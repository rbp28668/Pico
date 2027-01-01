#ifndef NEOPIXEL_HPP
#define NEOPIXEL_HPP


#include "pico/stdlib.h"
#include "pico/util/queue.h"
#include "../LedStrings/neopixels.h"

#define GRID_WIDTH (8)
#define GRID_HEIGHT (8)
#define PIXEL_COUNT (GRID_WIDTH * GRID_HEIGHT)
#define SCALE (10000.0f)  // for sending floats via ints


    // With input in top left and words on silk screen in normal orientation
    // layout of pixels is:
    // 0  1  2  3  4  5  6  7
    // 8  9  10 11 12 13 14 15
    // 16 17 18 19 20 21 22 23
    // ...
    // 56 57 58 59 60 61 62 63

class NeopixelGrid;

struct Command{
    uint16_t code;
    int32_t params[8];
};

/// @brief interface for animated patterns.
class Action{
    public:
    virtual void tick() = 0;
    virtual void start(NeopixelGrid* grid, Command* cmd) = 0;
    virtual bool everyTick() { return false; } // true to ignore the cycle time
};

/// @brief Holds normalised coordinates of a pixel
class Coordinate {
    public:
    float x;    // normalised to range -1 .. 1
    float y;    // normalised to range -1 .. 1
    float r;    // normalised to range 0 .. 1.414  (in the corners, 1 at edge)
    float theta; // -PI to +PI
};

class NeopixelGrid {

    Neopixels leds;

    uint cycle_time; // for animation etc.
    uint cycle;
    Action* currentAction;
    queue_t commandQueue;
    Coordinate coordinates[PIXEL_COUNT];

    void initialiseCoordinates();

    void sendRippleCmd(uint16_t code, float hue, float hue2, float value, float increment, float count, uint8_t white );

    public:
    NeopixelGrid();
    void send();
    void set(uint32_t rgb, uint8_t white);  // whole grid
    void setPixel(int idx, uint32_t rgb, uint8_t white);  // single pixel
    
    void tick(); // to run commands, animate etc.

    const Coordinate& coordinate(int idx) { return coordinates[idx];}
    bool run(Command* cmd); // true if accepted to run.

    void setAsync(uint32_t rgb, uint8_t white);
    void rateAsync(unsigned int rate);
    void colourChangeAsync(float value, float increment, uint8_t white);
    void rippleAsync(float hue, float hue2, float value, float increment, float count, uint8_t white);
    void spokesAsync(float hue, float hue2, float value, float increment, float count, uint8_t white);
    void horizontalAsync(float hue, float hue2, float value, float increment, float count, uint8_t white);
    void verticalAsync(float hue, float hue2, float value, float increment, float count, uint8_t white);
    void sparkleAsync();

    // For the shared matrix animations, see AnimationAction.
    void animateAsync(int animation);
    void animationSettingAsync(int setting, float value);
    void animationShakeAsync();
};


#endif