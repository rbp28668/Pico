// Turns raw IMU readings into what the displays need: a smoothed gravity
// direction, the rotation rate, and simple gestures.
// No Pico SDK dependencies, so this compiles on a desktop machine too.

#pragma once

struct Vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
};

enum class Gesture {
    None,
    TwistClockwise,      // quick wrist turn, clockwise seen from the front
    TwistAnticlockwise,  // quick wrist turn, anticlockwise
    Shake,               // several sharp jolts
};

const char* gestureName(Gesture g);

struct MotionState {
    // All vectors are in the panel frame described in config.h.
    Vec3 accel;      // latest accelerometer reading, in g
    Vec3 gravity;    // low-pass filtered reading; points up, about 1 g long
    Vec3 gyro;       // rotation rate, degrees per second

    // Direction of "down" across the LED face, in canvas units (column to
    // the right, row downwards). Its length runs from 0 when the panel is
    // flat to 1 when the panel is upright.
    float downCol = 0;
    float downRow = 1;
    float tilt = 0;          // length of (downCol, downRow)

    // Angle of the down direction, radians, measured from +column towards
    // +row. Holds its last value while the panel is close to flat.
    float downAngle = 1.5707963f;

    bool faceDown = false;   // panel has been facing the table for a while
};

class Motion {
public:
    // Feed one reading. Returns any gesture completed by this reading.
    Gesture update(const Vec3& accelG, const Vec3& gyroDps, float dt);

    const MotionState& state() const { return s; }

private:
    void updateGravity(const Vec3& accelG, float dt);
    void updateFaceDown(float dt);
    Gesture detectTwist(float dt, bool jolt);
    Gesture detectShake(bool jolt);

    MotionState s;
    bool gravityPrimed = false;
    float now = 0;              // seconds since start
    float lockoutUntil = 0;     // gestures ignored until this time
    float faceDownTime = 0;

    enum class TwistPhase { Idle, Turning, WaitForStill };
    TwistPhase twistPhase = TwistPhase::Idle;
    float twistAngle = 0;       // degrees about panel Z
    float twistOffAxis = 0;     // degrees about panel X and Y combined
    float twistTime = 0;
    int twistJolts = 0;

    static constexpr int MAX_JOLTS = 8;
    float joltTimes[MAX_JOLTS] = {};
    int joltCount = 0;
    float lastJolt = -1000;
};
