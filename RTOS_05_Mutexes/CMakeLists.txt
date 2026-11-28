# Generated from STM324x9I_EVAL/Applications/FreeRTOS/FreeRTOS_Mutexes for STM32F439NI
cmake_minimum_required(VERSION 3.22)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(RTOS_05_Mutexes C ASM)

# Path to the STM32CubeF4 firmware package (HAL, CMSIS, BSP, FreeRTOS)
set(CUBE_F4 "D:/STM32/STM32CubeF4" CACHE PATH "STM32CubeF4 package root")

add_executable(${PROJECT_NAME}
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/stm32f4xx_hal_timebase_tim.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/stm32f4xx_it.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/system_stm32f4xx.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_cortex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_crc.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma2d.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash_ex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_gpio.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_i2c.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_i2c_ex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_i2s.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr_ex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc_ex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_sram.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_tim.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_tim_ex.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_uart.c"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_usart.c"
    "${CUBE_F4}/Middlewares/Third_Party/FreeRTOS/Source/list.c"
    "${CUBE_F4}/Middlewares/Third_Party/FreeRTOS/Source/queue.c"
    "${CUBE_F4}/Middlewares/Third_Party/FreeRTOS/Source/tasks.c"
    "${CUBE_F4}/Middlewares/Third_Party/FreeRTOS/Source/timers.c"
    "${CUBE_F4}/Drivers/BSP/Components/stmpe1600/stmpe1600.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval.c"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL/stm324x9i_eval_io.c"
    "${CUBE_F4}/Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS/cmsis_os.c"
    "${CUBE_F4}/Middlewares/Third_Party/FreeRTOS/Source/portable/MemMang/heap_4.c"
    "${CUBE_F4}/Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F/port.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Startup/syscalls.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Startup/sysmem.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Startup/startup_stm32f439xx.s"
)

target_include_directories(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Inc"
    "${CUBE_F4}/Drivers/CMSIS/Device/ST/STM32F4xx/Include"
    "${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Inc"
    "${CUBE_F4}/Drivers/BSP/Components"
    "${CUBE_F4}/Drivers/BSP/STM324x9I_EVAL"
    "${CUBE_F4}/Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F"
    "${CUBE_F4}/Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS"
    "${CUBE_F4}/Middlewares/Third_Party/FreeRTOS/Source/include"
    "${CUBE_F4}/Utilities"
    "${CUBE_F4}/Drivers/CMSIS/Include"
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    USE_STM324x9I_EVAL
    USE_HAL_DRIVER
    STM32F439xx
    $<$<CONFIG:Debug>:DEBUG>
)

target_link_options(${PROJECT_NAME} PRIVATE
    -T${CMAKE_CURRENT_SOURCE_DIR}/STM32F439NIHX_FLASH.ld
    -Wl,-Map=${PROJECT_NAME}.map
)

# Print size and produce .hex/.bin after build
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${PROJECT_NAME}>
    COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:${PROJECT_NAME}> ${PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${PROJECT_NAME}> ${PROJECT_NAME}.bin
)
