#include "home_control.hpp"

HomeControl::HomeControl(BcdDisplay &display, const char *deviceId, const char *deviceName)
    : display(display), mqtt(deviceId), homeAssistant(mqtt, deviceId, deviceName)
{
    homeAssistant.add(light1);
    homeAssistant.add(light2);
    homeAssistant.add(movement);
    homeAssistant.add(lightLevel);
}

void HomeControl::begin(const char *host, const char *user, const char *password)
{
    mqtt.setCredentials(user, password);
    mqtt.begin(host);
}

void HomeControl::setSensors(bool moving, uint16_t light)
{
    movement.set(moving);
    lightLevel.set(light);
}

void HomeControl::run()
{
    mqtt.run();
    homeAssistant.run();

    if (light1.rgb() != shown1 || light2.rgb() != shown2)
    {
        shown1 = light1.rgb();
        shown2 = light2.rgb();
        display.setNotify1(shown1);
        display.setNotify2(shown2);
        display.redraw();
    }
}
