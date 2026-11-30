# MEM_14_FatFs_MultiDrives_SD_RAM - from STM324x9I_EVAL/Applications/FatFs/FatFs_MultiDrives (STM32CubeF4), retargeted to STM32F439NI
# Built from the top-level CMakeLists.txt; HAL/CMSIS/BSP/FreeRTOS come from ${CUBE_F4} (repo root).
project(MEM_14_FatFs_MultiDrives_SD_RAM C ASM)

add_executable(${PROJECT_NAME}
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/stm32f4xx_it.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/system_stm32f4xx.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_cortex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_crc.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash_ex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_gpio.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_i2c.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_i2c_ex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr_ex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_sd.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_sdram.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_smartcard.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_sram.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_uart.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_ll_fmc.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_ll_sdmmc.c"
    "${CUBE_F4}/Drivers/BSP/Components/stmpe1600/stmpe1600.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_io.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_sd.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_sdram.c"
    "${CUBE_F4}/Middlewares/Third_Party/FatFs/src/diskio.c"
    "${CUBE_F4}/Middlewares/Third_Party/FatFs/src/ff.c"
    "${CUBE_F4}/Middlewares/Third_Party/FatFs/src/ff_gen_drv.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/sd_diskio.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/sdram_diskio.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Startup/syscalls.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Startup/sysmem.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Startup/startup_stm32f439xx.s"
)

target_include_directories(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Inc"
    "${CUBE_F4}/Drivers/CMSIS/Device/ST/STM32F4xx/Include"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Inc"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL"
    "${CUBE_F4}/Middlewares/Third_Party/FatFs/src"
    "${CUBE_F4}/Drivers/CMSIS/Include"
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    USE_STM324x9I_EVAL
    USE_HAL_DRIVER
    STM32F439xx
    $<$<CONFIG:Debug>:DEBUG>
)

f439_finish_target(${PROJECT_NAME} ${CMAKE_CURRENT_SOURCE_DIR}/STM32F439NIHX_FLASH.ld)
