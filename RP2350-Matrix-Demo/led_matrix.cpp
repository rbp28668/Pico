#include "led_matrix.hpp"
#include "config.h"

#include <math.h>

namespace {

Neopixels::Order toOrder(config::ColourOrder order) {
    switch (order) {
        case config::ColourOrder::RGB: return Neopixels::Order::RGB;
        case config::ColourOrder::BRG: return Neopixels::Order::BRG;
        case config::ColourOrder::BGR: return Neopixels::Order::BGR;
        case config::ColourOrder::RBG: return Neopixels::Order::RBG;
        case config::ColourOrder::GBR: return Neopixels::Order::GBR;
        case config::ColourOrder::GRB:
        default:                       return Neopixels::Order::GRB;
    }
}

} // namespace

LedMatrix::LedMatrix()
    : leds(config::MATRIX_PIN, Canvas::SIZE * Canvas::SIZE,
           toOrder(config::MATRIX_COLOUR_ORDER), false, pio0) {
    for (int i = 0; i < 256; ++i) {
        gamma[i] = powf(i / 255.0f, config::GAMMA);
    }
}

void LedMatrix::show(const Canvas& canvas, float level) {
    if (level < 0) level = 0;
    if (level > 1) level = 1;
    float k = config::MAX_BRIGHTNESS * level;

    // Waveshare's layout: the LED for column x, row y is number 8 * x + y,
    // so the data runs down each column in turn.
    for (int col = 0; col < Canvas::SIZE; ++col) {
        for (int row = 0; row < Canvas::SIZE; ++row) {
            Rgb c = canvas.get(col, row);
            leds.setPixel(Canvas::SIZE * col + row,
                          (uint8_t)(gamma[c.r] * k + 0.5f),
                          (uint8_t)(gamma[c.g] * k + 0.5f),
                          (uint8_t)(gamma[c.b] * k + 0.5f));
        }
    }
    leds.send();
}
