#ifndef WEATHER_PUBLISHER_HPP
#define WEATHER_PUBLISHER_HPP

#include <cstdint>
#include "../Mqtt/mqtt.hpp"

// Publishes the readings as JSON, in the same format as the /data web page.
// Call run() regularly from the main loop.
class WeatherPublisher {
    static const uint32_t INTERVAL_MS = 60 * 1000;

    MqttClient& mqtt;
    const char* topic;
    uint32_t lastSample = 0;    // letterbox.samples when last published
    uint32_t lastTime = 0;      // ms

    public:
    WeatherPublisher(MqttClient& mqtt, const char* topic);
    void run();
};

#endif
