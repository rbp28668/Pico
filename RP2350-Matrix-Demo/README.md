# RP2350-Matrix demo

Animations for the [Waveshare RP2350-Matrix](https://www.waveshare.com/wiki/RP2350-Matrix)
(an RP2350 with an 8x8 RGB LED matrix and a QMI8658 motion sensor). The board
cycles through six displays, and each one responds to how the board is
tilted or turned.

## Displays

The six displays are shown in this order. Each one starts with a row of white
dots along its top edge showing its number: one dot for display 1, two for
display 2, and so on.

| # | Display | What you see |
|---|---------|--------------|
| 1 | Level | A spirit-level bubble. Four dim dots mark the centre. |
| 2 | Sand | 24 rainbow-coloured grains that pour and pile up like an hourglass. |
| 3 | Marbles | Red, green and blue marbles with fading trails. |
| 4 | Water | A tank about half full of blue water, with paler foam on the surface. |
| 5 | Fire | Flickering flames: red-orange at the base, yellow above, fading to dark. |
| 6 | Plasma | A flowing, rainbow-coloured pattern. |

### How each display responds to the sensor

| Display | Tilting or turning the board | Shaking it |
|---------|------------------------------|------------|
| Level | The bubble floats to the raised edge; about 20° of tilt takes it to the edge. It is green when level, yellow at a slight tilt and red beyond about 9°. | No effect |
| Sand | Grains run downhill and settle into 45° slopes. They move faster the steeper the tilt, and stop when the board is flat. The grains stay where they are between visits. | Scatters the grains randomly |
| Marbles | The marbles roll downhill, bounce off the walls and knock into each other, slowing gradually. | Kicks them in random directions |
| Water | The surface stays level as the board turns. It lags slightly and sloshes back and forth when turned quickly. Sudden movements make ripples. Laid flat, the water spreads evenly across the whole panel. | A big splash and slosh |
| Fire | The flames always rise away from the ground, whichever way the board is turned. They are tallest when the board is upright and lowest when it is flat. | Flares up briefly |
| Plasma | The pattern drifts downhill, faster the steeper the tilt. Spinning the board flat in the hand moves the colours round the rainbow: one full turn is one full cycle. | Changes the size of the pattern and jumps the colours |

Plasma is the only display that uses the gyroscope (rotation rate). The others
all use the accelerometer: which way is down, and how steeply the board is
tilted.

If the board has been lying flat since it was switched on, it cannot tell which
edge is "down". Until it is tilted, Water and Fire assume the bottom edge of the
LED grid is down.

## Gestures

These work on every display.

| Gesture | Effect |
|---------|--------|
| Tap the LED face or the back of the board | Next display |
| Double tap (two taps within 0.4 seconds) | Previous display |
| Shake (four sharp jolts within a second) | Stir up the current display (see table above) |
| Lay face down for one second | Fade to sleep (LEDs off); pick it up to wake |
| Leave it alone | Move on to the next display every 30 seconds; a tap restarts the timer |

A single tap takes effect 0.4 seconds later, once it is clear no second tap is
coming. A tap only counts if the board was held still for a moment first, so
moving, tilting or shaking it will not change the display. Displays fade out
and in when they change.

### Tuning taps

Taps are detected by the motion sensor's own tap engine, which checks every
accelerometer sample. At start-up the serial output says
`Using the IMU's tap engine`. If the sensor does not respond to the set-up, it
says so and falls back to software detection. Set `TAP_SOURCE` in `config.h` to
`TapSource::Software` to use software detection anyway.

**Sensor tap engine.** Each tap it reports is printed, for example
`sensor tap: single on IMU Z axis, negative direction`. Only taps on the IMU Z
axis (through the LED face) change the display; others are printed with
`(ignored: not through the face)`. Set `SENSOR_TAP_Z_ONLY` to `false` to accept
taps on any axis.

| What happens | Setting to adjust in `config.h` |
|--------------|---------------------------------|
| Taps missed (nothing printed) | Lower `SENSOR_TAP_PEAK_G2` (the threshold is in g squared: the default 0.25 is about 0.5 g; 0.1, about 0.32 g, was too sensitive) |
| Display changes on its own | Raise `SENSOR_TAP_PEAK_G2` |
| Firm taps missed, light ones work | Raise `SENSOR_TAP_PEAK_SECONDS` or `SENSOR_TAP_QUIET` |
| Double taps seen as two single taps | Raise `SENSOR_TAP_DOUBLE_SECONDS` |
| Double taps not recognised when quick | Lower `SENSOR_TAP_QUIET_SECONDS` |

The engine's settings are described in section 10.2 of the QMI8658A datasheet
(`Sensors/QMI8658A_Datasheet_Rev_A.pdf`).

**Software detection.** The serial output prints every spike bigger than
`TAP_G` and what happened to it, for example
`tap-like spike: 0.41 g through the face, 0.10 g sideways, 10 ms: accepted`.

| Printed | Meaning | Setting to adjust in `config.h` |
|---------|---------|---------------------------------|
| Nothing when you tap | Tap smaller than `TAP_G` | Lower `TAP_G` |
| `ignored: sideways` | Too much movement across the face | Lower `TAP_Z_RATIO` |
| `ignored: board was moving` | Board not still just before | Raise `TAP_STILL_G` or lower `TAP_STILL_SECONDS` |
| `ignored: too long` | Lasted longer than a tap | Raise `TAP_MAX_SECONDS` or `TAP_END_G` |
| Display changes on its own | Small bumps counted as taps | Raise `TAP_G` |

## Building

Build in WSL as for the other projects in this repository:

```sh
wsl -e bash -lc 'cd /mnt/c/Projects/Pico && export PICO_SDK_PATH=$HOME/pico-sdk \
  && export CXXFLAGS="-include stdint.h" \
  && cmake -S RP2350-Matrix-Demo -B RP2350-Matrix-Demo/build -G Ninja \
  && cmake --build RP2350-Matrix-Demo/build'
```

Hold BOOT while plugging in the board, then copy
`build/RP2350MatrixDemo.uf2` onto the drive that appears.

## Checking the orientation settings

Waveshare documents the pins but not how the motion sensor's axes line up with
the LEDs, or the LEDs' colour order. Both are set in `config.h`. Every display
works relative to gravity, so the axis mapping is the only orientation setting.
Connect a serial terminal to the USB port to see the gravity reading once a
second.

The settings in `config.h` have all been checked on a real board, so these steps
should only be needed for a board that behaves differently.

1. **Colour order.** Set to `RGB`, which has been checked on a real board (the
   fire showed green tips with `GRB`). The Level bubble is green when the board
   is flat. If it looks red when flat, red and green are swapped: change
   `MATRIX_COLOUR_ORDER` to `GRB`.
2. **Face up.** Set to `-1`, which has been checked on a real board (the IMU's
   Z axis points into the LED face, so with `+1` the board fell asleep when
   face up). Lay the board flat, LEDs facing up. The serial output should show
   `z` near `+1.00`. If it shows `-1.00`, the board falls asleep after a second.
   Flip `PANEL_Z_SIGN`.
3. **Tilt.** On the Level display, lift one edge of the board. The bubble should
   move towards the raised edge.
   - If it moves to the lowered edge, flip the sign for that direction
     (`PANEL_X_SIGN` for left/right on the LEDs, `PANEL_Y_SIGN` for up/down).
   - If it moves at right angles to the way you tilted, swap `PANEL_X_AXIS`
     and `PANEL_Y_AXIS`, then repeat this step.

The gyroscope uses the same mapping, so it is then right too.

If the motion sensor cannot be found at start-up, the matrix shows a red cross
for two seconds. The displays then run as if the board were lying flat.

## Code layout

| File | Purpose |
|------|---------|
| `config.h` | Pins, colour order, axis mapping, brightness, timing and gesture tuning |
| `main.cpp` | Start-up and the 200 frames-per-second loop |
| `led_matrix.*` | Maps the canvas onto the LED string with gamma correction and a brightness limit |
| `../MatrixAnimations/` | The six displays (`display.hpp`, `displays.cpp`), the 8x8 pixel buffer, colour helpers and random numbers (`canvas.hpp`), and the motion readings the displays use (`motion_state.hpp`). Shared with other projects |
| `motion.*` | Smooths gravity, works out which way is down, and detects gestures |
| `display_manager.*` | Cycling, fades, gestures and sleep |

The LEDs are driven by the shared `LedStrings/neopixels` driver (PIO plus
DMA, double buffered, so sending a frame does not hold up the CPU). The motion
sensor is read with the shared `Sensors/QMI8658` and `PicoHardware/i2c` classes;
`Sensors/QMI8658` also provides the tap engine set-up (`enableTap()`, `readTap()`). Everything except `main.cpp` and `led_matrix.*` is
free of Pico SDK calls, so the display and gesture logic can be compiled and
tried out on a desktop machine.

Brightness is limited to `MAX_BRIGHTNESS` (40 out of 255) by default. All 64
LEDs at full white would draw more current than a USB port supplies.
