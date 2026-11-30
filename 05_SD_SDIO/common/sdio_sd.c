/*
 * sdio_sd.c - register-level SD card driver for the STM32F4 SDIO controller.
 *
 * References:
 *   - SD Physical Layer Simplified Specification (sdcard.org), sections 4.2 (init), 4.7 (commands),
 *     4.9 (responses), 4.10 (card status), 5.1-5.3 (OCR, CID, CSD)
 *   - RM0090 section 31 (SDIO), section 10 (DMA)
 *   - ST's own implementation to compare with: Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_sd.c
 *     and stm32f4xx_ll_sdmmc.c (SDMMC_Cmd*, SDMMC_GetCmdResp*)
 *
 * Flow of sd_init():
 *   power on -> >=74 clocks -> CMD0 (idle) -> CMD8 (voltage check, v2 cards answer R7)
 *   -> loop CMD55+ACMD41 until OCR.busy=1 (CCS tells SDSC vs SDHC) -> CMD2 (CID)
 *   -> CMD3 (RCA) -> CMD9 (CSD) -> CMD7 (select, enter transfer state)
 *   -> CMD55+ACMD6 (4-bit bus) -> CMD16 (512-byte blocks, SDSC only) -> raise clock
 */
#include "sdio_sd.h"
#include "board.h"
#include <stddef.h>

volatile sd_stats_t sd_stats;

/* ---------------------------------------------------------------- constants */

#define CLKDIV_INIT         118U        /* 48 MHz / 120 = 400 kHz (identification max)   */
#define CLKDIV_DEFAULT_DATA   4U        /* 48 MHz / 6   = 8 MHz  (safe for CPU polling)    */

#define CMD_TIMEOUT_MS       100U
#define ACMD41_TIMEOUT_MS   1000U       /* spec: card must finish init within 1 s         */
#define BUSY_TIMEOUT_MS      500U       /* write programming time guard                   */
#define DATA_TIMEOUT_MS     1000U
#define DTIMER_CLOCKS  0x00FFFFFFU      /* hardware data timeout, in SDIO_CK cycles       */

/* R1 card status bits that mean "error" (same mask as SDMMC_OCR_ERRORBITS in the LL driver) */
#define R1_ERROR_BITS       0xFDFFE008U
#define R1_READY_FOR_DATA   (1U << 8)
#define R1_STATE(r1)        (((r1) >> 9) & 0xFU)
#define R1_STATE_TRAN       4U

#define OCR_BUSY            (1U << 31)  /* 1 = power-up routine finished                  */
#define OCR_CCS             (1U << 30)  /* card capacity status: 1 = SDHC/SDXC            */
#define OCR_HCS             (1U << 30)  /* host capacity support, in ACMD41 argument      */
#define OCR_VOLTAGE_3V2_3V4 0x00300000U /* 3.2-3.4 V window bits                          */

#define STA_CMD_DONE   (SDIO_STA_CMDREND | SDIO_STA_CCRCFAIL | SDIO_STA_CTIMEOUT)
#define STA_DATA_ERR   (SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT | SDIO_STA_RXOVERR | \
                        SDIO_STA_TXUNDERR | SDIO_STA_STBITERR)
#define ICR_ALL        (SDIO_ICR_CCRCFAILC | SDIO_ICR_DCRCFAILC | SDIO_ICR_CTIMEOUTC | \
                        SDIO_ICR_DTIMEOUTC | SDIO_ICR_TXUNDERRC | SDIO_ICR_RXOVERRC  | \
                        SDIO_ICR_CMDRENDC  | SDIO_ICR_CMDSENTC  | SDIO_ICR_DATAENDC  | \
                        SDIO_ICR_STBITERRC | SDIO_ICR_DBCKENDC  | SDIO_ICR_SDIOITC   | \
                        SDIO_ICR_CEATAENDC)

typedef enum { RESP_NONE, RESP_R1, RESP_R1B, RESP_R2, RESP_R3, RESP_R6, RESP_R7 } resp_t;

/* ---------------------------------------------------------------- hardware setup */

__attribute__((weak)) int sd_card_detect(void)
{
    return 1;
}

