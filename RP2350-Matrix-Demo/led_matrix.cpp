#include "led_matrix.hpp"
#include "config.h"

#include <math.h>
#include "pico/stdlib.h"
#include "ws2812.pio.h"

LedMatrix::LedMatrix() : pio(pio0) {
    sm = (uint)pio_claim_unused_sm(pio, true);
    uint offset = pio_add_program(pio, &ws2812_program);
    ws2812_program_init(pio, sm, offset, config::MATRIX_PIN, 800000, false);

    for (int i = 0; i < 256; ++i) {
        gamma[i] = powf(i / 255.0f, config::GAMMA);
    }
}

uint32_t LedMatrix::pack(uint8_t r, uint8_t g, uint8_t b) const {
    uint8_t first, second, third;
    switch (config::MATRIX_COLOUR_ORDER) {
        case config::ColourOrder::RGB: first = r; second = g; third = b; break;
        case config::ColourOrder::BRG: first = b; second = r; third = g; break;
        case config::ColourOrder::BGR: first = b; second = g; third = r; break;
        case config::ColourOrder::RBG: first = r; second = b; third = g; break;
        case config::ColourOrder::GBR: first = g; second = b; third = r; break;
        case config::ColourOrder::GRB:
        default:                       first = g; second = r; third = b; break;
    }
    // The PIO program shifts out the top 24 bits, most significant first.
    return ((uint32_t)first << 24) | ((uint32_t)second << 16) | ((uint32_t)third << 8);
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
            uint8_t r = (uint8_t)(gamma[c.r] * k + 0.5f);
            uint8_t g = (uint8_t)(gamma[c.g] * k + 0.5f);
            uint8_t b = (uint8_t)(gamma[c.b] * k + 0.5f);
            pio_sm_put_blocking(pio, sm, pack(r, g, b));
        }
    }
    // The LEDs latch after the line has been low for a while (at least
    // 50 us, more for some parts). The caller's frame delay provides that.
}
