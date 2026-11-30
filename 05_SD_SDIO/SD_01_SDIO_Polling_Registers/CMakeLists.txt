# SD_01_SDIO_Polling_Registers - register-level SD card driver over SDIO (no HAL). See Src/main.c and ../common/sdio_sd.c
project(SD_01_SDIO_Polling_Registers C ASM)
f439_baremetal_project(${PROJECT_NAME}
    Src/main.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../common/board.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../common/log.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../common/sdio_sd.c
)
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../common)