static void gpio_af12(GPIO_TypeDef *port, uint32_t pin, int pull_up)
{
    port->MODER   = (port->MODER   & ~(3U << (pin * 2U))) | (2U << (pin * 2U));   /* AF     */
    port->OSPEEDR |=  (3U << (pin * 2U));                                           /* v.high */
    port->OTYPER  &= ~(1U << pin);                                                  /* PP     */
    port->PUPDR   = (port->PUPDR   & ~(3U << (pin * 2U))) | ((pull_up ? 1U : 0U) << (pin * 2U));
    volatile uint32_t *afr = &port->AFR[pin >> 3];
    *afr = (*afr & ~(0xFU << ((pin & 7U) * 4U))) | (12U << ((pin & 7U) * 4U));
}

static void sdio_hw_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN | RCC_AHB1ENR_GPIODEN | RCC_AHB1ENR_DMA2EN;
    RCC->APB2ENR |= RCC_APB2ENR_SDIOEN;
    (void)RCC->APB2ENR;

    /* Reset the controller so a re-init starts from a known state */
    RCC->APB2RSTR |=  RCC_APB2RSTR_SDIORST;
    RCC->APB2RSTR &= ~RCC_APB2RSTR_SDIORST;

    /* D0..D3 and CMD need pull-ups (open-drain style bus idle high); CK does not */
    for (uint32_t p = 8U; p <= 11U; p++) gpio_af12(GPIOC, p, 1);
    gpio_af12(GPIOC, 12U, 0);
    gpio_af12(GPIOD, 2U, 1);

    NVIC_SetPriority(SDIO_IRQn, 5);
    NVIC_EnableIRQ(SDIO_IRQn);
    NVIC_SetPriority(DMA2_Stream3_IRQn, 6);
    NVIC_EnableIRQ(DMA2_Stream3_IRQn);
    NVIC_SetPriority(DMA2_Stream6_IRQn, 6);
    NVIC_EnableIRQ(DMA2_Stream6_IRQn);
}

void sd_set_clock_div(uint32_t div)
{
    /* Keep WIDBUS/CLKEN, replace CLKDIV. Never use NEGEDGE on F4 (errata: data corruption). */
    SDIO->CLKCR = (SDIO->CLKCR & ~SDIO_CLKCR_CLKDIV) | (div & SDIO_CLKCR_CLKDIV);
}

/* ---------------------------------------------------------------- command path */

static sd_err_t sd_cmd(uint8_t idx, uint32_t arg, resp_t rt, uint32_t *resp)
{
    uint32_t waitresp = 0U;
    if (rt == RESP_R2)        waitresp = SDIO_CMD_WAITRESP;      /* 11: long, 136 bits  */
    else if (rt != RESP_NONE) waitresp = SDIO_CMD_WAITRESP_0;    /* 01: short, 48 bits  */

    SDIO->ICR = ICR_ALL;
    SDIO->ARG = arg;
    SDIO->CMD = (idx & SDIO_CMD_CMDINDEX) | waitresp | SDIO_CMD_CPSMEN;

    uint32_t t0 = board_ms();
    uint32_t sta;

    if (rt == RESP_NONE) {
        while (!(SDIO->STA & SDIO_STA_CMDSENT)) {
            if ((board_ms() - t0) > CMD_TIMEOUT_MS) return SD_ERR_SW_TIMEOUT;
        }
        SDIO->ICR = ICR_ALL;
        return SD_OK;
    }

    do {
        sta = SDIO->STA;
        if ((board_ms() - t0) > CMD_TIMEOUT_MS) return SD_ERR_SW_TIMEOUT;
    } while (!(sta & STA_CMD_DONE));

    if (sta & SDIO_STA_CTIMEOUT) {
        sd_stats.cmd_timeout++;
        SDIO->ICR = ICR_ALL;
        return SD_ERR_CMD_TIMEOUT;
    }
    /* R3 (OCR) has no valid CRC7: the controller always flags CCRCFAIL for it */
    if ((sta & SDIO_STA_CCRCFAIL) && rt != RESP_R3) {
        sd_stats.cmd_crc++;
        SDIO->ICR = ICR_ALL;
        return SD_ERR_CMD_CRC;
    }
    /* R1/R1b/R6/R7 echo the command index; R2/R3 carry 0x3F there */
    if (rt != RESP_R2 && rt != RESP_R3 && (SDIO->RESPCMD & 0x3FU) != idx) {
        SDIO->ICR = ICR_ALL;
        return SD_ERR_CMD_INDEX;
    }

    if (resp) {
        resp[0] = SDIO->RESP1;
        if (rt == RESP_R2) {
            resp[1] = SDIO->RESP2;
            resp[2] = SDIO->RESP3;
            resp[3] = SDIO->RESP4;
        }
    }
    SDIO->ICR = ICR_ALL;
    return SD_OK;
}

