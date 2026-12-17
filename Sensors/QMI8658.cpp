//#include "QMI8658.h"
#include "QMI8658.h"
#include <math.h>
#include <stdio.h>

QMI8658::QMI8658(I2C *pI2C, uint8_t addr) : pI2C(pI2C),
                                            addr(addr)
{

    uint8_t id = 0;

    uint8_t reg = (uint8_t)QMI8658_WHO_AM_I;
    pI2C->write(addr, &reg,1,true );
    pI2C->read(addr, &id, 1, false);
    if (0x05 != id)
    {
        printf("QMI8658 not found!\r\n");
        return;
    }

    reset();
}

void QMI8658::reset()
{
    write((uint8_t)QMI8658_RESET, 0xb0); // Software reset
    sleep_ms(15);                                           // Data sheet saays wait 15mS
    write((uint8_t)QMI8658_CTRL1,0x40); // CTRL1 Serial auto-increment, little endian, int 1 & 2 hi-z, high seed osc enabled.
    write((uint8_t)QMI8658_CTRL7,0x03); // CTRL7 Accelerometer and gyro enabled.
    write((uint8_t)QMI8658_CTRL2,0x95); // CTRL2 1001 1001 - accel self test + 4g,  250Hz Output data rate (ODRP)
    write((uint8_t)QMI8658_CTRL3,0xd5); // CTRL3 1101 1001 - gyro self test +  512dps,  250Hz ODR
    sleep_ms(100);
}

void QMI8658::read()
{
    uint8_t status;
    read(QMI8658_STATUS0, &status, 1);
    if (status & 0x03)
    {
        read((uint8_t)QMI8658_AX_L, (uint8_t *)data, 12);
    }
    else
        printf("QMI8658 read data fail!");
}

void QMI8658::angles(QMI8658::XYZ &xyz)
{
    float mask = accf_x() / sqrt((accf_y() * accf_y() + accf_z() * accf_z()));
    xyz.x = atan(mask) * 57.29578f; // 180/π=57.29578
    mask = accf_y() / sqrt((accf_x() * accf_x() + accf_z() * accf_z()));
    xyz.y = atan(mask) * 57.29578f; // 180/π=57.29578
    mask = sqrt((accf_x() * accf_x() + accf_y() * accf_y())) / accf_z();
    xyz.z = atan(mask) * 57.29578f; // 180/π=57.29578
}

// ---------------------------------------------------------------------------
// Tap detection engine (datasheet section 10, CTRL9 protocol in 5.10).

namespace {
    const uint8_t CTRL9_CMD_ACK = 0x00;
    const uint8_t CTRL9_CMD_CONFIGURE_TAP = 0x0C;
    const uint8_t CTRL8_HANDSHAKE_STATUSINT = 0x80; // poll STATUSINT.bit7, not INT1
    const uint8_t CTRL8_TAP_EN = 0x01;
    const uint8_t STATUSINT_CMD_DONE = 0x80;
    const uint8_t STATUS1_TAP = 0x02;

    uint8_t toByte(float v) {
        if (v < 0) return 0;
        if (v > 255) return 255;
        return (uint8_t)(v + 0.5f);
    }

    uint16_t toWord(float v) {
        if (v < 0) return 0;
        if (v > 65535) return 65535;
        return (uint16_t)(v + 0.5f);
    }
}

QMI8658::TapConfig QMI8658::makeTapConfig(float odrHz, float peakWindowS, float tapWindowS,
                                          float dTapWindowS, float alpha, float gamma,
                                          float peakThrG2, float quietThr, uint8_t priority)
{
    TapConfig c;
    c.peakWindow = toByte(peakWindowS * odrHz);
    c.priority = priority & 0x07;
    c.tapWindow = toWord(tapWindowS * odrHz);
    c.dTapWindow = toWord(dTapWindowS * odrHz);
    c.alpha = toByte(alpha * 128);
    c.gamma = toByte(gamma * 128);
    c.peakMagThr = toWord(peakThrG2 * 1024);
    c.udmThr = toWord(quietThr * 1024);
    return c;
}

