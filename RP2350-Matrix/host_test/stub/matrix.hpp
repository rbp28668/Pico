#ifndef MATRIX_HPP
#define MATRIX_HPP

#include <stdlib.h>
#include <stdint.h>

#include "config.h"
#include "colour.hpp"

// Host stand-in for the LED matrix.  Same interface as the real driver, but it
// records what was drawn into memory instead of shifting it out to LEDs, so
// the display code can be run and inspected on a desktop.
class Matrix
{
    uint32_t drawn[PIXEL_COUNT];

public:
    Matrix() { clear(); }

    static int width() { return GRID_WIDTH; }
    static int height() { return GRID_HEIGHT; }

    static bool inBounds(int x, int y)
    {
        return x >= 0 && x < GRID_WIDTH && y >= 0 && y < GRID_HEIGHT;
    }

    // The real driver maps a coordinate onto the LED chain; here it only has
    // to be a bijection, since the displays deal in logical coordinates.
    static int indexOf(int x, int y)
    {
        if (!inBounds(x, y))
        {
            return -1;
        }
        return x * GRID_HEIGHT + y;
    }

    void setPixel(int x, int y, uint32_t rgb)
    {
        int i = indexOf(x, y);
        if (i >= 0)
        {
            drawn[i] = rgb;
        }
    }

    uint32_t getPixel(int x, int y) const
    {
        int i = indexOf(x, y);
        return i >= 0 ? drawn[i] : 0u;
    }

    void addPixel(int x, int y, uint32_t rgb)
    {
        int i = indexOf(x, y);
        if (i >= 0)
        {
            drawn[i] = colour::add(drawn[i], rgb);
        }
    }

    void fill(uint32_t rgb)
    {
        for (int i = 0; i < PIXEL_COUNT; ++i)
        {
            drawn[i] = rgb;
        }
    }

    void clear() { fill(0u); }

    // The same line and rectangle as the real driver, so a display that draws
    // them is exercised here rather than silently drawing nothing.
    void line(int x0, int y0, int x1, int y1, uint32_t rgb)
    {
        int dx = abs(x1 - x0);
        int dy = -abs(y1 - y0);
        int sx = x0 < x1 ? 1 : -1;
        int sy = y0 < y1 ? 1 : -1;
        int err = dx + dy;

        while (true)
        {
            setPixel(x0, y0, rgb);
            if (x0 == x1 && y0 == y1)
            {
                break;
            }
            int e2 = 2 * err;
            if (e2 >= dy)
            {
                err += dy;
                x0 += sx;
            }
            if (e2 <= dx)
            {
                err += dx;
                y0 += sy;
            }
        }
    }

    void rect(int x0, int y0, int x1, int y1, uint32_t rgb)
    {
        for (int x = x0; x <= x1; ++x)
        {
            setPixel(x, y0, rgb);
            setPixel(x, y1, rgb);
        }
        for (int y = y0; y <= y1; ++y)
        {
            setPixel(x0, y, rgb);
            setPixel(x1, y, rgb);
        }
    }

    void show() {}
    void setBrightness(float) {}
    float getBrightness() const { return 1.0f; }
};

#endif
