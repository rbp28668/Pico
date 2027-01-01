// The shared matrix animations, and the classes that help to run them.

#include <cmath>
#include <functional>
#include <limits>

#include "check.hpp"
#include "../MatrixAnimations/display.hpp"
#include "../MatrixAnimations/panel_levels.hpp"
#include "../MatrixAnimations/simulated_motion.hpp"
#include "../RP2350-Matrix-Demo/motion.hpp"

static const float DT = 0.02f;
static const int SIZE = Canvas::SIZE;

static bool same(const Canvas& a, const Canvas& b) {
    for (int row = 0; row < SIZE; ++row) {
        for (int col = 0; col < SIZE; ++col) {
            Rgb p = a.get(col, row), q = b.get(col, row);
            if (p.r != q.r || p.g != q.g || p.b != q.b) return false;
        }
    }
    return true;
}

static void testSimulatedMotion() {
    // Feed the made up acceleration to the real motion code: it should agree
    // about which way is down.
    bool agrees = true;
    for (float direction : {0.0f, 90.0f, 137.0f, 270.0f, 355.0f}) {
        for (float strength : {0.3f, 0.8f, 1.0f}) {
            SimulatedMotion simulated;
            simulated.setDirection(direction);
            simulated.setStrength(strength);
            Motion real;
            real.update(simulated.state().accel, Vec3(), 0.005f);
            const MotionState& s = simulated.state();
            const MotionState& r = real.state();
            float turn = remainderf(s.downAngle - r.downAngle, 2 * (float)M_PI);
            agrees = agrees && fabsf(s.downCol - r.downCol) < 1e-4f && fabsf(s.downRow - r.downRow) < 1e-4f &&
                     fabsf(s.tilt - r.tilt) < 1e-4f && fabsf(turn) < 1e-4f;
        }
    }
    check(agrees, "simulated motion agrees with the motion sensor code");

    SimulatedMotion m;
    check(m.state().downRow > 0.999f, "down is the bottom edge to start with");
    m.setDirection(90);
    check(m.state().downCol < -0.999f, "90 degrees is the left edge");

    m.setDirection(0);
    m.setTurnSpeed(45);
    for (int i = 0; i < 100; ++i) m.update(DT);
    check(m.state().downCol < -0.99f && m.state().gyro.z == 45, "turns at the speed set");

    int shakes = 0;
    m.setShakeInterval(2);
    for (int i = 0; i < 525; ++i) shakes += m.update(DT);   // 10.5 seconds
    check(shakes == 5, "shakes at the interval set");
    m.setShakeInterval(0);
    shakes = 0;
    for (int i = 0; i < 500; ++i) shakes += m.update(DT);
    check(shakes == 0, "0 turns shaking off");

    const float NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();
    m.setDirection(std::numeric_limits<float>::infinity());
    m.setStrength(NOT_A_NUMBER);
    m.setTurnSpeed(NOT_A_NUMBER);
    m.update(1);
    check(std::isfinite(m.state().downCol) && std::isfinite(m.state().downAngle), "nonsense settings are safe");
}

static void testPanelLevels() {
    Canvas white;
    white.clear(Rgb(255, 255, 255));

    PanelLevels levels(1e6f);
    levels.setBrightness(1);
    check(levels.apply(white).get(0, 0).r == 255, "full brightness");
    levels.setBrightness(0.5f);
    check(levels.apply(white).get(0, 0).r == 128, "half brightness");
    levels.setBrightness(0);
    check(levels.apply(white).get(0, 0).r == 0, "no brightness");

    PanelLevels limited(500);
    limited.setBrightness(1);
    Rgb c = limited.apply(white).get(0, 0);
    float current = SIZE * SIZE * (c.r + c.g + c.b) * 20 / 255.0f;
    check(current > 400 && current < 520, "all white is dimmed to the current limit: " + std::to_string((int)current) + " mA");

    Canvas one;
    one.set(2, 3, Rgb(255, 128, 0));
    Canvas out = limited.apply(one);
    check(out.get(2, 3).r == 255 && out.get(2, 3).g == 56 && out.get(3, 2).r == 0, "a few LEDs are not dimmed, and have gamma applied");
}

