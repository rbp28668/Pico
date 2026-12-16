// Host harness for the RP2350-Matrix displays.
//
// The display, orientation and gesture sources are compiled unchanged; only
// the matrix, the I2C bus and the IMU driver are stood in for.  Each pose is
// fed in as raw accelerometer counts, exactly as the real sensor would report
// them, and the resulting drawings are inspected.
//
// The point of this is the geometry.  A sign error anywhere in the chain shows
// up as a display that leans the wrong way or a picture that turns the wrong
// way, which is the one class of fault that cannot be caught by the compiler
// and cannot be checked without putting the firmware on a board.
//
// See README.md for what is and is not covered.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "matrix.hpp"
#include "orientation.hpp"
#include "displays.hpp"
#include "gestures.hpp"
#include "colour.hpp"
#include "PicoHardware/i2c.h"

int16_t QMI8658::rawAccel[3] = {0, 0, 0};
int16_t QMI8658::rawGyro[3] = {0, 0, 0};

static int checks = 0;
static int failures = 0;

static void check(bool ok, const char *what)
{
    ++checks;
    if (!ok)
    {
        ++failures;
    }
    printf("  %s  %s\n", ok ? "pass" : "FAIL", what);
}

static bool near(float a, float b, float tolerance)
{
    return fabsf(a - b) <= tolerance;
}

/// @brief How bright a pixel is.
///
/// The largest channel rather than the sum: these displays set the value of a
/// colour through hue/saturation/value, and with saturation at full a mixture
/// of two channels sums higher than a pure one, so a sum would rank a dim
/// green above a bright blue.
static int brightness(uint32_t c)
{
    int r = colour::red(c);
    int g = colour::green(c);
    int b = colour::blue(c);
    int best = r > g ? r : g;
    return b > best ? b : best;
}

/// @brief Puts the board in a pose and lets the filter settle.
/// The counts are what the sensor reads at rest: positive on whichever axis
/// points up, so a board held flat with the LEDs up reads a full g on its z
/// axis.  A quarter turn clockwise, which swings the panel's left edge up,
/// ends with the sensor's x axis pointing at the floor, and so reading -g.
static void settle(Orientation &orientation, int16_t ax, int16_t ay, int16_t az)
{
    QMI8658::rawAccel[0] = ax;
    QMI8658::rawAccel[1] = ay;
    QMI8658::rawAccel[2] = az;
    QMI8658::rawGyro[0] = 0;
    QMI8658::rawGyro[1] = 0;
    QMI8658::rawGyro[2] = 0;

    for (int i = 0; i < 400; ++i)
    {
        orientation.update(16);
    }
}

static int meanRow(const Matrix &m, int y)
{
    int total = 0;
    for (int x = 0; x < GRID_WIDTH; ++x)
    {
        total += brightness(m.getPixel(x, y));
    }
    return total / GRID_WIDTH;
}

static int meanColumn(const Matrix &m, int x)
{
    int total = 0;
    for (int y = 0; y < GRID_HEIGHT; ++y)
    {
        total += brightness(m.getPixel(x, y));
    }
    return total / GRID_HEIGHT;
}

static int countRow(const Matrix &m, int y)
{
    int n = 0;
    for (int x = 0; x < GRID_WIDTH; ++x)
    {
        if (m.getPixel(x, y) != 0u)
        {
            ++n;
        }
    }
    return n;
}

static int countColumn(const Matrix &m, int x)
{
    int n = 0;
    for (int y = 0; y < GRID_HEIGHT; ++y)
    {
        if (m.getPixel(x, y) != 0u)
        {
            ++n;
        }
    }
    return n;
}

static int compareColours(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a;
    uint32_t y = *(const uint32_t *)b;
    return x < y ? -1 : (x > y ? 1 : 0);
}

static void flatten(const Matrix &m, uint32_t *out)
{
    int n = 0;
    for (int y = 0; y < GRID_HEIGHT; ++y)
    {
        for (int x = 0; x < GRID_WIDTH; ++x)
        {
            out[n++] = m.getPixel(x, y);
        }
    }
}