bool QMI8658::ctrl9Command(uint8_t command)
{
    write((uint8_t)QMI8658_CTRL9, command);

    // Wait for the sensor to report the command done, then acknowledge it
    // and wait for the done flag to clear.
    uint8_t status = 0;
    int waited = 0;
    for (;;) {
        read((uint8_t)QMI8658_STATUSINT, &status, 1);
        if (status & STATUSINT_CMD_DONE) break;
        if (++waited > 100) {
            write((uint8_t)QMI8658_CTRL9, CTRL9_CMD_ACK);   // leave the protocol idle
            return false;
        }
        sleep_ms(1);
    }

    write((uint8_t)QMI8658_CTRL9, CTRL9_CMD_ACK);
    waited = 0;
    for (;;) {
        read((uint8_t)QMI8658_STATUSINT, &status, 1);
        if (!(status & STATUSINT_CMD_DONE)) return true;
        if (++waited > 100) return false;
        sleep_ms(1);
    }
}

bool QMI8658::enableTap(const TapConfig& config)
{
    // The engine must be configured with the sensors switched off.
    uint8_t ctrl7 = 0;
    read((uint8_t)QMI8658_CTRL7, &ctrl7, 1);
    write((uint8_t)QMI8658_CTRL7, 0x00);

    uint8_t ctrl8 = 0;
    read((uint8_t)QMI8658_CTRL8, &ctrl8, 1);
    ctrl8 = (uint8_t)((ctrl8 | CTRL8_HANDSHAKE_STATUSINT) & ~CTRL8_TAP_EN);
    write((uint8_t)QMI8658_CTRL8, ctrl8);

    // First parameter set (Table 36).
    write((uint8_t)QMI8658_CATL1_L, config.peakWindow);
    write((uint8_t)QMI8658_CATL1_H, config.priority);
    write((uint8_t)QMI8658_CATL2_L, (uint8_t)(config.tapWindow & 0xFF));
    write((uint8_t)QMI8658_CATL2_H, (uint8_t)(config.tapWindow >> 8));
    write((uint8_t)QMI8658_CATL3_L, (uint8_t)(config.dTapWindow & 0xFF));
    write((uint8_t)QMI8658_CATL3_H, (uint8_t)(config.dTapWindow >> 8));
    write((uint8_t)QMI8658_CATL4_L, 0x00);
    write((uint8_t)QMI8658_CATL4_H, 0x01);
    bool ok = ctrl9Command(CTRL9_CMD_CONFIGURE_TAP);

    // Second parameter set.
    if (ok) {
        write((uint8_t)QMI8658_CATL1_L, config.alpha);
        write((uint8_t)QMI8658_CATL1_H, config.gamma);
        write((uint8_t)QMI8658_CATL2_L, (uint8_t)(config.peakMagThr & 0xFF));
        write((uint8_t)QMI8658_CATL2_H, (uint8_t)(config.peakMagThr >> 8));
        write((uint8_t)QMI8658_CATL3_L, (uint8_t)(config.udmThr & 0xFF));
        write((uint8_t)QMI8658_CATL3_H, (uint8_t)(config.udmThr >> 8));
        write((uint8_t)QMI8658_CATL4_L, 0x00);
        write((uint8_t)QMI8658_CATL4_H, 0x02);
        ok = ctrl9Command(CTRL9_CMD_CONFIGURE_TAP);
    }

    if (ok) write((uint8_t)QMI8658_CTRL8, (uint8_t)(ctrl8 | CTRL8_TAP_EN));
    write((uint8_t)QMI8658_CTRL7, ctrl7);   // sensors back on as they were
    return ok;
}

void QMI8658::disableTap()
{
    uint8_t ctrl8 = 0;
    read((uint8_t)QMI8658_CTRL8, &ctrl8, 1);
    write((uint8_t)QMI8658_CTRL8, (uint8_t)(ctrl8 & ~CTRL8_TAP_EN));
}

bool QMI8658::readTap(TapEvent& event)
{
    uint8_t status1 = 0;
    read((uint8_t)QMI8658_STATUS1, &status1, 1);
    if (!(status1 & STATUS1_TAP)) return false;

    uint8_t tap = 0;
    read((uint8_t)QMI8658_TAP_STATUS, &tap, 1);
    event.taps = tap & 0x03;
    event.axis = (tap >> 4) & 0x03;
    event.negative = (tap & 0x80) != 0;
    return event.taps == 1 || event.taps == 2;
}
