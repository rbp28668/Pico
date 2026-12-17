# RP2350-Matrix demo

Animations for the [Waveshare RP2350-Matrix](https://www.waveshare.com/wiki/RP2350-Matrix)
(an RP2350 with an 8x8 RGB LED matrix and a QMI8658 motion sensor). The board
cycles through six displays, and each one responds to how the board is
tilted or turned.

## Displays

| # | Name | What it does | Tilt / turn | Shake |
|---|------|--------------|-------------|-------|
| 1 | Level | Spirit-level bubble; green when level, red when tilted | Bubble floats to the raised side | — |
| 2 | Sand | 24 coloured grains that pour and pile up | Grains run downhill, faster when steeper | Scatter the grains |
| 3 | Marbles | Three marbles with fading trails | Roll downhill, bounce off walls and each other | Kick them |
| 4 | Water | Tank half full of water | Surface stays level and sloshes; spreads out when flat | Splash |
| 5 | Fire | Flickering flames | Always rise away from the ground; taller when upright | Flare up |
| 6 | Plasma | Flowing colour pattern | Drifts downhill; spinning the board turns the colours | New pattern size |

When a display starts, a row of white dots along the top edge shows its number.

## Gestures

| Gesture | Effect |
|---------|--------|
| Tap the LED face or the back of the board | Next display |
| Double tap (two taps within 0.4 seconds) | Previous display |
| Shake (four sharp jolts within a second) | Stir up the current display (see table above) |
| Lay face down for one second | Sleep (LEDs off); pick it up to wake |

A single tap takes effect 0.4 seconds later, once it is clear no second tap is
coming. A tap only counts if the board was held still for a moment first, so
moving, tilting or shaking it will not change the display.

Displays also move on by themselves every 30 seconds. A tap resets that timer.

### Tuning taps

The serial output prints every spike bigger than `TAP_G` and what happened to
it, for example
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

1. **Colour order.** Set to `RGB`, which has been checked on a real board (the
   fire showed green tips with `GRB`). The Level bubble is green when the board
   is flat. If it looks red when flat, red and green are swapped: change
   `MATRIX_COLOUR_ORDER` to `GRB`.
2. **Face up.** Lay the board flat, LEDs facing up. The serial output should
   show `z` near `+1.00`. If it shows `-1.00`, the board falls asleep after a
   second. Flip `PANEL_Z_SIGN`.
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
| `motion.*` | Smooths gravity, works out which way is down, and detects gestures |
| `display.hpp`, `displays.cpp` | The six displays |
| `display_manager.*` | Cycling, fades, gestures and sleep |
| `canvas.hpp` | 8x8 pixel buffer, colour helpers, random numbers |

The LEDs are driven by the shared `LedStrings/neopixels` driver (PIO plus
DMA, double buffered, so sending a frame does not hold up the CPU). The motion
sensor is read with the shared `Sensors/QMI8658` and `PicoHardware/i2c` classes. Everything except `main.cpp` and `led_matrix.*` is
free of Pico SDK calls, so the display and gesture logic can be compiled and
tried out on a desktop machine.

Brightness is limited to `MAX_BRIGHTNESS` (40 out of 255) by default. All 64
LEDs at full white would draw more current than a USB port supplies.
