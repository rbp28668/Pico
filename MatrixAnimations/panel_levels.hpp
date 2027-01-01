// Turns a canvas into the levels to send to the LEDs: applies gamma and
// brightness, and dims frames that would draw too much current.
// No Pico SDK dependencies, so this compiles on a desktop machine too.

#pragma once

#include "canvas.hpp"

class PanelLevels {
public:
    // currentLimit: most that the LEDs may draw, in mA. This is an estimate,
    // taking 20 mA for each red, green or blue LED at full brightness.
    explicit PanelLevels(float currentLimit, float gamma = 2.2f);

    // 0 to 1, where 1 allows full output.
    void setBrightness(float brightness);

    Canvas apply(const Canvas& canvas) const;

private:
    float currentLimit;
    float brightness = 0.2f;
    float gammaTable[256];
};
