// Maps the 8x8 canvas onto the board's LED string, with gamma correction
// and the brightness limit. The LEDs are driven by the shared
// LedStrings/neopixels driver, which sends each frame by DMA.

#pragma once

#include "../LedStrings/neopixels.h"
#include "../MatrixAnimations/canvas.hpp"

class LedMatrix {
public:
    LedMatrix();

    // Sends the canvas to the LEDs, scaled by level (0 to 1) on top of the
    // gamma correction and the brightness limit in config.h. Returns
    // straight away; the frame loads in the background (about 2 ms).
    void show(const Canvas& canvas, float level);

private:
    Neopixels leds;
    float gamma[256];   // 0 to 1 after gamma correction
};
