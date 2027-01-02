#ifndef HOME_CONTROL_HPP
#define HOME_CONTROL_HPP

#include "../Mqtt/home_assistant.hpp"
#include "display.hpp"

/// @brief Connects the clock to Home Assistant: the two notification lights, the
/// movement sensor and the light level. The lights also work without it.
class HomeControl
{
    BcdDisplay &display;

    MqttClient mqtt;
    HomeAssistant homeAssistant;

    HaLight light1{"light1", "Light 1"};
    HaLight light2{"light2", "Light 2"};
    HaBinarySensor movement{"movement", "Movement", "motion"};
    HaSensor lightLevel{"light_level", "Light level"};

    // Colours being displayed
    uint32_t shown1 = 0;
    uint32_t shown2 = 0;

public:
    /// @param deviceId has to be different for each clock.
    HomeControl(BcdDisplay &display, const char *deviceId, const char *deviceName);

    /// @brief Connects to the MQTT server, once WiFi is up.
    void begin(const char *host, const char *user, const char *password);

    /// @brief Call whenever the sensors are read.
    void setSensors(bool moving, uint16_t light);

    void setNotify1(uint32_t rgb) { light1.set(rgb); }
    void setNotify2(uint32_t rgb) { light2.set(rgb); }

    /// @brief Call regularly from the main loop.
    void run();
};

#endif
