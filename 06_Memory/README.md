# 06_Memory: every kind of memory on the STM32F439 + STM324x9I-EVAL, through the HAL

All projects are ST examples (STM32CubeF4 V1.29.0) retargeted to STM32F439xx. Their HAL drivers are in
`Drivers/STM32F4xx_HAL_Driver/`. Ctrl+Click any `HAL_*` call to read the implementation.

## Memory map (RM0090 section 2.3)

| Address | Memory | Size on F439NI / EVAL | HAL driver | Projects |
|---|---|---|---|---|
| 0x0800_0000 | Internal Flash, 2 banks × 1 MB, 24 sectors | 2 MB | `stm32f4xx_hal_flash.c`, `_flash_ex.c` | MEM_01–04, MEM_15–16 |
| 0x1FFF_0000 | System memory (ST ROM bootloader) | 30 KB | | BOOT0 pin / MEM_03 |
| 0x1FFF_C000 | Option bytes (RDP, WRP, BOR, BFB2) | | `HAL_FLASHEx_OBProgram` | MEM_02, MEM_03 |
| 0x1000_0000 | CCM RAM (CPU only, **no DMA**) | 64 KB | | linker `CCMRAM` |
| 0x2000_0000 | SRAM1/2/3 | 192 KB | | all |
| 0x4002_3000 | CRC unit | | `stm32f4xx_hal_crc.c` | MEM_05 |
| 0x6000_0000 | FMC bank 1: NOR flash (EVAL: NOR at 0x6000_0000) | | `stm32f4xx_hal_nor.c`, `ll_fmc.c` | MEM_12 |
| 0x6400_0000 | FMC bank 1: SRAM (EVAL: 2 MB SRAM at 0x6400_0000) | 2 MB | `stm32f4xx_hal_sram.c`, `ll_fmc.c` | MEM_07, MEM_08, MEM_12 |
| 0xC000_0000 | FMC SDRAM bank 1 | EVAL: 32 MB SDRAM (MEM_10 links 1 MB of it as RAM) | `stm32f4xx_hal_sdram.c`, `ll_fmc.c` | MEM_09–11, MEM_13–14 |
| | microSD over SDIO | card | `stm32f4xx_hal_sd.c`, `ll_sdmmc.c` | MEM_12, MEM_14, ../05_SD_SDIO |
| | I2C EEPROM M24LR64 (on the optional ANT7-M24LR-A daughter board, not shipped with the EVAL) | 8 KB | `stm32f4xx_hal_i2c.c` via `stm324x9i_eval_eeprom.c` | MEM_12 |

## Projects

| Project | Memory | What you learn |
|---|---|---|
| MEM_01_FLASH_EraseProgram | Internal Flash | Unlock, sector erase, word program, verify (`HAL_FLASH_Unlock`, `HAL_FLASHEx_Erase`, `HAL_FLASH_Program`) |
| MEM_02_FLASH_WriteProtection | Option bytes | Write-protect sectors (WRP), option byte launch/reset |
| MEM_03_FLASH_DualBoot | Dual bank | Boot from bank 1 or bank 2 (BFB2 option bit): basis of A/B firmware updates |
| MEM_04_EEPROM_Emulation_Flash | Flash as EEPROM | Two-page wear levelling with virtual addresses (ST AN3969) |
| MEM_05_CRC_Hardware | CRC unit | CRC-32 (Ethernet polynomial) in hardware: data integrity checks |
| MEM_06_MPU_Regions | MPU | Region base/size/permissions, MemManage fault on a forbidden access |
| MEM_07_FMC_SRAM | External SRAM | FMC NOR/SRAM controller timings, `HAL_SRAM_Write_16b` / `Read_16b` |
| MEM_08_FMC_SRAM_DataMemory | External SRAM as RAM | Stack + heap + data in external SRAM. `SystemInit_ExtMemCtl()` sets up the FMC **before** `main` (startup uses a temporary stack in internal SRAM) |
| MEM_09_FMC_SDRAM | External SDRAM | SDRAM init sequence (clock enable, precharge all, auto-refresh, load mode register), refresh rate |
| MEM_10_FMC_SDRAM_DataMemory | External SDRAM as RAM | Same as MEM_08 with SDRAM at 0xC000_0000 (linker `RAM` region there) |
| MEM_11_FMC_SDRAM_LowPower | SDRAM self-refresh | Keep SDRAM content through STOP mode |
| MEM_12_BSP_All_Memories | All of them | ST's board demo: SD, EEPROM (I2C), NOR, SRAM, SDRAM tests through the BSP (uses the LCD + buttons) |
| MEM_13_FatFs_RAMDisk_SDRAM | SDRAM + FatFs | A FAT volume in SDRAM (`sdram_diskio.c`) |
| MEM_14_FatFs_MultiDrives_SD_RAM | SD + SDRAM + FatFs | Two FatFs drives at once, copy between them |
| MEM_15_IAP_Bootloader | Flash (IAP) | In-application programming over UART (YMODEM): erase/program app sectors, jump to the app |
| MEM_16_IAP_App_Template | Flash (app) | An application linked at **0x0800_8000** with `SCB->VTOR` moved: what a bootloader loads |

## Concepts to read in the code

- **Flash programming rules:** erase is per sector (16/64/128 KB), program needs erased (0xFF) cells, `VoltageRange` sets the parallelism (x8/x16/x32), the CPU stalls while Flash is busy unless code runs from RAM.
- **Wait states:** `FLASH_LATENCY_5` at 168–180 MHz. Wrong latency = random hard faults.
- **FMC timing:** `FMC_NORSRAM_TimingTypeDef` (address setup, data setup in HCLK cycles) and `FMC_SDRAM_TimingTypeDef` (tRCD, tRP, tWR, refresh). Derive them from the memory datasheet.
- **DMA reach:** DMA2 can access Flash, SRAM, FMC; **not** CCM RAM. Wrong buffer placement = silent DMA error.
- **Boot flow:** reset vector → `Reset_Handler` (startup) → `SystemInit` (clocks, FMC for DataMemory) → `.data` copy / `.bss` clear → `main`. IAP: bootloader checks the app's stack pointer value, sets `SCB->VTOR`, `__set_MSP`, jumps to the app's `Reset_Handler`.
- **Integrity:** CRC unit (MEM_05), SD's CRC7/CRC16 in hardware (05_SD_SDIO), ECC on NAND (`stm32f4xx_hal_nand.c`, not on this board).

## Board notes
The FMC projects need the STM324x9I-EVAL's external SRAM, SDRAM and NOR (sizes and addresses are in `Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_sram.h`, `_sdram.h`, `_nor.h`); the EEPROM part of MEM_12 needs the ANT7-M24LR-A board on CN3.
On another board, MEM_01–06 and MEM_15–16 still work (internal resources only); the FMC projects need your memory's pins and timings.
