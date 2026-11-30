# STM32F439NI hands-on: bare metal → interrupts → DMA → FreeRTOS

A single VS Code workspace with the **full STM32F4 HAL / LL / CMSIS / FreeRTOS source code** inside it,
so you can Ctrl+Click from your code down to the register level, and 42 small firmware projects
that build in one go, ending with an SD card / SDIO driver track and a memory track (Flash, FMC SRAM/SDRAM, bootloader).

Target: **STM32F439NI** (Cortex-M4F, 2 MB flash, 192 KB SRAM + 64 KB CCM).
Board pins follow ST's **STM324x9I-EVAL** (LED1..4 = PG6/PG7/PG10/PG12, WAKEUP button = PA0, COM1 = USART1 PA9/PA10).
On another board, change the pins first.

## Open it
1. Double-click **`STM32F439_HandsOn.code-workspace`** in File Explorer, or in VS Code use **File → Open Folder… → `D:\STM32\workspace`** (the folder itself, not a sub-folder). Trust the folder when asked, otherwise C/C++ and CMake stay off (Restricted Mode).
2. CMake Tools configures automatically (preset **Debug**). The status bar shows the **Build** target and **Launch** target. Pick the project there.
3. **F7** builds the selected target. Running `_tools\Build-All.ps1` builds all 42 projects.

## Reading the code base

| Action | Key |
|---|---|
| Go to definition (function, macro, register, bit mask) | **Ctrl+Click** or **F12** |
| Peek definition inline | **Alt+F12** |
| Find all references | **Shift+F12** |
| Go back / forward after jumping | **Alt+←** / **Alt+→** |
| Jump to any symbol in the whole code base | **Ctrl+T** (e.g. `HAL_DMA_Start_IT`, `EXTI_IRQHandler`, `xQueueSend`) |
| Symbols in the current file | **Ctrl+Shift+O** |
| Open any file by name | **Ctrl+P** (e.g. `stm32f4xx_hal_gpio.c`, `stm32f439xx.h`, `tasks.c`) |
| Text search across everything | **Ctrl+Shift+F** |
| Call hierarchy (who calls this / what it calls) | **Shift+Alt+H** |

`Drivers/` and `Middlewares/` open **read-only** on purpose, so you can't change ST's code by accident.
All 90 HAL and LL `.c` files are indexed (CMake target `hal_ll_full_index`), even the ones no project uses yet.

### Where things live
| Layer | Path |
|---|---|
| Register map and bit masks (`GPIOA->MODER`, `RCC_AHB1ENR_GPIOAEN`) | `Drivers/CMSIS/Device/ST/STM32F4xx/Include/stm32f439xx.h` |
| Cortex-M4 core: NVIC, SysTick, `__WFI` | `Drivers/CMSIS/Include/core_cm4.h` |
| Vector table, reset handler | `Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates/gcc/startup_stm32f439xx.s` |
| `SystemInit`, `SystemCoreClock` | `.../Source/Templates/system_stm32f4xx.c` (bare metal) or each project's `Src/system_stm32f4xx.c` |
| HAL drivers | `Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_*.c` |
| LL drivers (thin, register-level inline functions) | `Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_*.h` |
| Board support (LEDs, buttons, COM port) | `Drivers/BSP/STM324x9I_EVAL/` |
| FreeRTOS kernel | `Middlewares/Third_Party/FreeRTOS/Source/` (`tasks.c`, `queue.c`, `portable/GCC/ARM_CM4F/port.c`) |
| CMSIS-RTOS v1 wrapper used by the RTOS examples | `Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS/cmsis_os.c` |
| SD card: HAL driver / low-level SDIO commands | `Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_sd.c` / `stm32f4xx_ll_sdmmc.c` (eMMC: `stm32f4xx_hal_mmc.c`) |
| SD card: register-level driver written for this repo | `05_SD_SDIO/common/sdio_sd.c` |
| FAT file system | `Middlewares/Third_Party/FatFs/src/ff.c` |

## Learning path