static sd_err_t sd_cmd_r1(sd_card_t *c, uint8_t idx, uint32_t arg, resp_t rt)
{
    uint32_t r1 = 0;
    sd_err_t e = sd_cmd(idx, arg, rt, &r1);
    if (e != SD_OK) return e;
    c->last_r1 = r1;
    return (r1 & R1_ERROR_BITS) ? SD_ERR_CARD_STATUS : SD_OK;
}

static sd_err_t sd_acmd(sd_card_t *c, uint8_t idx, uint32_t arg, resp_t rt, uint32_t *resp)
{
    /* Application commands are always preceded by CMD55 (APP_CMD) with the card's RCA.
     * Before CMD3 (rca == 0) only the response itself is checked: a v1.x card may still
     * flag ILLEGAL_COMMAND left over from the CMD8 it did not understand. */
    sd_err_t e = (c->rca == 0U) ? sd_cmd(55, 0, RESP_R1, NULL)
                                : sd_cmd_r1(c, 55, (uint32_t)c->rca << 16, RESP_R1);
    if (e != SD_OK) return e;
    return sd_cmd(idx, arg, rt, resp);
}

/* Poll CMD13 (SEND_STATUS) until the card is back in TRAN state and ready for data.
 * This is how the end of a write (card "programming", D0 held low) is detected. */
static sd_err_t sd_wait_ready(sd_card_t *c, uint32_t timeout_ms)
{
    uint32_t t0 = board_ms();
    for (;;) {
        sd_err_t e = sd_cmd_r1(c, 13, (uint32_t)c->rca << 16, RESP_R1);
        if (e != SD_OK) return e;
        if ((c->last_r1 & R1_READY_FOR_DATA) && R1_STATE(c->last_r1) == R1_STATE_TRAN) return SD_OK;
        if ((board_ms() - t0) > timeout_ms) return SD_ERR_BUSY_TIMEOUT;
    }
}

/* ---------------------------------------------------------------- identification */

static uint32_t csd_block_count(const uint32_t csd[4])
{
    if ((csd[0] >> 30) == 1U) {
        /* CSD v2.0 (SDHC/SDXC): C_SIZE = bits [69:48]; capacity = (C_SIZE+1) * 512 KB */
        uint32_t c_size = ((csd[1] & 0x3FU) << 16) | (csd[2] >> 16);
        return (c_size + 1U) * 1024U;
    }
    /* CSD v1.0 (SDSC): capacity = (C_SIZE+1) * 2^(C_SIZE_MULT+2) * 2^READ_BL_LEN bytes */
    uint32_t read_bl_len = (csd[1] >> 16) & 0xFU;                          /* [83:80] */
    uint32_t c_size      = ((csd[1] & 0x3FFU) << 2) | (csd[2] >> 30);       /* [73:62] */
    uint32_t c_size_mult = (csd[2] >> 15) & 0x7U;                           /* [49:47] */
    uint32_t blocks = (c_size + 1U) << (c_size_mult + 2U);
    return blocks << read_bl_len >> 9;                                      /* / 512   */
}

