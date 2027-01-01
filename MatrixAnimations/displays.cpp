#include "display.hpp"

#include <math.h>

namespace {

constexpr float PI = 3.14159265f;
constexpr float CENTRE = (Canvas::SIZE - 1) * 0.5f;   // 3.5

float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// Wraps an angle difference into the range -pi to pi.
float wrapAngle(float a) {
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    return a;
}

} // namespace

Rng& rng() {
    static Rng instance;
    return instance;
}

// =================================================================== Level

void LevelDisplay::frame(const MotionState& m, float, Canvas& c) {
    c.clear();

    // Markers round the centre so that "level" has something to aim at.
    const Rgb marker(25, 25, 25);
    c.set(2, 2, marker);
    c.set(5, 2, marker);
    c.set(2, 5, marker);
    c.set(5, 5, marker);

    // The bubble floats uphill: the opposite way to down. About 20 degrees
    // of tilt takes it to the edge.
    const float GAIN = 10.0f;
    float bc = CENTRE + clampf(-m.downCol * GAIN, -CENTRE, CENTRE);
    float br = CENTRE + clampf(-m.downRow * GAIN, -CENTRE, CENTRE);

    // Green when level, through yellow to red as the tilt grows.
    float degrees = asinf(clampf(m.tilt, 0, 1)) * 180.0f / PI;
    float t = clampf((degrees - 1.0f) / 8.0f, 0, 1);
    Rgb colour = t < 0.5f ? blend(Rgb(0, 255, 40), Rgb(255, 200, 0), t * 2)
                          : blend(Rgb(255, 200, 0), Rgb(255, 20, 0), t * 2 - 1);

    for (int row = 0; row < Canvas::SIZE; ++row) {
        for (int col = 0; col < Canvas::SIZE; ++col) {
            float d = hypotf(col - bc, row - br);
            float k = clampf(1.6f - d, 0, 1);
            if (k > 0) c.add(col, row, scale(colour, k));
        }
    }
}

// ==================================================================== Sand

void SandDisplay::start() {
    if (!started) {
        scatter();
        started = true;
    }
}

void SandDisplay::scatter() {
    for (auto& row : occupied) for (auto& cell : row) cell = false;
    for (int i = 0; i < GRAINS; ++i) {
        int col, row;
        do {
            col = rng().below(Canvas::SIZE);
            row = rng().below(Canvas::SIZE);
        } while (occupied[row][col]);
        occupied[row][col] = true;
        grains[i] = {col, row, hsv((float)i / GRAINS * 0.85f, 0.9f, 1.0f)};
    }
}

void SandDisplay::shake() {
    scatter();
}

