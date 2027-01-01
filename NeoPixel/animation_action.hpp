#ifndef ANIMATION_ACTION_HPP
#define ANIMATION_ACTION_HPP

#include "neopixel.hpp"
#include "../MatrixAnimations/display.hpp"
#include "../MatrixAnimations/panel_levels.hpp"
#include "../MatrixAnimations/simulated_motion.hpp"

/// @brief Runs the shared matrix animations (fire, sand etc.) on the grid.
/// There's no motion sensor so which way is down etc. is set by command.
/// All on core 1, apart from find().
class AnimationAction: public Action {
    public:
    /// @brief Settings that can be changed while an animation is running.
    enum class Setting { DIRECTION, STRENGTH, TURN, SHAKE_INTERVAL, BRIGHTNESS };

    private:
    static const uint32_t FRAME_US = 20000;         // 50 frames per second, if it can keep up
    static const uint32_t REPORT_US = 10000000;     // how often to print the frame time
    static constexpr float CURRENT_LIMIT_MA = 4000; // the grid has its own 5A supply. Use about 500 for USB

    NeopixelGrid* grid;
    Display* display;
    SimulatedMotion motion;
    PanelLevels levels;
    Canvas canvas;

    uint32_t lastFrame;     // us
    uint32_t lastReport;
    uint32_t worstFrame;    // longest time taken to draw a frame since last report

    public:
    AnimationAction();

    /// @brief Finds an animation by name.
    /// @return its index, for params[0] of the start command, or -1 if there isn't one.
    static int find(const char* name);

    virtual bool everyTick() { return true; } // has its own timing
    virtual void tick();
    virtual void start(NeopixelGrid* grid, Command* cmd);
    void set(Setting setting, float value);
    void shake();
};

#endif
