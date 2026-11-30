# Shared helpers for all STM32F439NI projects in this repo.

set(F439_CMSIS_INCLUDES
    ${CUBE_F4}/Drivers/CMSIS/Include
    ${CUBE_F4}/Drivers/CMSIS/Device/ST/STM32F4xx/Include
)
set(F439_STARTUP   ${CUBE_F4}/Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates/gcc/startup_stm32f439xx.s)
set(F439_SYSTEM    ${CUBE_F4}/Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates/system_stm32f4xx.c)
set(F439_LINKER_SCRIPT ${CMAKE_CURRENT_LIST_DIR}/STM32F439NIHX_FLASH.ld)

# Linker script, map file, size report and .hex/.bin for one firmware image.
function(f439_finish_target target linker_script)
    target_link_options(${target} PRIVATE
        -T${linker_script}
        -Wl,-Map=$<TARGET_FILE_DIR:${target}>/${target}.map
    )
    set_target_properties(${target} PROPERTIES LINK_DEPENDS ${linker_script})
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${target}>
        COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:${target}> $<TARGET_FILE_DIR:${target}>/${target}.hex
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${target}> $<TARGET_FILE_DIR:${target}>/${target}.bin
        VERBATIM
    )
endfunction()

# A register-level project: CMSIS headers + startup + SystemInit, no HAL.
function(f439_baremetal_project target)
    add_executable(${target} ${ARGN} ${F439_STARTUP} ${F439_SYSTEM})
    target_include_directories(${target} PRIVATE ${F439_CMSIS_INCLUDES} ${CMAKE_CURRENT_SOURCE_DIR}/Inc)
    target_compile_definitions(${target} PRIVATE STM32F439xx)
    f439_finish_target(${target} ${F439_LINKER_SCRIPT})
endfunction()

# A HAL project written for this repo: lists only the HAL modules it uses.
#   f439_hal_project(<target>
#       SOURCES     Src/main.c ...
#       HAL_MODULES hal_gpio hal_rcc ... ll_sdmmc     (file names without stm32f4xx_ / .c)
#       INCLUDES    dirs with stm32f4xx_hal_conf.h etc.)
function(f439_hal_project target)
    cmake_parse_arguments(ARG "" "" "SOURCES;HAL_MODULES;INCLUDES" ${ARGN})
    set(hal_srcs
        ${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal.c
        ${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_cortex.c)
    foreach(m IN LISTS ARG_HAL_MODULES)
        list(APPEND hal_srcs ${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_${m}.c)
    endforeach()
    add_executable(${target} ${ARG_SOURCES} ${hal_srcs} ${F439_STARTUP})
    target_include_directories(${target} PRIVATE
        ${ARG_INCLUDES}
        ${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Inc
        ${F439_CMSIS_INCLUDES})
    target_compile_definitions(${target} PRIVATE STM32F439xx USE_HAL_DRIVER)
    f439_finish_target(${target} ${F439_LINKER_SCRIPT})
endfunction()

# Index-only target: compiles EVERY HAL and LL source so all of them appear in
# compile_commands.json (full Ctrl+Click / Find All References inside the drivers).
# Not part of "all"; build it with:  cmake --build --preset Debug --target hal_ll_full_index
file(GLOB F439_HAL_LL_ALL_SOURCES ${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Src/*.c)
list(FILTER F439_HAL_LL_ALL_SOURCES EXCLUDE REGEX "_template\\.c$")
add_library(hal_ll_full_index OBJECT EXCLUDE_FROM_ALL ${F439_HAL_LL_ALL_SOURCES})
target_include_directories(hal_ll_full_index PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/hal_conf_full
    ${CUBE_F4}/Drivers/STM32F4xx_HAL_Driver/Inc
    ${F439_CMSIS_INCLUDES}
)
target_compile_definitions(hal_ll_full_index PRIVATE STM32F439xx USE_HAL_DRIVER USE_FULL_LL_DRIVER)
