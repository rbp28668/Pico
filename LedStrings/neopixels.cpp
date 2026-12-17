#include "neopixels.h"

#include <math.h>
#include <string.h>
#include "hardware/clocks.h"
#include "ws2812.pio.h"

namespace {
constexpr float BIT_RATE = 800000.0f;
// Time the line must stay low for the LEDs to latch. The original WS2812
// needs 50 us; newer WS2812B parts need 280 us.
constexpr uint32_t LATCH_US = 300;
}

Neopixels::Neopixels(uint pin, uint count, Order colourOrder, bool withWhite, PIO pioBlock)
    : pio(pioBlock)
    , pixelCount(count)
    , order(colourOrder)
    , rgbw(withWhite)
    , buffers(new uint32_t[2 * count]())
    , back(buffers)
    , readyAt(get_absolute_time())
{
    sm = (uint)pio_claim_unused_sm(pio, true);
    offset = pio_add_program(pio, &ws2812_program);
    ws2812_program_init(pio, sm, offset, pin, BIT_RATE, withWhite);

    uint bits = count * (withWhite ? 32 : 24);
    frameUs = (uint32_t)(bits * 1e6f / BIT_RATE) + 1 + LATCH_US;

    DmaConfig cfg = dma.getDefaultConfig();
    cfg.transferDataSize(DMA_SIZE_32);
    cfg.readIncrement(true);
    cfg.writeIncrement(false);
    cfg.dreq(pio_get_dreq(pio, sm, true));
    dma.configure(cfg, &pio->txf[sm], buffers, count, false);
}

Neopixels::~Neopixels() {
    dma.abort();
    pio_sm_set_enabled(pio, sm, false);
    pio_remove_program(pio, &ws2812_program, offset);
    pio_sm_unclaim(pio, sm);
    delete[] buffers;
}

uint32_t Neopixels::pack(uint8_t r, uint8_t g, uint8_t b, uint8_t w) const {
    uint8_t first, second, third;
    switch (order) {
        case Order::RGB: first = r; second = g; third = b; break;
        case Order::BRG: first = b; second = r; third = g; break;
        case Order::BGR: first = b; second = g; third = r; break;
        case Order::RBG: first = r; second = b; third = g; break;
        case Order::GBR: first = g; second = b; third = r; break;
        case Order::GRB:
        default:         first = g; second = r; third = b; break;
    }
    // The PIO program shifts out from the most significant bit: 24 bits for
    // RGB parts, 32 for RGBW parts with white last.
    return ((uint32_t)first << 24) | ((uint32_t)second << 16) | ((uint32_t)third << 8)
         | (rgbw ? w : 0);
}

void Neopixels::setPixel(uint index, uint8_t r, uint8_t g, uint8_t b, uint8_t w) {
    if (index < pixelCount) back[index] = pack(r, g, b, w);
}

void Neopixels::setPixelRgb(uint index, uint32_t rgb, uint8_t w) {
    setPixel(index, (uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, w);
}

void Neopixels::setPixelRaw(uint index, uint32_t word) {
    if (index < pixelCount) back[index] = word;
}

void Neopixels::clear() {
    memset(back, 0, pixelCount * sizeof(uint32_t));
}

bool Neopixels::busy() const {
    return absolute_time_diff_us(get_absolute_time(), readyAt) > 0;
}

void Neopixels::send() {
    // Wait for the previous frame to be clocked out and latched. Once DMA
    // starts, the state machine outputs at a fixed rate, so the finish time
    // is known from the start time.
    busy_wait_until(readyAt);

    readyAt = make_timeout_time_us(frameUs);
    dma.fromBufferNow(back, pixelCount);

    // Swap, and start the new back buffer as a copy of the frame in flight.
    uint32_t* sent = back;
    back = (back == buffers) ? buffers + pixelCount : buffers;
    memcpy(back, sent, pixelCount * sizeof(uint32_t));
}

uint32_t Neopixels::hsvToRgb(float hue, float saturation, float value) {
    hue -= floorf(hue);
    if (saturation < 0) saturation = 0;
    if (saturation > 1) saturation = 1;
    if (value < 0) value = 0;
    if (value > 1) value = 1;

    float h6 = hue * 6.0f;
    int sector = (int)h6;
    float f = h6 - sector;
    float p = value * (1 - saturation);
    float q = value * (1 - saturation * f);
    float t = value * (1 - saturation * (1 - f));
    float r, g, b;
    switch (sector) {
        case 0:  r = value; g = t;     b = p;     break;
        case 1:  r = q;     g = value; b = p;     break;
        case 2:  r = p;     g = value; b = t;     break;
        case 3:  r = p;     g = q;     b = value; break;
        case 4:  r = t;     g = p;     b = value; break;
        default: r = value; g = p;     b = q;     break;
    }
    return ((uint32_t)(r * 255 + 0.5f) << 16) | ((uint32_t)(g * 255 + 0.5f) << 8)
         | (uint32_t)(b * 255 + 0.5f);
}
