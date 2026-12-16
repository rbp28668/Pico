#include "display_manager.hpp"
#include "config.h"

#include <math.h>

DisplayManager::DisplayManager(Display* const* list, int size)
    : displays(list), count(size) {}

void DisplayManager::change(int step) {
    int from = phase == Phase::FadingOut ? pending : index;
    pending = ((from + step) % count + count) % count;
    phase = Phase::FadingOut;
}

void DisplayManager::frame(const MotionState& m, Gesture gesture, float dt, Canvas& canvas) {
    if (!started) {
        displays[index]->start();
        dotsTimer = config::INDEX_DOTS_SECONDS;
        started = true;
    }

    // Sleep while face down; wake when picked up again.
    const float WAKE_SECONDS = 0.5f;
    awake += (m.faceDown ? -dt : dt) / WAKE_SECONDS;
    awake = awake < 0 ? 0 : (awake > 1 ? 1 : awake);

    switch (gesture) {
        case Gesture::TwistClockwise:     change(+1); break;
        case Gesture::TwistAnticlockwise: change(-1); break;
        case Gesture::Shake:              displays[index]->shake(); break;
        default: break;
    }

    // The cycle timer restarts after every change, so a display chosen by
    // hand stays for the full period. It does not run while asleep.
    if (!m.faceDown && phase == Phase::Showing) {
        cycleTimer += dt;
        if (config::AUTO_CYCLE_SECONDS > 0 && cycleTimer >= config::AUTO_CYCLE_SECONDS) {
            change(+1);
        }
    }

    switch (phase) {
        case Phase::FadingOut:
            fade -= dt / config::FADE_SECONDS;
            if (fade <= 0) {
                fade = 0;
                index = pending;
                displays[index]->start();
                phase = Phase::FadingIn;
                cycleTimer = 0;
                dotsTimer = config::INDEX_DOTS_SECONDS;
            }
            break;
        case Phase::FadingIn:
            fade += dt / config::FADE_SECONDS;
            if (fade >= 1) {
                fade = 1;
                phase = Phase::Showing;
            }
            break;
        case Phase::Showing:
            break;
    }

    if (awake <= 0) {
        canvas.clear();
        return;
    }

    displays[index]->frame(m, dt, canvas);

    if (dotsTimer > 0) {
        dotsTimer -= dt;
        drawIndexDots(m, canvas);
    }
}

// Shows which display this is as a row of white dots along whichever edge
// is currently at the top.
void DisplayManager::drawIndexDots(const MotionState& m, Canvas& canvas) const {
    const int N = Canvas::SIZE;
    int dots = index + 1 < N ? index + 1 : N;
    int first = (N - dots) / 2;

    // Which way is down, to the nearest quarter turn: 0 is +column,
    // 1 is +row, 2 is -column, 3 is -row.
    int side = (int)lroundf(m.downAngle / 1.5707963f);
    side = (side % 4 + 4) % 4;

    const Rgb white(255, 255, 255);
    for (int i = first; i < first + dots; ++i) {
        switch (side) {
            case 0: canvas.set(0, i, white); break;        // top edge is column 0
            case 1: canvas.set(i, 0, white); break;        // top edge is row 0
            case 2: canvas.set(N - 1, i, white); break;
            default: canvas.set(i, N - 1, white); break;
        }
    }
}
