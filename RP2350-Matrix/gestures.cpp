#include <math.h>

#include "gestures.hpp"

GestureDetector::GestureDetector()
: shakeArmed(true)
, holdDirection(0)
, holdFired(false)
, holdTime(0)
{
}

Gesture GestureDetector::update(const Orientation &orientation, uint32_t elapsed_ms)
{
    if (!orientation.isPresent())
    {
        return Gesture::None;
    }

    // A shake has to be released before it can fire again, otherwise one
    // shake would step through every display in turn.
    if (shakeArmed && orientation.shake() > MATRIX_SHAKE_THRESHOLD)
    {
        shakeArmed = false;
        return Gesture::Next;
    }
    if (!shakeArmed && orientation.shake() < MATRIX_SHAKE_THRESHOLD * 0.5f)
    {
        shakeArmed = true;
    }

    // Rotating the board in its own plane.  The angle is only meaningful
    // while the panel is off horizontal, and a spin means the user is
    // turning the board rather than holding it, so ignore both cases.
    float roll = orientation.roll();
    bool usable = fabsf(orientation.pitch()) < MATRIX_TILT_VALID_PITCH
                  && fabsf(orientation.spinRate()) < MATRIX_SPIN_INHIBIT_DPS;

    int direction = 0;
    if (usable)
    {
        if (roll > MATRIX_TILT_HOLD_RADIANS)
        {
            direction = 1;
        }
        else if (roll < -MATRIX_TILT_HOLD_RADIANS)
        {
            direction = -1;
        }
    }

    if (direction == 0 || direction != holdDirection)
    {
        // Back within the release angle, so the gesture can be used again.
        if (direction == 0 && fabsf(roll) < MATRIX_TILT_RELEASE_RADIANS)
        {
            holdFired = false;
        }
        holdDirection = direction;
        holdTime = 0;
        return Gesture::None;
    }

    if (holdFired)
    {
        return Gesture::None;
    }

    holdTime += elapsed_ms;
    if (holdTime >= MATRIX_TILT_HOLD_MS)
    {
        holdFired = true;
        return direction > 0 ? Gesture::Next : Gesture::Previous;
    }

    return Gesture::None;
}