sd_err_t sd_init(sd_card_t *c)
{
    sd_err_t e;
    uint32_t r[4];

    *c = (sd_card_t){ 0 };
    if (!sd_card_detect()) return SD_ERR_NO_CARD;

    sdio_hw_init();

    /* Power sequencing: controller power on, then let the card see >= 74 clocks at <= 400 kHz */
    SDIO->CLKCR = CLKDIV_INIT;                 /* 1-bit bus, rising edge, no power save   */
    SDIO->POWER = SDIO_POWER_PWRCTRL;          /* 11 = power on                           */
    board_delay_ms(2);
    SDIO->CLKCR |= SDIO_CLKCR_CLKEN;
    board_delay_ms(2);                         /* 2 ms at 400 kHz = 800 clocks            */

    /* CMD0 GO_IDLE_STATE */
    if ((e = sd_cmd(0, 0, RESP_NONE, NULL)) != SD_OK) return e;

    /* CMD8 SEND_IF_COND: VHS = 2.7-3.6 V, check pattern 0xAA. v1.x cards don't answer. */
    e = sd_cmd(8, 0x000001AAU, RESP_R7, r);
    if (e == SD_OK) {
        if ((r[0] & 0xFFFU) != 0x1AAU) return SD_ERR_UNUSABLE_CARD;
        c->spec_v2 = 1;
    } else if (e != SD_ERR_CMD_TIMEOUT) {
        return e;
    }

    /* ACMD41 SD_SEND_OP_COND until the card leaves "busy" (OCR bit 31 = 1) */
    uint32_t arg = 0x80000000U | OCR_VOLTAGE_3V2_3V4 | (c->spec_v2 ? OCR_HCS : 0U);
    uint32_t t0 = board_ms();
    do {
        if ((e = sd_acmd(c, 41, arg, RESP_R3, r)) != SD_OK) return e;
        c->ocr = r[0];
        if ((board_ms() - t0) > ACMD41_TIMEOUT_MS) return SD_ERR_INIT_TIMEOUT;
    } while (!(c->ocr & OCR_BUSY));
    c->high_capacity = (c->ocr & OCR_CCS) ? 1U : 0U;

    /* CMD2 ALL_SEND_CID (R2) */
    if ((e = sd_cmd(2, 0, RESP_R2, c->cid)) != SD_OK) return e;

    /* CMD3 SEND_RELATIVE_ADDR (R6): RCA in bits [31:16] */
    if ((e = sd_cmd(3, 0, RESP_R6, r)) != SD_OK) return e;
    c->rca = (uint16_t)(r[0] >> 16);

    /* CMD9 SEND_CSD (R2) */
    if ((e = sd_cmd(9, (uint32_t)c->rca << 16, RESP_R2, c->csd)) != SD_OK) return e;
    c->block_count = csd_block_count(c->csd);

    /* CMD7 SELECT_CARD (R1b): stand-by -> transfer state */
    if ((e = sd_cmd_r1(c, 7, (uint32_t)c->rca << 16, RESP_R1B)) != SD_OK) return e;
    if ((e = sd_wait_ready(c, BUSY_TIMEOUT_MS)) != SD_OK) return e;

    /* ACMD6 SET_BUS_WIDTH: arg 2 = 4-bit. Card first, then the controller. */
    if ((e = sd_acmd(c, 6, 2U, RESP_R1, r)) != SD_OK) return e;
    SDIO->CLKCR = (SDIO->CLKCR & ~SDIO_CLKCR_WIDBUS) | SDIO_CLKCR_WIDBUS_0;
    c->bus_width = 4;

    /* CMD16 SET_BLOCKLEN: SDHC/SDXC are fixed at 512, SDSC needs it */
    if (!c->high_capacity) {
        if ((e = sd_cmd_r1(c, 16, SD_BLOCK_SIZE, RESP_R1)) != SD_OK) return e;
    }

    /* Leave identification speed: 8 MHz default (polling-safe) */
    sd_set_clock_div(CLKDIV_DEFAULT_DATA);
    return SD_OK;
}

/* ---------------------------------------------------------------- data path helpers */

static void data_path_setup(uint32_t bytes, int card_to_host, int use_dma)
{
    SDIO->DTIMER = DTIMER_CLOCKS;
    SDIO->DLEN   = bytes;
    SDIO->DCTRL  = (9U << SDIO_DCTRL_DBLOCKSIZE_Pos)            /* 2^9 = 512-byte blocks */
                 | (card_to_host ? SDIO_DCTRL_DTDIR : 0U)
                 | (use_dma ? SDIO_DCTRL_DMAEN : 0U)
                 | SDIO_DCTRL_DTEN;
}

