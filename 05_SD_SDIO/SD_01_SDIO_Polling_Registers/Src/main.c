/*
 * SD_01_SDIO_Polling_Registers - STM32F439NI, registers only (no HAL)
 *
 * Bring up a microSD card over the SDIO controller and talk to it in polling mode:
 *   1. clock tree: PLL48CLK = 48 MHz for SDIO (common/board.c)
 *   2. SD identification: CMD0, CMD8, ACMD41, CMD2, CMD3, CMD9, CMD7, ACMD6 (common/sdio_sd.c)
 *   3. decode CID (who made the card) and CSD (capacity)
 *   4. read block 0 (MBR), check the 0x55AA signature, print the partition table
 *   5. optional write/read-back test (OFF by default: it overwrites one block!)
 *
 * Output: USART1 115200 8N1 (PA9/PA10).  LED1 = OK, LED3 = error.
 * Debug: put a breakpoint in sd_cmd() and watch SDIO->STA / RESP1 per command,
 *        or probe CK/CMD/D0 with a logic analyser (decode as "SD card / SDIO").
 */
#include "board.h"
#include "log.h"
#include "sdio_sd.h"

/* Set to 1 to write a test pattern to WRITE_TEST_LBA and read it back. DESTROYS that block. */
#define SD_ENABLE_WRITE_TEST   0
#define WRITE_TEST_LBA         (card.block_count - 1U)    /* last block of the card */

static sd_card_t card;
static uint32_t  block[SD_BLOCK_SIZE / 4] __attribute__((aligned(16)));

static void fail(const char *what, sd_err_t e)
{
    log_str("ERROR in "); log_str(what); log_str(": "); log_str(sd_err_str(e));
    log_str("  (last R1 = 0x"); log_hex(card.last_r1, 8); log_str(")\n");
    board_led(3, 1);
    while (1) { __WFI(); }
}

static void print_card_info(void)
{
    char pnm[6];
    sd_cid_pnm(&card, pnm);
    log_str("\n--- card ---\n");
    log_str("type        : "); log_str(card.high_capacity ? "SDHC/SDXC (block addressing)\n"
                                                         : "SDSC (byte addressing)\n");
    log_str("spec        : "); log_str(card.spec_v2 ? "2.0 or later (answered CMD8)\n" : "1.x\n");
    log_kv_hex("OCR         ", card.ocr);
    log_kv_hex("RCA         ", card.rca);
    log_str("CID MID/PNM : 0x"); log_hex(sd_cid_mid(&card), 2); log_str(" / "); log_str(pnm); log_str("\n");
    log_kv_hex("CID PSN     ", sd_cid_psn(&card));
    log_kv_dec("CSD version ", sd_csd_version(&card) + 1U);
    log_kv_dec("blocks      ", card.block_count);
    log_kv_dec("size MB     ", card.block_count / 2048U);
    log_kv_dec("bus width   ", card.bus_width);
}

static void print_mbr(const uint8_t *b)
{
    log_str("\n--- block 0 ---\n");
    log_hexdump(b, 64);
    log_str("...\n");
    log_hexdump(b + 0x1B0, 0x50);
    if (b[510] != 0x55 || b[511] != 0xAA) {
        log_str("no 0x55AA boot signature (raw card or no MBR)\n");
        return;
    }
    for (int i = 0; i < 4; i++) {
        const uint8_t *p = b + 0x1BE + 16 * i;
        uint32_t start = p[8] | (p[9] << 8) | (p[10] << 16) | ((uint32_t)p[11] << 24);
        uint32_t size  = p[12] | (p[13] << 8) | (p[14] << 16) | ((uint32_t)p[15] << 24);
        if (p[4] == 0) continue;
        log_str("partition "); log_dec(i + 1); log_str(": type 0x"); log_hex(p[4], 2);
        log_str(p[4] == 0x0C || p[4] == 0x0B ? " (FAT32)" : p[4] == 0x07 ? " (exFAT/NTFS)" : "");
        log_str("  start LBA "); log_dec(start); log_str("  blocks "); log_dec(size); log_str("\n");
    }
}

int main(void)
{
    board_init();
    log_init();
    log_str("\n\nSD_01: SDIO polling driver (registers only)\n");

    sd_err_t e = sd_init(&card);
    if (e != SD_OK) fail("sd_init", e);
    print_card_info();

    e = sd_read_blocks(&card, 0, block, 1);
    if (e != SD_OK) fail("read block 0", e);
    print_mbr((const uint8_t *)block);

#if SD_ENABLE_WRITE_TEST
    for (uint32_t i = 0; i < SD_BLOCK_SIZE / 4; i++) block[i] = 0xA5000000U | i;
    e = sd_write_blocks(&card, WRITE_TEST_LBA, block, 1);
    if (e != SD_OK) fail("write", e);
    for (uint32_t i = 0; i < SD_BLOCK_SIZE / 4; i++) block[i] = 0;
    e = sd_read_blocks(&card, WRITE_TEST_LBA, block, 1);
    if (e != SD_OK) fail("read back", e);
    for (uint32_t i = 0; i < SD_BLOCK_SIZE / 4; i++) {
        if (block[i] != (0xA5000000U | i)) fail("compare", SD_ERR_DATA_CRC);
    }
    log_str("write/read-back test: OK\n");
#endif

    log_str("\nstats: cmd_timeout="); log_dec(sd_stats.cmd_timeout);
    log_str(" cmd_crc=");      log_dec(sd_stats.cmd_crc);
    log_str(" data_crc=");     log_dec(sd_stats.data_crc);
    log_str(" data_timeout="); log_dec(sd_stats.data_timeout);
    log_str(" rx_overrun=");   log_dec(sd_stats.rx_overrun);
    log_str("\nDONE\n");
    board_led(1, 1);
    while (1) { __WFI(); }
}
