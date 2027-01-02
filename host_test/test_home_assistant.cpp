// The Home Assistant classes and BcdClock's use of them: from messages on an MQTT
// server to what the LEDs are sent.

#include <memory>

#include "check.hpp"
#include "mqtt_broker.hpp"
#include "../BcdClock/home_control.hpp"

static BcdDisplay display;
static std::unique_ptr<HomeControl> home;

static bool moving = false;
static int lightLevel = 1000;

// As the loop in main.cpp, which reads the sensors every second.
static void loop(int ms) {
    for (int i = 0; i < ms; i += 10) {
        if (now % 1000 == 0) {
            home->setSensors(moving, lightLevel);
            display.update(1000000);
        }
        runFor(10);
        now_us += 10000;
        home->run();
    }
}

static void restart() {
    home.reset();
    runFor(1000);
    display.setNotify1(0);
    display.setNotify2(0);
    display.update(1000000);
    home.reset(new HomeControl(display, "bcd-clock", "BCD Clock"));
    home->begin("127.0.0.1", "user", "password");
}

// What a light is showing. The LEDs are sent green, red, blue.
static uint32_t light(int number) {
    uint32_t sent = leds_out.frame[27 + number];
    return (sent & 0x00ff0000) | (sent >> 16 & 0xff00) | (sent >> 8 & 0xff);
}

static std::string state(const char* id) { return broker.retained[std::string("bcd-clock/") + id + "/state"]; }

static int countPublished(const std::string& start) {
    int count = 0;
    for (const std::string& p : broker.published) count += p.compare(0, start.size(), start) == 0;
    return count;
}