static sd_err_t data_error(uint32_t sta)
{
    if (sta & SDIO_STA_DTIMEOUT) { sd_stats.data_timeout++; return SD_ERR_DATA_TIMEOUT; }
    if (sta & SDIO_STA_DCRCFAIL) { sd_stats.data_crc++;     return SD_ERR_DATA_CRC; }
    if (sta & SDIO_STA_RXOVERR)  { sd_stats.rx_overrun++;   return SD_ERR_RX_OVERRUN; }
    if (sta & SDIO_STA_TXUNDERR) { sd_stats.tx_underrun++;  return SD_ERR_TX_UNDERRUN; }
    if (sta & SDIO_STA_STBITERR) { sd_stats.start_bit++;    return SD_ERR_START_BIT; }
    return SD_OK;
}

static uint32_t card_addr(const sd_card_t *c, uint32_t lba)
{
    return c->high_capacity ? lba : lba * SD_BLOCK_SIZE;     /* SDSC uses byte addresses */
}

static sd_err_t finish_transfer(sd_card_t *c, uint32_t count, sd_err_t result)
{
    SDIO->DCTRL = 0;
    if (count > 1U) {
        /* CMD12 STOP_TRANSMISSION ends an open-ended multi-block transfer (R1b) */
        sd_err_t e = sd_cmd_r1(c, 12, 0, RESP_R1B);
        if (result == SD_OK) result = e;
    }
    SDIO->ICR = ICR_ALL;
    sd_err_t e = sd_wait_ready(c, BUSY_TIMEOUT_MS);
    return (result == SD_OK) ? e : result;
}

/* ---------------------------------------------------------------- polling transfers */

sd_err_t sd_read_blocks(sd_card_t *c, uint32_t lba, uint32_t *buf, uint32_t count)
{
    if (!buf || !count || lba + count > c->block_count) return SD_ERR_PARAM;

    /* For reads, arm the data path before the command: data can follow the response quickly */
    data_path_setup(count * SD_BLOCK_SIZE, 1, 0);
    sd_err_t e = sd_cmd_r1(c, count > 1U ? 18 : 17, card_addr(c, lba), RESP_R1);
    if (e != SD_OK) return finish_transfer(c, 1, e);

    uint32_t remaining = count * (SD_BLOCK_SIZE / 4U);
    uint32_t t0 = board_ms();
    uint32_t sta;
    for (;;) {
        sta = SDIO->STA;
        if (sta & STA_DATA_ERR) break;
        if (sta & SDIO_STA_DATAEND) break;
        if ((sta & SDIO_STA_RXFIFOHF) && remaining >= 8U) {   /* FIFO half full = 8 words */
            for (int i = 0; i < 8; i++) *buf++ = SDIO->FIFO;
            remaining -= 8U;
        }
        if ((board_ms() - t0) > DATA_TIMEOUT_MS) return finish_transfer(c, count, SD_ERR_SW_TIMEOUT);
    }
    while ((SDIO->STA & SDIO_STA_RXDAVL) && remaining) {     /* drain what is left */
        *buf++ = SDIO->FIFO;
        remaining--;
    }
    e = data_error(sta);
    return finish_transfer(c, count, e);
}

sd_err_t sd_write_blocks(sd_card_t *c, uint32_t lba, const uint32_t *buf, uint32_t count)
{
    if (!buf || !count || lba + count > c->block_count) return SD_ERR_PARAM;

    /* For writes, send the command first, then start the data path */
    sd_err_t e = sd_cmd_r1(c, count > 1U ? 25 : 24, card_addr(c, lba), RESP_R1);
    if (e != SD_OK) return e;
    data_path_setup(count * SD_BLOCK_SIZE, 0, 0);

    uint32_t remaining = count * (SD_BLOCK_SIZE / 4U);
    uint32_t t0 = board_ms();
    uint32_t sta;
    for (;;) {
        sta = SDIO->STA;
        if (sta & STA_DATA_ERR) break;
        if (sta & SDIO_STA_DATAEND) break;
        if ((sta & SDIO_STA_TXFIFOHE) && remaining) {         /* FIFO half empty: room for 8 */
            uint32_t n = remaining < 8U ? remaining : 8U;
            for (uint32_t i = 0; i < n; i++) SDIO->FIFO = *buf++;
            remaining -= n;
        }
        if ((board_ms() - t0) > DATA_TIMEOUT_MS) return finish_transfer(c, count, SD_ERR_SW_TIMEOUT);
    }
    e = data_error(sta);
    return finish_transfer(c, count, e);
}

