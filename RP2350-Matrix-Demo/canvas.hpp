// Pixel buffer and colour helpers shared by all displays.
// No Pico SDK dependencies, so this compiles on a desktop machine too.

#pragma once

#include <stdint.h>
#include <math.h>
#include "config.h"

struct Rgb {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;

    constexpr Rgb() = default;
    constexpr Rgb(uint8_t red, uint8_t green, uint8_t blue) : r(red), g(green), b(blue) {}
};

inline uint8_t clampByte(float v) {
    if (v <= 0.0f) return 0;
    if (v >= 255.0f) return 255;
    return (uint8_t)(v + 0.5f);
}

inline float clampUnit(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

inline Rgb scale(Rgb c, float k) {
    return Rgb(clampByte(c.r * k), clampByte(c.g * k), clampByte(c.b * k));
}

inline Rgb blend(Rgb a, Rgb b, float t) {
    return Rgb(clampByte(a.r + (b.r - a.r) * t),
               clampByte(a.g + (b.g - a.g) * t),
               clampByte(a.b + (b.b - a.b) * t));
}

// Hue in turns (0 to 1, wraps), saturation and value 0 to 1.
inline Rgb hsv(float h, float s, float v) {
    h -= floorf(h);
    float h6 = h * 6.0f;
    int sector = (int)h6;
    float f = h6 - sector;
    float p = v * (1.0f - s);
    float q = v * (1.0f - s * f);
    float t = v * (1.0f - s * (1.0f - f));
    float r, g, b;
    switch (sector) {
        case 0:  r = v; g = t; b = p; break;
        case 1:  r = q; g = v; b = p; break;
        case 2:  r = p; g = v; b = t; break;
        case 3:  r = p; g = q; b = v; break;
        case 4:  r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    return Rgb(clampByte(r * 255.0f), clampByte(g * 255.0f), clampByte(b * 255.0f));
}

// Logical 8x8 image. Column 0 is the left edge, row 0 the top edge.
class Canvas {
public:
    static constexpr int SIZE = config::MATRIX_SIZE;

    void clear(Rgb c = Rgb()) {
        for (auto& row : pixels) for (auto& p : row) p = c;
    }

    static bool inside(int col, int row) {
        return col >= 0 && col < SIZE && row >= 0 && row < SIZE;
    }

    void set(int col, int row, Rgb c) {
        if (inside(col, row)) pixels[row][col] = c;
    }

    Rgb get(int col, int row) const {
        return inside(col, row) ? pixels[row][col] : Rgb();
    }

    // Adds a colour, saturating each channel at 255.
    void add(int col, int row, Rgb c) {
        if (!inside(col, row)) return;
        Rgb& p = pixels[row][col];
        p.r = (uint8_t)(p.r + c.r > 255 ? 255 : p.r + c.r);
        p.g = (uint8_t)(p.g + c.g > 255 ? 255 : p.g + c.g);
        p.b = (uint8_t)(p.b + c.b > 255 ? 255 : p.b + c.b);
    }

    // Draws a soft dot at a fractional position by sharing its colour
    // between the four nearest pixels.
    void splat(float col, float row, Rgb c) {
        int c0 = (int)floorf(col);
        int r0 = (int)floorf(row);
        float fc = col - c0;
        float fr = row - r0;
        add(c0,     r0,     scale(c, (1 - fc) * (1 - fr)));
        add(c0 + 1, r0,     scale(c, fc * (1 - fr)));
        add(c0,     r0 + 1, scale(c, (1 - fc) * fr));
        add(c0 + 1, r0 + 1, scale(c, fc * fr));
    }

    // Multiplies every pixel by k (0 to 1). Rounds down, so that repeated
    // fading always reaches black.
    void fade(float k) {
        for (auto& row : pixels) {
            for (auto& p : row) {
                p = Rgb((uint8_t)(p.r * k), (uint8_t)(p.g * k), (uint8_t)(p.b * k));
            }
        }
    }

private:
    Rgb pixels[SIZE][SIZE];
};

// Small, fast pseudo-random generator (xorshift32).
class Rng {
public:
    explicit Rng(uint32_t seed = 0x12345678u) { reseed(seed); }

    void reseed(uint32_t seed) { state = seed ? seed : 0x12345678u; }

    uint32_t next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    // Uniform in [0, 1).
    float unit() { return (next() >> 8) * (1.0f / 16777216.0f); }

    // Uniform in [lo, hi).
    float range(float lo, float hi) { return lo + (hi - lo) * unit(); }

    // Uniform integer in [0, n).
    int below(int n) { return (int)(next() % (uint32_t)n); }

private:
    uint32_t state;
};

// One generator shared by every display; main.cpp seeds it at start-up.
Rng& rng();
