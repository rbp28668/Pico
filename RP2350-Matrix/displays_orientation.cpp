// Displays that show the attitude of the board directly: a horizon, a level,
// a ball that rolls downhill and a pile of sand that falls to the low side.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "displays.hpp"
#include "colour.hpp"

// ---------------------------------------------------------------------------
// Horizon
// ---------------------------------------------------------------------------

void HorizonDisplay::update(Matrix &matrix, const Orientation &orientation,
                            uint32_t elapsed_ms)
{
    (void)elapsed_ms;

    const float cx = (GRID_WIDTH - 1) * 0.5f;
    const float cy = (GRID_HEIGHT - 1) * 0.5f;

    float gx, gy;
    if (!planeGravity(orientation, gx, gy))
    {
        // Laid flat: all sky with the LEDs up, all ground with them face down.
        matrix.fill(orientation.screenZ() < 0.0f ? MATRIX_SKY_COLOUR
                                                 : MATRIX_GROUND_COLOUR);
        return;
    }

    // Leaning the board back shows more sky, as on a real attitude indicator.
    float offset = orientation.pitch() * MATRIX_HORIZON_LEAN * (float)GRID_HEIGHT;

    // Distance of each pixel from the horizon line, measured along gravity.
    float distance[PIXEL_COUNT];
    for (int y = 0; y < GRID_HEIGHT; ++y)
    {
        for (int x = 0; x < GRID_WIDTH; ++x)
        {
            distance[y * GRID_WIDTH + x] =
                (x - cx) * gx + (y - cy) * gy - offset;
        }
    }

    for (int y = 0; y < GRID_HEIGHT; ++y)
    {
        for (int x = 0; x < GRID_WIDTH; ++x)
        {
            float d = distance[y * GRID_WIDTH + x];
            uint32_t shade;
            if (fabsf(d) < 0.6f)
            {
                shade = MATRIX_HORIZON_COLOUR;  // the line itself
            }
            else
            {
                shade = d < 0.0f ? MATRIX_SKY_COLOUR : MATRIX_GROUND_COLOUR;
            }
            matrix.setPixel(x, y, shade);
        }
    }
}

// ---------------------------------------------------------------------------
// Level
// ---------------------------------------------------------------------------

void LevelDisplay::update(Matrix &matrix, const Orientation &orientation,
                          uint32_t elapsed_ms)
{
    (void)elapsed_ms;

    matrix.clear();

    float gx = orientation.screenX();
    float gy = orientation.screenY();

    // A bubble floats to the high side, so it runs opposite to gravity.
    float bx = (GRID_WIDTH - 1) * 0.5f - gx * MATRIX_LEVEL_TRAVEL;
    float by = (GRID_HEIGHT - 1) * 0.5f - gy * MATRIX_LEVEL_TRAVEL;

    // Only a board that is also flat can be level; a vertical panel with
    // gravity running down it is not a level reading.
    float tilt = sqrtf(gx * gx + gy * gy);
    bool level = orientation.pitch() > MATRIX_LEVEL_MIN_PITCH
                 && tilt < MATRIX_LEVEL_TOLERANCE;

    uint32_t bubble = level ? MATRIX_LEVEL_OK : MATRIX_LEVEL_OFF;
    uint32_t frame = level ? MATRIX_LEVEL_OK : MATRIX_LEVEL_FRAME;

    matrix.rect(0, 0, GRID_WIDTH - 1, GRID_HEIGHT - 1, frame);

    int ix = (int)floorf(bx + 0.5f);
    int iy = (int)floorf(by + 0.5f);

    for (int dy = 0; dy < 2; ++dy)
    {
        for (int dx = 0; dx < 2; ++dx)
        {
            matrix.setPixel(ix + dx, iy + dy, bubble);
        }
    }
}

// ---------------------------------------------------------------------------
// Ball
// ---------------------------------------------------------------------------

BallDisplay::BallDisplay()
: x((GRID_WIDTH - 1) * 0.5f)
, y((GRID_HEIGHT - 1) * 0.5f)
, vx(0.0f)
, vy(0.0f)
{
    for (int i = 0; i < TRAIL; ++i)
    {
        trailX[i] = x;
        trailY[i] = y;
    }
}

