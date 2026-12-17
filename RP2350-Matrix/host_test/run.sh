#!/bin/sh
#
# Builds and runs the host test for the RP2350-Matrix displays.
#
# The sources under test are copied unchanged into build/ alongside the stubs,
# because orientation.hpp and orientation.cpp reach for ../Sensors and
# ../PicoHardware, and a quoted include always resolves against the directory
# of the file containing it.  Copying on every run means the test always
# compiles the current sources.

set -e

here=$(cd "$(dirname "$0")" && pwd)
parent=$(cd "$here/.." && pwd)
build="$here/build"

# The sources worth testing on a host.  main.cpp is left out because it has its
# own main and needs the SDK, matrix.cpp because it is all PIO and DMA, and
# ws2812.pio because it is a PIO program.
sources="colour.hpp config.h display.hpp displays.hpp orientation.hpp
         orientation.cpp displays_orientation.cpp displays_effects.cpp
         gestures.hpp gestures.cpp"

rm -rf "$build"
mkdir -p "$build/RP2350-Matrix" "$build/Sensors" "$build/PicoHardware"

for file in $sources; do
    cp "$parent/$file" "$build/RP2350-Matrix/$file"
done

cp "$here/stub/matrix.hpp" "$build/RP2350-Matrix/matrix.hpp"
cp "$here/stub/Sensors/QMI8658.h" "$build/Sensors/QMI8658.h"
cp "$here/stub/PicoHardware/i2c.h" "$build/PicoHardware/i2c.h"
cp "$here/harness.cpp" "$build/harness.cpp"

echo "compiling"
g++ -std=c++17 -Wall -Wextra -I "$build/RP2350-Matrix" \
    -o "$build/harness" \
    "$build/harness.cpp" \
    "$build/RP2350-Matrix/orientation.cpp" \
    "$build/RP2350-Matrix/displays_orientation.cpp" \
    "$build/RP2350-Matrix/displays_effects.cpp" \
    "$build/RP2350-Matrix/gestures.cpp" \
    -lm

echo "running"
"$build/harness"
