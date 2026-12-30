cmake_minimum_required(VERSION 3.22)

# UF2 bootloader for NightClock v1d (STM32L052R8). Bare metal: no HAL, no libc,
# only the CMSIS device headers shared with the application project.
#
# Always built size-optimised with debug info — the whole thing has to fit the
# 8 KB reserved at the start of flash (see boot.ld and src/config.h).

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

project(nightclock-2-boot C)

set(APP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../nightclock-2)

add_executable(${PROJECT_NAME}
    src/startup.c
    src/main.c
    src/usb.c
    src/msc.c
    src/ghostfat.c
    src/flash.c
    src/util.c
)

target_include_directories(${PROJECT_NAME} PRIVATE
    src
    ${APP_DIR}/Drivers/CMSIS/Device/ST/STM32L0xx/Include
    ${APP_DIR}/Drivers/CMSIS/Include
)

target_compile_definitions(${PROJECT_NAME} PRIVATE STM32L052xx)

target_compile_options(${PROJECT_NAME} PRIVATE
    -mcpu=cortex-m0plus -mthumb
    -Os -g3
    -ffreestanding -ffunction-sections -fdata-sections
    -Wall -Wextra -Werror
)

target_link_options(${PROJECT_NAME} PRIVATE
    -mcpu=cortex-m0plus -mthumb
    -nostdlib -nostartfiles
    -T ${CMAKE_CURRENT_SOURCE_DIR}/boot.ld
    -Wl,--gc-sections
    -Wl,--no-warn-rwx-segments   # .data carries the RAM-resident flash routine
    -Wl,-Map=${PROJECT_NAME}.map
    -Wl,--print-memory-usage
)
target_link_libraries(${PROJECT_NAME} gcc)
set_target_properties(${PROJECT_NAME} PROPERTIES LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/boot.ld)
