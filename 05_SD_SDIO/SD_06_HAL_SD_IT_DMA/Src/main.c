/*
 * SD_06_HAL_SD_IT_DMA - the three HAL SD transfer modes on the same card, timed
 *
 *   polling : HAL_SD_ReadBlocks()      CPU busy-waits and drains the FIFO
 *   IT      : HAL_SD_ReadBlocks_IT()   SDIO_IRQHandler -> HAL_SD_IRQHandler drains the FIFO
 *                                       on every RXFIFOHF interrupt (8 words), CPU free between
 *   DMA     : HAL_SD_ReadBlocks_DMA()  DMA2 Stream3 moves the data, one SDIO IRQ at the end
 *   (all three end in HAL_SD_RxCpltCallback for IT/DMA, see common_hal/sd_hal_port.c)
 *
 * Prints KB/s for each mode and SDIO clock, the number of SDIO interrupts per MB
 * (IT mode = thousands, DMA mode = a few), and checks all three return the same data.
 * Read-only: nothing is written to the card.
 * Output: printf on USART1 115200 8N1. LED1 = OK, LED3 = error.
 */
#include "hal_board.h"
#include "sd_hal_port.h"
#include <string.h>

#define CHUNK_BLOCKS  32U                         /* 16 KB per multi-block command */
#define TEST_BLOCKS   2048U                       /* 1 MB per measurement          */
#define TIMEOUT_MS    2000U

static uint8_t buf[CHUNK_BLOCKS * BLOCKSIZE] __attribute__((aligned(16)));
static uint8_t ref[BLOCKSIZE]                __attribute__((aligned(16)));

static volatile uint32_t sdio_irq_count;

/* Count SDIO interrupts (hook called from SDIO_IRQHandler in sd_hal_port.c) */
void sd_hal_sdio_irq_hook(void) { sdio_irq_count++; }

typedef enum { MODE_POLL, MODE_IT, MODE_DMA } xfer_mode_t;
static const char *const mode_name[] = { "polling", "IT     ", "DMA    " };

static HAL_StatusTypeDef read_chunk(xfer_mode_t m, uint32_t lba, uint32_t n)
{
    HAL_StatusTypeDef st;
    sd_rx_done = 0;
    sd_error   = 0;
    switch (m) {
    case MODE_POLL:
        st = HAL_SD_ReadBlocks(&hsd, buf, lba, n, TIMEOUT_MS);
        break;
    case MODE_IT:
        st = HAL_SD_ReadBlocks_IT(&hsd, buf, lba, n);
        if (st == HAL_OK) st = sd_hal_wait_rx(TIMEOUT_MS);
        break;
    default:
        st = HAL_SD_ReadBlocks_DMA(&hsd, buf, lba, n);
        if (st == HAL_OK) st = sd_hal_wait_rx(TIMEOUT_MS);
        break;
    }
    if (st == HAL_OK) st = sd_hal_wait_ready(TIMEOUT_MS);
    return st;
}

static void measure(xfer_mode_t m, uint32_t clock_div)
{
    HAL_SD_CardInfoTypeDef info;
    HAL_SD_GetCardInfo(&hsd, &info);
    uint32_t blocks = TEST_BLOCKS < info.LogBlockNbr ? TEST_BLOCKS : info.LogBlockNbr;

    sd_hal_set_clock_div(clock_div);
    uint32_t irq0 = sdio_irq_count;
    uint32_t c0 = hal_board_cycles();
    HAL_StatusTypeDef st = HAL_OK;
    for (uint32_t lba = 0; lba < blocks && st == HAL_OK; lba += CHUNK_BLOCKS) {
        st = read_chunk(m, lba, CHUNK_BLOCKS);
    }
    uint32_t us = (hal_board_cycles() - c0) / (SystemCoreClock / 1000000U);

    printf("%s  SDIO_CK %5lu kHz  ", mode_name[m], (unsigned long)(48000U / (clock_div + 2U)));
    if (st != HAL_OK) {
        uint32_t err = HAL_SD_GetError(&hsd);
        printf("FAILED: %s\n", sd_hal_error_str(err));
        /* Recover: abort leaves the HAL state machine READY again */
        HAL_SD_Abort(&hsd);
        hsd.ErrorCode = HAL_SD_ERROR_NONE;
        sd_hal_wait_ready(TIMEOUT_MS);
        return;
    }
    printf("%5lu KB/s   SDIO IRQs: %lu\n",
           (unsigned long)((uint64_t)blocks * BLOCKSIZE * 1000000U / 1024U / (us ? us : 1U)),
           (unsigned long)(sdio_irq_count - irq0));
}

int main(void)
{
    hal_board_init();
    printf("\n\nSD_06: HAL SD polling vs IT vs DMA (SYSCLK %lu MHz)\n",
           (unsigned long)(SystemCoreClock / 1000000U));

    if (sd_hal_init(2U) != HAL_OK) {
        printf("init failed: %s\n", sd_hal_error_str(HAL_SD_GetError(&hsd)));
        Error_Handler();
    }

    /* Same block through all three paths */
    for (xfer_mode_t m = MODE_POLL; m <= MODE_DMA; m++) {
        if (read_chunk(m, 0, 1) != HAL_OK) {
            printf("%s read of block 0 failed: %s\n", mode_name[m], sd_hal_error_str(HAL_SD_GetError(&hsd)));
            Error_Handler();
        }
        if (m == MODE_POLL) memcpy(ref, buf, BLOCKSIZE);
        else if (memcmp(ref, buf, BLOCKSIZE) != 0) {
            printf("%s data differs from polling!\n", mode_name[m]);
            Error_Handler();
        }
    }
    printf("block 0 identical in polling / IT / DMA mode\n\n");

    printf("--- 1 MB multi-block reads ---\n");
    measure(MODE_POLL, 2U);     /* 12 MHz */
    measure(MODE_IT,   2U);
    measure(MODE_DMA,  2U);
    measure(MODE_DMA,  0U);     /* 24 MHz: SD default-speed limit is 25 MHz */
    measure(MODE_IT,   0U);     /* IRQ every 32 bytes at 12 MB/s: may overrun */
    sd_hal_set_clock_div(2U);

    printf("DONE\n");
    hal_board_led(1, 1);
    while (1) { __WFI(); }
}
