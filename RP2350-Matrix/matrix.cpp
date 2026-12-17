#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/clocks.h"

#include "ws2812.pio.h"
#include "matrix.hpp"

Matrix::Matrix()
: pixels(buffer)
, pio(pio0)
, sm(0)
, brightness(MATRIX_DEFAULT_BRIGHTNESS)
{
    // Setup PIO.  The program is the standard 800kHz WS2812 one, run with a
    // 24 bit shift because the matrix is plain RGB rather than RGBW.
    pio_sm_claim(pio, sm);
    uint offset = pio_add_program(pio, &ws2812_program);
    ws2812_program_init(pio, sm, offset, MATRIX_PIN, 800000, false);

    // Setup DMA to shovel the pixel buffer into the PIO transmit FIFO.  The
    // read address walks the buffer, the write address stays on the FIFO.
    DmaConfig cfg = dma.getDefaultConfig();
    cfg.bswap(false);
    cfg.transferDataSize(DMA_SIZE_32);
    cfg.dreq(pio_get_dreq(pio, sm, true));
    cfg.enable(true);
    cfg.readIncrement(true);
    cfg.writeIncrement(false);
    dma.configure(cfg, &pio->txf[sm], 0, PIXEL_COUNT);

    memset(buffer, 0, sizeof(buffer));

    buildGammaTable();
}

void Matrix::buildGammaTable()
{
    for (int i = 0; i < 256; ++i)
    {
        float value = powf((float)i / 255.0f, MATRIX_GAMMA) * 255.0f;
        if (value > 255.0f) value = 255.0f;
        gamma[i] = (uint8_t)(value + 0.5f);
    }
}

/// @brief Position of a logical coordinate in the LED chain.
///
/// The chain runs in straight lines, either down the columns or along the
/// rows, and on some boards alternate lines are reversed so the data can run
/// as a snake without doubling back.  All three choices are set in config.h.
/// For this board the chain runs down the columns, unreversed.
int Matrix::indexOf(int x, int y)
{
    if (x < 0 || x >= GRID_WIDTH || y < 0 || y >= GRID_HEIGHT)
    {
        return -1;
    }

#if MATRIX_COLUMN_MAJOR
    int line = x;                   // one run of the chain per column
    int along = y;                  // running down the column
    const int lineLength = GRID_HEIGHT;
#else
    int line = y;                   // one run of the chain per row
    int along = x;                  // running along the row
    const int lineLength = GRID_WIDTH;
#endif

#if MATRIX_SERPENTINE
    if (line & 1)
    {
        along = lineLength - 1 - along;
    }
#endif

    return line * lineLength + along;
}

void Matrix::setPixel(int x, int y, uint32_t rgb)
{
    int idx = indexOf(x, y);
    if (idx >= 0)
    {
        pixels[idx] = rgb;
    }
}

uint32_t Matrix::getPixel(int x, int y) const
{
    int idx = indexOf(x, y);
    return idx >= 0 ? pixels[idx] : 0;
}

void Matrix::addPixel(int x, int y, uint32_t rgb)
{
    int idx = indexOf(x, y);
    if (idx >= 0)
    {
        pixels[idx] = colour::add(pixels[idx], rgb);
    }
}

void Matrix::fill(uint32_t rgb)
{
    for (int i = 0; i < PIXEL_COUNT; ++i)
    {
        pixels[i] = rgb;
    }
}

void Matrix::line(int x0, int y0, int x1, int y1, uint32_t rgb)
{
    // Bresenham.  The grid is tiny so the simple version is plenty.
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

void Matrix::rect(int x0, int y0, int x1, int y1, uint32_t rgb)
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

/// @brief Converts one linear colour into the value to shift out.
uint32_t Matrix::toWire(uint32_t rgb) const
{
    // Gamma first, then brightness.  Scaling after the gamma curve makes the
    // brightness setting a fraction of full output, which is what people
    // expect from a dimmer, and it keeps the colour the same as it dims.
    // Scaling before the curve would make even full brightness very dark.
    uint8_t r = (uint8_t)(gamma[colour::red(rgb)] * brightness);
    uint8_t g = (uint8_t)(gamma[colour::green(rgb)] * brightness);
    uint8_t b = (uint8_t)(gamma[colour::blue(rgb)] * brightness);

    // The PIO shifts out the top 24 bits, most significant bit first, so
    // whichever channel sits in bits 31:24 leaves the pin first.
#if MATRIX_COLOUR_ORDER_RGB
    return ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8);
#else
    return ((uint32_t)g << 24) | ((uint32_t)r << 16) | ((uint32_t)b << 8);
#endif
}

/// @brief Converts the frame, limits it and sends it.
void Matrix::show()
{
    while (dma.isBusy())
    {
        ::sleep_us(50);
    }

    // Work out how much current the frame would draw and, if that is over
    // budget, dim the whole frame to fit.  Without this an all white frame
    // would try to pull several amps through the board.
    uint32_t total = 0;
    for (int i = 0; i < PIXEL_COUNT; ++i)
    {
        uint32_t wire = toWire(pixels[i]);
        total += ((wire >> 24) & 0xFF) + ((wire >> 16) & 0xFF) + ((wire >> 8) & 0xFF);
        pixels[i] = wire;   // hold the converted value, in case we have to scale
    }

    // Each unit of a channel is about 20mA / 255 at full on.
    const uint32_t budget = (uint32_t)(MATRIX_CURRENT_BUDGET_MA * 255.0f / 20.0f);
    if (total > budget)
    {
        // The same factor applies to all three channels, so there is no need
        // to know which byte is which colour.
        float factor = (float)budget / (float)total;
        for (int i = 0; i < PIXEL_COUNT; ++i)
        {
            uint32_t wire = pixels[i];
            uint32_t first  = (uint32_t)(((wire >> 24) & 0xFF) * factor);
            uint32_t second = (uint32_t)(((wire >> 16) & 0xFF) * factor);
            uint32_t third  = (uint32_t)(((wire >> 8) & 0xFF) * factor);
            pixels[i] = (first << 24) | (second << 16) | (third << 8);
        }
    }

    dma.fromBufferNow((const volatile void *)pixels, PIXEL_COUNT);

    // Flip the buffer so the next frame is drawn while this one drains, and
    // clear the half we are about to draw into.
    if (pixels == buffer)
    {
        pixels = buffer + PIXEL_COUNT;
    }
    else
    {
        pixels = buffer;
    }
    memset(pixels, 0, PIXEL_COUNT * sizeof(uint32_t));
}

void Matrix::setBrightness(float value)
{
    if (value < 0.0f) value = 0.0f;
    if (value > 1.0f) value = 1.0f;
    brightness = value;
}