int main()
{
    // ---------------------------------------------------------------- colours
    printf("colour\n");
    check(colour::rgb(300, -5, 130) == 0xFF0082u, "channels are clamped");
    check(colour::hsv(0.0f, 1.0f, 1.0f) == 0xFF0000u, "hue 0 is red");
    check(colour::hsv(1.0f / 3.0f, 1.0f, 1.0f) == 0x00FF00u, "hue 1/3 is green");
    check(colour::hsv(2.0f / 3.0f, 1.0f, 1.0f) == 0x0000FFu, "hue 2/3 is blue");

    // ------------------------------------------------------------ orientation
    printf("orientation\n");
    I2C bus;
    Orientation o(&bus, MATRIX_IMU_ADDRESS);
    check(o.begin(), "the IMU is detected from its identity register");

    // Upright, USB socket at the top: gravity runs down the panel.
    settle(o, 0, 8192, 0);
    check(near(o.screenX(), 0.0f, 0.02f) && near(o.screenY(), 1.0f, 0.02f)
              && near(o.screenZ(), 0.0f, 0.02f),
          "upright: gravity runs down the panel");
    check(near(o.roll(), 0.0f, 0.02f), "upright: roll is zero");
    check(near(o.pitch(), 0.0f, 0.02f), "upright: pitch is zero");

    // Flat with the LEDs facing the ceiling.
    settle(o, 0, 0, 8192);
    check(near(o.screenZ(), -1.0f, 0.02f), "flat LEDs up: gravity points into the panel");
    check(near(o.pitch(), 1.5708f, 0.02f), "flat LEDs up: pitch is a right angle");

    settle(o, -8192, 0, 0);
    check(near(o.roll(), 1.5708f, 0.02f), "quarter turn clockwise: roll is +90 degrees");
    check(near(o.screenX(), 1.0f, 0.02f),
          "quarter turn clockwise: gravity runs to the panel's right");

    settle(o, 8192, 0, 0);
    check(near(o.roll(), -1.5708f, 0.02f), "quarter turn anticlockwise: roll is -90 degrees");

    // ---------------------------------------------------------------- horizon
    printf("horizon\n");
    Matrix m;
    HorizonDisplay horizon;

    settle(o, 0, 8192, 0);                      // upright
    horizon.update(m, o, 20);
    check(m.getPixel(0, 0) == MATRIX_SKY_COLOUR, "upright: the top is sky");
    check(m.getPixel(0, 7) == MATRIX_GROUND_COLOUR, "upright: the bottom is ground");
    check(m.getPixel(0, 0) == m.getPixel(7, 0), "upright: the top row is level");

    settle(o, -8192, 0, 0);                     // quarter turn clockwise
    horizon.update(m, o, 20);
    check(m.getPixel(0, 3) == MATRIX_SKY_COLOUR, "turned clockwise: the left is sky");
    check(m.getPixel(7, 3) == MATRIX_GROUND_COLOUR, "turned clockwise: the right is ground");

    // ------------------------------------------------------------------ level
    printf("level\n");
    LevelDisplay level;

    settle(o, 0, 0, 8192);                      // flat and level
    level.update(m, o, 20);
    check(m.getPixel(0, 0) == MATRIX_LEVEL_OK, "flat and level: the frame reads level");

    // Flat, LEDs up, but leaning sideways, so nowhere near level.
    settle(o, -3277, -819, 7463);
    level.update(m, o, 20);
    check(m.getPixel(0, 0) == MATRIX_LEVEL_FRAME,
          "flat but leaning: the frame does not read level");

    // ------------------------------------------------------------------- ball
    printf("ball\n");
    BallDisplay ball;

    settle(o, 0, 8192, 0);                      // downhill is the bottom edge
    ball.start(m, o);
    for (int i = 0; i < 400; ++i)
    {
        ball.update(m, o, 20);
    }
    check(meanRow(m, 7) > meanRow(m, 0), "upright: the ball settles at the bottom");

    settle(o, -8192, 0, 0);                     // downhill is the right edge
    ball.start(m, o);
    for (int i = 0; i < 400; ++i)
    {
        ball.update(m, o, 20);
    }
    check(meanColumn(m, 7) > meanColumn(m, 0), "turned clockwise: the ball settles to the right");

    // ------------------------------------------------------------------- sand
    printf("sand\n");
    SandDisplay sand;

    settle(o, 0, 8192, 0);                      // downhill is the bottom edge
    sand.start(m, o);
    for (int i = 0; i < 400; ++i)
    {
        sand.update(m, o, 20);
    }
    check(countRow(m, 0) == 0, "upright: the top row empties");
    check(countRow(m, 7) > 0, "upright: the sand piles at the bottom");

    settle(o, -8192, 0, 0);                     // downhill is the right edge
    for (int i = 0; i < 600; ++i)
    {
        sand.update(m, o, 20);
    }
    check(countColumn(m, 7) > 0, "turned clockwise: the sand runs to the right");
    check(countColumn(m, 0) == 0, "turned clockwise: the left column empties");

    // ------------------------------------------------------------------- fire
    printf("fire\n");
    FireDisplay fire;

    settle(o, 0, 8192, 0);
    fire.start(m, o);
    for (int i = 0; i < 150; ++i)
    {
        fire.update(m, o, MATRIX_FIRE_STEP_MS);
    }
    check(meanRow(m, 7) > meanRow(m, 0), "upright: the fire burns at the bottom");

    // The embers at the ground are the reddest part and the colour runs
    // towards yellow going up.  Yellow is red mixed with green, so the share
    // of green should be higher in the flames than in the embers.  This is the
    // way round the palette was asked for, and swapping it back would fail
    // here rather than silently looking wrong on a board.
    {
        int brightestX = 0;
        for (int x = 1; x < GRID_WIDTH; ++x)
        {
            if (brightness(m.getPixel(x, 7)) > brightness(m.getPixel(brightestX, 7)))
            {
                brightestX = x;
            }
        }
        uint32_t ember = m.getPixel(brightestX, 7);
        int emberGreenShare = (colour::green(ember) * 100) / (colour::red(ember) + 1);

        int flamesRed = 0;
        int flamesGreen = 0;
        int flames = 0;
        for (int y = 0; y < GRID_HEIGHT - 1; ++y)
        {
            for (int x = 0; x < GRID_WIDTH; ++x)
            {
                uint32_t p = m.getPixel(x, y);
                if (p != 0u)
                {
                    flamesRed += colour::red(p);
                    flamesGreen += colour::green(p);
                    ++flames;
                }
            }
        }
        int flameGreenShare = flames > 0 ? (flamesGreen * 100) / (flamesRed + 1) : 0;

        check(flames > 0 && flameGreenShare > emberGreenShare,
              "the embers at the ground are the red end and the flames above are yellower");
    }

    settle(o, -8192, 0, 0);
    fire.start(m, o);
    for (int i = 0; i < 150; ++i)
    {
        fire.update(m, o, MATRIX_FIRE_STEP_MS);
    }
    check(meanColumn(m, 7) > meanColumn(m, 0),
          "turned clockwise: the fire burns to the right, still away from the ground");

    // ------------------------------------------------------------------- dial
    printf("dial\n");
    DialDisplay dial;

    // The spoke marks which way is up, so it sits opposite the low edge.
    // Comparing against the pixel diametrically opposite takes out the effect
    // of the brightness ramp with radius, which is the same for both.
    settle(o, 0, 8192, 0);
    dial.update(m, o, 20);
    check(brightness(m.getPixel(3, 0)) > brightness(m.getPixel(4, 7)) + 20,
          "upright: the spoke points at the top of the panel");

    settle(o, -8192, 0, 0);
    dial.update(m, o, 20);
    check(brightness(m.getPixel(0, 3)) > brightness(m.getPixel(7, 4)) + 20,
          "turned clockwise: the spoke points at the panel's left");

    // ------------------------------------------------------------------- life
    printf("life\n");
    LifeDisplay lifeA;
    LifeDisplay lifeB;

    settle(o, 0, 8192, 0);                      // roll 0
    srand(7);
    lifeA.start(m, o);
    for (int i = 0; i < 40; ++i)
    {
        lifeA.update(m, o, 50);
    }
    uint32_t pictureA[PIXEL_COUNT];
    flatten(m, pictureA);

    settle(o, -8192, 0, 0);                     // roll +90 degrees
    srand(7);
    lifeB.start(m, o);
    for (int i = 0; i < 40; ++i)
    {
        lifeB.update(m, o, 50);
    }
    uint32_t pictureB[PIXEL_COUNT];
    flatten(m, pictureB);

    uint32_t sortedA[PIXEL_COUNT];
    uint32_t sortedB[PIXEL_COUNT];
    memcpy(sortedA, pictureA, sizeof(sortedA));
    memcpy(sortedB, pictureB, sizeof(sortedB));
    qsort(sortedA, PIXEL_COUNT, sizeof(uint32_t), compareColours);
    qsort(sortedB, PIXEL_COUNT, sizeof(uint32_t), compareColours);

    bool anyAlive = false;
    for (int i = 0; i < PIXEL_COUNT; ++i)
    {
        if (pictureA[i] != MATRIX_LIFE_DEAD)
        {
            anyAlive = true;
        }
    }
    check(anyAlive, "the colony is alive");
    // A quarter turn is a rearrangement, not a change of content, so the same
    // cells must still be present, just somewhere else.
    check(memcmp(sortedA, sortedB, sizeof(sortedA)) == 0,
          "a quarter turn keeps exactly the same cells");
    check(memcmp(pictureA, pictureB, sizeof(pictureA)) != 0, "a quarter turn moves them");

    // ----------------------------------------------------------------- plasma
    printf("plasma\n");
    PlasmaDisplay plasma;

    settle(o, 0, 8192, 0);
    plasma.update(m, o, 20);
    uint32_t plasmaUpright[PIXEL_COUNT];
    flatten(m, plasmaUpright);

    settle(o, -8192, 0, 0);
    plasma.update(m, o, 20);
    uint32_t plasmaTurned[PIXEL_COUNT];
    flatten(m, plasmaTurned);

    check(memcmp(plasmaUpright, plasmaTurned, sizeof(plasmaUpright)) != 0,
          "turning the board changes the pattern");

    // --------------------------------------------------------------- gestures
    printf("gestures\n");

    // A shake asks for the next display, and must not repeat while the shaking
    // carries on, or one shake would run through every display in turn.
    {
        GestureDetector g;
        settle(o, 0, 8192, 0);
        check(g.update(o, MATRIX_FRAME_MS) == Gesture::None, "a still board asks for nothing");

        Gesture asked = Gesture::None;
        for (int i = 0; i < 10; ++i)
        {
            QMI8658::rawAccel[1] = 13107;       // a shake: 1.6g rather than 1g
            o.update(16);
            Gesture gesture = g.update(o, MATRIX_FRAME_MS);
            if (gesture != Gesture::None)
            {
                asked = gesture;
            }
        }
        check(asked == Gesture::Next, "a shake asks for the next display");

        int repeats = 0;
        for (int i = 0; i < 30; ++i)
        {
            QMI8658::rawAccel[1] = 13107;
            o.update(16);
            if (g.update(o, MATRIX_FRAME_MS) != Gesture::None)
            {
                ++repeats;
            }
        }
        check(repeats == 0, "shaking on asks for nothing more");

        // Let the movement die down, then shake again.
        for (int i = 0; i < 200; ++i)
        {
            QMI8658::rawAccel[1] = 8192;
            o.update(16);
            g.update(o, MATRIX_FRAME_MS);
        }
        bool again = false;
        for (int i = 0; i < 20; ++i)
        {
            QMI8658::rawAccel[1] = 13107;
            o.update(16);
            if (g.update(o, MATRIX_FRAME_MS) == Gesture::Next)
            {
                again = true;
            }
        }
        check(again, "once the movement stops, a shake works again");
    }

    // Turning the board within its own plane and holding it there.
    {
        GestureDetector g;
        settle(o, 0, 8192, 0);
        g.update(o, MATRIX_FRAME_MS);

        settle(o, -8192, 0, 0);                 // quarter turn clockwise
        Gesture asked = Gesture::None;
        for (int i = 0; i < 80 && asked == Gesture::None; ++i)
        {
            asked = g.update(o, MATRIX_FRAME_MS);
        }
        check(asked == Gesture::Next,
              "turned clockwise and held: asks for the next display");
    }

    {
        GestureDetector g;
        settle(o, 0, 8192, 0);
        g.update(o, MATRIX_FRAME_MS);

        settle(o, 8192, 0, 0);                  // quarter turn anticlockwise
        Gesture asked = Gesture::None;
        for (int i = 0; i < 80 && asked == Gesture::None; ++i)
        {
            asked = g.update(o, MATRIX_FRAME_MS);
        }
        check(asked == Gesture::Previous,
              "turned anticlockwise and held: asks for the previous display");
    }

    // A quick spin is how the board is turned as a display input, so it must
    // not be mistaken for a request to change display.
    {
        GestureDetector g;
        settle(o, -8192, 0, 0);                 // already turned clockwise
        QMI8658::rawGyro[2] = 19200;            // 300 degrees per second

        bool asked = false;
        for (int i = 0; i < 80; ++i)
        {
            o.update(MATRIX_FRAME_MS);
            if (g.update(o, MATRIX_FRAME_MS) != Gesture::None)
            {
                asked = true;
            }
        }
        check(!asked, "a spin is not taken for a hold");
        QMI8658::rawGyro[2] = 0;
    }

    // Laid on a desk, the angle within the panel means nothing.
    {
        GestureDetector g;
        settle(o, -8192, 0, 0);                 // turned clockwise, so a hold would work
        settle(o, 0, 0, 8192);                  // now laid flat

        bool asked = false;
        for (int i = 0; i < 80; ++i)
        {
            if (g.update(o, MATRIX_FRAME_MS) != Gesture::None)
            {
                asked = true;
            }
        }
        check(!asked, "a flat board asks for nothing");
    }

    printf("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
