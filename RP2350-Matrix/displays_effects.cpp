// Displays that are driven by the attitude of the board but are not pictures
// of gravity itself: flowing colour, a hue wheel, life and fire.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "displays.hpp"
#include "colour.hpp"

static const float TWO_PI = 6.28318530718f;
static const float HALF_PI = 1.57079632679f;

/// @brief Draws a picture turned so that it holds its orientation in the world
/// rather than staying glued to the board.
///
/// Matrix coordinates are fixed to the board, so a picture drawn straight into
/// them turns with the board and looks as though it were painted on.  Turning
/// the picture the other way by the angle the board has been turned cancels
/// that out, which is how the horizon behaves, and it is what the flames need
/// so that they always run away from the ground.
///
/// @param roll the angle the board has been turned through, as reported by
///        Orientation::roll().  The picture is turned by the opposite angle.
///
/// Each pixel takes the colour of whichever cell of the picture lands on it,
/// so this is nearest neighbour sampling.  It is only exact at multiples of a
/// quarter turn, so callers snap the angle before calling it.
static void renderWorldUpright(Matrix &matrix, const uint32_t *picture, float roll)
{
    const float cx = (GRID_WIDTH - 1) * 0.5f;
    const float cy = (GRID_HEIGHT - 1) * 0.5f;

    float angle = -roll;
    float cosA = cosf(angle);
    float sinA = sinf(angle);

    for (int y = 0; y < GRID_HEIGHT; ++y)
    {
        for (int x = 0; x < GRID_WIDTH; ++x)
        {
            // Where this pixel of the panel falls in the turned picture.
            float dx = (float)x - cx;
            float dy = (float)y - cy;
            float sx = dx * cosA + dy * sinA + cx;
            float sy = -dx * sinA + dy * cosA + cy;

            int ix = (int)floorf(sx + 0.5f);
            int iy = (int)floorf(sy + 0.5f);

            uint32_t shade = 0;
            if (ix >= 0 && ix < GRID_WIDTH && iy >= 0 && iy < GRID_HEIGHT)
            {
                shade = picture[iy * GRID_WIDTH + ix];
            }
            matrix.setPixel(x, y, shade);
        }
    }
}

/// @brief Rounds an angle to the nearest quarter turn, so that a turned
/// picture lands exactly on the grid instead of turning into a mess.
static float quarterTurns(float angle)
{
    return floorf(angle / HALF_PI + 0.5f) * HALF_PI;
}

// ---------------------------------------------------------------------------
// Plasma
// ---------------------------------------------------------------------------

PlasmaDisplay::PlasmaDisplay()
: phase(0.0f)
{
}

void PlasmaDisplay::update(Matrix &matrix, const Orientation &orientation,
                           uint32_t elapsed_ms)
{
    float dt = (float)elapsed_ms / 1000.0f;
    if (dt > 0.1f)
    {
        dt = 0.1f;
    }

    phase += dt * MATRIX_PLASMA_SPEED;
    if (phase > TWO_PI * 32.0f)
    {
        // Keep the phase small enough that it stays precise in a float.
        phase -= TWO_PI * 32.0f;
    }

    float gx, gy;
    if (!planeGravity(orientation, gx, gy))
    {
        // Laid flat, so there is no downhill direction to pour towards.  Run
        // it down the panel instead, which is what an upright board does.
        gx = 0.0f;
        gy = 1.0f;
    }

    const float cx = (GRID_WIDTH - 1) * 0.5f;
    const float cy = (GRID_HEIGHT - 1) * 0.5f;

    for (int y = 0; y < GRID_HEIGHT; ++y)
    {
        for (int x = 0; x < GRID_WIDTH; ++x)
        {
            // Distance along and across the direction gravity points, so the
            // bands run at right angles to it and travel downhill.
            float dx = (float)x - cx;
            float dy = (float)y - cy;
            float along = dx * gx + dy * gy;
            float across = -dx * gy + dy * gx;

            float wave = sinf(along * 0.9f - phase)
                         + sinf(across * 0.7f + phase * 0.7f);

            float hue = MATRIX_PLASMA_BASE_HUE + MATRIX_PLASMA_HUE_SPREAD * wave;
            float value = 0.6f + 0.25f * wave;

            matrix.setPixel(x, y, colour::hsv(hue, 0.9f, value));
        }
    }
}

