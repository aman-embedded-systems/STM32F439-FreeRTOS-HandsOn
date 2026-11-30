# STM32F439NI hands-on: one CMake tree, one compile_commands.json.
# Every project below is its own firmware image (.elf/.hex/.bin).
# In VS Code: CMake status bar -> pick a "Build target" / "Launch target", F7 builds.
cmake_minimum_required(VERSION 3.22)

project(STM32F439_HandsOn C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Root of the firmware sources (Drivers/, Middlewares/) - this repo.
set(CUBE_F4 "${CMAKE_CURRENT_SOURCE_DIR}" CACHE PATH "Root that holds Drivers/ and Middlewares/")

include(cmake/f439.cmake)

# ---- 01 Bare metal (registers + CMSIS only, no HAL) ----
add_subdirectory(01_BareMetal/BM_01_GPIO_Blink)
add_subdirectory(01_BareMetal/BM_02_SysTick_Delay)
add_subdirectory(01_BareMetal/BM_03_EXTI_Button)
add_subdirectory(01_BareMetal/BM_04_USART1_Polling)

# ---- 02 Interrupts (HAL) ----
add_subdirectory(02_Interrupts/IRQ_01_GPIO_EXTI)
add_subdirectory(02_Interrupts/IRQ_02_TIM_TimeBase)
add_subdirectory(02_Interrupts/IRQ_03_UART_IT)
add_subdirectory(02_Interrupts/IRQ_04_ADC_IT)

# ---- 03 DMA ----
add_subdirectory(03_DMA/DMA_01_MemToMem_Registers)
add_subdirectory(03_DMA/DMA_02_FLASHToRAM_HAL)
add_subdirectory(03_DMA/DMA_03_FIFOMode_HAL)
add_subdirectory(03_DMA/DMA_04_UART_DMA)
add_subdirectory(03_DMA/DMA_05_ADC_DMA)
add_subdirectory(03_DMA/DMA_06_TIM_PWM_DMA)

# ---- 04 FreeRTOS (CMSIS-RTOS v1 API on FreeRTOS) ----
add_subdirectory(04_FreeRTOS/RTOS_01_ThreadCreation)
add_subdirectory(04_FreeRTOS/RTOS_02_Queues)
add_subdirectory(04_FreeRTOS/RTOS_03_Semaphore)
add_subdirectory(04_FreeRTOS/RTOS_04_SemaphoreFromISR)
add_subdirectory(04_FreeRTOS/RTOS_05_Mutexes)
add_subdirectory(04_FreeRTOS/RTOS_06_Timers)

# ---- 05 SD card / SDIO (registers, then HAL + FatFs, then FreeRTOS) ----
add_subdirectory(05_SD_SDIO/SD_01_SDIO_Polling_Registers)
add_subdirectory(05_SD_SDIO/SD_02_SDIO_DMA_IRQ_Registers)
add_subdirectory(05_SD_SDIO/SD_03_FatFs_uSD_HAL)
add_subdirectory(05_SD_SDIO/SD_04_FatFs_uSD_RTOS)

# ---- 05 SD (HAL driver, written for this repo) ----
add_subdirectory(05_SD_SDIO/SD_05_HAL_SD_Polling)
add_subdirectory(05_SD_SDIO/SD_06_HAL_SD_IT_DMA)

# ---- 06 Memory: internal Flash, CRC, MPU, external SRAM/SDRAM (FMC), RAM disk, bootloader ----
add_subdirectory(06_Memory/MEM_01_FLASH_EraseProgram)
add_subdirectory(06_Memory/MEM_02_FLASH_WriteProtection)
add_subdirectory(06_Memory/MEM_03_FLASH_DualBoot)
add_subdirectory(06_Memory/MEM_04_EEPROM_Emulation_Flash)
add_subdirectory(06_Memory/MEM_05_CRC_Hardware)
add_subdirectory(06_Memory/MEM_06_MPU_Regions)
add_subdirectory(06_Memory/MEM_07_FMC_SRAM)
add_subdirectory(06_Memory/MEM_08_FMC_SRAM_DataMemory)
add_subdirectory(06_Memory/MEM_09_FMC_SDRAM)
add_subdirectory(06_Memory/MEM_10_FMC_SDRAM_DataMemory)
add_subdirectory(06_Memory/MEM_11_FMC_SDRAM_LowPower)
add_subdirectory(06_Memory/MEM_12_BSP_All_Memories)
add_subdirectory(06_Memory/MEM_13_FatFs_RAMDisk_SDRAM)
add_subdirectory(06_Memory/MEM_14_FatFs_MultiDrives_SD_RAM)
add_subdirectory(06_Memory/MEM_15_IAP_Bootloader)
add_subdirectory(06_Memory/MEM_16_IAP_App_Template)
