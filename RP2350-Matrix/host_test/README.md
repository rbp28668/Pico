# Host test

Runs the display and orientation code on a desktop, so the geometry can be
checked without a board.  What it is really for is the signs: a mistake
anywhere in the chain from sensor axes to what gets lit shows up as a display
that leans the wrong way or a picture that turns the wrong way.  That is the
one class of fault a compiler cannot catch and that is awkward to find by eye.

## Running it

```sh
RP2350-Matrix/host_test/run.sh
```

Needs a host C++ compiler and nothing else — no Pico SDK, no Arm toolchain.  It
exits non-zero if any check fails.

## What it covers

Each pose is fed in as raw accelerometer counts, exactly as the QMI8658 would
report them at rest, so the real filtering, axis mapping and angle maths all
run.  The drawings that come out are then inspected:

| Area | Checked |
|---|---|
| Colours | Channel clamping, and that the hue wheel gives red, green and blue in the right places |
| Orientation | Upright, flat face up, and a quarter turn in each direction give the expected gravity direction, roll and pitch; and which way the panel faces decides the face-down state |
| Horizon | Stays level with the world: sky above and ground below when upright, and sky left and ground right after a quarter turn clockwise; laid flat it falls back to all sky or all ground depending on which way the LEDs face |
| Level | Reads level when flat, and does not when flat but leaning |
| Ball | Settles at the low edge, upright and turned |
| Sand | Empties the high edge and piles at the low one, and follows when the board is turned |
| Fire | Burns at the bottom when upright, and to the right after a quarter turn, so the flames always run away from the ground; and the embers at the ground are the red end of the palette with the flames above them yellower |
| Dial | The spoke that marks which way is up points at the top when upright and at the panel's left after a quarter turn clockwise |
| Life | A quarter turn rearranges the same cells exactly, and actually moves them |
| Plasma | Turning the board changes the pattern |
| Gestures | A shake asks for the next display and does not repeat while it continues; turning and holding asks for next clockwise and previous anticlockwise; a spin is not mistaken for a hold; a flat board asks for nothing |

## What it does not cover

`matrix.cpp` is left out, because it is all PIO, DMA and clocks, and none of
that can be exercised off the board.  Its coordinate mapping and its colour
order are the two things that can only be confirmed on real hardware, and both
are single settings in `config.h`.

## How it is put together

The sources under test are compiled unchanged.  Only three things are stood in
for, in `stub/`:

* `matrix.hpp` records what was drawn instead of shifting it out to LEDs;
* `Sensors/QMI8658.h` reports whatever raw counts the test has put in it;
* `PicoHardware/i2c.h` answers any read with the IMU's identity byte, so the
  code believes the part is fitted.

`run.sh` copies the sources into `build/` alongside those stubs before
compiling.  The copy is not laziness: `orientation.hpp` reaches for
`../Sensors/QMI8658.h` and `orientation.cpp` for `../PicoHardware/i2c.h`, and a
quoted include is always resolved against the directory of the file containing
it, so the real ones would win over anything the test put on the include path.
Laying the tree out the same way in the build directory is the only way to
substitute them without editing the sources.  Copying on every run is what
keeps the test honest: it always compiles the current sources rather than a
stale duplicate.

`build/` is ignored by git.
