/*
 * sd_hal_port.h - SD card on the HAL driver (stm32f4xx_hal_sd.c), board glue for STM324x9I-EVAL
 *
 * What lives where (follow with Ctrl+Click):
 *   HAL_SD_Init()            -> SD_PowerON() (CMD0, CMD8, ACMD41) -> SD_InitCard() (CMD2, CMD3, CMD9, CMD7)
 *   HAL_SD_MspInit()         -> here: clocks, GPIO AF12, DMA2 streams, NVIC (the "MSP" = board part)
 *   HAL_SD_ReadBlocks()      -> polling: CPU drains the FIFO
 *   HAL_SD_ReadBlocks_IT()   -> SDIO_IRQHandler -> HAL_SD_IRQHandler moves 8 words per FIFO-half IRQ
 *   HAL_SD_ReadBlocks_DMA()  -> DMA2 Stream3 + SDIO IRQ -> HAL_SD_RxCpltCallback()
 *   low-level commands       -> stm32f4xx_ll_sdmmc.c (SDMMC_CmdReadSingleBlock, SDMMC_GetCmdResp1 ...)
 */
#ifndef SD_HAL_PORT_H
#define SD_HAL_PORT_H

#include "stm32f4xx_hal.h"

extern SD_HandleTypeDef hsd;

/* Completion flags set by the HAL callbacks (IT and DMA modes) */
extern volatile int sd_rx_done, sd_tx_done, sd_error;

/* Init card + 4-bit bus. clock_div: SDIO_CK = 48 MHz / (clock_div + 2) */
HAL_StatusTypeDef sd_hal_init(uint32_t clock_div);

/* Change the transfer clock after init (writes CLKCR.CLKDIV) */
void sd_hal_set_clock_div(uint32_t clock_div);

/* Wait until the card is back in TRANSFER state (after a write: programming done) */
HAL_StatusTypeDef sd_hal_wait_ready(uint32_t timeout_ms);

/* Wait for an IT/DMA transfer started with *_IT / *_DMA. Returns HAL_OK / HAL_ERROR / HAL_TIMEOUT */
HAL_StatusTypeDef sd_hal_wait_rx(uint32_t timeout_ms);
HAL_StatusTypeDef sd_hal_wait_tx(uint32_t timeout_ms);

/* Called at the start of every SDIO interrupt (weak, empty by default) */
void sd_hal_sdio_irq_hook(void);

/* Decode HAL_SD_GetError() bits (SDMMC_ERROR_*) into a short text */
const char *sd_hal_error_str(uint32_t err);

#endif
