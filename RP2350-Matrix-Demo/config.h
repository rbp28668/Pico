// Board configuration and tuning for the RP2350-Matrix demo.
//
// Hardware facts come from Waveshare's demo source for the RP2350-Matrix
// (https://files.waveshare.com/wiki/RP2350-Matrix/RP2350-Matrix.zip):
//   - 8x8 WS2812-style LEDs on a single data line, GPIO 25.
//   - LED index for column x, row y is 8 * x + y (not serpentine).
//   - QMI8658 IMU on i2c1, SDA GPIO 6, SCL GPIO 7, address 0x6B.
//
// Two things the documentation does not state are left switchable here:
// the LED colour order and how the IMU axes line up with the LED grid.
// See README.md for how to check them with the Level display.
//
// This header must stay free of Pico SDK includes so that the display
// and motion code can also be compiled on a desktop machine.

#pragma once

#include <stdint.h>

namespace config {

// ---------------------------------------------------------------- LEDs ---

constexpr unsigned MATRIX_PIN = 25;
constexpr int MATRIX_SIZE = 8;

// Order the LEDs expect the three colour bytes in. Many WS2812B parts use
// GRB, but the RP2350-Matrix's LEDs use RGB: with GRB, red showed as green.
enum class ColourOrder { RGB, GRB, BRG, BGR, RBG, GBR };
constexpr ColourOrder MATRIX_COLOUR_ORDER = ColourOrder::RGB;

// Overall brightness limit, 0 to 255. Sixty-four LEDs at full white draw
// well over 3 A, which USB cannot supply, and are uncomfortably bright.
constexpr uint8_t MAX_BRIGHTNESS = 40;

// Gamma applied to every channel so that fades look even to the eye.
constexpr float GAMMA = 2.2f;

// ----------------------------------------------------------------- IMU ---

constexpr unsigned IMU_SDA_PIN = 6;
constexpr unsigned IMU_SCL_PIN = 7;
constexpr uint8_t IMU_ADDRESS = 0x6B;
constexpr unsigned IMU_I2C_BAUD = 400 * 1000;

// Scale factors for the ranges set by Sensors/QMI8658.cpp (plus or minus
// 4 g and plus or minus 512 degrees per second).
constexpr float ACCEL_COUNTS_PER_G = 8192.0f;
constexpr float GYRO_COUNTS_PER_DPS = 64.0f;

// Mapping from IMU axes (0 = X, 1 = Y, 2 = Z) to the panel frame used by
// all the displays:
//   panel X points along the LEDs towards increasing canvas column,
//   panel Y points along the LEDs towards decreasing canvas row,
//   panel Z points out of the LED face, towards the viewer.
// Each panel axis takes one IMU axis multiplied by a sign. The same
// mapping is applied to the accelerometer and the gyroscope. Every display
// works relative to gravity, so this mapping is the only orientation
// setting needed; README.md describes how to check it.
constexpr int PANEL_X_AXIS = 0;
constexpr float PANEL_X_SIGN = 1.0f;
constexpr int PANEL_Y_AXIS = 1;
constexpr float PANEL_Y_SIGN = 1.0f;
constexpr int PANEL_Z_AXIS = 2;
constexpr float PANEL_Z_SIGN = 1.0f;

// ------------------------------------------------------------- Timing ---

constexpr float FRAME_SECONDS = 0.01f;          // 100 frames per second
constexpr float AUTO_CYCLE_SECONDS = 30.0f;     // 0 disables auto-cycling
constexpr float FADE_SECONDS = 0.15f;           // fade out, then fade in
constexpr float INDEX_DOTS_SECONDS = 1.0f;      // show display number

// ----------------------------------------------------------- Gestures ---

// Twist: a quick turn of the wrist about the panel's Z axis.
constexpr float TWIST_START_DPS = 200.0f;       // rate that starts a twist
constexpr float TWIST_END_DPS = 80.0f;          // rate that ends it
constexpr float TWIST_MIN_DEGREES = 45.0f;      // turn needed to count
constexpr float TWIST_MAX_SECONDS = 0.5f;       // slower turns are ignored
constexpr float TWIST_OFF_AXIS_RATIO = 0.6f;    // reject tumbling movements

// Shake: several sharp jolts in a short time.
constexpr float SHAKE_JOLT_G = 0.8f;            // change in size of reading
constexpr int SHAKE_JOLTS_NEEDED = 4;
constexpr float SHAKE_WINDOW_SECONDS = 1.0f;
constexpr float SHAKE_JOLT_GAP_SECONDS = 0.06f; // one jolt per this time

// After any gesture, ignore further gestures for this long.
constexpr float GESTURE_LOCKOUT_SECONDS = 0.7f;

// Face down: the panel facing the table for this long puts it to sleep.
constexpr float FACE_DOWN_Z_G = -0.85f;
constexpr float FACE_DOWN_RELEASE_Z_G = -0.5f;
constexpr float FACE_DOWN_SECONDS = 1.0f;

// Time constant of the low-pass filter that separates gravity from
// movement. Longer is smoother but slower to follow tilting.
constexpr float GRAVITY_FILTER_SECONDS = 0.08f;

} // namespace config
