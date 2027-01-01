// Stands in for a motion sensor on projects that don't have one: makes up a
// MotionState from a chosen direction and strength of gravity.
// No Pico SDK dependencies, so this compiles on a desktop machine too.

#pragma once

#include "motion_state.hpp"

class SimulatedMotion {
public:
    SimulatedMotion();

    // Which way is down, in degrees clockwise from the bottom edge of the
    // canvas: 0 is the bottom, 90 the left, 180 the top and 270 the right.
    void setDirection(float degrees);

    // How strongly things fall: 0 is a panel lying flat, 1 an upright one.
    void setStrength(float strength);

    // Turns the direction steadily, in degrees per second clockwise. Without
    // this, or a regular shake, some displays settle and come to rest.
    void setTurnSpeed(float degreesPerSecond);

    // Seconds between automatic shakes. 0 turns them off.
    void setShakeInterval(float seconds);

    // Advance by dt seconds. Returns true when it is time to shake the display.
    bool update(float dt);

    const MotionState& state() const { return s; }

private:
    MotionState s;
    float direction = 0;
    float strength = 1;
    float turnSpeed = 0;
    float shakeInterval = 0;
    float shakeTimer = 0;
    void refresh();
};