/* ---------------------------------------------------------------- DMA + interrupt transfers */

static volatile int      s_xfer_state;     /* 0 = running, 1 = DATAEND, <0 = -sd_err_t */
static volatile int      s_dma_state;      /* 0 = running, 1 = TC, -1 = error          */

void SDIO_IRQHandler(void)
{
    uint32_t sta = SDIO->STA & SDIO->MASK;
    sd_stats.sdio_irqs++;
    if (sta & STA_DATA_ERR) {
        s_xfer_state = -(int)data_error(sta);
    } else if (sta & SDIO_STA_DATAEND) {
        s_xfer_state = 1;
    }
    SDIO->ICR = sta;
    SDIO->MASK = 0;                         /* one-shot: re-armed for the next transfer */
}

static void dma_stream_irq(DMA_Stream_TypeDef *s, volatile uint32_t *isr, volatile uint32_t *ifcr,
                           uint32_t shift)
{
    uint32_t flags = (*isr >> shift) & 0x3DU;   /* FEIF|DMEIF|TEIF|HTIF|TCIF of one stream */
    *ifcr = flags << shift;
    sd_stats.dma_irqs++;
    if (flags & ((DMA_LISR_TEIF0 | DMA_LISR_DMEIF0))) {
        sd_stats.dma_error++;
        s_dma_state = -1;
    } else if (flags & DMA_LISR_TCIF0) {
        s_dma_state = 1;
    }
    (void)s;
}

/* Stream3: flags in LISR/LIFCR at bit 22. Stream6: HISR/HIFCR at bit 16. */
void DMA2_Stream3_IRQHandler(void) { dma_stream_irq(DMA2_Stream3, &DMA2->LISR, &DMA2->LIFCR, 22U); }
void DMA2_Stream6_IRQHandler(void) { dma_stream_irq(DMA2_Stream6, &DMA2->HISR, &DMA2->HIFCR, 16U); }

static void dma_setup(DMA_Stream_TypeDef *s, int card_to_host, uint32_t *mem)
{
    s->CR &= ~DMA_SxCR_EN;
    while (s->CR & DMA_SxCR_EN) { }
    if (s == DMA2_Stream3) DMA2->LIFCR = 0x3DU << 22;
    else                   DMA2->HIFCR = 0x3DU << 16;

    s->PAR  = (uint32_t)&SDIO->FIFO;
    s->M0AR = (uint32_t)mem;
    s->NDTR = 0;                               /* ignored: SDIO is the flow controller   */
    s->FCR  = DMA_SxFCR_DMDIS | DMA_SxFCR_FTH; /* FIFO on, full threshold (for bursts)   */
    s->CR   = (4U << DMA_SxCR_CHSEL_Pos)       /* channel 4 = SDIO                       */
            | DMA_SxCR_MBURST_0 | DMA_SxCR_PBURST_0   /* INCR4 bursts on both sides      */
            | DMA_SxCR_PL                      /* very high priority                     */
            | DMA_SxCR_MSIZE_1 | DMA_SxCR_PSIZE_1     /* 32-bit                          */
            | DMA_SxCR_MINC
            | DMA_SxCR_PFCTRL                  /* peripheral flow control: SDIO says stop */
            | (card_to_host ? 0U : DMA_SxCR_DIR_0)    /* 00 P->M, 01 M->P                 */
            | DMA_SxCR_TCIE | DMA_SxCR_TEIE | DMA_SxCR_DMEIE;
    s_dma_state = 0;
    s->CR |= DMA_SxCR_EN;
}

