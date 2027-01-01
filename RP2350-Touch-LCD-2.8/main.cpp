#include <ctype.h>
#include <stdint.h>
#include "../PicoHardware/i2c.h"
#include "../PicoHardware/spi.h"
#include "../Displays/GFX_Canvas.h"
#include "../Displays/ST_LCD/ST7789T3_pico.h"
#include "../Sensors/QMI8658.h"
#include "../Sensors/CST328.h"
#include "lcd_brightness.h"
#include "battery.h"
#include "horizon_display.h"
#include "SensorFusion/SensorFusion.h"
#include "main.h"

void show_colours(ST7789T3_pico &display);
void show_imu(Battery &battery, QMI8658 &imu, ST7789T3_pico &display);
void draw(Battery &battery, CST328 &touch, ST7789T3_pico &display);
void set_brightness(Battery &battery, CST328 &touch, LcdBrightness &brightness, ST7789T3_pico &display);
void horizon(Battery &battery, I2C &i2c, ST7789T3_pico &display);

uint16_t canvas_buffer[240 * 320];
GFXcanvas16 canvas(canvas_buffer, 240, 320);

void showBar(TFTDisplay &display, int value, int y)
{
    int bar = (120 * value) / (16 * 8192); // scale summed reading to pixels
    if (bar > 0)
    {
        display.fillRect(120, y, bar, 10, 0);
        display.fillRect(120 + bar, y, 120 - bar, 10, 0xF81F);
        display.fillRect(0, y, 120, 10, 0xF81F);
    }
    else
    {
        display.fillRect(120 + bar, y, -bar, 10, 0xFFFF);
        display.fillRect(0, y, 120 + bar, 10, 0xF81F);
        display.fillRect(120, y, 120, 10, 0xF81F);
    }
}

// Wait for the battery button to be released.
void wait_released(Battery &battery)
{
    while (!battery.get_key_level())
        ;
}

int main(int argc, char **argv)
{

    // Pinouts

    // I2S sound
    const uint8_t I2S_BCK = 2;
    const uint8_t I2S_LRCK = 3;
    const uint8_t I2s_DIN = 4;

    // RTC
    const uint8_t RTC_INT = 5;

    // SDA/SCL for device I2C - shared
    const uint8_t DEV_SDA = 6;
    const uint8_t DEV_SCL = 7;

    // IMU
    const uint8_t IMU_INT1 = 8;
    const uint8_t LCD_INT2 = 9;

    // LCD
    const uint8_t LCD_SCK = 10;  // SPI
    const uint8_t LCD_MOSI = 11; // SPI
    const uint8_t LCD_MISO = 12; // SPI
    const uint8_t LCD_CS = 13;   // LCD chip select
    const uint8_t LCD_D_C = 14;  // Data / Command
    const uint8_t LCD_RST = 15;  // Reset
    const uint8_t LCD_BL = 16;   // Backlight

    // Touchpad
    const uint8_t TP_RST = 17; // touchpad reset
    const uint8_t TP_INT = 18; // touchpad interrupt

    // SD Card
    const uint8_t SD_SCK = 19;
    const uint8_t SD_CMD = 20;
    const uint8_t SD_D0 = 21;
    const uint8_t SD_D1 = 22;
    const uint8_t SD_D2 = 23;
    const uint8_t SD_D3 = 24;

    // I2d Addresses
    const uint8_t QMI8658_DEVICE_ADDR = QMI8658_SECONDARY_I2C; // IMU
    const uint8_t PCF85063_DEVICE_ADDR = 0x51;                 // RTC

    HardwareSPI spi(spi1, LCD_MISO, LCD_SCK, LCD_MOSI, 25000000); // Run SPI at 25MHz
    spi.setDedicated(LCD_CS);

    ST7789T3_pico display(&spi, LCD_CS, LCD_D_C, LCD_RST);
    display.fillScreen(GFX::color565(GFX::CYAN));

    LcdBrightness backlight(LCD_BL);
    backlight.set(100);

    I2C i2c(i2c1, DEV_SDA, DEV_SCL, 400 * 1000); // fast enough to read every IMU sample
    QMI8658 imu(&i2c, QMI8658_DEVICE_ADDR);
    imu.reset();

    CST328 touch(&i2c, TP_RST, TP_INT, 0, 240, 320); // no rotation,

    Battery battery; // not using battery but want to read the switch

    display.setTextColor(GFX::color565(GFX::BLACK));

    show_colours(display);
    while (true)
    {
        show_imu(battery, imu, display);
        draw(battery, touch, display);
        set_brightness(battery, touch, backlight, display);
        horizon(battery, i2c, display);
        imu.reset(); // horizon uses its own IMU settings
    }
    return 0;
}

