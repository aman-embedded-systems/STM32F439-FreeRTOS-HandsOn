/*
 * SD_02_SDIO_DMA_IRQ_Registers - STM32F439NI, registers only (no HAL)
 *
 * Same driver as SD_01, but data moves by DMA2 (Stream3 RX / Stream6 TX, channel 4)
 * with the SDIO as flow controller, and the end of transfer / errors arrive by interrupt
 * (SDIO_IRQHandler, DMA2_Streamx_IRQHandler in common/sdio_sd.c).
 *
 * What it shows (the topics in an SD/SDIO driver job):
 *   - polling vs DMA: same data, compare block 0 read both ways
 *   - throughput: multi-block reads (CMD18 + CMD12) at different SDIO_CK speeds,
 *     timed with the DWT cycle counter -> KB/s
 *   - error handling: every CRC/timeout/overrun/DMA error is counted in sd_stats
 *   - why DMA matters: polling at 24 MHz overruns the FIFO (RX_OVERRUN), DMA does not
 *
 * Output: USART1 115200 8N1 (PA9/PA10).  LED1 = OK, LED3 = error.
 */
#include "board.h"
#include "log.h"
#include "sdio_sd.h"

#define CHUNK_BLOCKS   32U                     /* 16 KB per CMD18                    */
#define TEST_BLOCKS    2048U                   /* 1 MB read per speed                */

static sd_card_t card;
static uint32_t  buf_dma[CHUNK_BLOCKS * SD_BLOCK_SIZE / 4] __attribute__((aligned(16)));
static uint32_t  buf_cpu[SD_BLOCK_SIZE / 4]                 __attribute__((aligned(16)));

static void fail(const char *what, sd_err_t e)
{
    log_str("ERROR in "); log_str(what); log_str(": "); log_str(sd_err_str(e)); log_str("\n");
    board_led(3, 1);
    while (1) { __WFI(); }
}

typedef sd_err_t (*read_fn)(sd_card_t *, uint32_t, uint32_t *, uint32_t);

/* Read TEST_BLOCKS starting at LBA 0 and print KB/s. Returns the first error. */
static sd_err_t throughput(const char *name, read_fn fn, uint32_t clkdiv)
{
    sd_set_clock_div(clkdiv);
    uint32_t blocks = TEST_BLOCKS < card.block_count ? TEST_BLOCKS : card.block_count;
    uint32_t start = board_cycles();
    sd_err_t e = SD_OK;
    for (uint32_t lba = 0; lba < blocks && e == SD_OK; lba += CHUNK_BLOCKS) {
        e = fn(&card, lba, buf_dma, CHUNK_BLOCKS);
    }
    uint32_t cycles = board_cycles() - start;
    uint32_t us = cycles / (SystemCoreClock / 1000000U);

    log_str(name); log_str("  SDIO_CK=");
    log_dec(BOARD_SDIOCLK_HZ / (clkdiv + 2U) / 1000U); log_str(" kHz  ");
    if (e != SD_OK) {
        log_str("FAILED: "); log_str(sd_err_str(e)); log_str("\n");
    } else {
        log_dec((uint32_t)((uint64_t)blocks * SD_BLOCK_SIZE * 1000000U / 1024U / (us ? us : 1U)));
        log_str(" KB/s\n");
    }
    return e;
}

int main(void)
{
    board_init();
    log_init();
    log_str("\n\nSD_02: SDIO DMA + interrupt driver (registers only)\n");

    sd_err_t e = sd_init(&card);
    if (e != SD_OK) fail("sd_init", e);
    log_kv_dec("card blocks", card.block_count);

    /* 1. Same block, two paths */
    if ((e = sd_read_blocks(&card, 0, buf_cpu, 1)) != SD_OK)     fail("polling read", e);
    if ((e = sd_read_blocks_dma(&card, 0, buf_dma, 1)) != SD_OK) fail("DMA read", e);
    for (unsigned i = 0; i < SD_BLOCK_SIZE / 4; i++) {
        if (buf_cpu[i] != buf_dma[i]) fail("polling vs DMA compare", SD_ERR_DATA_CRC);
    }
    log_str("block 0: polling == DMA\n\n");

    /* 2. Throughput. clkdiv 4 = 8 MHz, 1 = 16 MHz, 0 = 24 MHz (SD default-speed max 25 MHz) */
    log_str("--- throughput, 1 MB multi-block reads ---\n");
    throughput("polling ", sd_read_blocks, 4);
    throughput("DMA     ", sd_read_blocks_dma, 4);
    throughput("DMA     ", sd_read_blocks_dma, 1);
    throughput("DMA     ", sd_read_blocks_dma, 0);
    /* Expected to fail with RX_OVERRUN at -O0: the CPU cannot empty the FIFO at 24 MHz x 4 bit */
    throughput("polling ", sd_read_blocks, 0);
    sd_set_clock_div(4);

    log_str("\n--- error counters ---\n");
    log_kv_dec("cmd_timeout ", sd_stats.cmd_timeout);
    log_kv_dec("cmd_crc     ", sd_stats.cmd_crc);
    log_kv_dec("data_timeout", sd_stats.data_timeout);
    log_kv_dec("data_crc    ", sd_stats.data_crc);
    log_kv_dec("rx_overrun  ", sd_stats.rx_overrun);
    log_kv_dec("tx_underrun ", sd_stats.tx_underrun);
    log_kv_dec("dma_error   ", sd_stats.dma_error);
    log_kv_dec("sdio_irqs   ", sd_stats.sdio_irqs);
    log_kv_dec("dma_irqs    ", sd_stats.dma_irqs);
    log_str("DONE\n");
    board_led(1, 1);
    while (1) { __WFI(); }
}
