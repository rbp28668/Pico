// Interface for one of the animations shown on the matrix, and the
// animations themselves.
// No Pico SDK dependencies, so this compiles on a desktop machine too.
//
// To use them: add ../MatrixAnimations/displays.cpp to the executable, seed
// rng(), then each frame pass a MotionState to the current display and send
// the canvas it draws to the LEDs. The project does any gamma correction and
// brightness limiting.

#pragma once

#include "canvas.hpp"
#include "motion_state.hpp"

class Display {
public:
    virtual ~Display() = default;

    virtual const char* name() const = 0;

    // Called each time the display becomes the current one.
    virtual void start() {}

    // Advance the animation by dt seconds and draw it.
    virtual void frame(const MotionState& motion, float dt, Canvas& canvas) = 0;

    // The board has been shaken while this display is showing.
    virtual void shake() {}
};

// Spirit level: a bubble that drifts to the raised side. Also the quickest
// way to check a project's motion sensor axis settings.
class LevelDisplay : public Display {
public:
    const char* name() const override { return "level"; }
    void frame(const MotionState& motion, float dt, Canvas& canvas) override;
};

// Coloured grains that pour downhill and pile up, like an hourglass.
class SandDisplay : public Display {
public:
    const char* name() const override { return "sand"; }
    void start() override;
    void frame(const MotionState& motion, float dt, Canvas& canvas) override;
    void shake() override;

private:
    static constexpr int GRAINS = 24;
    struct Grain { int col, row; Rgb colour; };
    Grain grains[GRAINS];
    bool occupied[Canvas::SIZE][Canvas::SIZE];
    float stepTimer = 0;
    bool started = false;
    void scatter();
    void step(float downCol, float downRow);
};

// Marbles that roll with tilt, bounce off the walls and each other, and
// leave fading trails.
class MarbleDisplay : public Display {
public:
    const char* name() const override { return "marbles"; }
    void start() override;
    void frame(const MotionState& motion, float dt, Canvas& canvas) override;
    void shake() override;

private:
    static constexpr int MARBLES = 3;
    struct Marble { float col, row, vCol, vRow; Rgb colour; };
    Marble marbles[MARBLES];
    Canvas trails;
};

// A tank half full of water. The surface stays level as the board turns,
// and sloshes when it is moved quickly.
class WaterDisplay : public Display {
public:
    const char* name() const override { return "water"; }
    void start() override;
    void frame(const MotionState& motion, float dt, Canvas& canvas) override;
    void shake() override;

private:
    bool primed = false;
    float angle = 1.5707963f;   // direction of down the water is following
    float angleRate = 0;
    float wave = 0;             // ripple height, pixels
    float phase = 0;
};

// Flames that always rise away from the ground, whichever way up the
// board is held. Tilting further from flat makes them burn higher.
class FireDisplay : public Display {
public:
    const char* name() const override { return "fire"; }
    void start() override;
    void frame(const MotionState& motion, float dt, Canvas& canvas) override;
    void shake() override;

private:
    // The simulation grid is larger than the panel so that it still covers
    // every LED when it is drawn rotated.
    static constexpr int GRID = 12;
    float heat[GRID][GRID];      // [row][col], row 0 is the bottom
    float stepTimer = 0;
    float flare = 0;
    void step(float strength);
    float sample(float col, float row) const;
};

// Flowing colour pattern. It drifts downhill as the board is tilted, and
// spinning the board turns the colours round the colour wheel.
class PlasmaDisplay : public Display {
public:
    const char* name() const override { return "plasma"; }
    void frame(const MotionState& motion, float dt, Canvas& canvas) override;
    void shake() override;

private:
    float offsetCol = 0;
    float offsetRow = 0;
    float time = 0;
    float hueShift = 0;
    float zoom = 0.7f;
};

// Conway's Game of Life, with the edges joined up. Cells fade as they age,
// and it starts again when everything dies or stops changing. The picture is
// drawn with its bottom row towards the ground, to the nearest quarter turn.
class LifeDisplay : public Display {
public:
    const char* name() const override { return "life"; }
    void start() override;
    void frame(const MotionState& motion, float dt, Canvas& canvas) override;
    void shake() override;

private:
    static constexpr int SIZE = Canvas::SIZE;
    bool alive[SIZE][SIZE];
    uint8_t age[SIZE][SIZE];     // steps since birth
    float stepTimer = 0;
    int staleSteps = 0;
    void reseed();
    void step();
    int neighbours(int col, int row) const;
};