void show_colours(ST7789T3_pico &display)
{
    display.fillScreen(0xF800);
    display.setCursor(10, 30);
    display.print("RED");
    sleep_ms(1000);

    display.fillScreen(0x07E0); // GREEN 0x07E0
    display.setCursor(10, 30);
    display.print("GREEN");
    sleep_ms(1000);

    display.fillScreen(0x001F); // BLUE 0x001F
    display.setCursor(10, 30);
    display.print("BLUE");
    sleep_ms(1000);
}
void show_imu(Battery &battery, QMI8658 &imu, ST7789T3_pico &display)
{
    display.fillScreen(0xF81F); // magenta 0xF81F : GFX::color565(GFX::MAGENTA)
    display.setTextColor(GFX::color565(GFX::BLACK));

    while (battery.get_key_level())
    {

        int acc_x = 0, acc_y = 0, acc_z = 0;
        int gyro_x = 0, gyro_y = 0, gyro_z = 0;

        for (int i = 0; i < 16; ++i)
        {
            imu.read();
            acc_x += (int16_t)imu.acc_x();
            acc_y += (int16_t)imu.acc_y();
            acc_z += (int16_t)imu.acc_z();
            gyro_x += (int16_t)imu.gyro_x();
            gyro_y += (int16_t)imu.gyro_y();
            gyro_z += (int16_t)imu.gyro_z();
        }

        display.fillRect(0, 20, 240, 40, 0xF81F);
        display.setCursor(10, 30);
        display.print(acc_x);
        display.setCursor(80, 30);
        display.print(acc_y);
        display.setCursor(150, 30);
        display.print(acc_z);

        display.setCursor(10, 50);
        display.print(gyro_x);
        display.setCursor(80, 50);
        display.print(gyro_y);
        display.setCursor(150, 50);
        display.print(gyro_z);

        int y = 60;
        showBar(display, acc_x, y);
        y += 15;
        showBar(display, acc_y, y);
        y += 15;
        showBar(display, acc_z, y);
        y += 40;

        showBar(display, gyro_x, y);
        y += 15;
        showBar(display, gyro_y, y);
        y += 15;
        showBar(display, gyro_z, y);

        sleep_ms(100);
    }
    wait_released(battery);
}

void draw(Battery &battery, CST328 &touch, ST7789T3_pico &display)
{
    display.fillScreen(0xFFFF); // GFX::color565(GFX::WHITE)
    while (battery.get_key_level())
    {
        touch.read();
        while (!touch.read_data_done)
            ;
        CST328::Data data;
        touch.get_touch_data(&data);
        int size = 2 * data.points;

        for (int i = 0; i < data.points; ++i)
        {
            display.fillRect(data.coords[i].x, data.coords[i].y, size, size, data.coords[i].pressure);
        }
    }
    wait_released(battery);
}

void set_brightness(Battery &battery, CST328 &touch, LcdBrightness &brightness, ST7789T3_pico &display)
{
    display.fillScreen(0xFFFF); // GFX::color565(GFX::WHITE)
    while (battery.get_key_level())
    {
        touch.read();
        while (!touch.read_data_done)
            ;
        CST328::Data data;
        touch.get_touch_data(&data);
        if (data.points > 0)
        {
            int pct = (data.coords[0].y * 100) / 320; // y coordinate to percentage
            brightness.set(pct);
        }
    }
    wait_released(battery);
}

