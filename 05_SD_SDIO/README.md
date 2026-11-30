# 05_SD_SDIO: SD card over SDIO, from registers to FatFs on FreeRTOS

| Project | Layer | What it shows |
|---|---|---|
| SD_01_SDIO_Polling_Registers | registers | Full SD identification sequence, CID/CSD decoding, single/multi-block read/write with the CPU moving the FIFO |
| SD_02_SDIO_DMA_IRQ_Registers | registers | Same driver with DMA2 (SDIO as flow controller) + SDIO/DMA interrupts, throughput at 8/16/24 MHz, polling overrun at 24 MHz, error counters |
| SD_03_FatFs_uSD_HAL | HAL + BSP + FatFs | ST example: `HAL_SD_*` + DMA, FatFs mount/format/write/read of a file |
| SD_04_FatFs_uSD_RTOS | HAL + FatFs + FreeRTOS | ST example: the same from an RTOS task (FatFs re-entrancy, DMA completion → semaphore) |
| SD_05_HAL_SD_Polling | HAL | `HAL_SD_Init`, card info/CID/CSD, `HAL_SD_ReadBlocks` / `WriteBlocks` / `Erase`, card-state polling (written for this repo, HAL twin of SD_01) |
| SD_06_HAL_SD_IT_DMA | HAL | Polling vs `HAL_SD_ReadBlocks_IT` vs `HAL_SD_ReadBlocks_DMA`: same data, KB/s and SDIO interrupts per MB for each, error recovery with `HAL_SD_Abort` (written for this repo) |

HAL glue for SD_05/06 is in [common_hal/](common_hal/): `HAL_SD_MspInit` (GPIO AF12, DMA2 Stream3/6 channel 4, NVIC), IRQ handlers, callbacks, 168 MHz clock, printf on USART1.
Suggested order: SD_01 (registers) → SD_05 (same with HAL) → SD_02 (registers + DMA) → SD_06 (HAL IT/DMA) → SD_03 (FatFs) → SD_04 (FatFs + RTOS).

The register-level driver is in [common/sdio_sd.c](common/sdio_sd.c) (~500 lines, every step commented).
Compare it with ST's: `Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_sd.c` (state machine, DMA callbacks)
and `stm32f4xx_ll_sdmmc.c` (`SDMMC_CmdGoIdleState`, `SDMMC_GetCmdResp1`…). Ctrl+Click works across both.