// ---------------------------------------------------------------------------
// Dial
// ---------------------------------------------------------------------------

void DialDisplay::update(Matrix &matrix, const Orientation &orientation,
                         uint32_t elapsed_ms)
{
    (void)elapsed_ms;

    float roll = orientation.roll();
    const float cx = (GRID_WIDTH - 1) * 0.5f;
    const float cy = (GRID_HEIGHT - 1) * 0.5f;

    matrix.clear();

    for (int y = 0; y < GRID_HEIGHT; ++y)
    {
        for (int x = 0; x < GRID_WIDTH; ++x)
        {
            float dx = (float)x - cx;
            float dy = (float)y - cy;

            // Angle of the pixel within the panel, measured from the top of
            // the panel and running clockwise, which is the way roll runs.
            float angle = atan2f(dx, -dy);

            float hue = angle / TWO_PI + 0.5f;
            float radius = sqrtf(dx * dx + dy * dy) / 4.95f;
            float value = 0.45f + 0.55f * radius;

            // The spoke marks which way is up in the world.  Gravity is what
            // is downhill, and up lies at panel angle -roll, so the spoke is
            // wherever angle + roll comes to nothing.
            float toUp = angle + roll;
            while (toUp > (float)M_PI)  toUp -= TWO_PI;
            while (toUp < -(float)M_PI) toUp += TWO_PI;

            if (fabsf(toUp) < MATRIX_DIAL_SPOKE_TOLERANCE)
            {
                value += MATRIX_DIAL_SPOKE_GAIN;
            }

            matrix.setPixel(x, y, colour::hsv(hue, 1.0f, value));
        }
    }
}

// ---------------------------------------------------------------------------
// Life
// ---------------------------------------------------------------------------

LifeDisplay::LifeDisplay()
: accumulator(0)
, staleSteps(0)
{
    memset(cells, 0, sizeof(cells));
    memset(age, 0, sizeof(age));
    reseed();
}

void LifeDisplay::reseed()
{
    for (int i = 0; i < PIXEL_COUNT; ++i)
    {
        cells[i] = (rand() % 100) < MATRIX_LIFE_DENSITY ? 1 : 0;
        age[i] = 0;
    }
    staleSteps = 0;
}

void LifeDisplay::start(Matrix &matrix, const Orientation &orientation)
{
    (void)matrix;
    (void)orientation;

    reseed();
    accumulator = 0;
}

/// @brief Live neighbours of a cell, wrapping at the edges so the colony
/// never starves against the border.
int LifeDisplay::neighbourCount(int x, int y) const
{
    int count = 0;

    for (int dy = -1; dy <= 1; ++dy)
    {
        for (int dx = -1; dx <= 1; ++dx)
        {
            if (dx == 0 && dy == 0)
            {
                continue;
            }

            int nx = (x + dx + GRID_WIDTH) % GRID_WIDTH;
            int ny = (y + dy + GRID_HEIGHT) % GRID_HEIGHT;
            count += cells[ny * GRID_WIDTH + nx] ? 1 : 0;
        }
    }

    return count;
}

void LifeDisplay::update(Matrix &matrix, const Orientation &orientation,
                         uint32_t elapsed_ms)
{
    accumulator += elapsed_ms;

    while (accumulator >= MATRIX_LIFE_STEP_MS)
    {
        accumulator -= MATRIX_LIFE_STEP_MS;

        uint8_t next[PIXEL_COUNT];
        uint8_t nextAge[PIXEL_COUNT];

        int population = 0;
        int changes = 0;

        for (int y = 0; y < GRID_HEIGHT; ++y)
        {
            for (int x = 0; x < GRID_WIDTH; ++x)
            {
                int idx = y * GRID_WIDTH + x;
                int neighbours = neighbourCount(x, y);
                bool alive = cells[idx] != 0;

                bool survives = alive ? (neighbours == 2 || neighbours == 3)
                                      : (neighbours == 3);
                next[idx] = survives ? 1 : 0;

                if (survives)
                {
                    ++population;
                    if (alive)
                    {
                        // Grow older, but stop before the counter wraps.
                        nextAge[idx] = age[idx] < 250 ? (uint8_t)(age[idx] + 1) : age[idx];
                    }
                    else
                    {
                        nextAge[idx] = 0;   // just born
                    }
                }
                else
                {
                    nextAge[idx] = 0;
                }

                if (survives != alive)
                {
                    ++changes;
                }
            }
        }

        memcpy(cells, next, sizeof(cells));
        memcpy(age, nextAge, sizeof(age));

        // Nothing left, or nothing happening: start again.
        if (population < 2 || changes == 0)
        {
            if (++staleSteps >= MATRIX_LIFE_STALE_STEPS)
            {
                reseed();
            }
        }
        else
        {
            staleSteps = 0;
        }
    }

    // Colour each cell by its age, then draw the picture the right way up in
    // the world, so the colony turns as you turn the board rather than being
    // painted onto it.  Quarter turns only, or the single pixel cells would
    // break up.
    uint32_t picture[PIXEL_COUNT];
    for (int i = 0; i < PIXEL_COUNT; ++i)
    {
        if (!cells[i])
        {
            picture[i] = MATRIX_LIFE_DEAD;
            continue;
        }

        float t = (float)age[i] / (float)MATRIX_LIFE_MAX_AGE;
        if (t > 1.0f)
        {
            t = 1.0f;
        }
        picture[i] = colour::lerp(MATRIX_LIFE_YOUNG, MATRIX_LIFE_OLD, t);
    }

    renderWorldUpright(matrix, picture, quarterTurns(orientation.roll()));
}

