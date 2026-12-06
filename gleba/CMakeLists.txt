# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(gleba C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

add_executable(gleba
      src/main.cpp
      src/devices.cpp
      src/shared.cpp
      src/core0.cpp
      src/core1.cpp
      src/ui.cpp
)
add_subdirectory(lib/IMU)
add_subdirectory(lib/color-sensor)
add_subdirectory(lib/hall-effect-sensor)
add_subdirectory(lib/LEDController)
add_subdirectory(lib/tca9534)
add_subdirectory(lib/TempSensor)


pico_set_program_name(gleba "gleba")
pico_set_program_version(gleba "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(gleba 0)
pico_enable_stdio_usb(gleba 1)

# Add the standard library to the build
target_link_libraries(gleba
        pico_stdlib
        pico_multicore
        pico_sync
        IMU                     # lib/IMU
        TempSensor              # lib/TempSensor
        hall_effect_driver      # lib/hall-effect-sensor
        tca9534                 # lib/tca9534
        color_sensor_driver     # lib/color-sensor
        LEDController)          # lib/LEDController

# Add the standard include files to the build
target_include_directories(gleba PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
)

# Add any user requested libraries
target_link_libraries(gleba 
        hardware_spi
        hardware_i2c
        hardware_dma
        hardware_timer
        )

pico_add_extra_outputs(gleba)

