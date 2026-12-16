// RP2350-Matrix: a set of displays for the 8x8 LED matrix on the Waveshare
// RP2350-Matrix board, all of them driven by the onboard IMU.
//
// Tilt the board and the displays follow gravity.  Turn the board within its
// own plane and the ones that have a sense of up turn to match.  Shake the
// board, or turn it and hold it, to move between displays.

#include <stdio.h>
#include <stdlib.h>

#include "pico/stdlib.h"

#include "config.h"
#include "matrix.hpp"
#include "orientation.hpp"
#include "gestures.hpp"
#include "displays.hpp"
#include "../PicoHardware/i2c.h"

// The displays, in the order they cycle.  Declared here rather than built on
// the heap: there are only a few of them and their state is small.
static HorizonDisplay horizon;
static LevelDisplay level;
static BallDisplay ball;
static SandDisplay sand;
static PlasmaDisplay plasma;
static DialDisplay dial;
static LifeDisplay life;
static FireDisplay fire;

static Display *const displayTable[] =
{
    &horizon,
    &level,
    &ball,
    &sand,
    &plasma,
    &dial,
    &life,
    &fire
};

static const int displayCount = (int)(sizeof(displayTable) / sizeof(displayTable[0]));

/// @brief Reports the raw sensor counts and the attitude worked out from them.
///
/// Printed for the first few seconds after start up only.  It is there so the
/// axis mapping in config.h can be checked against the real board: laid flat
/// with the LEDs up, the gravity figures should read roughly (0, 0, -1000),
/// and held upright with the USB socket at the top roughly (0, 1000, 0).
/// Whole numbers are used throughout so that printing never depends on
/// floating point support being compiled into printf.
static void reportAttitude(const Orientation &orientation)
{
    int16_t rawX, rawY, rawZ;
    orientation.rawCounts(rawX, rawY, rawZ);

    int roll = (int)(orientation.roll() * 57.29578f);
    int pitch = (int)(orientation.pitch() * 57.29578f);

    printf("raw (%6d %6d %6d)  gravity x1000 (%5d %5d %5d)  roll %4d  pitch %4d\n",
           rawX, rawY, rawZ,
           (int)(orientation.screenX() * 1000.0f),
           (int)(orientation.screenY() * 1000.0f),
           (int)(orientation.screenZ() * 1000.0f),
           roll,
           pitch);
}

int main()
{
    stdio_init_all();

    // Used to scatter the sand and to start the colony and the flames off
    // differently each time the board is powered up.
    srand(time_us_32());

    Matrix matrix;

    I2C i2c(MATRIX_IMU_I2C, MATRIX_IMU_SDA, MATRIX_IMU_SCL, MATRIX_IMU_BAUD);
    Orientation orientation(&i2c, MATRIX_IMU_ADDRESS);
    GestureDetector gestures;

    bool haveImu = orientation.begin();

    printf("\nRP2350-Matrix displays\n");
    printf("%d by %d matrix on GPIO %d, %d displays\n",
           GRID_WIDTH, GRID_HEIGHT, MATRIX_PIN, displayCount);

    if (!haveImu)
    {
        // Everything still runs; the displays simply show their untilted
        // appearance and there is nothing to change display with.
        printf("no IMU answered at 0x%02X, carrying on without tilt\n",
               MATRIX_IMU_ADDRESS);
    }

    int current = 0;
    displayTable[current]->start(matrix, orientation);
    printf("display: %s\n", displayTable[current]->name());

    const uint32_t reportUntilMs = 6000;
    uint32_t nextReportMs = 0;
    uint32_t previousMs = to_ms_since_boot(get_absolute_time());
    absolute_time_t nextFrame = get_absolute_time();

    while (true)
    {
        uint32_t nowMs = to_ms_since_boot(get_absolute_time());
        // Unsigned subtraction, so this stays right when the millisecond
        // counter wraps, which it does after about 49 days.
        uint32_t elapsedMs = nowMs - previousMs;
        previousMs = nowMs;

        orientation.update(elapsedMs);

        Gesture gesture = gestures.update(orientation, elapsedMs);
        if (gesture != Gesture::None)
        {
            int step = gesture == Gesture::Next ? 1 : displayCount - 1;
            current = (current + step) % displayCount;
            displayTable[current]->start(matrix, orientation);
            printf("display: %s\n", displayTable[current]->name());
        }

        // Turned face down, the panel dims right down, which is a convenient
        // way to park the board without unplugging it.  Turning it back up
        // brings the display straight back.
        matrix.setBrightness(orientation.faceDown() ? MATRIX_FACE_DOWN_BRIGHTNESS
                                                    : MATRIX_DEFAULT_BRIGHTNESS);

        displayTable[current]->update(matrix, orientation, elapsedMs);
        matrix.show();

        if (haveImu && nowMs < reportUntilMs && nowMs >= nextReportMs)
        {
            nextReportMs = nowMs + 500;
            reportAttitude(orientation);
        }

        nextFrame = delayed_by_ms(nextFrame, MATRIX_FRAME_MS);
        if (time_reached(nextFrame))
        {
            // A frame took longer than its slot, so start the next one from
            // now rather than trying to catch up for ever.
            nextFrame = delayed_by_ms(get_absolute_time(), MATRIX_FRAME_MS);
        }
        sleep_until(nextFrame);
    }

    return 0;
}
