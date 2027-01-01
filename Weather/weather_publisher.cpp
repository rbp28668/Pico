#include "weather_publisher.hpp"
#include "letterbox.hpp"
#include "lwip/sys.h"

WeatherPublisher::WeatherPublisher(MqttClient& mqtt, const char* topic)
: mqtt(mqtt), topic(topic) {
}

void WeatherPublisher::run() {
    if(!mqtt.isConnected()) return;

    // Only publish new readings, so that nothing is sent if the sensors stop.
    uint32_t sample = letterbox.samples;
    if(sample == lastSample) return;

    uint32_t now = sys_now();
    if(lastSample != 0 && now - lastTime < INTERVAL_MS) return;

    if(mqtt.publish(topic, letterbox.json().c_str())) {
        lastSample = sample;
        lastTime = now;
    }
}