class Hal : public sf::HalInterface
{

    I2C *_i2c;

public:
    Hal(I2C *i2c) : _i2c(i2c) {}

    virtual bool writeRegister(uint8_t devAddr, uint8_t reg, uint8_t value)
    {
        // Register and value must go in a single I2C write.
        uint8_t buffer[2] = {reg, value};
        return _i2c->write(devAddr, buffer, 2, false) == 2;
    }

    virtual bool readRegister(uint8_t devAddr, uint8_t reg, uint8_t *value)
    {
        return burstRead(devAddr, reg, value, 1);
    }

    virtual bool burstRead(uint8_t devAddr, uint8_t startReg,
                           uint8_t *buffer, uint8_t length)
    {
        if (_i2c->write(devAddr, &startReg, 1, true) != 1)
            return false;
        return _i2c->read(devAddr, buffer, length, false) == length;
    }

    // Monotonic millisecond timestamp
    virtual uint32_t millis()
    {
        uint64_t t = time_us_64();
        return t / 1000;
    }
};

// Settings for the horizon on this board. It is used standing upright, like an
// instrument panel, with the viewer looking forward through the screen.
sf::Config horizon_config()
{
    sf::Config cfg;

    // The sensor's x axis points down the screen, y to the left and z out of the
    // back (forward). This rotates those to x forward, y right, z down.
    const float HALF_SQRT2 = 0.70710678f;
    cfg.mountingRotation = sf::Quaternion(0, HALF_SQRT2, 0, HALF_SQRT2);

    // A rate at which every sample can be read and processed.
    cfg.accelOdr = sf::AccelODR::Hz224;
    cfg.gyroOdr = sf::GyroODR::Hz224;
    cfg.lpfMode = sf::LPFMode::BW_13_37;
    cfg.calibrationSamples = 224; // 1 second

    // There is no GPS or airspeed, so the velocity estimate can't be used.
    cfg.mekf.centripetalCompensation = false;

    // Allow for hand movement, which is much larger than the sensor's own noise.
    cfg.mekf.accelNoiseDensity = 0.05f;
    return cfg;
}

void horizon(Battery &battery, I2C &i2c, ST7789T3_pico &display)
{
    const float RAD_TO_DEG = 57.29578f;

    display.fillScreen(0x001F); // Blue
    display.setTextColor(GFX::color565(GFX::WHITE));
    display.setCursor(10, 30);

    // Static as the filter is too big for the stack. init() restarts it each time.
    static Hal hal(&i2c);
    static sf::SensorFusion sf(hal, QMI8658_SECONDARY_I2C);

    if (!sf.init(horizon_config()))
    {
        display.print("IMU not found");
        while (battery.get_key_level())
            ;
        wait_released(battery);
        return;
    }

    display.print("Hold still...");
    while (sf.isCalibrating() && battery.get_key_level())
    {
        sf.processImu();
    }

    GFX &disp = canvas;
    disp.setTextColor(GFX::color565(GFX::WHITE));

    while (battery.get_key_level())
    {
        // TODO -  airspeed
        // TODO - GPS
        // TODO - baro
        sf::Vec3 att = sf.output().euler; // roll, pitch, yaw

        draw_artificial_horizon(att.y, att.x, disp);
        disp.setCursor(10, 30);
        disp.print(att.x * RAD_TO_DEG);
        disp.setCursor(80, 30);
        disp.print(att.y * RAD_TO_DEG);
        disp.setCursor(150, 30);
        disp.print(att.z * RAD_TO_DEG);

        display.setAddrWindow(0, 0, 239, 319);
        display.pushColors(canvas_buffer, 240 * 320);

        // Sending a frame takes about 50ms, so keep up with the IMU meanwhile.
        do
        {
            sf.processImu();
        } while (display.isPushing());
        display.closeAddrWindow();
    }
    wait_released(battery);
}
