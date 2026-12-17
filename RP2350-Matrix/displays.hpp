#ifndef DISPLAYS_HPP
#define DISPLAYS_HPP

#include "display.hpp"

/// @brief Airspeed style attitude indicator.  The horizon stays level with the
/// real one, so rolling the board rolls the horizon and tipping the board
/// swaps sky for ground.
class HorizonDisplay : public Display
{
public:
    const char *name() const override { return "horizon"; }
    void update(Matrix &matrix, const Orientation &orientation,
                uint32_t elapsed_ms) override;
};

/// @brief Spirit level.  A bubble runs away from the low side of the board and
/// the whole grid turns green when the board is flat.
class LevelDisplay : public Display
{
public:
    const char *name() const override { return "level"; }
    void update(Matrix &matrix, const Orientation &orientation,
                uint32_t elapsed_ms) override;
};

/// @brief A ball that rolls under gravity and bounces off the edges, leaving a
/// fading trail.  Tilt the board to roll it around.
class BallDisplay : public Display
{
    static const int TRAIL = 8;

    float x, y;             // position in grid coordinates
    float vx, vy;           // cells per second
    float trailX[TRAIL];    // newest first
    float trailY[TRAIL];

public:
    BallDisplay();
    const char *name() const override { return "ball"; }
    void start(Matrix &matrix, const Orientation &orientation) override;
    void update(Matrix &matrix, const Orientation &orientation,
                uint32_t elapsed_ms) override;
};

/// @brief A handful of sand that falls in whichever direction is currently
/// down and piles up.  Turn the board over and the pile runs to the new
/// bottom corner.
class SandDisplay : public Display
{
    uint8_t cells[PIXEL_COUNT];
    uint32_t accumulator;

    void step(const Orientation &orientation);

public:
    SandDisplay();
    const char *name() const override { return "sand"; }
    void start(Matrix &matrix, const Orientation &orientation) override;
    void update(Matrix &matrix, const Orientation &orientation,
                uint32_t elapsed_ms) override;
};

/// @brief Colour bands that flow in the direction gravity points, so the
/// pattern pours towards whichever edge is lowest.
class PlasmaDisplay : public Display
{
    float phase;

public:
    PlasmaDisplay();
    const char *name() const override { return "plasma"; }
    void update(Matrix &matrix, const Orientation &orientation,
                uint32_t elapsed_ms) override;
};

/// @brief A hue wheel with a marker showing which way is up.  Turning the
/// board turns the wheel.
class DialDisplay : public Display
{
public:
    const char *name() const override { return "dial"; }
    void update(Matrix &matrix, const Orientation &orientation,
                uint32_t elapsed_ms) override;
};

/// @brief Conway's life on a lattice that is turned by the board, so the whole
/// colony rotates with your wrist.  Shake to reseed.
class LifeDisplay : public Display
{
    uint8_t cells[PIXEL_COUNT];
    uint8_t age[PIXEL_COUNT];
    uint32_t accumulator;
    int staleSteps;         // generations with no change, before reseeding

    void reseed();
    int neighbourCount(int x, int y) const;

public:
    LifeDisplay();
    const char *name() const override { return "life"; }
    void start(Matrix &matrix, const Orientation &orientation) override;
    void update(Matrix &matrix, const Orientation &orientation,
                uint32_t elapsed_ms) override;
};

/// @brief Fire that always burns away from the ground, whichever way the
/// ground happens to be.
class FireDisplay : public Display
{
    uint8_t heat[PIXEL_COUNT];
    uint32_t accumulator;

    void step();

public:
    FireDisplay();
    const char *name() const override { return "fire"; }
    void start(Matrix &matrix, const Orientation &orientation) override;
    void update(Matrix &matrix, const Orientation &orientation,
                uint32_t elapsed_ms) override;
};

#endif
