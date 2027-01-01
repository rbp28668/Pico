#include <stdio.h>
#include <string.h>

#include "animation_action.hpp"

static FireDisplay fire;
static PlasmaDisplay plasma;
static SandDisplay sand;
static MarbleDisplay marbles;
static WaterDisplay water;
static LifeDisplay life;

static Display* const displays[] = { &fire, &plasma, &sand, &marbles, &water, &life };
static const int DISPLAY_COUNT = sizeof(displays) / sizeof(displays[0]);

AnimationAction::AnimationAction()
: grid(0)
, display(0)
, levels(CURRENT_LIMIT_MA)
, lastFrame(0)
, lastReport(0)
, worstFrame(0)
{}

int AnimationAction::find(const char* name){
    for(int i=0; i<DISPLAY_COUNT; ++i){
        if(strcmp(displays[i]->name(), name) == 0) return i;
    }
    return -1;
}

void AnimationAction::start(NeopixelGrid* grid, Command* cmd){
    int index = cmd->params[0];
    if(index < 0 || index >= DISPLAY_COUNT) return;

    this->grid = grid;
    lastFrame = time_us_32();
    lastReport = lastFrame;
    worstFrame = 0;

    rng().reseed(lastFrame); // started by hand, so the time is random enough
    display = displays[index];
    display->start();
}

void AnimationAction::tick(){
    if(!display) return;

    uint32_t now = time_us_32();
    uint32_t elapsed = now - lastFrame;
    if(elapsed < FRAME_US) return;
    lastFrame = now;

    // Limit the step so that a delay doesn't make things jump.
    float dt = elapsed < 100000 ? elapsed * 1e-6f : 0.1f;
    if(motion.update(dt)) display->shake();
    display->frame(motion.state(), dt, canvas);

    Canvas out = levels.apply(canvas);
    for(int y=0; y<GRID_HEIGHT; ++y){
        for(int x=0; x<GRID_WIDTH; ++x){
            Rgb c = out.get(x, y);
            grid->setPixel(y * GRID_WIDTH + x, (c.r << 16) | (c.g << 8) | c.b, 0);
        }
    }

    uint32_t taken = time_us_32() - now;
    if(taken > worstFrame) worstFrame = taken;
    grid->send();

    if(now - lastReport >= REPORT_US){
        printf("%s: up to %lu us to draw a frame\n", display->name(), (unsigned long)worstFrame);
        lastReport = now;
        worstFrame = 0;
    }
}

void AnimationAction::set(Setting setting, float value){
    switch(setting){
        case Setting::DIRECTION:        motion.setDirection(value); break;
        case Setting::STRENGTH:         motion.setStrength(value); break;
        case Setting::TURN:             motion.setTurnSpeed(value); break;
        case Setting::SHAKE_INTERVAL:   motion.setShakeInterval(value); break;
        case Setting::BRIGHTNESS:       levels.setBrightness(value); break;
    }
}

void AnimationAction::shake(){
    if(display) display->shake();
}
