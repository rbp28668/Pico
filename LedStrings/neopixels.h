#pragma once

// Driver for WS2812 / SK6812 style addressable LEDs ("NeoPixels") on one
// data line. A PIO state machine generates the bit timing and DMA feeds it,
// so send() returns straight away and the CPU is free while the LEDs load.
//
// Pixels are double buffered: setPixel() writes the back buffer, send()
// hands it to DMA and switches to the other buffer. The buffer being sent
// is never written to.
//
// Build: add ../LedStrings/neopixels.cpp and ../PicoHardware/dma.cpp to
// the executable, generate the PIO header with
//   pico_generate_pio_header(<target> ${CMAKE_CURRENT_LIST_DIR}/../LedStrings/ws2812.pio)
// and link hardware_pio, hardware_dma and hardware_clocks.

#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "../PicoHardware/dma.h"

class Neopixels {
public:
    // Order the LEDs expect the colour bytes in. WS2812B parts use GRB.
    enum class Order { RGB, GRB, BRG, BGR, RBG, GBR };

    // pin:   GPIO for the data line.
    // count: number of LEDs on the line.
    // colourOrder: colour byte order.
    // withWhite:   true for RGBW LEDs with a white channel (32 bits each).
    // pioBlock:    PIO block to use; a free state machine on it is claimed.
    Neopixels(uint pin, uint count, Order colourOrder = Order::GRB, bool withWhite = false, PIO pioBlock = pio0);
    ~Neopixels();

    Neopixels(const Neopixels&) = delete;
    Neopixels& operator=(const Neopixels&) = delete;

    uint count() const { return pixelCount; }

    // Write one pixel of the back buffer. Out-of-range indexes are ignored.
    void setPixel(uint index, uint8_t r, uint8_t g, uint8_t b, uint8_t w = 0);

    // As setPixel, with colour as 0xRRGGBB.
    void setPixelRgb(uint index, uint32_t rgb, uint8_t w = 0);

    // Write a word already in the LEDs' own format (first byte in bits 31-24).
    void setPixelRaw(uint index, uint32_t word);

    // Set every pixel of the back buffer to off.
    void clear();

    // Start sending the back buffer, then swap buffers. If the previous frame
    // has not finished loading and latching, this waits for it first. The new
    // back buffer is a copy of what was just sent, so a caller can change a
    // few pixels and send again.
    void send();

    // True while a frame is still loading or latching.
    bool busy() const;

    // Colour helpers; results are 0xRRGGBB. Hue, saturation and value 0 to 1.
    static uint32_t hsvToRgb(float hue, float saturation, float value);

private:
    uint32_t pack(uint8_t r, uint8_t g, uint8_t b, uint8_t w) const;

    PIO pio;
    uint sm;
    uint offset;
    uint pixelCount;
    Order order;
    bool rgbw;

    uint32_t* buffers;      // two frames, one after the other
    uint32_t* back;         // the frame being written
    Dma dma;
    absolute_time_t readyAt; // when the last frame has fully latched
    uint32_t frameUs;        // time to clock out one frame plus latch
};
