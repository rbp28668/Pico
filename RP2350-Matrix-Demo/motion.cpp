#include "motion.hpp"
#include "config.h"

#include <math.h>

const char* gestureName(Gesture g) {
    switch (g) {
        case Gesture::TwistClockwise:     return "twist clockwise";
        case Gesture::TwistAnticlockwise: return "twist anticlockwise";
        case Gesture::Shake:              return "shake";
        default:                          return "none";
    }
}

static float length(const Vec3& v) {
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

Gesture Motion::update(const Vec3& accelG, const Vec3& gyroDps, float dt) {
    now += dt;
    s.accel = accelG;
    s.gyro = gyroDps;

    updateGravity(accelG, dt);
    updateFaceDown(dt);

    // A jolt is a sudden change in the size of the measured acceleration.
    // Turning the board does not change the size, only the direction, so
    // this separates shaking from twisting.
    bool jolt = fabsf(length(accelG) - 1.0f) > config::SHAKE_JOLT_G;

    Gesture twist = detectTwist(dt, jolt);
    Gesture shake = detectShake(jolt);

    if (s.faceDown || now < lockoutUntil) return Gesture::None;

    Gesture result = shake != Gesture::None ? shake : twist;
    if (result != Gesture::None) {
        lockoutUntil = now + config::GESTURE_LOCKOUT_SECONDS;
        joltCount = 0;
    }
    return result;
}

void Motion::updateGravity(const Vec3& a, float dt) {
    if (!gravityPrimed) {
        s.gravity = a;
        gravityPrimed = true;
    } else {
        float k = dt / (config::GRAVITY_FILTER_SECONDS + dt);
        s.gravity.x += (a.x - s.gravity.x) * k;
        s.gravity.y += (a.y - s.gravity.y) * k;
        s.gravity.z += (a.z - s.gravity.z) * k;
    }

    // The accelerometer reads the reaction to gravity, which points up, so
    // down is its negative. Panel Y points up the canvas, so the row
    // component changes sign once more.
    float g = length(s.gravity);
    if (g < 0.2f) g = 0.2f; // free fall: avoid dividing by nearly zero
    s.downCol = -s.gravity.x / g;
    s.downRow = s.gravity.y / g;
    s.tilt = sqrtf(s.downCol * s.downCol + s.downRow * s.downRow);
    if (s.tilt > 0.15f) {
        s.downAngle = atan2f(s.downRow, s.downCol);
    }
}

void Motion::updateFaceDown(float dt) {
    float z = s.gravity.z / (length(s.gravity) + 1e-6f);
    if (s.faceDown) {
        if (z > config::FACE_DOWN_RELEASE_Z_G) {
            s.faceDown = false;
            faceDownTime = 0;
            lockoutUntil = now + config::GESTURE_LOCKOUT_SECONDS;
        }
    } else if (z < config::FACE_DOWN_Z_G) {
        faceDownTime += dt;
        if (faceDownTime >= config::FACE_DOWN_SECONDS) s.faceDown = true;
    } else {
        faceDownTime = 0;
    }
}

Gesture Motion::detectTwist(float dt, bool jolt) {
    float rate = s.gyro.z;
    float absRate = fabsf(rate);

    switch (twistPhase) {
        case TwistPhase::Idle:
            if (absRate < config::TWIST_START_DPS) return Gesture::None;
            twistPhase = TwistPhase::Turning;
            twistAngle = 0;
            twistOffAxis = 0;
            twistTime = 0;
            twistJolts = 0;
            [[fallthrough]];

        case TwistPhase::Turning: {
            twistAngle += rate * dt;
            twistOffAxis += sqrtf(s.gyro.x * s.gyro.x + s.gyro.y * s.gyro.y) * dt;
            twistTime += dt;
            if (jolt) ++twistJolts;

            if (twistTime > config::TWIST_MAX_SECONDS) {
                // Too slow to be a flick: probably someone turning the
                // board on purpose. Wait until it stops before re-arming.
                twistPhase = TwistPhase::WaitForStill;
                return Gesture::None;
            }
            if (absRate > config::TWIST_END_DPS) return Gesture::None;

            twistPhase = TwistPhase::Idle;
            float turned = fabsf(twistAngle);
            if (turned < config::TWIST_MIN_DEGREES) return Gesture::None;
            if (twistOffAxis > config::TWIST_OFF_AXIS_RATIO * turned) return Gesture::None;
            if (twistJolts > 0) return Gesture::None;
            // Panel Z points at the viewer, so a positive rate is
            // anticlockwise as seen from the front.
            return twistAngle > 0 ? Gesture::TwistAnticlockwise : Gesture::TwistClockwise;
        }

        case TwistPhase::WaitForStill:
            if (absRate < config::TWIST_END_DPS) twistPhase = TwistPhase::Idle;
            return Gesture::None;
    }
    return Gesture::None;
}

Gesture Motion::detectShake(bool jolt) {
    if (!jolt || now - lastJolt < config::SHAKE_JOLT_GAP_SECONDS) return Gesture::None;
    lastJolt = now;

    // Keep only jolts inside the time window, then add this one.
    int kept = 0;
    for (int i = 0; i < joltCount; ++i) {
        if (now - joltTimes[i] <= config::SHAKE_WINDOW_SECONDS) joltTimes[kept++] = joltTimes[i];
    }
    joltCount = kept;
    if (joltCount < MAX_JOLTS) joltTimes[joltCount++] = now;

    return joltCount >= config::SHAKE_JOLTS_NEEDED ? Gesture::Shake : Gesture::None;
}
