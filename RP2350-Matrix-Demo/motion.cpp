#include "motion.hpp"
#include "config.h"

#include <math.h>

const char* gestureName(Gesture g) {
    switch (g) {
        case Gesture::Tap:       return "tap";
        case Gesture::DoubleTap: return "double tap";
        case Gesture::Shake:     return "shake";
        default:                 return "none";
    }
}

const char* tapResultName(TapResult r) {
    switch (r) {
        case TapResult::Accepted: return "accepted";
        case TapResult::TooLong:  return "ignored: too long";
        case TapResult::Sideways: return "ignored: sideways";
        case TapResult::NotStill: return "ignored: board was moving";
    }
    return "";
}

static float length(const Vec3& v) {
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

static Vec3 minus(const Vec3& a, const Vec3& b) {
    Vec3 d;
    d.x = a.x - b.x;
    d.y = a.y - b.y;
    d.z = a.z - b.z;
    return d;
}

Gesture Motion::update(const Vec3& accelG, const Vec3& gyroDps, float dt, Gesture sensorTap) {
    now += dt;
    s.accel = accelG;
    s.gyro = gyroDps;

    // Taps are judged against gravity from before this reading, and gravity
    // is held still during a tap so the spike does not drag it about.
    Gesture tap = sensorTaps ? sensorTap
                : gravityPrimed ? detectTap(accelG, dt) : Gesture::None;
    if (tapPhase != TapPhase::Spike) updateGravity(accelG, dt);
    updateFaceDown(dt);

    // A jolt is a sudden change in the size of the measured acceleration.
    // Turning the board does not change the size, only the direction.
    bool jolt = fabsf(length(accelG) - 1.0f) > config::SHAKE_JOLT_G;
    Gesture shake = detectShake(jolt);
    if (shake != Gesture::None) tapPending = false;

    if (s.faceDown || now < lockoutUntil) return Gesture::None;

    Gesture result = shake != Gesture::None ? shake : tap;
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

void Motion::reportTap(TapResult result, float sideways) {
    tapReport.count++;
    tapReport.peakG = tapPeak;
    tapReport.sidewaysG = sideways;
    tapReport.seconds = tapTime;
    tapReport.result = result;
}

Gesture Motion::detectTap(const Vec3& a, float dt) {
    Gesture result = Gesture::None;

    // A single tap is reported once it is clear no second tap is coming.
    if (tapPending && now - tapPendingSince > config::DOUBLE_TAP_SECONDS) {
        tapPending = false;
        result = Gesture::Tap;
    }

    switch (tapPhase) {
        case TapPhase::Idle: {
            Vec3 d = minus(a, s.gravity);
            float dz = fabsf(d.z);
            float sideways = sqrtf(d.x * d.x + d.y * d.y);
            if (dz > config::TAP_G) {
                tapTime = 0;
                tapPeak = dz;
                tapSideways = sideways;
                if (dz <= config::TAP_Z_RATIO * sideways) {
                    reportTap(TapResult::Sideways, sideways);
                    tapPhase = TapPhase::WaitForStill;
                } else if (stillTime < config::TAP_STILL_SECONDS) {
                    reportTap(TapResult::NotStill, sideways);
                    tapPhase = TapPhase::WaitForStill;
                } else {
                    tapPhase = TapPhase::Spike;
                    tapBaseline = s.gravity;
                }
            } else if (length(d) < config::TAP_STILL_G) {
                stillTime += dt;
            } else {
                stillTime = 0;
            }
            break;
        }

        case TapPhase::Spike: {
            Vec3 d = minus(a, tapBaseline);
            tapTime += dt;
            if (fabsf(d.z) > tapPeak) tapPeak = fabsf(d.z);

            if (length(d) < config::TAP_END_G) {
                bool accepted = tapTime <= config::TAP_MAX_SECONDS;
                reportTap(accepted ? TapResult::Accepted : TapResult::TooLong, tapSideways);
                tapPhase = TapPhase::Idle;
                stillTime = 0;
                if (accepted) {
                    if (tapPending) {
                        tapPending = false;
                        result = Gesture::DoubleTap;
                    } else {
                        tapPending = true;
                        tapPendingSince = now;
                    }
                }
            } else if (tapTime > config::TAP_MAX_SECONDS) {
                // Too long for a tap: the board is being pushed or moved.
                reportTap(TapResult::TooLong, tapSideways);
                tapPhase = TapPhase::WaitForStill;
            }
            break;
        }

        case TapPhase::WaitForStill:
            if (length(minus(a, s.gravity)) < config::TAP_STILL_G) {
                tapPhase = TapPhase::Idle;
                stillTime = 0;
            }
            break;
    }
    return result;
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