void BallDisplay::start(Matrix &matrix, const Orientation &orientation)
{
    (void)matrix;
    (void)orientation;

    x = (GRID_WIDTH - 1) * 0.5f;
    y = (GRID_HEIGHT - 1) * 0.5f;
    vx = 0.0f;
    vy = 0.0f;

    for (int i = 0; i < TRAIL; ++i)
    {
        trailX[i] = x;
        trailY[i] = y;
    }
}

void BallDisplay::update(Matrix &matrix, const Orientation &orientation,
                         uint32_t elapsed_ms)
{
    float dt = (float)elapsed_ms / 1000.0f;
    if (dt > 0.1f)
    {
        // A long stall, at start up or when the debugger stops, must not
        // fling the ball across the grid.
        dt = 0.1f;
    }

    // Gravity in the plane of the panel is what accelerates the ball; the
    // component along the normal just presses it into the board.
    vx += orientation.screenX() * MATRIX_BALL_ACCELERATION * dt;
    vy += orientation.screenY() * MATRIX_BALL_ACCELERATION * dt;

    // A little drag so it settles when the board is held still.
    float drag = expf(-dt / MATRIX_BALL_DRAG_S);
    vx *= drag;
    vy *= drag;

    x += vx * dt;
    y += vy * dt;

    const float maxX = (float)(GRID_WIDTH - 1);
    const float maxY = (float)(GRID_HEIGHT - 1);

    if (x < 0.0f)
    {
        x = 0.0f;
        vx = -vx * MATRIX_BALL_RESTITUTION;
    }
    else if (x > maxX)
    {
        x = maxX;
        vx = -vx * MATRIX_BALL_RESTITUTION;
    }

    if (y < 0.0f)
    {
        y = 0.0f;
        vy = -vy * MATRIX_BALL_RESTITUTION;
    }
    else if (y > maxY)
    {
        y = maxY;
        vy = -vy * MATRIX_BALL_RESTITUTION;
    }

    for (int i = TRAIL - 1; i > 0; --i)
    {
        trailX[i] = trailX[i - 1];
        trailY[i] = trailY[i - 1];
    }
    trailX[0] = x;
    trailY[0] = y;

    matrix.clear();

    // Oldest first, so the head of the trail ends up drawn on top.
    for (int i = TRAIL - 1; i >= 0; --i)
    {
        float fade = 1.0f - (float)i / (float)TRAIL;
        matrix.addPixel((int)floorf(trailX[i] + 0.5f),
                        (int)floorf(trailY[i] + 0.5f),
                        colour::scale(MATRIX_BALL_COLOUR, fade * fade));
    }
}

// ---------------------------------------------------------------------------
// Sand
// ---------------------------------------------------------------------------

SandDisplay::SandDisplay()
: accumulator(0)
{
    memset(cells, 0, sizeof(cells));
}

void SandDisplay::start(Matrix &matrix, const Orientation &orientation)
{
    (void)matrix;
    (void)orientation;

    memset(cells, 0, sizeof(cells));
    accumulator = 0;

    // Start them spread over the upper half so there is somewhere to fall to.
    int capacity = (GRID_HEIGHT / 2) * GRID_WIDTH;
    int wanted = MATRIX_SAND_GRAINS;
    if (wanted > capacity)
    {
        wanted = capacity;
    }

    int placed = 0;
    for (int attempt = 0; placed < wanted && attempt < capacity * 4; ++attempt)
    {
        int x = rand() % GRID_WIDTH;
        int y = rand() % (GRID_HEIGHT / 2);
        int idx = y * GRID_WIDTH + x;

        if (!cells[idx])
        {
            cells[idx] = 1;
            ++placed;
        }
    }
}

