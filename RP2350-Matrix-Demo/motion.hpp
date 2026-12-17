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
    Tap,         // one knock on the face or back of the board
    DoubleTap,   // two knocks in quick succession
    Shake,       // several sharp jolts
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

// What happened to the last tap-like spike, for tuning on real hardware.
enum class TapResult {
    Accepted,
    TooLong,     // lasted longer than TAP_MAX_SECONDS: a push, not a tap
    Sideways,    // mostly across the face rather than through it
    NotStill,    // the board was moving just before
};

const char* tapResultName(TapResult r);

struct TapReport {
    int count = 0;           // goes up by one for each spike seen
    float peakG = 0;         // largest Z change
    float sidewaysG = 0;     // sideways change when the spike started
    float seconds = 0;       // how long it lasted (0 if rejected at once)
    TapResult result = TapResult::Accepted;
};

class Motion {
public:
    // Feed one reading. Returns any gesture completed by this reading.
    // sensorTap is a tap reported by the IMU's own tap engine, used in
    // place of software detection after useSensorTaps(true).
    Gesture update(const Vec3& accelG, const Vec3& gyroDps, float dt,
                   Gesture sensorTap = Gesture::None);

    void useSensorTaps(bool on) { sensorTaps = on; }
    bool usingSensorTaps() const { return sensorTaps; }

    const MotionState& state() const { return s; }
    const TapReport& lastTap() const { return tapReport; }

private:
    void updateGravity(const Vec3& accelG, float dt);
    void updateFaceDown(float dt);
    Gesture detectTap(const Vec3& accelG, float dt);
    void reportTap(TapResult result, float sideways);
    Gesture detectShake(bool jolt);

    MotionState s;
    bool gravityPrimed = false;
    bool sensorTaps = false;
    // Times are double: a float counting up in 5 ms steps stops advancing
    // after about 36 hours, which would freeze every gesture.
    double now = 0;             // seconds since start
    double lockoutUntil = 0;    // gestures ignored until this time
    float faceDownTime = 0;

    enum class TapPhase { Idle, Spike, WaitForStill };
    TapPhase tapPhase = TapPhase::Idle;
    float stillTime = 0;        // how long the board has been still
    Vec3 tapBaseline;           // gravity when the spike started
    float tapTime = 0;
    float tapPeak = 0;
    float tapSideways = 0;
    bool tapPending = false;    // one tap seen; waiting to see if another follows
    double tapPendingSince = 0;
    TapReport tapReport;

    static constexpr int MAX_JOLTS = 8;
    double joltTimes[MAX_JOLTS] = {};
    int joltCount = 0;
    double lastJolt = -1000;
};
