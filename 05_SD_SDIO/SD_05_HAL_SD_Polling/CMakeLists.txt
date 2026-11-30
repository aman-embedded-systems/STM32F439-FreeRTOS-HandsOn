# SD_05_HAL_SD_Polling - SD card through the ST HAL driver (stm32f4xx_hal_sd.c + stm32f4xx_ll_sdmmc.c). See Src/main.c
project(SD_05_HAL_SD_Polling C ASM)
set(COMMON_HAL ${CMAKE_CURRENT_SOURCE_DIR}/../common_hal)
f439_hal_project(${PROJECT_NAME}
    SOURCES
        Src/main.c
        ${COMMON_HAL}/hal_board.c
        ${COMMON_HAL}/sd_hal_port.c
        ${COMMON_HAL}/system_stm32f4xx.c
        ${COMMON_HAL}/syscalls.c
        ${COMMON_HAL}/sysmem.c
    HAL_MODULES
        hal_rcc hal_rcc_ex hal_gpio hal_dma hal_dma_ex hal_pwr hal_pwr_ex
        hal_flash hal_flash_ex hal_uart hal_sd ll_sdmmc
    INCLUDES
        ${COMMON_HAL}
)
