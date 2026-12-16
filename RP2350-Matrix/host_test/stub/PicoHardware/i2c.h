#ifndef I2C_H
#define I2C_H

#include <stddef.h>
#include <stdint.h>

// Host stand-in for the I2C wrapper.  Any read answers with the QMI8658
// identity byte, so the code under test believes the IMU is fitted.
class I2C
{
public:
    I2C() {}

    I2C(const void *instance, int sda, int scl, int bps = 100 * 1000)
    {
        (void)instance;
        (void)sda;
        (void)scl;
        (void)bps;
    }

    int read(uint8_t addr, uint8_t *dst, size_t len, bool nostop)
    {
        (void)addr;
        (void)nostop;
        for (size_t i = 0; i < len; ++i)
        {
            dst[i] = 0x05;      // the QMI8658 identity byte
        }
        return (int)len;
    }

    int write(uint8_t addr, const uint8_t *src, size_t len, bool nostop)
    {
        (void)addr;
        (void)src;
        (void)nostop;
        return (int)len;
    }
};

#endif