// Runs a display and returns where the average of a colour's weight is, as
// (column, row) from the centre.
static void average(Display& display, SimulatedMotion& motion, const std::function<float(Rgb)>& weight, float& x, float& y) {
    Canvas canvas;
    display.start();
    for (int i = 0; i < 400; ++i) display.frame(motion.state(), DT, canvas);
    float total = 0;
    x = y = 0;
    for (int i = 0; i < 50; ++i) {
        display.frame(motion.state(), DT, canvas);
        for (int row = 0; row < SIZE; ++row) {
            for (int col = 0; col < SIZE; ++col) {
                float w = weight(canvas.get(col, row));
                x += w * (col - 3.5f);
                y += w * (row - 3.5f);
                total += w;
            }
        }
    }
    if (total > 0) { x /= total; y /= total; }
}

static void testFalling(Display& display, const std::function<float(Rgb)>& weight) {
    const struct { float direction; int x, y; } EDGES[] = {{0, 0, 1}, {90, -1, 0}, {180, 0, -1}, {270, 1, 0}};
    bool ok = true;
    for (const auto& edge : EDGES) {
        SimulatedMotion motion;
        motion.setDirection(edge.direction);
        float x, y;
        average(display, motion, weight, x, y);
        ok = ok && x * edge.x + y * edge.y > 1;
    }
    check(ok, std::string(display.name()) + " goes to the bottom, left, top and right");
}

// Every display should keep moving, with either a steady turn or shakes.
static void testKeepsMoving(Display& display) {
    for (bool turning : {true, false}) {
        SimulatedMotion motion;
        if (turning) motion.setTurnSpeed(20);
        else motion.setShakeInterval(10);

        Canvas canvas, last;
        float still = 0, longest = 0;
        display.start();
        for (int i = 0; i < 120 / DT; ++i) {
            if (motion.update(DT)) display.shake();
            display.frame(motion.state(), DT, canvas);
            still = same(canvas, last) ? still + DT : 0;
            if (still > longest) longest = still;
            last = canvas;
        }
        check(longest < 10.5f, std::string(display.name()) + " keeps moving when " + (turning ? "turning" : "shaken") +
              ": still for up to " + std::to_string(longest).substr(0, 4) + " s");
    }
}

static void testLife() {
    // The same game drawn at each quarter turn.
    Canvas drawn[4];
    for (int i = 0; i < 4; ++i) {
        rng().reseed(99);
        LifeDisplay life;
        SimulatedMotion motion;
        motion.setDirection(i * 90.0f);
        life.start();
        for (int f = 0; f < 20; ++f) life.frame(motion.state(), DT, drawn[i]);
    }
    bool ok = true;
    for (int row = 0; row < SIZE; ++row) {
        for (int col = 0; col < SIZE; ++col) {
            uint8_t g = drawn[0].get(col, row).g;
            ok = ok && drawn[1].get(7 - row, col).g == g && drawn[2].get(7 - col, 7 - row).g == g && drawn[3].get(row, 7 - col).g == g;
        }
    }
    check(ok && !same(drawn[0], drawn[1]), "life turns with the direction");
}

int main() {
    testSimulatedMotion();
    testPanelLevels();

    LevelDisplay level;
    SandDisplay sand;
    MarbleDisplay marbles;
    WaterDisplay water;
    FireDisplay fire;
    PlasmaDisplay plasma;
    LifeDisplay life;

    auto brightness = [](Rgb c) { return (float)(c.r + c.g + c.b); };
    testFalling(sand, brightness);
    testFalling(marbles, brightness);
    testFalling(water, brightness);
    // The base of the fire is red, and the flames above it yellow.
    testFalling(fire, [](Rgb c) { return c.r > 200 && c.g < 90 ? 1.0f : 0.0f; });

    for (Display* d : {(Display*)&sand, (Display*)&marbles, (Display*)&water, (Display*)&fire, (Display*)&plasma, (Display*)&life}) {
        testKeepsMoving(*d);
    }
    testLife();

    // The bubble floats up.
    SimulatedMotion flat;
    flat.setStrength(0);
    Canvas canvas;
    level.frame(flat.state(), DT, canvas);
    check(canvas.get(3, 3).g > 100 && canvas.get(3, 3).r < 50, "level is green in the middle when flat");
    flat.setStrength(1);
    level.frame(flat.state(), DT, canvas);
    check(canvas.get(3, 0).r > 100 && canvas.get(3, 3).r == 0, "level's bubble floats to the top when upright");

    return summary();
}
