#include <math.h>

#include "orientation.hpp"
#include "../PicoHardware/i2c.h"

/// @brief Picks one of the three sensor axes by index.
static float pickAxis(float x, float y, float z, int axis)
{
    switch (axis)
    {
        case 0:  return x;
        case 1:  return y;
        default: return z;
    }
}

Orientation::Orientation(I2C *i2c, uint8_t address)
: i2c(i2c)
, imu(i2c, address)
, address(address)
, present(false)
, sx(0.0f)
, sy(1.0f)      // start as if the board were upright
, sz(0.0f)
, rollAngle(0.0f)
, pitchAngle(0.0f)
, spin(0.0f)
, gMagnitude(1.0f)
, shakeLevel(0.0f)
, ax(0)
, ay(0)
, az(0)
, gx(0)
, gy(0)
, gz(0)
{
}

/// @brief Checks the identity register ourselves so we can carry on without
/// an IMU rather than reading a device that is not there.
bool Orientation::begin()
{
    uint8_t reg = 0;        // QMI8658_WHO_AM_I
    uint8_t id = 0;

    if (i2c->write(address, &reg, 1, true) < 0)
    {
        present = false;
        return false;
    }
    if (i2c->read(address, &id, 1, false) < 0)
    {
        present = false;
        return false;
    }

    present = (id == 0x05);
    return present;
}

void Orientation::mapAxes(float rawX, float rawY, float rawZ,
                          float &x, float &y, float &z) const
{
    x = pickAxis(rawX, rawY, rawZ, MATRIX_SCREEN_X_AXIS) * (float)MATRIX_SCREEN_X_SIGN;
    y = pickAxis(rawX, rawY, rawZ, MATRIX_SCREEN_Y_AXIS) * (float)MATRIX_SCREEN_Y_SIGN;
    z = pickAxis(rawX, rawY, rawZ, MATRIX_SCREEN_Z_AXIS) * (float)MATRIX_SCREEN_Z_SIGN;
}

void Orientation::update(uint32_t elapsed_ms)
{
    if (!present)
    {
        return;
    }

    imu.read();
    ax = (int16_t)imu.acc_x();
    ay = (int16_t)imu.acc_y();
    az = (int16_t)imu.acc_z();
    gx = (int16_t)imu.gyro_x();
    gy = (int16_t)imu.gyro_y();
    gz = (int16_t)imu.gyro_z();

    // Sensor axes to screen axes, and counts to physical units.  A stationary
    // accelerometer measures the reaction to gravity, so it reads positive on
    // whichever axis points up.  Put that into screen axes, then turn it round
    // to get the direction gravity actually pulls.
    float upX, upY, upZ;
    mapAxes((float)ax, (float)ay, (float)az, upX, upY, upZ);

    float magnitude = sqrtf(upX * upX + upY * upY + upZ * upZ);
    gMagnitude = magnitude / MATRIX_IMU_ACCEL_LSB_PER_G;

    float dt = (float)elapsed_ms / 1000.0f;
    if (dt <= 0.0f || dt > 0.5f)     // first frame, or a long stall
    {
        dt = 1.0f / 60.0f;
    }

    if (magnitude > 1.0f)
    {
        float nx = -upX / magnitude;
        float ny = -upY / magnitude;
        float nz = -upZ / magnitude;

        // Low pass the gravity direction.  Filtering the vector rather than
        // the angles avoids trouble where the angles wrap.
        float alpha = 1.0f - expf(-dt / MATRIX_ORIENTATION_TAU_S);
        sx += (nx - sx) * alpha;
        sy += (ny - sy) * alpha;
        sz += (nz - sz) * alpha;

        // Renormalise, since the three filtered components drift apart.
        float length = sqrtf(sx * sx + sy * sy + sz * sz);
        if (length > 0.0001f)
        {
            sx /= length;
            sy /= length;
            sz /= length;
        }
    }

    // Rotation within the plane of the panel.  Only meaningful while the
    // panel is off horizontal, so freeze it when the board is laid flat.
    if (sqrtf(sx * sx + sy * sy) > MATRIX_ROLL_VALID_RADIUS)
    {
        rollAngle = atan2f(sx, sy);
    }

    float lean = -sz;
    if (lean > 1.0f) lean = 1.0f;
    if (lean < -1.0f) lean = -1.0f;
    pitchAngle = asinf(lean);

    // Rate of turn about the panel normal, from the gyroscope.
    float gyroX, gyroY, gyroZ;
    mapAxes((float)gx, (float)gy, (float)gz, gyroX, gyroY, gyroZ);
    spin = gyroZ / MATRIX_IMU_GYRO_LSB_PER_DPS;

    // Movement: rises fast with any deviation from one g, decays slowly.
    float deviation = fabsf(gMagnitude - 1.0f);
    if (deviation > shakeLevel)
    {
        float attack = 1.0f - expf(-dt / MATRIX_SHAKE_ATTACK_S);
        shakeLevel += (deviation - shakeLevel) * attack;
    }
    else
    {
        shakeLevel *= expf(-dt / MATRIX_SHAKE_DECAY_S);
    }
    if (shakeLevel > 1.0f) shakeLevel = 1.0f;
    if (shakeLevel < 0.0f) shakeLevel = 0.0f;
}

bool Orientation::faceDown() const
{
    return sz >= MATRIX_FACE_DOWN_COS;
}

bool Orientation::heldSteady() const
{
    return shakeLevel < MATRIX_STEADY_SHAKE && fabsf(spin) < MATRIX_STEADY_SPIN_DPS;
}

void Orientation::rawCounts(int16_t &rawX, int16_t &rawY, int16_t &rawZ) const
{
    rawX = ax;
    rawY = ay;
    rawZ = az;
}
