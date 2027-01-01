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
#include "hardware/gpio.h"

#include "../PicoHardware/i2c.h"
#include "../Sensors/QMI8658.h"

#include "config.h"
#include "../MatrixAnimations/canvas.hpp"
#include "motion.hpp"
#include "../MatrixAnimations/display.hpp"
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

// Frees the I2C bus if the IMU is holding the data line low. That happens
// if the RP2350 was reset in the middle of a transfer: the IMU keeps power
// and waits for clock pulses to finish its byte. Nine clock pulses and a
// stop condition release it. Must run before the I2C peripheral takes the pins.
void recoverI2cBus() {
    const uint sda = config::IMU_SDA_PIN;
    const uint scl = config::IMU_SCL_PIN;
    gpio_init(sda);
    gpio_init(scl);
    gpio_pull_up(sda);
    gpio_pull_up(scl);
    gpio_set_dir(sda, GPIO_IN);
    gpio_set_dir(scl, GPIO_IN);
    sleep_us(10);

    // Drive the clock by switching between output-low and input (pulled up).
    gpio_put(scl, 0);
    for (int i = 0; i < 9 && !gpio_get(sda); ++i) {
        gpio_set_dir(scl, GPIO_OUT);   // low
        sleep_us(5);
        gpio_set_dir(scl, GPIO_IN);    // released: high
        sleep_us(5);
    }
    // Stop condition: data rises while the clock is high.
    gpio_put(sda, 0);
    gpio_set_dir(sda, GPIO_OUT);
    sleep_us(5);
    gpio_set_dir(scl, GPIO_IN);
    sleep_us(5);
    gpio_set_dir(sda, GPIO_IN);
    sleep_us(5);
}

// Result of looking for the IMU, kept so it can be reported on the serial
// output after a terminal has connected.
struct ImuProbe {
    bool found = false;
    int writeResult = 0;   // bytes written, or a negative Pico SDK error code
    int readResult = 0;    // bytes read, or a negative error code
    uint8_t id = 0;        // WHO_AM_I value; 0x05 for a QMI8658
    int attempts = 0;
};

ImuProbe probeImu(I2C& i2c) {
    ImuProbe p;
    for (p.attempts = 1; p.attempts <= 5; ++p.attempts) {
        uint8_t reg = 0x00;   // WHO_AM_I
        p.id = 0;
        p.writeResult = i2c.write(config::IMU_ADDRESS, &reg, 1, true, 10000);
        p.readResult = p.writeResult == 1
                     ? i2c.read(config::IMU_ADDRESS, &p.id, 1, false, 10000) : 0;
        if (p.readResult == 1 && p.id == 0x05) {
            p.found = true;
            return p;
        }
        sleep_ms(20);
    }
    p.attempts = 5;
    return p;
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

    sleep_ms(20);             // IMU needs about 15 ms after power-up
    recoverI2cBus();
    I2C i2c(i2c1, config::IMU_SDA_PIN, config::IMU_SCL_PIN, config::IMU_I2C_BAUD);
    ImuProbe probe = probeImu(i2c);
    QMI8658* imu = nullptr;
    if (probe.found) {
        static QMI8658 device(&i2c, config::IMU_ADDRESS);
        imu = &device;
    } else {
        printf("QMI8658 not found at 0x%02x: running without motion\n", config::IMU_ADDRESS);
        showImuMissing(matrix);
    }

    rng().reseed((uint32_t)time_us_64() ^ 0x9e3779b9u);

    Motion motion;
    DisplayManager manager(DISPLAYS, DISPLAY_COUNT);

    if (imu && config::TAP_SOURCE == config::TapSource::Sensor) {
        QMI8658::TapConfig tap = QMI8658::makeTapConfig(
            config::SENSOR_TAP_ODR_HZ, config::SENSOR_TAP_PEAK_SECONDS,
            config::SENSOR_TAP_QUIET_SECONDS, config::SENSOR_TAP_DOUBLE_SECONDS,
            config::SENSOR_TAP_ALPHA, config::SENSOR_TAP_GAMMA,
            config::SENSOR_TAP_PEAK_G2, config::SENSOR_TAP_QUIET,
            4);   // priority Z > X > Y: favour taps through the LED face
        bool ok = imu->enableTap(tap);
        motion.useSensorTaps(ok);
        printf(ok ? "Using the IMU's tap engine\n"
                  : "IMU tap engine did not respond: using software tap detection\n");
    }

    const uint32_t frameUs = (uint32_t)(config::FRAME_SECONDS * 1e6f);
    absolute_time_t next = make_timeout_time_us(frameUs);
    uint64_t lastReport = time_us_64();
    int lastIndex = -1;
    int lastTapCount = 0;

    while (true) {
        // Without an IMU, pretend to lie flat, face up.
        Vec3 panelAccel;
        panelAccel.z = 1;
        Vec3 panelGyro;
        Gesture sensorTap = Gesture::None;
        if (imu) {
            float accel[3], gyro[3];
            imu->read();
            // The library stores raw readings as unsigned; they are signed.
            accel[0] = (int16_t)imu->acc_x() / config::ACCEL_COUNTS_PER_G;
            accel[1] = (int16_t)imu->acc_y() / config::ACCEL_COUNTS_PER_G;
            accel[2] = (int16_t)imu->acc_z() / config::ACCEL_COUNTS_PER_G;
            gyro[0] = (int16_t)imu->gyro_x() / config::GYRO_COUNTS_PER_DPS;
            gyro[1] = (int16_t)imu->gyro_y() / config::GYRO_COUNTS_PER_DPS;
            gyro[2] = (int16_t)imu->gyro_z() / config::GYRO_COUNTS_PER_DPS;
            panelAccel = toPanel(accel);
            panelGyro = toPanel(gyro);

            QMI8658::TapEvent event;
            if (motion.usingSensorTaps() && imu->readTap(event)) {
                // Axis and direction are the IMU's own; IMU Z is through the face.
                bool counts = !config::SENSOR_TAP_Z_ONLY || event.axis == 3;
                printf("sensor tap: %s on IMU %c axis, %s direction%s\n",
                       event.taps == 2 ? "double" : "single", " XYZ"[event.axis],
                       event.negative ? "negative" : "positive",
                       counts ? "" : " (ignored: not through the face)");
                if (counts) sensorTap = event.taps == 2 ? Gesture::DoubleTap : Gesture::Tap;
            }
        }

        Gesture gesture = motion.update(panelAccel, panelGyro, config::FRAME_SECONDS, sensorTap);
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
            // The tap source is repeated here because the start-up message is
            // usually printed before a serial terminal has connected.
            printf("gravity x %+.2f y %+.2f z %+.2f g  gyro z %+6.1f dps  taps: %s%s\n",
                   m.gravity.x, m.gravity.y, m.gravity.z, m.gyro.z,
                   !imu ? "none (no IMU)"
                        : motion.usingSensorTaps() ? "IMU tap engine" : "software",
                   m.faceDown ? "  (asleep)" : "");
            if (!imu) {
                printf("IMU not found at start-up after %d attempts: WHO_AM_I write returned %d, "
                       "read returned %d, id 0x%02x (expected 0x05). Unplug the board and plug "
                       "it back in to power-cycle the IMU.\n",
                       probe.attempts, probe.writeResult, probe.readResult, probe.id);
            }
        }

        sleep_until(next);
        next = delayed_by_us(next, frameUs);
    }
}