### 01_BareMetal: registers only, no HAL (written for this repo)
| Project | You learn |
|---|---|
| BM_01_GPIO_Blink | RCC clock enable, GPIO MODER/BSRR, why a peripheral needs its clock |
| BM_02_SysTick_Delay | Your first exception: SysTick, `SysTick_Handler`, the vector table, `__WFI` |
| BM_03_EXTI_Button | GPIO → SYSCFG → EXTI → NVIC → `EXTI0_IRQHandler`, clearing pending flags |
| BM_04_USART1_Polling | Alternate functions (AFR), baud-rate divider (BRR), TXE/RXNE polling |

### 02_Interrupts: HAL (ST examples)
| Project | You learn |
|---|---|
| IRQ_01_GPIO_EXTI | Same as BM_03 through HAL. Follow `EXTI0_IRQHandler → HAL_GPIO_EXTI_IRQHandler → HAL_GPIO_EXTI_Callback` |
| IRQ_02_TIM_TimeBase | Timer update interrupt, `HAL_TIM_PeriodElapsedCallback` |
| IRQ_03_UART_IT | `HAL_UART_Transmit_IT` / `Receive_IT`, the UART IRQ state machine in `stm32f4xx_hal_uart.c` |
| IRQ_04_ADC_IT | ADC end-of-conversion interrupt |

### 03_DMA
| Project | You learn |
|---|---|
| DMA_01_MemToMem_Registers | DMA2 stream programmed by hand: SxCR/PAR/M0AR/NDTR/FCR, LISR/LIFCR, TC interrupt (written for this repo) |
| DMA_02_FLASHToRAM_HAL | The same copy with `HAL_DMA_Start_IT`. Compare with DMA_01 |
| DMA_03_FIFOMode_HAL | DMA FIFO, burst, threshold |
| DMA_04_UART_DMA | Peripheral ↔ memory: UART TX/RX by DMA |
| DMA_05_ADC_DMA | Continuous ADC conversions into a buffer |
| DMA_06_TIM_PWM_DMA | Timer events triggering DMA to update PWM duty cycle |

### 04_FreeRTOS: CMSIS-RTOS v1 API on FreeRTOS (ST examples)
| Project | You learn |
|---|---|
| RTOS_01_ThreadCreation | Tasks, priorities, suspend/resume. Then read `xTaskCreate` in `tasks.c` |
| RTOS_02_Queues | Producer/consumer, blocking on a queue |
| RTOS_03_Semaphore | Binary semaphore between tasks |
| RTOS_04_SemaphoreFromISR | Interrupt → task hand-off, `...FromISR`, `portYIELD_FROM_ISR` |
| RTOS_05_Mutexes | Mutex and priority inheritance |
| RTOS_06_Timers | Software timers and the timer service task |

Tip: in RTOS projects, read `FreeRTOSConfig.h` (Inc/) and `port.c` (`xPortPendSVHandler`, `xPortSysTickHandler`) to see how the scheduler uses the Cortex-M4 exceptions.

### 05_SD_SDIO: SD card driver track (registers → HAL → FatFs → FreeRTOS)
Puts the previous four steps together: clock tree, GPIO alternate functions, interrupts, DMA and an RTOS, all on one real peripheral.
Full notes (init sequence, commands/responses, error-flag debugging map, throughput, eMMC differences): [05_SD_SDIO/README.md](05_SD_SDIO/README.md).

| Project | You learn |
|---|---|
| SD_01_SDIO_Polling_Registers | PLL48 clock, power sequencing, CMD0/CMD8/ACMD41/CMD2/CMD3/CMD9/CMD7/ACMD6, CID/CSD decode, block read/write, R1 status and CRC/timeout handling (written for this repo) |
| SD_02_SDIO_DMA_IRQ_Registers | DMA2 with peripheral flow control, SDIO + DMA interrupts, multi-block CMD18/CMD12, throughput at 8/16/24 MHz, FIFO overrun when polling (written for this repo) |
| SD_03_FatFs_uSD_HAL | `HAL_SD_*` with DMA, BSP card detect, FatFs on top (ST example) |
| SD_04_FatFs_uSD_RTOS | Same from a FreeRTOS task (ST example) |
| SD_05_HAL_SD_Polling | The HAL SD driver: `HAL_SD_Init`, CID/CSD, read/write/erase, `HAL_SD_MspInit` (written for this repo) |
| SD_06_HAL_SD_IT_DMA | HAL polling vs IT vs DMA on the same card: throughput and interrupt count (written for this repo) |

