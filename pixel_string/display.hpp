#ifndef LED_DISPLAY_HPP
#define LED_DISPLAY_HPP

#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include "../LedStrings/neopixels.h"
#include <cstdint>

class LedDisplay {

    static constexpr unsigned int LED_PIN = 15;
    static constexpr unsigned int LENGTH = 50;

    Neopixels neopixels;
    uint32_t colours[LENGTH];
    unsigned long tick;
 
    // HSV colour space for current colour
    float h,s,v;

    bool chase;    // true if we run a chaser light through th string
    bool rainbow;  // true if we shift colours through the string
    float delta_v;
    bool sparkle;

    void shiftOut(){
        for(int i=LENGTH-1; i>=1; --i) colours[i] = colours[i-1];
    }

    void shiftIn(){
        for(int i=0;i<LENGTH-1;++i) colours[i] = colours[i+1];
    }

    public:
    LedDisplay();

    inline void setChase(bool chase) {this->chase = chase;}
    inline void setRainbow(bool rainbow) {this->rainbow = rainbow;}
    inline void setSparkle(bool sparkle) {this->sparkle = sparkle;}
    inline void setHueChange(float dv) {
        if(dv < 0) dv = 0; 
        if(dv > 0.5f) dv = 0.5f; 
        this->delta_v = dv;
    }

    void setHSV(float hue, float sat, float val){
        if(hue < 0.0f) hue = 0.0f;
        if(hue > 1.0f) hue = 1.0f;
        if(sat < 0.0f) sat = 0.0f;
        if(sat > 1.0f) sat = 1.0f;
        if(val < 0.0f) val = 0.0f;
        if(val > 1.0f) val = 1.0f;
        this->h = hue;
        this->s = sat;
        this->v = val;
    }

    void update();

    void redraw();
    
};

#endif