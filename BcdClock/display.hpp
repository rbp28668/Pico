#ifndef BCD_DISPLAY_HPP
#define BCD_DISPLAY_HPP

#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include "../LedStrings/neopixels.h"
#include <cstdint>

class BcdDisplay {

    static constexpr unsigned int LED_PIN = 7;
    static constexpr unsigned int LENGTH = 30;

    Neopixels neopixels;

    uint32_t colours[LENGTH];
    time_t lastTime;

    // HSV colour space for digits
    float dh,ds,dv;

    // HSV colour space for colon
    float ch,cs,cv;

    bool autoBrightness = false;
    float brightness = 0.0f;

    int setDigit(int idx, int digit, bool up);

    public:
    BcdDisplay();

    void update(time_t t);

    void setDigitColour(uint32_t rgb);
    void setColonColour(uint32_t rgb);
    
    void setDigitColour(float h, float s, float v);
    void setColonColour(float h, float s, float v);
    
    void setBrightness(float v);

    void setNotify1(uint32_t rgb);
    void setNotify2(uint32_t rgb);
    
    void setAutoBrightness(bool on);
    void setLightLevel(uint32_t light);

    void redraw();
    
};

#endif