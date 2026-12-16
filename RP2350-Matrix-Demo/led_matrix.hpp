// Drives the 8x8 WS2812-style LED matrix through a PIO state machine.

#pragma once

#include "hardware/pio.h"
#include "canvas.hpp"

class LedMatrix {
public:
    LedMatrix();

    // Sends the canvas to the LEDs, scaled by level (0 to 1) on top of the
    // gamma correction and the brightness limit in config.h. Takes about
    // 2 ms; the state machine's buffer is fed as it goes.
    void show(const Canvas& canvas, float level);

private:
    uint32_t pack(uint8_t r, uint8_t g, uint8_t b) const;

    PIO pio;
    uint sm;
    float gamma[256];   // 0 to 1 after gamma correction
};
