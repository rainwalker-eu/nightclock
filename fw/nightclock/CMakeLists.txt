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
set(CMAKE_PROJECT_NAME nightclock)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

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
    App/clock.c
    App/display.c
    App/cdc.c
    App/i2cbus.c
    App/illum.c
    App/lowpower.c
    App/opt3001.c
    App/power.c
    App/tps631013.c
    App/ui.c
    App/sleep_baseline.c
)

# Low-power measurement harness. When SLEEP_BASELINE=ON, app_main hands off
# to sleep_baseline_run_forever instead of running the normal display loop.
# See App/sleep_baseline.c for the measurement procedure.
option(SLEEP_BASELINE "Build low-power baseline measurement harness" OFF)
if(SLEEP_BASELINE)
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE SLEEP_BASELINE=1)
    message("** SLEEP_BASELINE harness enabled — normal app loop is skipped **")
endif()

# USBX DCD glue for STM32: CubeMX adds the include path but forgets to list
# these .c files in cmake/stm32cubemx/CMakeLists.txt. Pull them in here so the
# stm32cubemx-generated file can stay regenerated without manual edits.
file(GLOB USBX_DCD_STM32_SRC
    ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/ST/usbx/common/usbx_stm32_device_controllers/*.c
)
target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${USBX_DCD_STM32_SRC})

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
