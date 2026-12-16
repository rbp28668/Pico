#ifndef QMI8658_H
#define QMI8658_H

#include <stdint.h>

class I2C;

#define QMI8658_PRIMARY_I2C   (0x6A)
#define QMI8658_SECONDARY_I2C (0x6B)

// Host stand-in for the real driver.  It reports whatever raw counts the test
// has put in it, so a pose can be pretended.  The counts are what the real
// part reports at rest: positive on whichever axis points up.
class QMI8658
{
public:
    struct XYZ
    {
        float x;
        float y;
        float z;
    };

    static int16_t rawAccel[3];
    static int16_t rawGyro[3];

    QMI8658(I2C *pI2C, uint8_t addr)
    {
        (void)pI2C;
        (void)addr;
    }

    void reset() {}
    void read() {}
    void angles(XYZ &xyz)
    {
        xyz.x = 0.0f;
        xyz.y = 0.0f;
        xyz.z = 0.0f;
    }

    uint16_t acc_x() { return (uint16_t)rawAccel[0]; }
    uint16_t acc_y() { return (uint16_t)rawAccel[1]; }
    uint16_t acc_z() { return (uint16_t)rawAccel[2]; }
    uint16_t gyro_x() { return (uint16_t)rawGyro[0]; }
    uint16_t gyro_y() { return (uint16_t)rawGyro[1]; }
    uint16_t gyro_z() { return (uint16_t)rawGyro[2]; }

    float accf_x() { return (float)rawAccel[0]; }
    float accf_y() { return (float)rawAccel[1]; }
    float accf_z() { return (float)rawAccel[2]; }
};

#endif
