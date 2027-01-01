
#include <cmath>
#include <algorithm>
#include "../Displays/GFX.h"

// Display Constants for horizon.
const int WIDTH = 240;
const int HEIGHT = 320;
const int CENTER_X = 120;
const int CENTER_Y = 160;
const float PIXELS_PER_RADIAN = 200.0f; // Zoom level for pitch

const uint16_t COLOR_SKY_BLUE = 0x001F;
const uint16_t COLOR_GROUND_BROWN = 0x7BE0; // more olive!
const uint16_t COLOR_YELLOW = 0xFFE0;
const uint16_t COLOR_WHITE = 0xFFFF;

// Draws an artificial horizon as seen from the cockpit, filling the display.
// pitch: radians, positive nose up, which moves the horizon down the screen.
// roll: radians, positive right wing down, which tilts the horizon anticlockwise.
// Any roll is valid, including upside down.
void draw_artificial_horizon(float pitch, float roll, GFX& display) {
    const float cos_r = cosf(roll);
    const float sin_r = sinf(roll);

    // Relative to the centre, with y down the screen, (cos_r, -sin_r) runs
    // along the horizon and (sin_r, cos_r) points straight at the ground.
    // A pixel is ground if it is further than this in that direction:
    const float offset = pitch * PIXELS_PER_RADIAN;

    display.fillScreen(COLOR_SKY_BLUE);

    for (int y = 0; y < HEIGHT; ++y) {
        const float needed = offset - (y - CENTER_Y) * cos_r; // ground where dx * sin_r > needed

        int left = 0;
        int right = WIDTH; // one past the end
        if (fabsf(sin_r) < 1e-4f) {
            if (needed >= 0) continue; // level, and this line is all sky
        } else {
            // Limit before converting, as the crossing can be far off screen.
            float edge = std::clamp(CENTER_X + needed / sin_r, 0.0f, (float)WIDTH);
            if (sin_r > 0) left = (int)ceilf(edge);
            else right = (int)ceilf(edge);
        }
        if (right > left) display.drawFastHLine(left, y, right - left, COLOR_GROUND_BROWN);
    }

    // Pitch ladder every 5 degrees, with longer lines every 10.
    for (int deg = -90; deg <= 90; deg += 5) {
        if (deg == 0) continue; // the horizon itself

        const float d = offset - deg * (float)M_PI / 180.0f * PIXELS_PER_RADIAN;
        if (fabsf(d) > 220.0f) continue; // off screen at any roll

        const float cx = CENTER_X + d * sin_r;
        const float cy = CENTER_Y + d * cos_r;
        const float half = (deg % 10 == 0) ? 20.0f : 10.0f;

        display.drawLine(cx - half * cos_r, cy + half * sin_r,
                         cx + half * cos_r, cy - half * sin_r, COLOR_WHITE);
    }

    // Fixed aircraft reference in the centre.
    display.drawLine(CENTER_X - 20, CENTER_Y, CENTER_X - 5, CENTER_Y, COLOR_YELLOW);
    display.drawLine(CENTER_X + 5, CENTER_Y, CENTER_X + 20, CENTER_Y, COLOR_YELLOW);
    display.fillRect(CENTER_X - 2, CENTER_Y - 2, 4, 4, COLOR_YELLOW);
}
