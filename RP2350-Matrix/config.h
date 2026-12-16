#ifndef CONFIG_H
#define CONFIG_H

// Everything that is specific to the board, or that you might want to change
// to alter how the displays behave, lives here.
//
// Board: Waveshare RP2350-Matrix.  See README.md for the pinout used and how
// to check it against your own board.

// ---------------------------------------------------------------------------
// Panel geometry
// ---------------------------------------------------------------------------

#define GRID_WIDTH   (8)
#define GRID_HEIGHT  (8)
#define PIXEL_COUNT  (GRID_WIDTH * GRID_HEIGHT)

// ---------------------------------------------------------------------------
// LED wiring
// ---------------------------------------------------------------------------

// GPIO driving the matrix data line.
#define MATRIX_PIN (25)

// Order of the three colour bytes on the wire.  Waveshare's own demo for this
// board sends red first, so that is the default.  Most WS2812B parts want
// green first, and the part fitted here is not documented either way, so if
// red and green come out swapped on your board, set this to 0.
#define MATRIX_COLOUR_ORDER_RGB (1)

// The LEDs are wired in columns, not rows: the data line runs down the first
// column top to bottom, then down the next, and so on.  The official demo uses
// index = 8 * x + y, which is what MATRIX_COLUMN_MAJOR selects.
#define MATRIX_COLUMN_MAJOR (1)

// Set to 1 only if your board reverses alternate columns, which some matrix
// boards do so the data line can run as a snake.  This board does not.
#define MATRIX_SERPENTINE (0)

// ---------------------------------------------------------------------------
// Brightness and power
// ---------------------------------------------------------------------------

// Gamma correction for the LED output.  2.2 matches the standard sRGB curve
// and makes dim colours look right; 1.0 turns correction off.
#define MATRIX_GAMMA (2.2f)

// Starting brightness, 0..1.
#define MATRIX_DEFAULT_BRIGHTNESS (0.25f)

// Brightness used while the board is turned face down, so that parking it on
// the desk does not leave 64 LEDs glaring at the table.  This is a fraction of
// full output applied after the gamma curve, so at 0.01 a pixel at full value
// comes out at two or three counts.  Set it to 0 to turn the matrix off
// altogether while the board is face down.
#define MATRIX_FACE_DOWN_BRIGHTNESS (0.01f)

// Ceiling for the brightness adjustment, so the displays cannot be turned up
// into something the supply cannot deliver.
#define MATRIX_MAX_BRIGHTNESS (0.5f)

// The whole frame is dimmed to stay within this budget.  A WS2812 takes about
// 20mA per colour at full on, so 64 LEDs of full white would be 3.8A, against
// an on board regulator rated at 800mA and a USB port that may only give 500mA.
// Waveshare suggest a supply above 1A for full brightness.  Raise this only if
// you know the supply can take it.
#define MATRIX_CURRENT_BUDGET_MA (500.0f)

// ---------------------------------------------------------------------------
// IMU
// ---------------------------------------------------------------------------

#define MATRIX_IMU_I2C     (i2c1)
#define MATRIX_IMU_SDA     (6)
#define MATRIX_IMU_SCL     (7)
#define MATRIX_IMU_BAUD    (400 * 1000)

// The driver probes this first; 0x6B is what Waveshare's demos use.
#define MATRIX_IMU_ADDRESS (0x6B)

// Mapping from the sensor's own axes onto the screen axes.  The screen axes
// are measured looking at the LEDs: x to the right, y downwards, z out of the
// panel towards you.  For each screen axis, name the sensor axis that points
// along it (0 for the sensor's x, 1 for y, 2 for z) and whether it points the
// same way (+1) or the opposite way (-1).
//
// On this board the sensor is mounted square to the panel.  With the USB
// socket at the top and the LEDs facing you, the sensor's +x runs to the
// right and its +y runs up the panel, which is against screen y.  Its +z runs
// into the panel rather than out of the LED face, which is against screen z:
// that one was corrected against a real board, where the LEDs facing the
// ceiling read a full g the other way round from the first guess.
// Hence: x the same way, y and z opposite.
//
// The start up banner prints gravity in screen axes, which is the quickest way
// to check this.  Laid flat with the LEDs up it should read about
// (0.00, 0.00, -1.00); held upright with the USB socket at the top it should
// read about (0.00, 1.00, 0.00).
#define MATRIX_SCREEN_X_AXIS (0)
#define MATRIX_SCREEN_X_SIGN (1)
#define MATRIX_SCREEN_Y_AXIS (1)
#define MATRIX_SCREEN_Y_SIGN (-1)
#define MATRIX_SCREEN_Z_AXIS (2)
#define MATRIX_SCREEN_Z_SIGN (-1)

// Sensitivities, from the settings the driver programs into the QMI8658:
// plus or minus 4g and 512 degrees per second.  If Sensors/QMI8658.cpp is
// changed to a different range, change these to match.
#define MATRIX_IMU_ACCEL_LSB_PER_G   (8192.0f)
#define MATRIX_IMU_GYRO_LSB_PER_DPS  (64.0f)

// ---------------------------------------------------------------------------
// Orientation filtering
// ---------------------------------------------------------------------------

// Time constant of the low pass on the gravity direction.  Bigger is smoother
// but slower to follow a deliberate movement.
#define MATRIX_ORIENTATION_TAU_S (0.12f)

// The in-plane rotation is only meaningful while the panel is off horizontal.
// Below this much in-plane gravity the previous angle is kept instead, which
// stops the displays spinning wildly when the board is laid flat.
#define MATRIX_ROLL_VALID_RADIUS (0.20f)

// Panel normal pointing far enough towards the floor to count as face down.
#define MATRIX_FACE_DOWN_COS (0.6f)