// ---------------------------------------------------------------------------
// Fire
// ---------------------------------------------------------------------------

FireDisplay::FireDisplay()
: accumulator(0)
{
    memset(heat, 0, sizeof(heat));
}

void FireDisplay::start(Matrix &matrix, const Orientation &orientation)
{
    (void)matrix;
    (void)orientation;

    memset(heat, 0, sizeof(heat));
    accumulator = 0;
}

/// @brief One step of the fire.
///
/// Every cell takes its heat from the cells below it, less a fixed decay and a
/// random cooling, and the bottom row is kept hot, so the flames rise up the
/// buffer.  Below means below in the buffer, not in the world: the picture is
/// turned the right way up when it is drawn, so whichever way the board is
/// held the flames run away from the ground.
void FireDisplay::step()
{
    for (int x = 0; x < GRID_WIDTH; ++x)
    {
        heat[(GRID_HEIGHT - 1) * GRID_WIDTH + x] = MATRIX_FIRE_SEED;
    }

    for (int y = 0; y < GRID_HEIGHT - 1; ++y)
    {
        for (int x = 0; x < GRID_WIDTH; ++x)
        {
            int below = heat[(y + 1) * GRID_WIDTH + x];
            int left = heat[(y + 1) * GRID_WIDTH + (x + GRID_WIDTH - 1) % GRID_WIDTH];
            int right = heat[(y + 1) * GRID_WIDTH + (x + 1) % GRID_WIDTH];

            // Weighted towards the cell directly below, so the flames lean
            // upwards rather than spreading sideways.
            int average = (below * 2 + left + right) / 4;
            int cooling = rand() % MATRIX_FIRE_COOLING;

            int value = average - cooling - MATRIX_FIRE_DECAY;
            if (value < 0)
            {
                value = 0;
            }
            heat[y * GRID_WIDTH + x] = (uint8_t)value;
        }
    }
}

void FireDisplay::update(Matrix &matrix, const Orientation &orientation,
                         uint32_t elapsed_ms)
{
    accumulator += elapsed_ms;

    while (accumulator >= MATRIX_FIRE_STEP_MS)
    {
        accumulator -= MATRIX_FIRE_STEP_MS;
        step();
    }

    // The hottest row is at the ground, so it takes the ground hue and the
    // colour runs towards the flame hue as the heat falls away going up:
    // red embers at the base, yellow in the flames above them.
    uint32_t picture[PIXEL_COUNT];
    for (int i = 0; i < PIXEL_COUNT; ++i)
    {
        float t = (float)heat[i] / 255.0f;

        float hue = MATRIX_FIRE_HUE_GROUND
                    + (MATRIX_FIRE_HUE_FLAME - MATRIX_FIRE_HUE_GROUND) * (1.0f - t);

        // The square root lifts the cooler end.  Part way up, the heat has
        // already fallen a long way, so a straight proportion would leave the
        // flame colours too dim to make out before the fire fades out, and
        // only the embers at the base would show.
        float value = sqrtf(t);

        picture[i] = colour::hsv(hue, 1.0f, value);
    }

    renderWorldUpright(matrix, picture, quarterTurns(orientation.roll()));
}
