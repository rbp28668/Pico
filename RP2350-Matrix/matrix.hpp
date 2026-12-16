#ifndef MATRIX_HPP
#define MATRIX_HPP

#include "pico/stdlib.h"
#include "hardware/pio.h"

#include "config.h"
#include "colour.hpp"
#include "../PicoHardware/dma.h"

/// @brief Drives the WS2812 matrix on the RP2350-Matrix board.
///
/// The display code deals only in logical (x, y) coordinates and plain linear
/// RGB colours.  This class owns everything that is specific to the hardware:
///
///  * the mapping from (x, y) to a position in the LED chain, which is a
///    snake on most boards (see MATRIX_SERPENTINE in config.h);
///  * the gamma curve, without which dim colours look wrong and steps are
///    visible at the bottom of the range;
///  * the global brightness limit, because 64 LEDs at full white would draw
///    far more current than a USB port can supply, so it is capped;
///  * the packing into the WS2812 wire order (GRB) and the hand off to PIO
///    and DMA.
///
/// (x, y) is measured from the top left with x across and y down, as you look
/// at the front of the board with the LEDs facing you.
class Matrix
{
    uint32_t buffer[2 * PIXEL_COUNT];   // double buffered
    uint32_t *pixels;                   // the half currently being drawn

    PIO pio;
    uint sm;
    Dma dma;

    uint8_t gamma[256];                 // gamma correction lookup
    float brightness;                   // 0..1 user brightness

    void buildGammaTable();
    uint32_t toWire(uint32_t rgb) const;

public:
    Matrix();

    static int width()  { return GRID_WIDTH; }
    static int height() { return GRID_HEIGHT; }
    static bool inBounds(int x, int y)
    {
        return x >= 0 && x < GRID_WIDTH && y >= 0 && y < GRID_HEIGHT;
    }

    /// @brief Position in the LED chain for a logical coordinate.
    static int indexOf(int x, int y);

    /// @brief Sets one pixel, ignoring anything outside the grid.
    void setPixel(int x, int y, uint32_t rgb);

    /// @brief Reads back a pixel, so an effect can add to what is there.
    uint32_t getPixel(int x, int y) const;

    /// @brief Adds a colour to a pixel, saturating.
    void addPixel(int x, int y, uint32_t rgb);

    /// @brief Sets every pixel to one colour.
    void fill(uint32_t rgb);

    /// @brief Sets every pixel to black.
    void clear() { fill(0); }

    /// @brief Draws a line, used by a couple of the displays.
    void line(int x0, int y0, int x1, int y1, uint32_t rgb);

    /// @brief Draws a rectangle outline.
    void rect(int x0, int y0, int x1, int y1, uint32_t rgb);

    /// @brief Applies gamma and brightness and sends the frame to the LEDs.
    /// Returns once the DMA transfer has been started; the next frame can be
    /// drawn while it drains.
    void show();

    void setBrightness(float value);
    float getBrightness() const { return brightness; }
};

#endif