int main() {
    quiet();        // the client prints its progress
    lwip_init();
    broker.listen();
    broker.real = true;

    // Without a server
    home.reset(new HomeControl(display, "bcd-clock", "BCD Clock"));
    loop(1000);
    home->setNotify1(0x200000);
    loop(20);
    check(light(1) == 0x200000 && light(2) == 0, "lights can be set without Home Assistant");
    loop(10000);
    check(broker.connects == 0, "and nothing is connected to");

    restart();
    loop(2000);
    check(broker.retained["homeassistant/light/bcd-clock_light1/config"] ==
          "{\"name\":\"Light 1\",\"unique_id\":\"bcd-clock_light1\",\"state_topic\":\"bcd-clock/light1/state\","
          "\"availability_topic\":\"bcd-clock/status\",\"schema\":\"json\",\"command_topic\":\"bcd-clock/light1/set\","
          "\"brightness\":true,\"supported_color_modes\":[\"rgb\"],\"flash\":false,\"transition\":false,"
          "\"device\":{\"identifiers\":[\"bcd-clock\"],\"name\":\"BCD Clock\"}}", "describes a light");
    check(broker.retained["homeassistant/binary_sensor/bcd-clock_movement/config"] ==
          "{\"name\":\"Movement\",\"unique_id\":\"bcd-clock_movement\",\"state_topic\":\"bcd-clock/movement/state\","
          "\"availability_topic\":\"bcd-clock/status\",\"device_class\":\"motion\","
          "\"device\":{\"identifiers\":[\"bcd-clock\"],\"name\":\"BCD Clock\"}}", "describes the movement sensor");
    check(broker.retained.count("homeassistant/light/bcd-clock_light2/config") &&
          broker.retained.count("homeassistant/sensor/bcd-clock_light_level/config"), "and the others");
    check(broker.retained["bcd-clock/status"] == "online", "says it's online");
    check(state("movement") == "OFF" && state("light_level") == "1000", "publishes the sensors");
    loop(3000);
    check(state("light1") == "{\"state\":\"OFF\",\"brightness\":255,\"color_mode\":\"rgb\",\"color\":{\"r\":255,\"g\":255,\"b\":255}}",
          "lights start off");

    broker.fromOthers("bcd-clock/light1/set", "{\"state\":\"ON\",\"color\":{\"r\":255,\"g\":0,\"b\":0}}");
    loop(50);
    check(light(1) == 0xff0000 && light(2) == 0, "a light turned on from Home Assistant, at once");
    loop(500);
    check(state("light1").find("{\"state\":\"ON\",\"brightness\":255,") == 0, "and confirmed");
    broker.fromOthers("bcd-clock/light1/set", "{\"state\": \"ON\", \"brightness\": 51}");
    loop(500);
    check(light(1) == 0x330000, "brightness alone keeps the colour");
    broker.fromOthers("bcd-clock/light1/set", "{\"state\":\"OFF\"}");
    loop(500);
    check(light(1) == 0 && state("light1").find("\"OFF\"") != std::string::npos, "off");
    broker.fromOthers("bcd-clock/light1/set", "{\"state\":\"ON\"}");
    loop(500);
    check(light(1) == 0x330000, "on again, as it was");

    broker.fromOthers("bcd-clock/light2/set", "{\"state\":\"ON\",\"color\":{\"b\":999,\"g\":-5,\"r\":\"x\"},\"brightness\":255}");
    loop(500);
    check(light(2) == 0xff00ff, "values out of range are limited, and others ignored");
    for (const std::string& odd : {std::string("rubbish {\"state\""), std::string("{\"state\""), std::string(), std::string(2000, 'x')}) {
        broker.fromOthers("bcd-clock/light2/set", odd, 1);   // lwIP oversteps its buffer with an empty one at QoS 0
        loop(500);
    }
    check(state("light2").find("\"color\":{\"r\":255,\"g\":0,\"b\":255}") != std::string::npos, "rubbish is survived");

    bool exact = true;
    for (uint32_t c : {0x200000u, 0x010203u, 0xfe7f01u, 0xffffffu, 0x000000u, 0x0000ffu}) {
        home->setNotify2(c);
        loop(50);
        exact = exact && light(2) == c;
    }
    check(exact, "web requests give the exact colour");
    home->setNotify2(0x002000);
    loop(500);
    check(state("light2") == "{\"state\":\"ON\",\"brightness\":32,\"color_mode\":\"rgb\",\"color\":{\"r\":0,\"g\":255,\"b\":0}}",
          "and Home Assistant is told");

    broker.published.clear();
    loop(60000);
    check(broker.published.empty(), "nothing is sent without a change");
    moving = true;
    loop(1500);
    check(state("movement") == "ON", "movement is published at once");
    broker.published.clear();
    for (int i = 0; i < 300; ++i) { lightLevel = 1001 + i; loop(1000); }
    check(countPublished("bcd-clock/light_level") == 5, "a changing light level once a minute");

    home.reset();
    runFor(1000);
    check(broker.retained["bcd-clock/status"] == "offline", "shown as offline when it stops");
    restart();
    loop(5);
    check(light(1) == 0, "lights are off after a restart");
    loop(2000);
    check(light(1) == 0x330000 && light(2) == 0x002000, "until their colours come back from the server");
    loop(5000);
    check(state("light1").find("\"brightness\":51") != std::string::npos && broker.retained["bcd-clock/status"] == "online",
          "which still has them");

    broker.slow = true;
    restart();
    loop(2000);
    broker.sendHeld();
    loop(5000);
    broker.slow = false;
    check(light(1) == 0x330000 && light(2) == 0x002000, "and do from a slow server");

    home->setNotify1(0x0000ff);
    loop(500);
    broker.drop();
    home->setNotify1(0x00ff00);         // while disconnected
    loop(10000);
    check(light(1) == 0x00ff00 && state("light1").find("\"g\":255") != std::string::npos,
          "a change made while disconnected is kept");

    // A server that has forgotten everything
    broker.drop();
    broker.retained.clear();
    loop(10000);
    check(broker.retained.size() == 9 && light(1) == 0x00ff00, "everything is published again on reconnecting");

    home.reset();
    runFor(100);
    return summary();
}
