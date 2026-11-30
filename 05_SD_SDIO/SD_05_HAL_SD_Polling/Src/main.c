/*
 * SD_05_HAL_SD_Polling - SD card with the ST HAL driver, polling mode
 *
 * The HAL version of SD_01. Compare the two side by side:
 *   SD_01 sd_init()        <->  HAL_SD_Init() + HAL_SD_ConfigWideBusOperation()
 *   SD_01 sd_read_blocks() <->  HAL_SD_ReadBlocks()
 *   SD_01 card fields      <->  HAL_SD_GetCardInfo / GetCardCID / GetCardCSD
 * Ctrl+Click any HAL_SD_* call to read its implementation in stm32f4xx_hal_sd.c.
 *
 * Steps: init card -> print info -> read block 0 (MBR) -> optional write/read-back
 *        -> erase test (CMD32/CMD33/CMD38, also optional)
 * Output: printf on USART1 115200 8N1. LED1 = OK, LED3 = error.
 */
#include "hal_board.h"
#include "sd_hal_port.h"
#include <string.h>

/* 1 = write a pattern to the LAST block of the card and read it back. DESTROYS that block. */
#define SD_ENABLE_WRITE_TEST  0

#define SD_CLOCK_DIV          2U          /* 48 MHz / 4 = 12 MHz: safe for CPU polling */
#define SD_TIMEOUT_MS         1000U

static uint8_t block[BLOCKSIZE] __attribute__((aligned(4)));

static void fail(const char *what)
{
    uint32_t err = HAL_SD_GetError(&hsd);
    printf("ERROR in %s: HAL error 0x%08lX (%s), state %d\n",
           what, (unsigned long)err, sd_hal_error_str(err), (int)HAL_SD_GetState(&hsd));
    Error_Handler();
}

static void print_card_info(void)
{
    HAL_SD_CardInfoTypeDef info;
    HAL_SD_CardCIDTypeDef  cid;
    HAL_SD_CardCSDTypeDef  csd;
    HAL_SD_GetCardInfo(&hsd, &info);
    HAL_SD_GetCardCID(&hsd, &cid);
    HAL_SD_GetCardCSD(&hsd, &csd);

    char pnm[6] = {
        (char)(cid.ProdName1 >> 24), (char)(cid.ProdName1 >> 16), (char)(cid.ProdName1 >> 8),
        (char)(cid.ProdName1), (char)cid.ProdName2, 0
    };
    printf("\n--- card (HAL_SD_GetCardInfo / CID / CSD) ---\n");
    printf("type         : %s\n", info.CardType == CARD_SDHC_SDXC ? "SDHC/SDXC" : "SDSC");
    printf("version      : %s\n", info.CardVersion == CARD_V2_X ? "2.x+" : "1.x");
    printf("RCA          : 0x%04lX\n", (unsigned long)info.RelCardAdd);
    printf("manufacturer : 0x%02X  product: %s  serial: 0x%08lX\n",
           cid.ManufacturerID, pnm, (unsigned long)cid.ProdSN);
    printf("CSD struct   : %u, max bus clock code 0x%02X\n", csd.CSDStruct, csd.MaxBusClkFrec);
    printf("blocks       : %lu x %lu bytes = %lu MB\n", (unsigned long)info.LogBlockNbr,
           (unsigned long)info.LogBlockSize,
           (unsigned long)(info.LogBlockNbr / 2048U));
}

int main(void)
{
    hal_board_init();
    printf("\n\nSD_05: HAL SD driver, polling mode (SYSCLK %lu MHz)\n",
           (unsigned long)(SystemCoreClock / 1000000U));

    if (sd_hal_init(SD_CLOCK_DIV) != HAL_OK) fail("sd_hal_init");
    print_card_info();

    /* Block address in BLOCKS: the HAL multiplies by 512 itself for SDSC cards */
    if (HAL_SD_ReadBlocks(&hsd, block, 0, 1, SD_TIMEOUT_MS) != HAL_OK) fail("HAL_SD_ReadBlocks");
    if (sd_hal_wait_ready(SD_TIMEOUT_MS) != HAL_OK) fail("wait ready");
    printf("\nblock 0 signature: %02X %02X (%s)\n", block[510], block[511],
           (block[510] == 0x55 && block[511] == 0xAA) ? "MBR/boot sector found" : "no 0x55AA");

#if SD_ENABLE_WRITE_TEST
    HAL_SD_CardInfoTypeDef info;
    HAL_SD_GetCardInfo(&hsd, &info);
    uint32_t lba = info.LogBlockNbr - 1U;
    for (unsigned i = 0; i < BLOCKSIZE; i++) block[i] = (uint8_t)(i ^ 0x5A);

    if (HAL_SD_WriteBlocks(&hsd, block, lba, 1, SD_TIMEOUT_MS) != HAL_OK) fail("HAL_SD_WriteBlocks");
    if (sd_hal_wait_ready(SD_TIMEOUT_MS) != HAL_OK) fail("wait after write");  /* card programming */

    memset(block, 0, sizeof block);
    if (HAL_SD_ReadBlocks(&hsd, block, lba, 1, SD_TIMEOUT_MS) != HAL_OK) fail("read back");
    if (sd_hal_wait_ready(SD_TIMEOUT_MS) != HAL_OK) fail("wait after read");
    for (unsigned i = 0; i < BLOCKSIZE; i++) {
        if (block[i] != (uint8_t)(i ^ 0x5A)) fail("compare");
    }
    printf("write/read-back of block %lu: OK\n", (unsigned long)lba);

    /* Erase = CMD32 (start) + CMD33 (end) + CMD38. Erased data reads as all 0 or all 1 (SCR bit) */
    if (HAL_SD_Erase(&hsd, lba, lba) != HAL_OK) fail("HAL_SD_Erase");
    if (sd_hal_wait_ready(SD_TIMEOUT_MS) != HAL_OK) fail("wait after erase");
    printf("erase of block %lu: OK\n", (unsigned long)lba);
#endif

    printf("DONE\n");
    hal_board_led(1, 1);
    while (1) { __WFI(); }
}