void SandDisplay::step(float downCol, float downRow) {
    // The eight neighbouring directions, anticlockwise from +column in
    // canvas terms (row grows downwards).
    static const int DIRS[8][2] = {
        {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
    int k = (int)lroundf(atan2f(downRow, downCol) / (PI / 4));
    k = (k % 8 + 8) % 8;

    // Move the lowest grains first so that a column falls as one.
    int order[GRAINS];
    float depth[GRAINS];
    for (int i = 0; i < GRAINS; ++i) {
        order[i] = i;
        depth[i] = grains[i].col * downCol + grains[i].row * downRow;
    }
    for (int i = 1; i < GRAINS; ++i) {
        int v = order[i];
        int j = i - 1;
        while (j >= 0 && depth[order[j]] < depth[v]) {
            order[j + 1] = order[j];
            --j;
        }
        order[j + 1] = v;
    }

    for (int n = 0; n < GRAINS; ++n) {
        Grain& g = grains[order[n]];
        // Straight down first, then the two diagonals in random order, so
        // piles settle into slopes.
        int side = rng().below(2) ? 1 : 7;
        int tries[3] = {k, (k + side) % 8, (k + 8 - side) % 8};
        for (int dir : tries) {
            int nc = g.col + DIRS[dir][0];
            int nr = g.row + DIRS[dir][1];
            if (Canvas::inside(nc, nr) && !occupied[nr][nc]) {
                occupied[g.row][g.col] = false;
                occupied[nr][nc] = true;
                g.col = nc;
                g.row = nr;
                break;
            }
        }
    }
}

void SandDisplay::frame(const MotionState& m, float dt, Canvas& c) {
    // Grains stay put when the board is flat, and pour faster the steeper
    // it is held.
    if (m.tilt > 0.2f) {
        float interval = clampf(0.08f / m.tilt, 0.03f, 0.4f);
        stepTimer += dt;
        while (stepTimer >= interval) {
            stepTimer -= interval;
            step(m.downCol, m.downRow);
        }
    } else {
        stepTimer = 0;
    }

    c.clear();
    for (const Grain& g : grains) c.set(g.col, g.row, g.colour);
}

// ================================================================= Marbles

void MarbleDisplay::start() {
    static const Rgb COLOURS[MARBLES] = {
        Rgb(255, 40, 20), Rgb(30, 255, 60), Rgb(40, 80, 255)};
    for (int i = 0; i < MARBLES; ++i) {
        marbles[i] = {1.5f + i * 2.0f, 1.5f + i * 2.0f, 0, 0, COLOURS[i]};
    }
    trails.clear();
}

void MarbleDisplay::shake() {
    for (Marble& b : marbles) {
        b.vCol += rng().range(-20, 20);
        b.vRow += rng().range(-20, 20);
    }
}

void MarbleDisplay::frame(const MotionState& m, float dt, Canvas& c) {
    const float GRAVITY = 40.0f;      // pixels per second squared per g
    const float FRICTION = 0.6f;      // fraction of speed lost per second
    const float WALL_BOUNCE = 0.6f;
    const float MAX = Canvas::SIZE - 1;

    for (Marble& b : marbles) {
        b.vCol += m.downCol * GRAVITY * dt;
        b.vRow += m.downRow * GRAVITY * dt;
        b.vCol *= 1 - FRICTION * dt;
        b.vRow *= 1 - FRICTION * dt;
        b.col += b.vCol * dt;
        b.row += b.vRow * dt;

        if (b.col < 0)   { b.col = 0;   b.vCol = -b.vCol * WALL_BOUNCE; }
        if (b.col > MAX) { b.col = MAX; b.vCol = -b.vCol * WALL_BOUNCE; }
        if (b.row < 0)   { b.row = 0;   b.vRow = -b.vRow * WALL_BOUNCE; }
        if (b.row > MAX) { b.row = MAX; b.vRow = -b.vRow * WALL_BOUNCE; }
    }

    // Marbles are one pixel across. Equal masses: swap the parts of their
    // velocities along the line between them, losing a little energy.
    for (int i = 0; i < MARBLES; ++i) {
        for (int j = i + 1; j < MARBLES; ++j) {
            Marble& a = marbles[i];
            Marble& b = marbles[j];
            float dc = b.col - a.col;
            float dr = b.row - a.row;
            float d = sqrtf(dc * dc + dr * dr);
            if (d >= 1.0f) continue;
            if (d < 1e-4f) { dc = 1; dr = 0; d = 1e-4f; }
            float nc = dc / d;
            float nr = dr / d;

            float push = (1.0f - d) * 0.5f;
            a.col -= nc * push; a.row -= nr * push;
            b.col += nc * push; b.row += nr * push;

            float closing = (a.vCol - b.vCol) * nc + (a.vRow - b.vRow) * nr;
            if (closing > 0) {
                float impulse = closing * 0.9f;
                a.vCol -= impulse * nc; a.vRow -= impulse * nr;
                b.vCol += impulse * nc; b.vRow += impulse * nr;
            }
        }
    }

    trails.fade(expf(-dt / 0.12f));
    for (const Marble& b : marbles) trails.splat(b.col, b.row, b.colour);
    c = trails;
}

// =================================================================== Water

void WaterDisplay::start() {
    primed = false;
    angleRate = 0;
    wave = 0;
}

void WaterDisplay::shake() {
    wave = 1.5f;
    angleRate += rng().range(-8, 8);
}

void WaterDisplay::frame(const MotionState& m, float dt, Canvas& c) {
    if (!primed) {
        angle = m.downAngle;
        primed = true;
    }

    // The surface follows gravity through a lightly damped spring, so it
    // overshoots and sloshes when the board is turned quickly.
    const float STIFFNESS = 60.0f;
    const float DAMPING = 5.0f;
    float error = wrapAngle(m.downAngle - angle);
    angleRate += (STIFFNESS * error - DAMPING * angleRate) * dt;
    angle = wrapAngle(angle + angleRate * dt);

    // Jolts raise ripples, which then die away.
    float jx = m.accel.x - m.gravity.x;
    float jy = m.accel.y - m.gravity.y;
    float jolt = sqrtf(jx * jx + jy * jy);
    wave = fmaxf(wave * expf(-dt / 0.8f), fminf(1.5f, jolt * 1.5f));
    phase = fmodf(phase + dt * 7.0f, 2 * PI);   // keep small so sinf stays accurate

    float dc = cosf(angle), dr = sinf(angle);    // down
    float tc = -dr, tr = dc;                     // along the surface

    // Fill the deepest 45% of the LEDs: find the depth that separates them.
    const int CELLS = Canvas::SIZE * Canvas::SIZE;
    const int WET = CELLS * 45 / 100;
    float depths[CELLS];
    for (int i = 0; i < CELLS; ++i) {
        float pc = (i % Canvas::SIZE) - CENTRE;
        float pr = (i / Canvas::SIZE) - CENTRE;
        depths[i] = pc * dc + pr * dr;
    }
    float sorted[CELLS];
    for (int i = 0; i < CELLS; ++i) {
        float v = depths[i];
        int j = i - 1;
        while (j >= 0 && sorted[j] < v) { sorted[j + 1] = sorted[j]; --j; }
        sorted[j + 1] = v;
    }
    float level = (sorted[WET - 1] + sorted[WET]) * 0.5f;

    // Nearly flat, the water spreads evenly across the whole panel.
    float flat = clampf((0.35f - m.tilt) / 0.25f, 0, 1);

    const Rgb DEEP(0, 20, 150);
    const Rgb SHALLOW(0, 120, 220);
    const Rgb FOAM(150, 220, 255);
    for (int i = 0; i < CELLS; ++i) {
        int col = i % Canvas::SIZE;
        int row = i / Canvas::SIZE;
        float pc = col - CENTRE;
        float pr = row - CENTRE;
        float ripple = wave * sinf((pc * tc + pr * tr) * 1.3f + phase);

        float below = depths[i] - level + ripple;   // >0 means under water
        float cover = clampf(below + 0.5f, 0, 1);
        Rgb tilted = blend(SHALLOW, DEEP, clampf(below / 4.0f, 0, 1));
        if (below > -0.5f && below < 0.7f) tilted = blend(tilted, FOAM, 0.35f);
        tilted = scale(tilted, cover);

        Rgb spread = scale(SHALLOW, 0.35f + 0.15f * ripple / 1.5f);
        c.set(col, row, blend(tilted, spread, flat));
    }
}

// ==================================================================== Fire

void FireDisplay::start() {
    for (auto& row : heat) for (auto& h : row) h = 0;
    stepTimer = 0;
    flare = 0;
}

void FireDisplay::shake() {
    flare = 0.8f;
}

void FireDisplay::step(float strength) {
    // Heat rises: each cell takes a blur of the cells below it.
    for (int r = GRID - 1; r > 0; --r) {
        for (int col = 0; col < GRID; ++col) {
            int left = col > 0 ? col - 1 : col;
            int right = col < GRID - 1 ? col + 1 : col;
            float h = (heat[r - 1][left] + 2 * heat[r - 1][col] + heat[r - 1][right]) * 0.25f;
            h -= rng().range(0, 0.3f * (1.5f - strength));
            heat[r][col] = clampf(h, 0, 1);
        }
    }
    // New sparks along the bottom.
    for (int col = 0; col < GRID; ++col) {
        float spark = rng().range(0.3f, 1.0f) * strength + flare;
        heat[0][col] = clampf(heat[0][col] * 0.5f + spark * 0.6f, 0, 1);
    }
}

float FireDisplay::sample(float col, float row) const {
    if (col < 0 || row < 0 || col > GRID - 1 || row > GRID - 1) return 0;
    int c0 = (int)col, r0 = (int)row;
    int c1 = c0 < GRID - 1 ? c0 + 1 : c0;
    int r1 = r0 < GRID - 1 ? r0 + 1 : r0;
    float fc = col - c0, fr = row - r0;
    float top = heat[r1][c0] * (1 - fc) + heat[r1][c1] * fc;
    float bottom = heat[r0][c0] * (1 - fc) + heat[r0][c1] * fc;
    return bottom * (1 - fr) + top * fr;
}

void FireDisplay::frame(const MotionState& m, float dt, Canvas& c) {
    // Flat on the table the fire is low; held upright it roars.
    float strength = 0.45f + 0.55f * clampf(m.tilt, 0, 1);

    stepTimer += dt;
    while (stepTimer >= 1.0f / 30) {
        stepTimer -= 1.0f / 30;
        step(strength);
    }
    flare *= expf(-dt / 0.4f);

    // Draw the grid rotated so its bottom row is towards the ground.
    float dc = cosf(m.downAngle), dr = sinf(m.downAngle);
    float rightC = dr, rightR = -dc;          // down turned a quarter turn
    const float mid = (GRID - 1) * 0.5f;
    for (int row = 0; row < Canvas::SIZE; ++row) {
        for (int col = 0; col < Canvas::SIZE; ++col) {
            float pc = col - CENTRE, pr = row - CENTRE;
            float gc = mid + pc * rightC + pr * rightR;
            float gr = mid - (pc * dc + pr * dr);
            float h = sample(gc, gr);
            // Red-orange at the hot base, yellow in the cooler flames above,
            // fading to dark at the tips.
            const Rgb RED(255, 40, 0), ORANGE(255, 110, 0), YELLOW(255, 210, 0);
            Rgb colour;
            if (h < 0.2f)       colour = scale(YELLOW, h / 0.2f);
            else if (h < 0.55f) colour = blend(YELLOW, ORANGE, (h - 0.2f) / 0.35f);
            else                colour = blend(ORANGE, RED, clampf((h - 0.55f) / 0.35f, 0, 1));
            c.set(col, row, colour);
        }
    }
}

// ================================================================== Plasma

void PlasmaDisplay::shake() {
    zoom = rng().range(0.4f, 1.1f);
    hueShift += 0.5f;
}

void PlasmaDisplay::frame(const MotionState& m, float dt, Canvas& c) {
    // The pattern drifts downhill, faster the steeper the tilt. The drifting
    // terms all repeat every 10 pi / zoom pixels and the time terms every
    // 20 pi, so wrapping at those lengths keeps the numbers small (and the
    // sines accurate) without a visible jump.
    const float drift = 10 * PI / zoom;
    offsetCol = fmodf(offsetCol + m.downCol * dt * 4.0f, drift);
    offsetRow = fmodf(offsetRow + m.downRow * dt * 4.0f, drift);
    time = fmodf(time + dt * 1.2f, 20 * PI);

    // One full turn of the board takes the colours once round the wheel.
    hueShift += m.gyro.z * dt / 360.0f + dt * 0.02f;
    hueShift -= floorf(hueShift);

    for (int row = 0; row < Canvas::SIZE; ++row) {
        for (int col = 0; col < Canvas::SIZE; ++col) {
            float x = (col - offsetCol) * zoom;
            float y = (row - offsetRow) * zoom;
            // The ripple term stays centred on the panel rather than drifting.
            float rc = (col - CENTRE) * zoom;
            float rr = (row - CENTRE) * zoom;
            float v = sinf(x + time)
                    + sinf(y * 0.8f + time * 0.7f)
                    + sinf((x + y) * 0.6f + time * 1.3f)
                    + sinf(sqrtf(rc * rc + rr * rr + 1.0f) * 1.2f - time);
            float brightness = 0.55f + 0.45f * sinf(v * 1.6f);
            c.set(col, row, hsv(v / 8.0f + hueShift, 1.0f, brightness));
        }
    }
}

// ==================================================================== Life

void LifeDisplay::start() {
    reseed();
}

void LifeDisplay::shake() {
    reseed();
}

void LifeDisplay::reseed() {
    const float DENSITY = 0.35f;
    for (auto& row : alive) for (auto& cell : row) cell = rng().unit() < DENSITY;
    for (auto& row : age) for (auto& a : row) a = 0;
    stepTimer = 0;
    staleSteps = 0;
}

int LifeDisplay::neighbours(int col, int row) const {
    int count = 0;
    for (int dr = -1; dr <= 1; ++dr) {
        for (int dc = -1; dc <= 1; ++dc) {
            if (dc == 0 && dr == 0) continue;
            count += alive[(row + dr + SIZE) % SIZE][(col + dc + SIZE) % SIZE];
        }
    }
    return count;
}

void LifeDisplay::step() {
    bool next[SIZE][SIZE];
    int population = 0;
    bool changed = false;

    for (int row = 0; row < SIZE; ++row) {
        for (int col = 0; col < SIZE; ++col) {
            int n = neighbours(col, row);
            bool was = alive[row][col];
            bool now = n == 3 || (was && n == 2);
            next[row][col] = now;
            population += now;
            changed |= now != was;
        }
    }

    for (int row = 0; row < SIZE; ++row) {
        for (int col = 0; col < SIZE; ++col) {
            bool survived = alive[row][col] && next[row][col];
            if (!survived) age[row][col] = 0;
            else if (age[row][col] < 255) ++age[row][col];
            alive[row][col] = next[row][col];
        }
    }

    // Leave the last picture up for a moment before starting again.
    const int STALE_STEPS = 4;
    if (population > 0 && changed) staleSteps = 0;
    else if (++staleSteps >= STALE_STEPS) reseed();
}

void LifeDisplay::frame(const MotionState& m, float dt, Canvas& c) {
    const float STEP_SECONDS = 0.16f;
    stepTimer += dt;
    while (stepTimer >= STEP_SECONDS) {
        stepTimer -= STEP_SECONDS;
        step();
    }

    const Rgb YOUNG(0, 255, 64);
    const Rgb OLD(0, 64, 16);
    const float OLD_AGE = 12;       // steps to fade from young to old

    // Quarter turns clockwise from upright.
    int turns = (int)lroundf(m.downAngle / (PI / 2)) - 1;
    turns = (turns % 4 + 4) % 4;
    const int LAST = SIZE - 1;
    for (int row = 0; row < SIZE; ++row) {
        for (int col = 0; col < SIZE; ++col) {
            Rgb colour;
            if (alive[row][col]) colour = blend(YOUNG, OLD, clampf(age[row][col] / OLD_AGE, 0, 1));
            switch (turns) {
                case 0:  c.set(col, row, colour); break;
                case 1:  c.set(LAST - row, col, colour); break;
                case 2:  c.set(LAST - col, LAST - row, colour); break;
                default: c.set(row, LAST - col, colour); break;
            }
        }
    }
}