### 06_Memory: internal Flash, CRC, MPU, external SRAM/SDRAM, RAM disk, bootloader (ST examples)
Memory map, HAL driver per memory and what each project teaches: [06_Memory/README.md](06_Memory/README.md).

| Project | You learn |
|---|---|
| MEM_01..03 FLASH | Erase/program, write protection (option bytes), dual-bank boot |
| MEM_04_EEPROM_Emulation_Flash | EEPROM emulation with wear levelling in Flash |
| MEM_05_CRC_Hardware | Hardware CRC-32 |
| MEM_06_MPU_Regions | Memory Protection Unit regions and faults |
| MEM_07..08 FMC_SRAM | External SRAM: FMC timings, then running data/stack from it |
| MEM_09..11 FMC_SDRAM | External SDRAM: init sequence, data memory, self-refresh in low power |
| MEM_12_BSP_All_Memories | ST's board demo for SD, I2C EEPROM, NOR, SRAM, SDRAM |
| MEM_13..14 FatFs | FAT file system on an SDRAM RAM disk, and SD + RAM disk together |
| MEM_15..16 IAP | UART bootloader (YMODEM) + an application linked at 0x0800_8000 |

## Build and debug
- Toolchain: Arm GNU Toolchain 14.2 (`arm-none-eabi-gcc`), CMake + Ninja, preset **Debug** (-O0 -g3) or **Release** (-Os).
- Output per project: `build/Debug/<category>/<project>/<project>.elf/.hex/.bin/.map`.
- Debug (Run and Debug panel) the selected **Launch target**:
  - "STM32Cube: ST-LINK" uses the STM32Cube extension. On first use it asks to install ST's debug bundle (ST-LINK GDB server).
  - "Cortex-Debug: ST-LINK" needs ST-LINK_gdbserver on PATH. FreeRTOS task view is enabled.

## Adding things
- New bare-metal project: copy a `01_BareMetal/BM_*` folder, rename it, add `add_subdirectory(...)` to `CMakeLists.txt`.
- Import another ST example for this board (needs the STM32CubeF4 package at `D:\STM32\STM32CubeF4`; list them in `Projects\STM324x9I_EVAL\Examples`):
  ```powershell
  .\_tools\New-F439Project.ps1 -Example Examples\ADC\ADC_InjectedConversion_Interrupt -Category 02_Interrupts -Name IRQ_05_ADC_Injected_IT
  ```
  then add the printed `add_subdirectory(...)` line to `CMakeLists.txt`.

## License
- `Drivers/` and `Middlewares/` are unmodified copies from STMicroelectronics' [STM32CubeF4](https://github.com/STMicroelectronics/STM32CubeF4) V1.29.0 and keep their own licenses (BSD-3-Clause / Apache-2.0 for ST code, MIT for FreeRTOS, see the LICENSE files in each folder).
- `Middlewares/Third_Party/FatFs` is FatFs by ChaN (BSD-style license, see its LICENSE file), as shipped in STM32CubeF4.
- Projects in `02_Interrupts`, `03_DMA/DMA_02..06`, `04_FreeRTOS`, `05_SD_SDIO/SD_03..04` and `06_Memory` are ST examples with their original headers. `Utilities/` (LCD log, fonts, CPU utils) is from STM32CubeF4.
- `01_BareMetal/*`, `03_DMA/DMA_01_MemToMem_Registers`, `05_SD_SDIO/common`, `05_SD_SDIO/common_hal`, `05_SD_SDIO/SD_01..02`, `05_SD_SDIO/SD_05..06`, `cmake/` and `_tools/` are written for this repo.
