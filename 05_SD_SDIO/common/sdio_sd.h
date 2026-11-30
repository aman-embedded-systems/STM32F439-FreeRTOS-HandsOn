/*
 * sdio_sd.h - register-level SD card driver for the STM32F4 SDIO controller
 *
 * Written for learning: every step of the SD Physical Layer spec is visible.
 * Supports SDSC (v1.x / v2.0) and SDHC/SDXC cards, 1-bit identification then 4-bit data,
 * polling (CPU reads/writes the FIFO) and DMA + interrupt data transfers.
 *
 * Pins (STM324x9I-EVAL microSD slot), AF12:
 *   SDIO_D0..D3 = PC8..PC11, SDIO_CK = PC12, SDIO_CMD = PD2
 * DMA (as in ST's BSP): RX = DMA2 Stream3 Channel4, TX = DMA2 Stream6 Channel4
 *
 * Buffers are uint32_t-aligned (the SDIO FIFO is 32 bits wide). For DMA keep them
 * 16-byte aligned (4-beat bursts) and in normal SRAM (not the 64 KB CCM RAM).
 */
#ifndef SDIO_SD_H
#define SDIO_SD_H

#include <stdint.h>

#define SD_BLOCK_SIZE  512U

typedef enum {
    SD_OK = 0,
    SD_ERR_NO_CARD,          /* card-detect says empty slot                          */
    SD_ERR_CMD_TIMEOUT,      /* no response within 64 SDIO_CK (STA.CTIMEOUT)          */
    SD_ERR_CMD_CRC,          /* response CRC7 wrong (STA.CCRCFAIL)                    */
    SD_ERR_CMD_INDEX,        /* response belongs to another command                  */
    SD_ERR_UNUSABLE_CARD,    /* CMD8 echo mismatch / voltage not supported           */
    SD_ERR_INIT_TIMEOUT,     /* ACMD41 never reported "power-up done" (OCR bit 31)   */
    SD_ERR_CARD_STATUS,      /* R1 card status has an error bit set                  */
    SD_ERR_DATA_TIMEOUT,     /* STA.DTIMEOUT                                         */
    SD_ERR_DATA_CRC,         /* STA.DCRCFAIL (read: CRC16 bad, write: card CRC status)*/
    SD_ERR_RX_OVERRUN,       /* STA.RXOVERR: FIFO not emptied fast enough            */
    SD_ERR_TX_UNDERRUN,      /* STA.TXUNDERR: FIFO not filled fast enough            */
    SD_ERR_START_BIT,        /* STA.STBITERR: start bit missing on a data line       */
    SD_ERR_DMA,              /* DMA transfer/direct-mode error                       */
    SD_ERR_BUSY_TIMEOUT,     /* card stayed in programming state too long            */
    SD_ERR_SW_TIMEOUT,       /* our own guard timer expired                          */
    SD_ERR_PARAM
} sd_err_t;

typedef struct {
    uint8_t  spec_v2;        /* answered CMD8 -> Physical Layer 2.0 or later         */
    uint8_t  high_capacity;  /* OCR.CCS: SDHC/SDXC, block addressing                 */
    uint8_t  bus_width;      /* 1 or 4                                                */
    uint16_t rca;            /* relative card address from CMD3                      */
    uint32_t ocr;
    uint32_t cid[4];         /* RESP1..4 of CMD2 (bits 127..0)                       */
    uint32_t csd[4];         /* RESP1..4 of CMD9                                      */
    uint32_t block_count;    /* capacity in 512-byte blocks                          */
    uint32_t last_r1;        /* last R1 card status                                  */
} sd_card_t;

/* Error counters: what a field engineer looks at first */
typedef struct {
    uint32_t cmd_timeout, cmd_crc, data_timeout, data_crc;
    uint32_t rx_overrun, tx_underrun, start_bit, dma_error;
    uint32_t sdio_irqs, dma_irqs;
} sd_stats_t;

extern volatile sd_stats_t sd_stats;

/* Card detect hook. Default (weak) returns 1. On the STM324x9I-EVAL the detect switch
 * goes through the I2C IO expander, so the HAL examples use BSP_SD_IsDetected() instead. */
int sd_card_detect(void);

sd_err_t sd_init(sd_card_t *card);

/* Polling mode: CPU moves data through the 32-word FIFO */
sd_err_t sd_read_blocks(sd_card_t *card, uint32_t lba, uint32_t *buf, uint32_t count);
sd_err_t sd_write_blocks(sd_card_t *card, uint32_t lba, const uint32_t *buf, uint32_t count);

/* DMA + interrupt mode: DMA2 moves the data, SDIO_IRQHandler reports the end/errors */
sd_err_t sd_read_blocks_dma(sd_card_t *card, uint32_t lba, uint32_t *buf, uint32_t count);
sd_err_t sd_write_blocks_dma(sd_card_t *card, uint32_t lba, const uint32_t *buf, uint32_t count);

/* SDIO_CK = 48 MHz / (div + 2). Polling is safe up to ~8 MHz at -O0; DMA can use 24 MHz. */
void sd_set_clock_div(uint32_t div);

const char *sd_err_str(sd_err_t e);

/* CID / CSD field helpers */
uint8_t  sd_cid_mid(const sd_card_t *c);          /* manufacturer ID          */
void     sd_cid_pnm(const sd_card_t *c, char out[6]); /* product name (5 chars) */
uint32_t sd_cid_psn(const sd_card_t *c);          /* serial number            */
uint8_t  sd_csd_version(const sd_card_t *c);      /* 0 = v1 (SDSC), 1 = v2    */

#endif