Hardware: STM324x9I-EVAL microSD slot. SDIO_D0..D3 = PC8..PC11, SDIO_CK = PC12, SDIO_CMD = PD2 (AF12).
Logs on USART1 115200 8N1. The write test in SD_01 is **off** by default (it overwrites the card's last block).

---

## 1. SD bus in one page

```
Host (SDIO)  CK  ───────────────▶  Card      CMD: commands + responses (48/136 bit, CRC7)
             CMD ◀──────────────▶            D0..D3: data blocks (+ CRC16 on every line),
             D0-3◀──────────────▶            D0 low = card busy (programming)
```

**Clock:** SDIOCLK = PLL48CLK (48 MHz). SDIO_CK = SDIOCLK / (CLKDIV + 2).
Identification ≤ 400 kHz (CLKDIV = 118), default speed ≤ 25 MHz (CLKDIV = 0 → 24 MHz), 1-bit then 4-bit.

### Initialization (SD Physical Layer spec 4.2), as coded in `sd_init()`

| Step | Command | Response | Purpose |
|---|---|---|---|
| Power | SDIO->POWER = 11, ≥ 74 clocks | | Power sequencing, card internal init |
| 1 | CMD0 GO_IDLE_STATE | none | Reset to idle |
| 2 | CMD8 SEND_IF_COND (0x1AA) | R7 | Voltage check. No answer → v1.x card |
| 3 | CMD55 + ACMD41 (HCS, 3.2–3.4 V) | R3 (no CRC!) | Repeat until OCR bit31 = 1 (≤ 1 s). OCR bit30 (CCS) = SDHC/SDXC |
| 4 | CMD2 ALL_SEND_CID | R2 (136 bit) | Manufacturer, product name, serial |
| 5 | CMD3 SEND_RELATIVE_ADDR | R6 | Card publishes its RCA |
| 6 | CMD9 SEND_CSD | R2 | Capacity, max speed, block length |
| 7 | CMD7 SELECT_CARD | R1b | Stand-by → transfer state |
| 8 | CMD55 + ACMD6 (arg 2) | R1 | 4-bit bus (card first, then CLKCR.WIDBUS) |
| 9 | CMD16 SET_BLOCKLEN 512 | R1 | SDSC only (SDHC is fixed 512) |
| 10 | raise CLKDIV | | 8 MHz (polling) / 24 MHz (DMA) |

### Data commands
| Command | Use |
|---|---|
| CMD17 / CMD18 | read single / multiple blocks (multi ends with CMD12) |
| CMD24 / CMD25 | write single / multiple blocks (multi ends with CMD12) |
| CMD12 | STOP_TRANSMISSION (R1b) |
| CMD13 | SEND_STATUS: R1 with CURRENT_STATE and READY_FOR_DATA. Used to wait out write busy |
| ACMD23 | pre-erase count before CMD25 (faster multi-block writes) |
| CMD6 | SWITCH_FUNC: high speed (50 MHz) / UHS modes |

Addressing: **SDSC = byte address, SDHC/SDXC = block (LBA) address** (`card_addr()`). Classic bug: wrong one → reads the wrong sector or ADDRESS_ERROR.

### Responses
R1 = 32-bit card status, R1b = R1 + busy on D0, R2 = CID/CSD (136 bit), R3 = OCR (**CRC field is all 1s**, so the controller reports CCRCFAIL, which is expected),
R6 = RCA + status, R7 = echo of CMD8. Error bits in R1: mask `0xFDFFE008` (OUT_OF_RANGE, ADDRESS_ERROR, COM_CRC_ERROR, ILLEGAL_COMMAND, CARD_ECC_FAILED, CC_ERROR, ERROR…).

---

## 2. Debugging map (symptom → where to look)

| Symptom | Register / flag | Usual causes | In this repo |
|---|---|---|---|
| No response at all | `STA.CTIMEOUT` on CMD0/CMD8 | No card, no pull-ups on CMD/D0-3, wrong AF (must be 12), clock not enabled (PLLQ), power not ON, < 74 clocks before CMD0 | `sdio_hw_init()`, `board.c` |
| Response CRC error | `STA.CCRCFAIL` | Expected for R3 (ACMD41) only. Otherwise: signal integrity, too fast clock, NEGEDGE mode (F4 errata) | `sd_cmd()` |
| ACMD41 never finishes | OCR bit31 stays 0 | Card needs more time, unsupported voltage window, missing HCS for SDHC | `ACMD41_TIMEOUT_MS` |
| Data CRC error (read) | `STA.DCRCFAIL` | Clock too fast for wiring, 4-bit on card but 1-bit on host (or reverse), noise on D1-D3 | `data_error()` |
| Data CRC error (write) | `STA.DCRCFAIL` after CMD24 | Card replied "CRC status error" (it received bad data) | `sd_write_blocks()` |
| Data timeout | `STA.DTIMEOUT` | DTIMER too small, wrong address (card never sends), card still busy | `DTIMER_CLOCKS` |
| RX overrun / TX underrun | `STA.RXOVERR` / `TXUNDERR` | CPU polling can't keep up: lower clock or use DMA. HW flow control (CLKCR.HWFC_EN) has errata on F4 | SD_02 shows it at 24 MHz |
| DMA error | DMA LISR.TEIF3 / DMEIF3 | Wrong channel (must be 4), buffer in CCM RAM (0x1000_0000, DMA can't reach it), burst crossing 1 KB, unaligned buffer | `dma_setup()` |
| Transfer never completes | no DATAEND IRQ | Forgot `SDIO->MASK`, NVIC not enabled, priority above `configMAX_SYSCALL_INTERRUPT_PRIORITY` in RTOS | `SDIO_IRQHandler` |
| Corrupted data, no errors | CPU reads stale data | D-cache coherency on M7 parts (not on this M4). On F4: buffer overwritten while DMA running, stack buffer going out of scope | |
| Card detect wrong | | EVAL board: detect pin is on the I2C IO expander → `BSP_SD_IsDetected()`; a custom board usually has a GPIO + EXTI | `sd_card_detect()` (weak) |
| Writes slow | | Small chunks (single-block writes), no ACMD23 pre-erase, polling CMD13 too aggressively, FAT cluster size | |

**Logic analyser:** probe CK, CMD, D0 (and D1-D3). Sigrok/PulseView and Saleae have an "SD card (SD mode)" decoder that shows each CMD/response with CRC check.
**Debugger:** break in `sd_cmd()` and read `SDIO->STA`, `RESPCMD`, `RESP1`; watch `sd_stats` live.

---

## 3. Throughput (what SD_02 measures)

Theoretical bus rate at 4-bit: 24 MHz × 4 bit = 12 MB/s raw. Real throughput is lower because of command overhead, per-block CRC and the card's internal access time (NAC).
That's why multi-block (CMD18/CMD25) and bigger chunks matter more than the clock. The DWT cycle counter (`board_cycles()`) gives µs-level timing without a timer peripheral.

## 4. On an RTOS (SD_04 and real products)
- One task owns the card (or protect it with a mutex); FatFs `_FS_REENTRANT` uses OS mutexes per volume.
- ISR side: SDIO/DMA IRQ → `xSemaphoreGiveFromISR` → the waiting task wakes (no busy-wait). IRQ priority must be numerically ≥ `configMAX_SYSCALL_INTERRUPT_PRIORITY`.
- Timeouts come from the OS tick, not loops.

## 5. eMMC vs SD (driver differences)
The STM324x9I-EVAL has no eMMC, but the HAL driver is in this repo: `Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_mmc.c`.

| | SD | eMMC |
|---|---|---|
| Init | CMD0, CMD8, ACMD41 loop | CMD0, **CMD1** (SEND_OP_COND) loop, no CMD8/ACMD41 |
| RCA | Card chooses it (CMD3 → R6) | **Host assigns** it (CMD3 with argument) |
| Extended registers | SCR, SD Status (ACMD13/ACMD51) | **EXT_CSD** 512 bytes (CMD8 means SEND_EXT_CSD here!) |
| Bus width / speed | ACMD6, CMD6 SWITCH_FUNC | **CMD6 SWITCH** writes EXT_CSD bytes (BUS_WIDTH 183, HS_TIMING 185) |
| Bus widths | 1 / 4 | 1 / 4 / **8** (+ DDR) |
| Partitions | none | Boot1/Boot2, RPMB, user area (EXT_CSD PARTITION_CONFIG) |
| Capacity > 2 GB | CSD v2 C_SIZE | EXT_CSD SEC_COUNT |

## 6. Where to read next in the HAL (Ctrl+P)
- `stm32f4xx_hal_sd.c`: `HAL_SD_Init` → `SD_PowerON` → `SD_InitCard`; `HAL_SD_ReadBlocks_DMA`; `HAL_SD_IRQHandler`
- `stm32f4xx_ll_sdmmc.c`: `SDMMC_SendCommand`, `SDMMC_GetCmdResp1/2/3/6/7`, `SDMMC_ConfigData`
- `stm324x9i_eval_sd.c`: board glue: pins, DMA streams, card detect through the IO expander
- `Middlewares/Third_Party/FatFs/src/ff.c`: `f_mount`, `f_open`, `f_write` → `disk_write` → `sd_diskio.c` (in SD_03/SD_04)
