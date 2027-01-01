// The NeoPixel project: web requests in, LED data out.

#include <cstring>

#include "check.hpp"
#include "../NeoPixel/animation_action.hpp"
#include "../NeoPixel/neopixel_webapp.hpp"

extern NeopixelGrid grid;
static NeopixelWebapp webapp;

// Passes a request to the web app. Returns the status code, or 0 if the app
// doesn't handle the path.
static int get(const std::string& path) {
    std::string text = "GET " + path + " HTTP/1.1\r\nHost: pico\r\n\r\n";
    std::vector<char> data(text.begin(), text.end());
    static BlockPool pool;      // as the web server does
    Block* block = pool.allocate();
    HttpTransaction* tx = new (block) HttpTransaction(block);
    tx->request().parse(data.data(), data.size());
    int status = 0;
    if (webapp.matches(tx->request().verb(), tx->request().path())) {
        webapp.process(tx->request(), tx->response());
        status = atoi(strchr(tx->response().protocolLine(), ' ') + 1);
    }
    block->free();
    return status;
}

// As run_neopixel(), for a limited time.
static void runFor(float seconds) {
    uint64_t end = now_us + (uint64_t)(seconds * 1e6f);
    while (now_us < end) {
        grid.tick();
        sleep_ms(1);
    }
}

static int framesIn(float seconds) {
    int before = leds_out.frames;
    runFor(seconds);
    return leds_out.frames - before;
}

static bool all(uint32_t word) {
    return leds_out.frame == std::vector<uint32_t>(64, word);
}

int main() {
    quiet();      // the web app prints every request
    check(leds_out.pin == 7 && leds_out.white, "set up for RGBW LEDs on pin 7");

    check(get("/set?rgb=%23102030&white=5") == 200, "set colour accepted");
    runFor(0.1f);
    check(all(0x20103005), "set colour");

    get("/cycle?rate=5");
    for (const char* name : {"/ripples", "/spokes", "/horizontal", "/vertical"}) {
        get(std::string(name) + "?hue=0.1&hue2=0.6&value=0.5&inc=30&count=1&white=0");
        int frames = framesIn(1);
        check(frames >= 195 && frames <= 205, std::string(name) + " follows the update rate: " + std::to_string(frames) + " frames a second");
    }

    check(get("/animate?name=nosuch") == 400, "unknown animation refused");
    check(get("/animation") == 0 && get("/shaker") == 0, "similar paths are not handled");
    for (const char* name : {"fire", "plasma", "sand", "marbles", "water", "life"}) {
        check(get(std::string("/animate?direction=0&strength=1&turn=0&shake=0&brightness=1&name=") + name) == 200 &&
              framesIn(1) >= 45 && !all(0), std::string(name) + " runs");
    }

    get("/animate?name=marbles&brightness=0.5&direction=0");
    runFor(20);
    uint32_t top = 0, bottom = 0;
    for (int i = 0; i < 8; ++i) { top |= leds_out.frame[i]; bottom |= leds_out.frame[56 + i]; }
    check(bottom && !top, "marbles end up in the bottom row of the grid");
    get("/animate?direction=180");
    runFor(20);
    top = bottom = 0;
    for (int i = 0; i < 8; ++i) { top |= leds_out.frame[i]; bottom |= leds_out.frame[56 + i]; }
    check(top && !bottom, "and move to the top when the direction changes");

    get("/animate?name=sand&strength=0");
    runFor(1);
    std::vector<uint32_t> before = leds_out.frame;
    runFor(5);
    check(leds_out.frame == before, "sand is still with no strength");
    check(get("/shake") == 200, "shake accepted");
    runFor(0.1f);
    check(leds_out.frame != before, "shake scatters it");

    get("/animate?brightness=0");
    runFor(0.1f);
    check(all(0), "brightness 0 is off");

    get("/set?rgb=%23ff0000&white=0");
    runFor(0.1f);
    get("/shake");
    runFor(0.5f);
    check(all(0x00ff0000), "setting a colour stops the animation");

    get("/animate?direction&strength=nan&turn=1e30&shake=-5&brightness=inf&name=water");
    check(framesIn(1) >= 45, "odd values are survived");

    // At the fastest rate, with various times taken to work out a frame.
    get("/cycle?rate=1");
    get("/ripples?hue=0.1&value=0.5&inc=3&count=1");
    runFor(0.1f);
    leds_out.shortestGap = INT64_MAX;
    for (int work = 0; work <= 2500; work += 50) {
        for (int i = 0; i < 50; ++i) {
            now_us += work;
            grid.tick();
            sleep_ms(1);
        }
    }
    check(leds_out.shortestGap >= 280, "always a gap between frames");

    return summary();
}
