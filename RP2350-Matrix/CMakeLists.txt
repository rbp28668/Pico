# Build file for the RP2350-Matrix displays project.
#
# Same shape as the other RP2350 projects in this repository: the SDK is pulled
# in before project(), the board is a Pico 2 because that is the RP2350 the
# matrix board is built around, and the shared code under PicoHardware and
# Sensors is compiled in by naming the files directly.

cmake_minimum_required(VERSION 3.16)

set(PICO_PLATFORM rp2350)
set(PICO_BOARD pico2 CACHE STRING "Board type")

# Pull in PICO SDK (must be before project)
include(pico_sdk_import.cmake)

project(RP2350Matrix C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Initialize the SDK
pico_sdk_init()

add_compile_options(-Wall)

add_executable(RP2350Matrix
        main.cpp
        matrix.cpp
        orientation.cpp
        gestures.cpp
        displays_orientation.cpp
        displays_effects.cpp
        ../PicoHardware/i2c.cpp
        ../PicoHardware/dma.cpp
        ../Sensors/QMI8658.cpp
        )

pico_generate_pio_header(RP2350Matrix ${CMAKE_CURRENT_LIST_DIR}/ws2812.pio)

target_include_directories(RP2350Matrix PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# Never block waiting for a USB host to attach, so that running the board from
# a plain charger cannot stall the displays part way through a frame.
target_compile_definitions(RP2350Matrix PRIVATE PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS=0)

target_link_libraries(RP2350Matrix
        pico_stdlib
        hardware_i2c
        hardware_pio
        hardware_dma
        hardware_clocks
        )

# enable usb output, disable uart output
pico_enable_stdio_usb(RP2350Matrix 1)
pico_enable_stdio_uart(RP2350Matrix 0)

# create map/bin/hex file etc.
pico_add_extra_outputs(RP2350Matrix)