static sd_err_t wait_dma_transfer(void)
{
    uint32_t t0 = board_ms();
    while (s_xfer_state == 0 || (s_xfer_state == 1 && s_dma_state == 0)) {
        if (s_dma_state < 0) return SD_ERR_DMA;
        if ((board_ms() - t0) > DATA_TIMEOUT_MS) return SD_ERR_SW_TIMEOUT;
        __WFI();                               /* CPU sleeps; IRQs wake it               */
    }
    if (s_xfer_state < 0) return (sd_err_t)(-s_xfer_state);
    return (s_dma_state < 0) ? SD_ERR_DMA : SD_OK;
}

sd_err_t sd_read_blocks_dma(sd_card_t *c, uint32_t lba, uint32_t *buf, uint32_t count)
{
    if (!buf || !count || lba + count > c->block_count || ((uint32_t)buf & 0xFU)) return SD_ERR_PARAM;

    s_xfer_state = 0;
    dma_setup(DMA2_Stream3, 1, buf);
    SDIO->ICR  = ICR_ALL;
    SDIO->MASK = SDIO_MASK_DATAENDIE | SDIO_MASK_DCRCFAILIE | SDIO_MASK_DTIMEOUTIE |
                 SDIO_MASK_RXOVERRIE | SDIO_MASK_STBITERRIE;
    data_path_setup(count * SD_BLOCK_SIZE, 1, 1);

    sd_err_t e = sd_cmd_r1(c, count > 1U ? 18 : 17, card_addr(c, lba), RESP_R1);
    if (e == SD_OK) e = wait_dma_transfer();
    SDIO->MASK = 0;
    DMA2_Stream3->CR &= ~DMA_SxCR_EN;
    return finish_transfer(c, count, e);
}

sd_err_t sd_write_blocks_dma(sd_card_t *c, uint32_t lba, const uint32_t *buf, uint32_t count)
{
    if (!buf || !count || lba + count > c->block_count || ((uint32_t)buf & 0xFU)) return SD_ERR_PARAM;

    sd_err_t e = sd_cmd_r1(c, count > 1U ? 25 : 24, card_addr(c, lba), RESP_R1);
    if (e != SD_OK) return e;

    s_xfer_state = 0;
    dma_setup(DMA2_Stream6, 0, (uint32_t *)buf);
    SDIO->ICR  = ICR_ALL;
    SDIO->MASK = SDIO_MASK_DATAENDIE | SDIO_MASK_DCRCFAILIE | SDIO_MASK_DTIMEOUTIE |
                 SDIO_MASK_TXUNDERRIE | SDIO_MASK_STBITERRIE;
    data_path_setup(count * SD_BLOCK_SIZE, 0, 1);

    e = wait_dma_transfer();
    SDIO->MASK = 0;
    DMA2_Stream6->CR &= ~DMA_SxCR_EN;
    return finish_transfer(c, count, e);
}

/* ---------------------------------------------------------------- helpers */

const char *sd_err_str(sd_err_t e)
{
    static const char *const names[] = {
        "OK", "NO_CARD", "CMD_TIMEOUT", "CMD_CRC", "CMD_INDEX", "UNUSABLE_CARD",
        "INIT_TIMEOUT", "CARD_STATUS", "DATA_TIMEOUT", "DATA_CRC", "RX_OVERRUN",
        "TX_UNDERRUN", "START_BIT", "DMA", "BUSY_TIMEOUT", "SW_TIMEOUT", "PARAM"
    };
    return ((unsigned)e < sizeof(names) / sizeof(names[0])) ? names[e] : "?";
}

/* CID layout (bits): MID [127:120], OID [119:104], PNM [103:64], PRV [63:56], PSN [55:24] */
uint8_t sd_cid_mid(const sd_card_t *c) { return (uint8_t)(c->cid[0] >> 24); }

void sd_cid_pnm(const sd_card_t *c, char out[6])
{
    out[0] = (char)(c->cid[0] & 0xFFU);
    out[1] = (char)(c->cid[1] >> 24);
    out[2] = (char)(c->cid[1] >> 16);
    out[3] = (char)(c->cid[1] >> 8);
    out[4] = (char)(c->cid[1]);
    out[5] = '\0';
}

uint32_t sd_cid_psn(const sd_card_t *c) { return (c->cid[2] << 8) | (c->cid[3] >> 24); }
uint8_t  sd_csd_version(const sd_card_t *c) { return (uint8_t)(c->csd[0] >> 30); }
