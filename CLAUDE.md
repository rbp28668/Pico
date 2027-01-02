# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

A monorepo of C++17 projects for Raspberry Pi Pico-family and similar boards (Pico, Pico W, Pico 2, Pico 2 W and others) using the RP2040 or RP2350.

The aim is a range of reusable C++ modules for the RPi hardware, sensors, displays, SD cards and so on, plus utilities such as MQTT and a built-in web server. Projects (LED animations, R/C telemetry, weather stations, whatever) are then built from those modules.

### Design model: light projects, reusable classes

Projects should be lightweight and lean heavily on the component libraries. Work to this split:

- **A project** holds what is specific to it: pin and board configuration, creating and connecting the component objects, and its own application behaviour.
- **A component class** holds everything reusable: device drivers, protocols, rendering, networking and other utilities. It should not assume a particular project, board or chip; pins, bus objects and settings are passed in by the project.

When a project needs something reusable, look for an existing component first, and extend it if it nearly fits. Otherwise write a new class in a shared directory rather than in the project. Don't copy component code into a project. Several older projects predate this model and keep private copies (see "Shared code"); treat those as candidates for moving to the shared versions, not as a pattern to follow.

## Building

There is no top-level CMake build: each project directory has its own `CMakeLists.txt` and is configured on its own. Builds are done in WSL/Linux with the Pico SDK (2.1.1 or later for the RP2350 projects), an Arm toolchain, CMake and Ninja. From the repository root:

```sh
export PICO_SDK_PATH=$HOME/pico/pico-sdk
cmake -S <Project> -B <Project>/build -G Ninja
cmake --build <Project>/build
```

The resulting `.uf2` in the build directory is copied to the board's BOOTSEL drive. It is named after the CMake target, not the directory (e.g. `RP2350-Touch-LCD-2.8` builds `RPTouch28.uf2`).

- **SDK path**: `PICO_SDK_PATH` is set in the WSL `.bashrc`, which only interactive shells read. Scripted builds (`wsl -e bash -lc '...'`) must export it themselves.
- **pioasm and host GCC 15+**: SDK 2.1.1's `pioasm` fails with `'uint8_t' does not name a type`, which affects every project using PIO. If that happens, delete the build directory and run `export CXXFLAGS="-include stdint.h"` before configuring. It isn't needed with SDK 2.3.1 and GCC 13.
- **WiFi projects** (`BcdClock`, `Weather`, `pixel_string`, `NeoPixel`) read `WIFI_SSID` and `WIFI_PASSWORD` from the environment **at configure time** and compile them in. If they are unset, the build still succeeds with empty credentials; re-run CMake after changing them.
- **MQTT in `Weather`** is set up the same way, from `MQTT_HOST`, `MQTT_USER`, `MQTT_PASSWORD` and `MQTT_TOPIC` (default `weather`). Without `MQTT_HOST` nothing is published.
- **Home Assistant in `BcdClock`** uses the same `MQTT_HOST`, `MQTT_USER` and `MQTT_PASSWORD`, and is off without `MQTT_HOST`. `CYW43_HOST_NAME` in its `CMakeLists.txt` is also its device id, so must differ between clocks.
- **Board selection** is set in each `CMakeLists.txt`: `pico_w` for the WiFi projects, `PICO_PLATFORM rp2350` with `pico2` for the `RP2350-*` projects.
- **Serial output** is over USB for most projects, but over UART for `BcdClock` and `NeoPixel`.

`python RP2350-Matrix-Demo/tools/serial_monitor.py` (needs `pyserial`) is an auto-reconnecting monitor for any board using USB serial; `--port COM5` and `--log out.txt` are optional.

## Tests

Tests run on the desktop with a host `g++`. `PICO_SDK_PATH` is only needed for the SDK's lwIP source; without it the `mqtt`, `home_assistant`, `neopixel`, `clock` and `history` tests are skipped:

```sh
host_test/run.sh              # all tests
host_test/run.sh leds mqtt    # only these
```

Run them after changing `LedStrings`, `MatrixAnimations`, `Mqtt`, `WebServer`, `NeoPixel`, the Weather publisher or `BcdClock`'s clock, NTP client, history, display or Home Assistant code. `host_test/README.md` lists what each covers and how to add one. `stub/` stands in for the SDK, with time that only passes when a test moves it on.

`RP2350-Matrix` has its own test, which the script above also runs as `matrix`. `RP2350-Matrix/host_test/run.sh` builds and runs every check in `harness.cpp`; there is no option to run a single one. The script copies the sources into `host_test/build/` next to stubs for `matrix.hpp`, `QMI8658.h` and `i2c.h`, because quoted relative includes would otherwise find the real headers. A new source file needed by the tests must be added to both the `sources` list and the `g++` command in `run.sh`. Run it after changing orientation, gesture or display code: it mainly catches sign and axis errors.

## Shared code

Shared directories are not CMake libraries. A project lists the files it needs by relative path in `add_executable`/`target_sources` (e.g. `../PicoHardware/i2c.cpp`) and includes headers the same way (`#include "../PicoHardware/i2c.h"`). Using a shared class therefore also means adding its `.cpp`, its dependencies' `.cpp` files and the matching `hardware_*` link libraries. Changes to shared code can affect several projects.

