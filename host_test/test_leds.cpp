// The shared LED string driver.

#include "check.hpp"
#include "../LedStrings/neopixels.h"

int main() {
    typedef Neopixels::Order Order;
    const struct { Order order; const char* name; uint32_t word; } ORDERS[] = {
        {Order::RGB, "RGB", 0x11223300}, {Order::GRB, "GRB", 0x22113300}, {Order::BRG, "BRG", 0x33112200},
        {Order::BGR, "BGR", 0x33221100}, {Order::RBG, "RBG", 0x11332200}, {Order::GBR, "GBR", 0x22331100}};
    for (const auto& o : ORDERS) {
        Neopixels leds(5, 2, o.order);
        leds.setPixel(0, 0x11, 0x22, 0x33, 0x44);
        leds.setPixelRgb(1, 0x112233);
        leds.send();
        check(leds_out.frame == std::vector<uint32_t>{o.word, o.word}, std::string("colour order ") + o.name);
    }
    check(leds_out.pin == 5 && leds_out.bitRate == 800000 && !leds_out.white, "pin and bit rate");

    {
        Neopixels leds(5, 1, Order::GRB, true);
        leds.setPixelRgb(0, 0x112233, 0x44);
        leds.send();
        check(leds_out.white && leds_out.frame[0] == 0x22113344, "white channel");
    }

    Neopixels leds(5, 30);
    leds.setPixelRgb(3, 0xff0000);
    leds.setPixelRgb(30, 0xffffff);     // off the end: ignored
    leds.send();
    std::vector<uint32_t> first = leds_out.frame;
    leds.send();
    std::vector<uint32_t> second = leds_out.frame;      // from the other buffer
    leds.send();
    check(first[3] == 0x00ff0000 && second == first && leds_out.frame == first, "pixels stay set in later frames");
    leds.clear();
    leds.send();
    check(leds_out.frame == std::vector<uint32_t>(30, 0), "clear");

    // The LEDs need the line to be quiet for 280 us to show a frame.
    leds_out.shortestGap = INT64_MAX;
    for (int pause = 0; pause < 2000; pause += 50) {
        now_us += pause;
        leds.send();
    }
    check(leds_out.shortestGap >= 280, "gap between frames, at least " + std::to_string(leds_out.shortestGap) + " us");

    check(Neopixels::hsvToRgb(0, 1, 1) == 0xff0000 && Neopixels::hsvToRgb(1 / 3.0f, 1, 1) == 0x00ff00 &&
          Neopixels::hsvToRgb(2 / 3.0f, 1, 1) == 0x0000ff, "red, green and blue hues");
    check(Neopixels::hsvToRgb(1, 1, 1) == 0xff0000, "a hue of 1 is red");
    check(Neopixels::hsvToRgb(0.4f, 0, 1) == 0xffffff && Neopixels::hsvToRgb(0.4f, 1, 0) == 0, "white and black");
    check(Neopixels::hsvToRgb(0, 2, 2) == 0xff0000 && Neopixels::hsvToRgb(0, -1, -1) == 0, "out of range values are limited");

    return summary();
}
