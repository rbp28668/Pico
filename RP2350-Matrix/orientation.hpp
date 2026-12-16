#ifndef ORIENTATION_HPP
#define ORIENTATION_HPP

#include <math.h>
#include <stdint.h>

#include "config.h"
#include "../Sensors/QMI8658.h"

class I2C;

/// @brief How the board is being held.
///
/// Everything here is derived from the accelerometer, which measures gravity
/// plus any movement.  That is enough for tilt and for rotation of the board
/// within its own plane, and it needs no calibration or drift correction.
/// Deliberately no gyro integration: a drifting attitude estimate would make
/// the displays wander, and for this use the gravity vector alone is stable.
///
/// The gyroscope is still read, because the rate of turn about the panel
/// normal is a clean way to tell a deliberate spin from a slow tilt.
///
/// Screen axes are the ones you see looking at the LEDs:
///   x  across the panel, to the right
///   y  down the panel
///   z  out of the panel towards you
/// The mapping from the sensor's own axes to these is set in config.h.
class Orientation
{
public:
    Orientation(I2C *i2c, uint8_t address);

    /// @brief True if the IMU answered on the bus.  Reads the identity
    /// register directly rather than trusting the driver, whose constructor
    /// only prints a message when the part is missing.
    bool begin();

    bool isPresent() const { return present; }

    /// @brief Reads the IMU and updates the filtered orientation.
    /// @param elapsed_ms time since the previous call, used to scale the
    ///        filter and the shake decay so the result does not depend on
    ///        the frame rate.
    void update(uint32_t elapsed_ms);

    /// Gravity as a unit vector in screen axes.
    float screenX() const { return sx; }
    float screenY() const { return sy; }
    float screenZ() const { return sz; }

    /// Gravity direction within the plane of the panel, in radians, measured
    /// from "down the panel" and increasing clockwise as you look at the
    /// LEDs.  Zero when the board is upright, so the horizon displays use
    /// this directly.  Undefined and frozen while the panel is flat.
    float roll() const { return rollAngle; }

    /// Lean of the panel out of the upright pose, in radians.  Zero when the
    /// panel is vertical, +PI/2 when it is flat with the LEDs facing the
    /// ceiling and -PI/2 when they face the floor.
    float pitch() const { return pitchAngle; }

    /// Rate of turn about the panel normal, in degrees per second.
    float spinRate() const { return spin; }

    /// Acceleration magnitude, 1.0 at rest.
    float totalG() const { return gMagnitude; }

    /// Movement level, 0..1.  Rises quickly with movement and decays slowly,
    /// so a shake stays visible for a moment after the movement stops.
    float shake() const { return shakeLevel; }

    /// True when the LEDs are pointing at the floor.
    bool faceDown() const;

    /// True when the board has been still for a moment.
    bool heldSteady() const;

    /// Raw accelerometer counts, for printing at start up so the axis mapping
    /// in config.h can be checked against the real board.
    void rawCounts(int16_t &ax, int16_t &ay, int16_t &az) const;

private:
    void mapAxes(float rawX, float rawY, float rawZ, float &x, float &y, float &z) const;

    I2C *i2c;       // not owned
    QMI8658 imu;
    uint8_t address;
    bool present;

    float sx, sy, sz;           // filtered unit gravity, screen axes
    float rollAngle;
    float pitchAngle;
    float spin;                 // gyro about the panel normal, deg/s
    float gMagnitude;
    float shakeLevel;

    int16_t ax, ay, az;         // last raw sample
    int16_t gx, gy, gz;
};

/// @brief Direction gravity pulls within the plane of the panel, as a unit
/// vector, and whether that direction means anything.
///
/// Laid flat, gravity runs along the normal, the in-plane part vanishes and
/// its direction is only sensor noise.  Every display that works in the plane
/// of the panel has to deal with that, so the test lives here.  The result is
/// in board coordinates: it is the direction that is downhill as painted on
/// the panel, which is what a display drawing into the matrix needs.
inline bool planeGravity(const Orientation &orientation, float &gx, float &gy)
{
    gx = orientation.screenX();
    gy = orientation.screenY();

    float length = sqrtf(gx * gx + gy * gy);
    if (length < MATRIX_PLANE_MIN_GRAVITY)
    {
        return false;
    }

    gx /= length;
    gy /= length;
    return true;
}

#endif