/// @brief One step of falling sand.
///
/// Each grain tries to move one cell the way gravity points.  Cells are
/// visited from the downstream end first, so a grain can never be moved twice
/// in one step and grains cannot pass through each other.  A grain that is
/// blocked rolls off to one side, which is what makes a pile form with a slope
/// rather than staying as a flat block.
void SandDisplay::step(const Orientation &orientation)
{
    float gx, gy;
    if (!planeGravity(orientation, gx, gy))
    {
        return;     // flat board, the sand just sits there
    }

    // Which way is down, in whole cells.  Deriving this from the sign of each
    // component alone would be wrong whenever gravity lies almost exactly on
    // an axis, which is how the board is held most of the time: a component of
    // zero would still be given a direction, so a grain held upright would
    // drift sideways and the pile would always run into a corner.  A component
    // that is barely off axis is therefore ignored, and the grain falls
    // straight down instead.
    int stepX = 0;
    int stepY = 0;
    if (fabsf(gx) > MATRIX_SAND_AXIS_TOLERANCE)
    {
        stepX = gx > 0.0f ? 1 : -1;
    }
    if (fabsf(gy) > MATRIX_SAND_AXIS_TOLERANCE)
    {
        stepY = gy > 0.0f ? 1 : -1;
    }
    if (stepX == 0 && stepY == 0)
    {
        stepY = 1;
    }

    // Order the cells by how far along gravity they lie, deepest first.
    // Measuring from the corner rather than the middle is enough here, since
    // shifting every cell by the same amount cannot change the order.
    int order[PIXEL_COUNT];
    int count = 0;
    for (int y = 0; y < GRID_HEIGHT; ++y)
    {
        for (int x = 0; x < GRID_WIDTH; ++x)
        {
            order[count++] = y * GRID_WIDTH + x;
        }
    }

    for (int i = 0; i < count - 1; ++i)
    {
        int best = i;
        float bestKey = (float)(order[i] % GRID_WIDTH) * gx
                        + (float)(order[i] / GRID_WIDTH) * gy;
        for (int j = i + 1; j < count; ++j)
        {
            float key = (float)(order[j] % GRID_WIDTH) * gx
                        + (float)(order[j] / GRID_WIDTH) * gy;
            if (key > bestKey)
            {
                bestKey = key;
                best = j;
            }
        }
        int swap = order[i];
        order[i] = order[best];
        order[best] = swap;
    }

    for (int i = 0; i < count; ++i)
    {
        int idx = order[i];
        if (!cells[idx])
        {
            continue;
        }

        int x = idx % GRID_WIDTH;
        int y = idx / GRID_WIDTH;

        int tx = x + stepX;
        int ty = y + stepY;

        if (Matrix::inBounds(tx, ty) && !cells[ty * GRID_WIDTH + tx])
        {
            cells[ty * GRID_WIDTH + tx] = 1;
            cells[idx] = 0;
            continue;
        }

        // Blocked, so try to roll off to one side.  Which side depends on
        // which way gravity is mostly pointing.
        int side = (rand() & 1) ? 1 : -1;
        for (int attempt = 0; attempt < 2; ++attempt)
        {
            int sx, sy;
            if (fabsf(gy) >= fabsf(gx))
            {
                sx = x + side;
                sy = y + stepY;
            }
            else
            {
                sx = x + stepX;
                sy = y + side;
            }
            side = -side;

            if (Matrix::inBounds(sx, sy) && !cells[sy * GRID_WIDTH + sx])
            {
                cells[sy * GRID_WIDTH + sx] = 1;
                cells[idx] = 0;
                break;
            }
        }
    }
}

void SandDisplay::update(Matrix &matrix, const Orientation &orientation,
                         uint32_t elapsed_ms)
{
    accumulator += elapsed_ms;
    while (accumulator >= MATRIX_SAND_STEP_MS)
    {
        accumulator -= MATRIX_SAND_STEP_MS;
        step(orientation);
    }

    float gx, gy;
    bool haveGravity = planeGravity(orientation, gx, gy);
    const float cx = (GRID_WIDTH - 1) * 0.5f;
    const float cy = (GRID_HEIGHT - 1) * 0.5f;

    matrix.clear();

    for (int y = 0; y < GRID_HEIGHT; ++y)
    {
        for (int x = 0; x < GRID_WIDTH; ++x)
        {
            if (!cells[y * GRID_WIDTH + x])
            {
                continue;
            }

            // Grains further down the pile are brighter, which gives the pile
            // some depth.
            float shade = 0.6f;
            if (haveGravity)
            {
                float along = (x - cx) * gx + (y - cy) * gy;
                shade = 0.45f + 0.5f * (along / 5.0f + 0.5f);
            }

            matrix.setPixel(x, y, colour::scale(MATRIX_SAND_COLOUR, shade));
        }
    }
}
