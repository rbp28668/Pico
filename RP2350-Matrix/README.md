# RP2350-Matrix

Displays for the 8x8 RGB LED matrix on the Waveshare RP2350-Matrix board, driven
by the board's own IMU.  Tilt the board and the displays follow gravity; turn
the board within its own plane and the ones that have a sense of up turn to
match.  Shake the board firmly to move on to the next display.

## The board

| | |
|---|---|
| LED matrix | 64 addressable LEDs in an 8x8 grid, 24 bits each |
| Matrix data line | GPIO 25 |
| LED chain | runs down each column in turn, not reversed |
| IMU | QMI8658, 6 axis, polled |
| IMU bus | i2c1, SDA GPIO 6, SCL GPIO 7, address 0x6B, 400kHz |
| Buttons | BOOT and RESET only, so navigation is by gesture |

There is no user button and no power switch pin, so nothing has to be driven to
light the matrix.  All of these are set in `config.h`.

Waveshare publish the pinout only as an image, so the facts above come from
their own demo code rather than from a pin table.  The matrix data line, the
chain order and the IMU bus are certain: all three demo languages agree on
them.  Two things are *not* documented anywhere and are worth a glance on real
hardware, both described below under "Checking it on the board": the colour
order of the LEDs, and the sign of each IMU axis.

## Building

Needs the Pico SDK 2.1.1 or later and an Arm toolchain.  From WSL or Linux:

```sh
export PICO_SDK_PATH=$HOME/pico-sdk
cmake -S RP2350-Matrix -B RP2350-Matrix/build -G Ninja
cmake --build RP2350-Matrix/build
```

That leaves `RP2350Matrix.uf2` in the build directory.  Hold BOOT, tap RESET,
and copy the file onto the mass storage device that appears.

### If pioasm fails to build

With a host GCC 15 or newer, the SDK's own `pioasm` tool does not compile.  Its
headers use `uint8_t` without including `<cstdint>`, and the newer libstdc++
no longer pulls that header in for them, so the build stops with errors such as
`'uint8_t' does not name a type` in `tools/pioasm/output_format.h`.

This is not specific to this project: it affects anything in this repository
that uses PIO, and it is a mismatch between SDK 2.1.1 and the host compiler
rather than a fault in the project.  Injecting the missing header for the host
build is enough, and it leaves the SDK checkout untouched:

```sh
export CXXFLAGS="-include stdint.h"
```

Set that before configuring, and remove the build directory first so that the
tool is configured again.  Installing a prebuilt `pioasm`, or moving to a newer
SDK, should also avoid it.

## The displays

There are eight, cycled in this order:

| Display | What tilt does | What turning the board does |
|---|---|---|
| `horizon` | Leaning the board back shows more sky, as on an attitude indicator | The horizon stays level with the real horizon while the panel turns |
| `level` | A bubble floats to the high side; the frame turns green when flat and level | Turns with the panel, so the bubble stays at the high corner |
| `ball` | A ball rolls downhill, bounces off the edges and leaves a fading trail | Rolls towards whichever corner is lowest |
| `sand` | Grains fall the way gravity points and pile up with a slope | Turn the board over and the pile runs to the new bottom corner |
| `plasma` | Bands of colour flow downhill, so the pattern pours towards the low edge | The bands swing round to stay at right angles to gravity |
| `dial` | Edge pixels are brighter, centre dimmer | A hue wheel fixed to the panel, with a spoke that sweeps round as you turn the board to show which way is up |
| `life` | Conway's life, advancing four times a second | The colony holds its orientation in the world, so it turns against the board a quarter turn at a time |
| `fire` | Flames always run away from the ground | Same: the fire stays upright in the world, a quarter turn at a time |

The `life` and `fire` displays snap their turning to quarter turns because they
are built from single pixels, and a picture of single pixels sampled at any
other angle breaks up into noise.  `horizon` and `dial` turn continuously,
because both work out their appearance from the angle directly instead of
sampling a picture.

## Gestures