// Movement level: how fast it reacts to movement, how slowly it fades, and
// what counts as still.
#define MATRIX_SHAKE_ATTACK_S (0.05f)
#define MATRIX_SHAKE_DECAY_S  (0.60f)
#define MATRIX_STEADY_SHAKE   (0.06f)
#define MATRIX_STEADY_SPIN_DPS (12.0f)

// ---------------------------------------------------------------------------
// Gestures
// ---------------------------------------------------------------------------

// Movement level that counts as a shake.
#define MATRIX_SHAKE_THRESHOLD (0.35f)

// Rotating the board in its own plane past this angle and holding it there
// changes display.  The angle is the same one the displays use, so holding
// well past what a display needs is what distinguishes the two.
#define MATRIX_TILT_HOLD_RADIANS    (0.87f)   // 50 degrees
#define MATRIX_TILT_RELEASE_RADIANS (0.44f)   // 25 degrees, for hysteresis
#define MATRIX_TILT_HOLD_MS         (900)

// Any turn faster than this is treated as a spin rather than a hold, so a
// flick of the wrist cannot change display by accident.
#define MATRIX_SPIN_INHIBIT_DPS (200.0f)

// Rotating only counts while the panel is off horizontal.  Laid on a desk,
// the in-plane angle means nothing.
#define MATRIX_TILT_VALID_PITCH (1.0f)        // about 57 degrees

// ---------------------------------------------------------------------------
// Frame rate
// ---------------------------------------------------------------------------

#define MATRIX_FRAME_MS (20)                  // 50 frames per second

// ---------------------------------------------------------------------------
// Display: horizon
// ---------------------------------------------------------------------------

#define MATRIX_SKY_COLOUR     (0x000820)      // deep blue
#define MATRIX_GROUND_COLOUR  (0x201000)      // brown
#define MATRIX_HORIZON_COLOUR (0x606060)      // the line itself
#define MATRIX_HORIZON_LEAN  (0.30f)          // how far the line shifts per radian

// Below this much in-plane gravity the board counts as flat and the direction
// of gravity within the panel is just noise.  Shared by every display that
// works in the plane of the panel.
#define MATRIX_PLANE_MIN_GRAVITY (0.15f)

// ---------------------------------------------------------------------------
// Display: level
// ---------------------------------------------------------------------------

#define MATRIX_LEVEL_TOLERANCE (0.12f)        // in-plane gravity for "level"
#define MATRIX_LEVEL_MIN_PITCH (0.35f)        // must be this flat to be level
#define MATRIX_LEVEL_TRAVEL    (3.0f)         // how far the bubble runs
#define MATRIX_LEVEL_FRAME     (0x101010)
#define MATRIX_LEVEL_OK        (0x00C000)
#define MATRIX_LEVEL_OFF       (0xC04000)

// ---------------------------------------------------------------------------
// Display: ball
// ---------------------------------------------------------------------------

#define MATRIX_BALL_ACCELERATION (90.0f)      // cells per second squared per g
#define MATRIX_BALL_DRAG_S       (1.20f)      // speed falls off with this
#define MATRIX_BALL_RESTITUTION  (0.55f)      // bounce
#define MATRIX_BALL_COLOUR       (0x00FF80)

// ---------------------------------------------------------------------------
// Display: sand
// ---------------------------------------------------------------------------

#define MATRIX_SAND_GRAINS  (26)
#define MATRIX_SAND_STEP_MS (55)
#define MATRIX_SAND_COLOUR  (0xC08000)

// A grain only slides sideways once gravity is this far off a panel axis, so
// that a pile does not creep sideways while the board is held upright.
#define MATRIX_SAND_AXIS_TOLERANCE (0.35f)

// ---------------------------------------------------------------------------
// Display: plasma
// ---------------------------------------------------------------------------

#define MATRIX_PLASMA_SPEED       (2.2f)      // radians per second
#define MATRIX_PLASMA_BASE_HUE    (0.55f)
#define MATRIX_PLASMA_HUE_SPREAD  (0.13f)

// ---------------------------------------------------------------------------
// Display: dial
// ---------------------------------------------------------------------------

#define MATRIX_DIAL_SPOKE_TOLERANCE (0.35f)   // radians either side of "up"
#define MATRIX_DIAL_SPOKE_GAIN      (0.6f)

// ---------------------------------------------------------------------------
// Display: life
// ---------------------------------------------------------------------------

#define MATRIX_LIFE_STEP_MS (160)
#define MATRIX_LIFE_DENSITY (35)              // per cent alive at reseed
#define MATRIX_LIFE_YOUNG   (0x00FF40)        // just born
#define MATRIX_LIFE_OLD     (0x004010)        // about to die of old age
#define MATRIX_LIFE_DEAD    (0x000000)
#define MATRIX_LIFE_MAX_AGE (12)              // steps to fade from young to old
#define MATRIX_LIFE_STALE_STEPS (4)           // unchanged steps before reseed

// ---------------------------------------------------------------------------
// Display: fire
// ---------------------------------------------------------------------------

#define MATRIX_FIRE_STEP_MS (70)
#define MATRIX_FIRE_SEED    (255)             // heat of the hottest row
#define MATRIX_FIRE_DECAY   (28)              // heat lost each row walked
#define MATRIX_FIRE_COOLING (40)              // extra random cooling

// Fire colours.  The hottest row is the one at the ground.  By default the
// embers there glow red and the colour runs through orange to yellow as the
// heat falls away going up.  Swapping the two hues gives the more usual fire
// palette, with the hot end yellow and the cooler end red.
#define MATRIX_FIRE_HUE_GROUND (0.02f)        // red, at the hottest row
#define MATRIX_FIRE_HUE_FLAME  (0.16f)        // yellow, at the coolest

#endif