- `PicoHardware/`: C++ wrappers for I2C, SPI, DMA and UART. Drivers take a pointer to the bus object.
- `Sensors/`: sensor and touch controller drivers on top of `PicoHardware`, with datasheets alongside.
- `LedStrings/`: double-buffered PIO + DMA WS2812 driver. Projects using it also call `pico_generate_pio_header` on `../LedStrings/ws2812.pio`.
- `MatrixAnimations/`: animations for 8x8 LED matrices. Each is a `Display` that draws to a `Canvas` from a `MotionState`, which the project fills in from a motion sensor or makes up. They know nothing about LEDs, pins or sensors. `SimulatedMotion` makes up the motion on boards without a sensor, and `PanelLevels` applies gamma, brightness and a current limit. `RP2350-Matrix-Demo` and `NeoPixel` use them.
- `Displays/`: graphics stack. `Print` → `GFX` → `TFTDisplay` (`ST_LCD/TFT_Display`) → specific ST77xx and ILI9341 controllers; `GFXcanvas1/8/16` are off-screen `GFX` targets. A driver must override `writePixel`, and should override the block operations (fills, opaque characters), since SPI traffic dominates the cost. `Displays/README.md` explains the origin/clip/offset variables and the three font types. `TFTDisplay` uses DMA (`TFT_USE_DMA`), so link `hardware_dma` and `PicoHardware/dma.cpp`, and only pass static or heap buffers to `pushColors()`. It works on either hardware SPI, but define `TFT_NO_DMA` when using `SoftwareSPI`, which does not support DMA.
- `WebServer/`: HTTP server over raw lwIP in polling mode, described below.
- `Mqtt/`: publish and subscribe client over lwIP's MQTT app. Link `pico_lwip_mqtt`; `mqtt.hpp` lists the `lwipopts.h` settings it needs and the message size limits. `Weather` and `BcdClock` use it. `home_assistant.hpp` builds on it to make a board appear in Home Assistant through MQTT discovery, with lights, binary sensors and sensors as `HaEntity` objects; `BcdClock/home_control.*` is an example.

One module has not been separated from a project yet:

- SD card: `SDFat_Pico/` is a standalone test project around a Pico port of SdFat, with its own copy of `spi.*`.

`Adafruit_Displays`, `ILI9341` and `ST77355` are separate standalone display ports with their own copies of the GFX and font code; `RP2350-Touch-LCD-2.8` uses `Displays/`. `RP2350-Matrix` has its own WS2812 driver in `matrix.cpp` rather than using `LedStrings/`.

## WiFi project architecture

`TcpServer` handles lwIP connections and passes events to a `ServerApplication`. `Webserver` is the `ServerApplication` that parses HTTP and passes each request to the first registered `WebApp` whose `matches(verb, path)` accepts it (so registration order matters), falling back to `webapp404`. To add an endpoint, subclass `WebApp` and register it with `webserver.addApplication()` in `main.cpp`.

Request and response objects are allocated from a per-transaction `Block` (`block_malloc`, `block_list`) using placement-style `new (block)`, and are released with the block. Don't `delete` them individually.

lwIP runs in poll mode, so the main loop must keep servicing it (`server.run()`, or `cyw43_arch_poll()` in a loop of its own, as the WiFi projects do). The loop should also call `WifiStation::run()`, which rejoins the network if the connection is lost. `NeoPixel` and `Weather` run their LED and sensor work on core 1.

Web pages are served from string literals in `index.cpp`. `form.html` is the editable source, but nothing in the build converts it: it has to be minified and escaped into `index.cpp` by hand (the tools used are linked in comments there).

## RP2350-Matrix and RP2350-Matrix-Demo

These are two separate implementations for the same Waveshare 8x8 LED + QMI8658 IMU board, with different `Display` interfaces, gestures and LED drivers; don't mix their code. `RP2350-Matrix-Demo`'s displays are in the shared `MatrixAnimations/`.

In both, `config.h` holds all pins, IMU axis mapping and signs, colour order, brightness limits and gesture tuning. Displays work only in logical panel coordinates, so fix orientation or colour problems in `config.h` rather than in a display. Keep display and gesture code free of Pico SDK calls so it can be compiled on a desktop. The brightness and current limits protect the USB supply, as 64 LEDs at full white far exceed what it can provide.

The README in each directory covers gestures, tap tuning and the on-board axis checks.

## Projects that don't currently build

With SDK 2.3.1, these fail and the other projects all build:

- `Adafruit_Displays`: `sleep_ms` is undeclared in `ILI9341_pico.cpp`, and `main.cpp` uses `drawString` and `Arial_18`, which its GFX copy doesn't provide.
- `RP2350-Touch-Demo`: `libraries/no-OS-FatFS-SD-SDIO-SPI-RPi-Pico` is committed as a submodule reference with no `.gitmodules`, so it is empty in a fresh clone.

## Vendored code

`RP2350-Touch-Demo` (the vendor's demo, including LVGL), `SDFat_Pico/SdFat-pico` and the `*-master` directories under `Adafruit_Displays` are third-party. Exclude them from repository-wide searches: they make up most of the files. `ST77355` also has CMake build output committed (`CMakeCache.txt`, `CMakeFiles/`).
