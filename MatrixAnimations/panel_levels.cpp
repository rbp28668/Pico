#include "panel_levels.hpp"

#include <math.h>

PanelLevels::PanelLevels(float limit, float gamma) : currentLimit(limit) {
    for (int i = 0; i < 256; ++i) gammaTable[i] = powf(i / 255.0f, gamma);
}

void PanelLevels::setBrightness(float value) {
    brightness = value > 0 ? (value < 1 ? value : 1) : 0;
}

Canvas PanelLevels::apply(const Canvas& canvas) const {
    float total = 0;
    for (int row = 0; row < Canvas::SIZE; ++row) {
        for (int col = 0; col < Canvas::SIZE; ++col) {
            Rgb c = canvas.get(col, row);
            total += gammaTable[c.r] + gammaTable[c.g] + gammaTable[c.b];
        }
    }

    const float MA_PER_LED = 20;
    float k = brightness;
    float current = total * k * MA_PER_LED;
    if (current > currentLimit) k *= currentLimit / current;

    Canvas out;
    for (int row = 0; row < Canvas::SIZE; ++row) {
        for (int col = 0; col < Canvas::SIZE; ++col) {
            Rgb c = canvas.get(col, row);
            out.set(col, row, Rgb(clampByte(gammaTable[c.r] * k * 255),
                                  clampByte(gammaTable[c.g] * k * 255),
                                  clampByte(gammaTable[c.b] * k * 255)));
        }
    }
    return out;
}
