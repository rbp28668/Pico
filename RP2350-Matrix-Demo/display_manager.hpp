// Chooses which display is showing: cycles through them on a timer, moves
// on or back when the board is tapped, passes shakes to the current
// display, fades between displays and sleeps while face down.
// No Pico SDK dependencies, so this compiles on a desktop machine too.

#pragma once

#include "../MatrixAnimations/display.hpp"
#include "motion.hpp"

class DisplayManager {
public:
    DisplayManager(Display* const* displays, int count);

    // Advance by dt seconds and draw the current display into canvas.
    void frame(const MotionState& motion, Gesture gesture, float dt, Canvas& canvas);

    // Overall level to show the canvas at, 0 to 1 (fades and sleep).
    float level() const { return fade * awake; }

    int current() const { return index; }
    const char* currentName() const { return displays[index]->name(); }

private:
    void change(int step);
    void drawIndexDots(const MotionState& motion, Canvas& canvas) const;

    Display* const* displays;
    int count;
    int index = 0;
    int pending = 0;

    enum class Phase { Showing, FadingOut, FadingIn };
    Phase phase = Phase::FadingIn;
    float fade = 0;          // 0 to 1, for changing display
    float awake = 1;         // 0 to 1, for face-down sleep
    float cycleTimer = 0;
    float dotsTimer = 0;
    bool started = false;
};
