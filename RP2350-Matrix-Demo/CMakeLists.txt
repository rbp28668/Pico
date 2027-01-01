# Build file for the RP2350-Matrix demo (Waveshare RP2350-Matrix board)
cmake_minimum_required(VERSION 3.16)

set(PICO_PLATFORM rp2350)
set(PICO_BOARD pico2 CACHE STRING "Board type")

# Pull in PICO SDK (must be before project)
include(pico_sdk_import.cmake)

project(RP2350MatrixDemo C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Initialise the SDK
pico_sdk_init()

add_executable(RP2350MatrixDemo
        main.cpp
        led_matrix.cpp
        motion.cpp
        display_manager.cpp
        ../MatrixAnimations/displays.cpp
        ../PicoHardware/i2c.cpp
        ../PicoHardware/dma.cpp
        ../LedStrings/neopixels.cpp
        ../Sensors/QMI8658.cpp
        )

pico_generate_pio_header(RP2350MatrixDemo ${CMAKE_CURRENT_LIST_DIR}/../LedStrings/ws2812.pio)

target_include_directories(RP2350MatrixDemo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(RP2350MatrixDemo
        pico_stdlib
        hardware_i2c
        hardware_pio
        hardware_dma
        hardware_clocks
        )

# enable usb output, disable uart output
pico_enable_stdio_usb(RP2350MatrixDemo 1)
pico_enable_stdio_uart(RP2350MatrixDemo 0)

# create map/bin/hex file etc.
pico_add_extra_outputs(RP2350MatrixDemo)
