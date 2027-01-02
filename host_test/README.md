# Desktop tests

Tests for the shared code that run on a PC, without a board.

```sh
export PICO_SDK_PATH=$HOME/pico/pico-sdk
host_test/run.sh            # everything
host_test/run.sh wifi leds  # only these
```

This needs a host `g++`. `mqtt`, `home_assistant`, `neopixel`, `clock` and `history` also use the lwIP source in the
Pico SDK, and are skipped if `PICO_SDK_PATH` isn't set. Nothing is left behind
in the repository, except for the build directory of the `RP2350-Matrix` test.
The script exits non-zero if anything fails, or if a test asked for by name
can't be run.

| Test | Covers |
|---|---|
| `wifi` | `WifiStation::run()` rejoining a lost network |
| `leds` | `LedStrings`: colour order, buffers, the gap between frames, `hsvToRgb()` |
| `animations` | `MatrixAnimations`: each display goes the right way and keeps moving, `SimulatedMotion`, the current limit |
| `neopixel` | The `NeoPixel` project, from web requests to the data sent to the LEDs |
| `clock` | `BcdClock` keeping time from NTP, with crystal error, network delay, lost replies and no internet |
| `history` | `BcdClock`'s movement history, up to the data sent to its web page |
| `mqtt` | `MqttClient` and Weather's publishing, using the real lwIP and a small broker in the test |
| `home_assistant` | The Home Assistant classes and `BcdClock`'s lights and sensors, from MQTT messages to the data sent to the LEDs |
| `matrix` | Runs `RP2350-Matrix/host_test`, which tests that project's own displays |

The code is compiled as it is, with the SDK replaced by `stub/`. Time there only
passes when a test moves it on, so minutes of retries take no time to run. The
address and undefined behaviour sanitisers are on, including for memory leaks.

They can't show that the hardware behaves as the stubs do: the PIO programs, the
DMA setup, the WiFi driver, code running on both cores and how fast anything runs
on the chip all need a board.

## Adding a test

Write `test_<name>.cpp`, using `check()` from `check.hpp` and returning
`summary()` from `main()`. Then add a `build_<name>` function to `run.sh` and the
name to its list of tests. If the code uses an SDK function that isn't in
`stub/sdk/sdk_stub.hpp`, add it there.
