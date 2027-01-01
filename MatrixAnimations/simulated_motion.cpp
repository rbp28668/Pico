#include "simulated_motion.hpp"

#include <math.h>

namespace {

constexpr float PI = 3.14159265f;
constexpr float MAX_TURN_SPEED = 360;

// Also turns NaN into lo.
float clampf(float v, float lo, float hi) {
    return v > lo ? (v < hi ? v : hi) : lo;
}

} // namespace

SimulatedMotion::SimulatedMotion() {
    refresh();
}

void SimulatedMotion::setDirection(float degrees) {
    direction = clampf(degrees, -360, 360);
    refresh();
}

void SimulatedMotion::setStrength(float value) {
    strength = clampf(value, 0, 1);
    refresh();
}

void SimulatedMotion::setTurnSpeed(float degreesPerSecond) {
    turnSpeed = clampf(degreesPerSecond, -MAX_TURN_SPEED, MAX_TURN_SPEED);
    refresh();
}

void SimulatedMotion::setShakeInterval(float seconds) {
    shakeInterval = clampf(seconds, 0, 3600);
    shakeTimer = 0;
}

bool SimulatedMotion::update(float dt) {
    if (turnSpeed != 0) {
        direction = fmodf(direction + turnSpeed * dt, 360);
        refresh();
    }

    if (shakeInterval <= 0) return false;
    shakeTimer += dt;
    if (shakeTimer < shakeInterval) return false;
    shakeTimer = 0;
    return true;
}

void SimulatedMotion::refresh() {
    // The state measures the angle from the right-hand edge, also clockwise.
    s.downAngle = remainderf((direction + 90) * PI / 180, 2 * PI);
    s.tilt = strength;
    s.downCol = strength * cosf(s.downAngle);
    s.downRow = strength * sinf(s.downAngle);

    s.gravity.x = -s.downCol;
    s.gravity.y = s.downRow;
    s.gravity.z = sqrtf(1 - strength * strength);
    s.accel = s.gravity;

    // Gravity turning clockwise is the same as the panel turning
    // anticlockwise, which is a positive rotation about Z.
    s.gyro.z = turnSpeed;
}