| Gesture | Result |
|---|---|
| Shake the board firmly | Next display, and round to the first after the last |
| Turn the board face down | Dims almost to nothing, until you turn it back up |

A firm shake is the only thing that changes display.  There used to be a second
gesture built on turning the board within its own plane and holding it there,
but turning the board is how several of the displays are driven, so it was
forever being set off by the very tilting those displays ask for.

Firm means the board has to be swung back and forth several times.  Each swing
takes the movement level up through the threshold and the detector counts them.
A single knock, or the board being set down, gives one swing, which is never
enough however hard it was.  Tilting or turning the board cannot set it off at
all, because that changes the direction gravity pulls without changing how
strong it is, and the movement level measures only the strength.

Having recognised a shake, the detector waits for the board to be still before
it will recognise another, so shaking on does not run through every display in
turn.

## Checking it on the board

For the first six seconds after start up the board prints its attitude on the
USB serial port, about twice a second, then stops:

```
raw (    12  -8184     41)  gravity x1000 (    2   999    -5)  roll    0  pitch    0
```

The `gravity x1000` figures are gravity in panel coordinates: x across to the
right, y downwards, z out of the face towards you.

1. **Axis mapping.**  Lay the board flat with the LEDs pointing up.  Gravity
   should read about `(0, 0, -1000)`.  Hold it upright with the USB socket at
   the top and it should read about `(0, 1000, 0)`.  If a sign is wrong, edit
   `MATRIX_SCREEN_*_AXIS` and `MATRIX_SCREEN_*_SIGN` in `config.h`.
2. **Colour order.**  Waveshare's own demo sends red first, and that is the
   default here, but the LED part number is undocumented and most WS2812B parts
   want green first.  If red and green come out swapped, set
   `MATRIX_COLOUR_ORDER_RGB` to 0.

If the picture is scrambled in stripes rather than wrong in colour, the chain
order is the thing to change: `MATRIX_COLUMN_MAJOR` and `MATRIX_SERPENTINE`.

## Power

64 LEDs at full white would draw about 3.8A, against an on board regulator
rated at 800mA and a USB port that may only offer 500mA.  Waveshare suggest a
supply above 1A for full brightness, and the LEDs get hot enough to notice.

Two things keep this in hand:

* `MATRIX_DEFAULT_BRIGHTNESS` starts at 0.25, which is applied after the gamma
  curve, so it is a quarter of full output.
* Every frame is measured before it is sent and dimmed as a whole if it would
  exceed `MATRIX_CURRENT_BUDGET_MA`, which defaults to 500mA.  A frame that is
  almost all white will therefore come out dimmer than the brightness setting
  asks for, which is the intended behaviour: it is what stops the board
  browning out.

Both are in `config.h`.

## Layout

| File | Contents |
|---|---|
| `config.h` | Every board specific and tunable value, in one place |
| `matrix.hpp/.cpp` | The WS2812 driver: coordinate mapping, gamma, brightness, power limiting, PIO and DMA |
| `colour.hpp` | Packed RGB colours and hue/saturation/value |
| `orientation.hpp/.cpp` | The IMU, and gravity resolved into tilt and rotation |
| `gestures.hpp/.cpp` | Firm shake detection |
| `display.hpp` | The interface all the displays implement |
| `displays.hpp` | The eight displays |
| `displays_orientation.cpp` | Horizon, level, ball, sand: pictures of gravity |
| `displays_effects.cpp` | Plasma, dial, life, fire |
| `main.cpp` | Wiring, the frame loop, and the start up check |
| `host_test/` | Runs the displays, the orientation maths and the gestures on a desktop, so the geometry can be checked without a board.  See its own README |

`ws2812.pio` is the standard Raspberry Pi 800kHz WS2812 program, run with a 24
bit shift.  `pico_sdk_import.cmake` is the same copy the other RP2350 projects
in this repository use.

The displays deal only in logical coordinates and plain linear RGB.  Everything
hardware specific, including the column-major chain order and the colour order
of the part, is settled inside `matrix.cpp`, so a display never needs to know
what board it is running on.
