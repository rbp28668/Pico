#!/bin/bash
#
# Builds and runs the desktop tests of the shared code. Give the names of tests
# to run only those, e.g. run.sh wifi leds
#
# Needs g++. Those listed in needs_lwip also use the lwIP source that comes with the Pico SDK, so PICO_SDK_PATH must be set; without it they are skipped.

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/.." && pwd)
lwip="$PICO_SDK_PATH/lib/lwip/src"
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT

# Alignment isn't checked because the web server's allocator is for 32 bit chips.
sanitize="-fsanitize=address,undefined -fno-sanitize=alignment -fno-sanitize-recover=undefined"
flags="-g -O1 $sanitize -I $here/stub/sdk"
lwip_flags="-I $here/stub/lwip -I $lwip/include"

# compile <test> <output> <flags and sources...>
compile() { g++ -std=c++17 $flags -o "$build/$1" "$here/test_$1.cpp" "${@:2}"; }

build_wifi() { compile wifi -I "$here/stub/wifi" "$root/WebServer/wifi.cpp"; }

build_leds() { compile leds "$root/LedStrings/neopixels.cpp" "$root/PicoHardware/dma.cpp"; }

build_animations() { compile animations "$root"/MatrixAnimations/*.cpp "$root/RP2350-Matrix-Demo/motion.cpp"; }

build_neopixel() {
    # NDEBUG because the allocator has an assert that only compiles for 32 bits.
    compile neopixel -DNDEBUG -I "$here/stub/web" $lwip_flags \
        "$root"/NeoPixel/{neopixel,animation_action,neopixel_webapp}.cpp \
        "$root"/MatrixAnimations/*.cpp "$root/LedStrings/neopixels.cpp" "$root/PicoHardware/dma.cpp" \
        "$root"/WebServer/{webserver,webapp404,block_malloc,block_list}.cpp
}

build_clock() { compile clock -I "$here/stub/web" $lwip_flags "$root"/BcdClock/{clock,ntp_client}.cpp; }

build_history() {
    compile history -DNDEBUG -I "$here/stub/web" $lwip_flags "$root"/BcdClock/{history,history_webapp,bst}.cpp \
        "$root"/WebServer/{webserver,webapp404,block_malloc,block_list}.cpp
}

# build_lwip <directory> <flags...>
build_lwip() {
    mkdir "$build/$1"
    (cd "$build/$1" && ls "$lwip"/core/*.c "$lwip"/core/ipv4/*.c "$lwip/apps/mqtt/mqtt.c" "$lwip/netif/ethernet.c" |
        xargs -P 4 -n 8 gcc $flags $lwip_flags "${@:2}" -w -c)
}

build_mqtt() {
    build_lwip lwip &&
    compile mqtt $lwip_flags "$build"/lwip/*.o \
        "$root/Mqtt/mqtt.cpp" "$root"/Weather/{weather_publisher,letterbox}.cpp
}

build_home_assistant() {
    size=-DMQTT_OUTPUT_RINGBUF_SIZE=1024    # as in BcdClock
    build_lwip lwip_ha $size &&
    compile home_assistant $size $lwip_flags "$build"/lwip_ha/*.o "$root"/Mqtt/{mqtt,home_assistant}.cpp \
        "$root"/BcdClock/{home_control,display}.cpp "$root/LedStrings/neopixels.cpp" "$root/PicoHardware/dma.cpp"
}

# The displays of RP2350-Matrix have their own test.
build_matrix() { printf '#!/bin/sh\nexec "%s"\n' "$root/RP2350-Matrix/host_test/run.sh" > "$build/matrix" && chmod +x "$build/matrix"; }

run() {
    if "build_$1" > "$build/$1.out" 2>&1; then
        timeout 120 "$build/$1" >> "$build/$1.out" 2>&1
        echo $? > "$build/$1.result"
    else
        echo "did not build" > "$build/$1.result"
    fi
}

tests=("$@")
[ ${#tests[@]} -eq 0 ] && tests=(wifi leds animations neopixel clock history mqtt home_assistant matrix)

needs_lwip=" neopixel clock history mqtt home_assistant "
skipped=()
running=()
for test in "${tests[@]}"; do
    if ! declare -F "build_$test" > /dev/null; then
        echo "no such test: $test"
        exit 2
    fi
    if [[ $needs_lwip == *" $test "* ]] && [ ! -d "$lwip/core" ]; then
        skipped+=("$test")
        continue
    fi
    running+=("$test")
    run "$test" &
done
wait

failed=()
for test in "${running[@]}"; do
    echo "=== $test"
    cat "$build/$test.out"
    [ "$(cat "$build/$test.result")" = 0 ] || failed+=("$test")
done

echo
[ ${#skipped[@]} -gt 0 ] && echo "SKIPPED, as PICO_SDK_PATH is not set to a Pico SDK with lwIP: ${skipped[*]}"
if [ ${#failed[@]} -gt 0 ]; then
    echo "FAILED: ${failed[*]}"
    exit 1
fi
[ ${#running[@]} -gt 0 ] && echo "passed: ${running[*]}"
# A test that was asked for by name has to run.
[ $# -eq 0 ] || [ ${#skipped[@]} -eq 0 ]
