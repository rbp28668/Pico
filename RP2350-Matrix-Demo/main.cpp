// RP2350-Matrix demo: cycles through animations on the 8x8 LED matrix,
// each one steered by tilting and turning the board.
//
//   Tap the LED face or the back          next display
//   Double tap                            previous display
//   Shake                                 stir up the current display
//   Lay face down for a second            sleep; pick up to wake
//
// Displays also change by themselves every 30 seconds (see config.h).
// Panel gravity and gestures are printed over USB serial for checking the
// IMU axis settings.

#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"

#include "../PicoHardware/i2c.h"
#include "../Sensors/QMI8658.h"

#include "config.h"
#include "canvas.hpp"
#include "motion.hpp"
#include "display.hpp"
#include "display_manager.hpp"
#include "led_matrix.hpp"

namespace {

LevelDisplay level;
SandDisplay sand;
MarbleDisplay marbles;
WaterDisplay water;
FireDisplay fire;
PlasmaDisplay plasma;

Display* const DISPLAYS[] = {&level, &sand, &marbles, &water, &fire, &plasma};
constexpr int DISPLAY_COUNT = sizeof(DISPLAYS) / sizeof(DISPLAYS[0]);

bool imuPresent(I2C& i2c) {
    uint8_t reg = 0x00;   // WHO_AM_I
    uint8_t id = 0;
    if (i2c.write(config::IMU_ADDRESS, &reg, 1, true, 10000) != 1) return false;
    if (i2c.read(config::IMU_ADDRESS, &id, 1, false, 10000) != 1) return false;
    return id == 0x05;
}

// Re-orders and re-signs IMU axes into the panel frame.
Vec3 toPanel(const float imu[3]) {
    Vec3 v;
    v.x = config::PANEL_X_SIGN * imu[config::PANEL_X_AXIS];
    v.y = config::PANEL_Y_SIGN * imu[config::PANEL_Y_AXIS];
    v.z = config::PANEL_Z_SIGN * imu[config::PANEL_Z_AXIS];
    return v;
}

// A red cross, shown briefly if the IMU cannot be found.
void showImuMissing(LedMatrix& matrix) {
    Canvas c;
    for (int i = 0; i < Canvas::SIZE; ++i) {
        c.set(i, i, Rgb(255, 0, 0));
        c.set(Canvas::SIZE - 1 - i, i, Rgb(255, 0, 0));
    }
    matrix.show(c, 1.0f);
    sleep_ms(2000);
}

} // namespace

int main() {
    stdio_init_all();

    LedMatrix matrix;
    Canvas canvas;
    matrix.show(canvas, 0);   // all off

    I2C i2c(i2c1, config::IMU_SDA_PIN, config::IMU_SCL_PIN, config::IMU_I2C_BAUD);
    sleep_ms(20);             // IMU needs about 15 ms after power-up
    bool haveImu = imuPresent(i2c);
    QMI8658* imu = nullptr;
    if (haveImu) {
        static QMI8658 device(&i2c, config::IMU_ADDRESS);
        imu = &device;
    } else {
        printf("QMI8658 not found at 0x%02x: running without motion\n", config::IMU_ADDRESS);
        showImuMissing(matrix);
    }

    rng().reseed((uint32_t)time_us_64() ^ 0x9e3779b9u);

    Motion motion;
    DisplayManager manager(DISPLAYS, DISPLAY_COUNT);

    const uint32_t frameUs = (uint32_t)(config::FRAME_SECONDS * 1e6f);
    absolute_time_t next = make_timeout_time_us(frameUs);
    uint64_t lastReport = time_us_64();
    int lastIndex = -1;
    int lastTapCount = 0;

    while (true) {
        float accel[3] = {0, 0, 1};   // without an IMU, pretend to lie flat
        float gyro[3] = {0, 0, 0};
        if (imu) {
            imu->read();
            // The library stores raw readings as unsigned; they are signed.
            accel[0] = (int16_t)imu->acc_x() / config::ACCEL_COUNTS_PER_G;
            accel[1] = (int16_t)imu->acc_y() / config::ACCEL_COUNTS_PER_G;
            accel[2] = (int16_t)imu->acc_z() / config::ACCEL_COUNTS_PER_G;
            gyro[0] = (int16_t)imu->gyro_x() / config::GYRO_COUNTS_PER_DPS;
            gyro[1] = (int16_t)imu->gyro_y() / config::GYRO_COUNTS_PER_DPS;
            gyro[2] = (int16_t)imu->gyro_z() / config::GYRO_COUNTS_PER_DPS;
        }

        Gesture gesture = motion.update(toPanel(accel), toPanel(gyro), config::FRAME_SECONDS);
        const MotionState& m = motion.state();
        if (gesture != Gesture::None) printf("gesture: %s\n", gestureName(gesture));
        if (motion.lastTap().count != lastTapCount) {
            const TapReport& t = motion.lastTap();
            lastTapCount = t.count;
            printf("tap-like spike: %.2f g through the face, %.2f g sideways, %.0f ms: %s\n",
                   t.peakG, t.sidewaysG, t.seconds * 1000, tapResultName(t.result));
        }

        manager.frame(m, gesture, config::FRAME_SECONDS, canvas);
        matrix.show(canvas, manager.level());

        if (manager.current() != lastIndex) {
            lastIndex = manager.current();
            printf("display %d: %s\n", lastIndex + 1, manager.currentName());
        }
        uint64_t nowUs = time_us_64();
        if (nowUs - lastReport >= 1000000) {
            lastReport = nowUs;
            printf("gravity x %+.2f y %+.2f z %+.2f g  gyro z %+6.1f dps%s\n",
                   m.gravity.x, m.gravity.y, m.gravity.z, m.gyro.z,
                   m.faceDown ? "  (asleep)" : "");
        }

        sleep_until(next);
        next = delayed_by_us(next, frameUs);
    }
}
