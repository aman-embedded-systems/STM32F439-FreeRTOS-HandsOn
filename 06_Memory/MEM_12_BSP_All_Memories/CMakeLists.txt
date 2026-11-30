# MEM_12_BSP_All_Memories - from STM324x9I_EVAL/Examples/BSP (STM32CubeF4), retargeted to STM32F439NI
# Built from the top-level CMakeLists.txt; HAL/CMSIS/BSP/FreeRTOS come from ${CUBE_F4} (repo root).
project(MEM_12_BSP_All_Memories C ASM)

add_executable(${PROJECT_NAME}
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/system_stm32f4xx.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_cortex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dcmi.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma2d.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma_ex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash_ex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_gpio.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_i2c.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_ltdc.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_nor.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr_ex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc_ex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_sd.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_sdram.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_sram.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_uart.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_ll_fmc.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_ll_sdmmc.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/eeprom.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/joystick.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/lcd.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/log.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/nor.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/sd.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/sdram.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/sram.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/stm32f4xx_it.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/touchscreen.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/ts_calibration.c"
    "${CUBE_F4}/Utilities/Log/lcd_log.c"
    "${CUBE_F4}/Drivers/BSP/Components/exc7200/exc7200.c"
    "${CUBE_F4}/Drivers/BSP/Components/stmpe1600/stmpe1600.c"
    "${CUBE_F4}/Drivers/BSP/Components/stmpe811/stmpe811.c"
    "${CUBE_F4}/Drivers/BSP/Components/ts3510/ts3510.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_eeprom.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_io.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_lcd.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_nor.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_sd.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_sdram.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_sram.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_ts.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Startup/syscalls.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Startup/sysmem.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Startup/startup_stm32f439xx.s"
)

target_include_directories(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Inc"
    "${CUBE_F4}/Drivers/CMSIS/Device/ST/STM32F4xx/Include"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Inc"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL"
    "${CUBE_F4}/Drivers/BSP/Components/Common"
    "${CUBE_F4}/Utilities/Log"
    "${CUBE_F4}/Drivers/CMSIS/Include"
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    USE_STM324x9I_EVAL
    USE_HAL_DRIVER
    STM32F439xx
    $<$<CONFIG:Debug>:DEBUG>
)

f439_finish_target(${PROJECT_NAME} ${CMAKE_CURRENT_SOURCE_DIR}/STM32F439NIHX_FLASH.ld)
