#ifndef COLOUR_HPP
#define COLOUR_HPP

#include <math.h>
#include <stdint.h>

/// @brief Colour helpers.
///
/// Throughout the display code a colour is a packed 24 bit value in the low
/// three bytes: 0x00RRGGBB.  The matrix driver is the only place that knows
/// about the WS2812 wire order (GRB) and about the gamma curve, so displays
/// can be written in plain linear RGB.
namespace colour
{

/// @brief Packs separate channels into a colour.  Values are clamped.
inline uint32_t rgb(int r, int g, int b)
{
    if (r < 0) { r = 0; }
    if (r > 255) { r = 255; }
    if (g < 0) { g = 0; }
    if (g > 255) { g = 255; }
    if (b < 0) { b = 0; }
    if (b > 255) { b = 255; }

    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

inline int red(uint32_t c)   { return (int)((c >> 16) & 0xFF); }
inline int green(uint32_t c) { return (int)((c >> 8) & 0xFF); }
inline int blue(uint32_t c)  { return (int)(c & 0xFF); }

/// @brief Hue, saturation and value in the range 0..1.  Hue wraps.
inline uint32_t hsv(float hue, float saturation, float value)
{
    hue = hue - floorf(hue);                       // wrap into 0..1
    if (hue < 0.0f) hue += 1.0f;
    if (saturation < 0.0f) saturation = 0.0f;
    if (saturation > 1.0f) saturation = 1.0f;
    if (value < 0.0f) value = 0.0f;
    if (value > 1.0f) value = 1.0f;

    int sector = (int)(hue * 6.0f);
    if (sector > 5) sector = 5;                    // guard hue == 1.0
    float f = hue * 6.0f - (float)sector;
    float p = value * (1.0f - saturation);
    float q = value * (1.0f - f * saturation);
    float t = value * (1.0f - (1.0f - f) * saturation);

    float r, g, b;
    switch (sector)
    {
        case 0:  r = value; g = t;     b = p;     break;
        case 1:  r = q;     g = value; b = p;     break;
        case 2:  r = p;     g = value; b = t;     break;
        case 3:  r = p;     g = q;     b = value; break;
        case 4:  r = t;     g = p;     b = value; break;
        default: r = value; g = p;     b = q;     break;
    }

    return rgb((int)(r * 255.0f + 0.5f),
               (int)(g * 255.0f + 0.5f),
               (int)(b * 255.0f + 0.5f));
}

/// @brief Scales a colour, saturating at 255.
inline uint32_t scale(uint32_t c, float factor)
{
    if (factor < 0.0f) factor = 0.0f;
    return rgb((int)(red(c) * factor + 0.5f),
               (int)(green(c) * factor + 0.5f),
               (int)(blue(c) * factor + 0.5f));
}

/// @brief Adds two colours, saturating rather than wrapping.  Used when
/// layering effects on top of one another.
inline uint32_t add(uint32_t a, uint32_t b)
{
    return rgb(red(a) + red(b), green(a) + green(b), blue(a) + blue(b));
}

/// @brief Linear interpolation between two colours, t in 0..1.
inline uint32_t lerp(uint32_t a, uint32_t b, float t)
{
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return rgb((int)(red(a)   + (red(b)   - red(a))   * t + 0.5f),
               (int)(green(a) + (green(b) - green(a)) * t + 0.5f),
               (int)(blue(a)  + (blue(b)  - blue(a))  * t + 0.5f));
}

} // namespace colour

#endif
