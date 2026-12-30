cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME nightclock-2)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# The application lives behind the UF2 bootloader (fw/nightclock-2-boot), so it
# links against STM32L052xx_APP.ld (flash from 0x08002000) instead of the
# CubeMX-generated STM32L052xx_FLASH.ld, which CubeMX rewrites on regeneration.
# The toolchain file hardcodes the generated script; swap it here.
string(REPLACE "STM32L052xx_FLASH.ld" "STM32L052xx_APP.ld"
       CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS}")

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    App/ambient.c
    App/app.c
    App/autobright.c
    App/brightness.c
    App/buttons.c
    App/cdc.c
    App/clock.c
    App/display.c
    App/i2cbus.c
    App/illum.c
    App/lowpower.c
    App/opt3001.c
    App/power.c
    App/sleep_baseline.c
    App/ui.c
)

# Sleep-floor measurement harness. When SLEEP_BASELINE=ON, app_main hands off
# to sleep_baseline_run_forever instead of running the normal loop. Configure it
# into its own build directory so the regular Debug tree stays untouched:
#   cmake -S . -B build/Baseline -G Ninja -DSLEEP_BASELINE=ON
#         -DCMAKE_TOOLCHAIN_FILE=cmake/gcc-arm-none-eabi.cmake -DCMAKE_BUILD_TYPE=Debug
# See App/sleep_baseline.c for the scenarios.
option(SLEEP_BASELINE "Build the sleep-floor measurement harness" OFF)
if(SLEEP_BASELINE)
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE SLEEP_BASELINE=1)
    message("** SLEEP_BASELINE harness enabled — normal app loop is skipped **")
endif()

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    App
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)

# UF2 image for the bootloader's USB drive: <build dir>/nightclock-2.uf2.
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.bin
    COMMAND powershell -NoProfile -ExecutionPolicy Bypass
            -File ${CMAKE_CURRENT_SOURCE_DIR}/scripts/make-uf2.ps1
            -In ${CMAKE_PROJECT_NAME}.bin -Out ${CMAKE_PROJECT_NAME}.uf2
    VERBATIM
)

# Factory image: bootloader + application in one ELF (<build dir>/nightclock-2-factory.elf),
# for programming a blank board in one step. Uses the bootloader from its own
# build tree (fw/nightclock-2-boot, preset Release); skipped with a note if that
# has not been built.
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND}
            -DBOOT_ELF=${CMAKE_CURRENT_SOURCE_DIR}/../nightclock-2-boot/build/Release/nightclock-2-boot.elf
            -DAPP_BIN=${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.bin
            -DOUT=${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_PROJECT_NAME}-factory.elf
            -DOBJCOPY=${CMAKE_OBJCOPY}
            -DLD_SCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/scripts/factory.ld
            -P ${CMAKE_CURRENT_SOURCE_DIR}/scripts/make-factory.cmake
    VERBATIM
)
