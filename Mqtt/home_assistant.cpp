#include "home_assistant.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "lwip/sys.h"

namespace
{
    const size_t MAX_RECEIVED = 512;

    // Finds a value in JSON that is known to be simple, as Home Assistant's light
    // commands are: each name is only used once. Returns nullptr if it isn't there.
    const char *findValue(const std::string &json, const char *name)
    {
        std::string quoted = std::string("\"") + name + "\"";
        size_t pos = json.find(quoted);
        if (pos == std::string::npos)
            return nullptr;
        const char *p = json.c_str() + pos + quoted.size();
        while (*p == ' ' || *p == ':')
            ++p;
        return p;
    }

    // Updates a value between 0 and 255, if it's there.
    void readByte(const std::string &json, const char *name, int &value)
    {
        const char *p = findValue(json, name);
        if (!p)
            return;
        char *end;
        long number = strtol(p, &end, 10);
        if (end != p)
            value = number < 0 ? 0 : number > 255 ? 255 : (int)number;
    }

    // a * b / c, rounded
    int scale(int a, int b, int c)
    {
        return (a * b + c / 2) / c;
    }
}

// ---------------------------------------------------------------- Sensors ---

void HaBinarySensor::set(bool value)
{
    if (known && value == on)
        return;
    on = value;
    known = changed = true;
}

void HaBinarySensor::addConfig(std::string &json, const std::string &) const
{
    if (deviceClass)
        json += std::string(",\"device_class\":\"") + deviceClass + "\"";
}

void HaSensor::set(float newValue)
{
    u32_t now = sys_now();
    if (known && (newValue == value || now - lastSet < intervalMs))
        return;
    if (!std::isfinite(newValue))
        return;
    value = newValue;
    lastSet = now;
    known = changed = true;
}

std::string HaSensor::state() const
{
    char buffer[24];
    snprintf(buffer, sizeof(buffer), "%.6g", value);
    return buffer;
}

void HaSensor::addConfig(std::string &json, const std::string &) const
{
    json += ",\"state_class\":\"measurement\"";
    if (unit)
        json += std::string(",\"unit_of_measurement\":\"") + unit + "\"";
}

// ------------------------------------------------------------------ Light ---

uint32_t HaLight::rgb() const
{
    if (!on)
        return 0;
    return (uint32_t)scale(r, brightness, 255) << 16 | (uint32_t)scale(g, brightness, 255) << 8 | (uint32_t)scale(b, brightness, 255);
}

void HaLight::set(uint32_t rgb)
{
    int red = rgb >> 16 & 0xFF, green = rgb >> 8 & 0xFF, blue = rgb & 0xFF;
    int most = std::max(red, std::max(green, blue));
    on = most > 0;
    if (on)
    {
        // Home Assistant has the brightness separately from the colour
        brightness = most;
        r = scale(red, 255, most);
        g = scale(green, 255, most);
        b = scale(blue, 255, most);
    }
    update();
}

// Its state is now known, so mustn't be replaced by what the server remembers.
void HaLight::update()
{
    known = changed = true;
}

void HaLight::nothingToRestore()
{
    if (!known)
        update();
}

void HaLight::apply(const std::string &json)
{
    if (const char *value = findValue(json, "state"))
        on = strncmp(value, "\"ON\"", 4) == 0;
    readByte(json, "brightness", brightness);
    readByte(json, "r", r);
    readByte(json, "g", g);
    readByte(json, "b", b);
}

void HaLight::onCommand(const std::string &json)
{
    apply(json);
    update();
}

void HaLight::onState(const std::string &json)
{
    // After a restart this is the state from before it. At any other time it's
    // only what has just been published.
    if (known || json.empty())
        return;
    apply(json);
    update();
}

std::string HaLight::state() const
{
    char buffer[120];
    snprintf(buffer, sizeof(buffer),
             "{\"state\":\"%s\",\"brightness\":%d,\"color_mode\":\"rgb\",\"color\":{\"r\":%d,\"g\":%d,\"b\":%d}}",
             on ? "ON" : "OFF", brightness, r, g, b);
    return buffer;
}

void HaLight::addConfig(std::string &json, const std::string &topic) const
{
    json += ",\"schema\":\"json\",\"command_topic\":\"" + topic + "/set\""
            ",\"brightness\":true,\"supported_color_modes\":[\"rgb\"],\"flash\":false,\"transition\":false";
}

void HaLight::subscribe(MqttClient &mqtt, const std::string &topic)
{
    mqtt.subscribe((topic + "/set").c_str(), &commands);
    mqtt.subscribe((topic + "/state").c_str(), &states);
}

void HaLight::Listener::OnData(const u8_t *part, u16_t len, u8_t flags)
{
    if (data.size() + len <= MAX_RECEIVED)
        data.append((const char *)part, len);
    if (flags & MQTT_DATA_FLAG_LAST)
        (light.*received)(data);
}

// ---------------------------------------------------------- HomeAssistant ---

HomeAssistant::HomeAssistant(MqttClient &mqtt, const char *deviceId, const char *deviceName)
    : mqtt(mqtt), deviceId(deviceId), deviceName(deviceName), statusTopic(this->deviceId + "/status")
{
    // The server publishes this if the board disappears
    mqtt.setWill(statusTopic.c_str(), "offline", true);
}

void HomeAssistant::add(HaEntity &entity)
{
    entities.push_back(&entity);
    entity.subscribe(mqtt, topicFor(entity));
}

void HomeAssistant::run()
{
    if (!mqtt.isConnected())
    {
        connected = false;
        return;
    }
    if (!connected)
    {
        // Publish everything again, in case the server has forgotten it
        connected = true;
        connectedAt = sys_now();
        described = 0;
        online = false;
        for (HaEntity *entity : entities)
            entity->changed = entity->known;
    }

    // Publishing fails if too much is waiting to be sent, so carry on next time
    for (; described < entities.size(); ++described)
        if (!describe(*entities[described]))
            return;

    if (!online && !publish(statusTopic, "online"))
        return;
    online = true;

    if (!restored && sys_now() - connectedAt >= RESTORE_MS)
    {
        restored = true;
        for (HaEntity *entity : entities)
            entity->nothingToRestore();
    }

    for (HaEntity *entity : entities)
    {
        if (!entity->changed)
            continue;
        if (!publish(topicFor(*entity) + "/state", entity->state()))
            return;
        entity->changed = false;
    }
}

bool HomeAssistant::describe(const HaEntity &entity)
{
    std::string topic = topicFor(entity);
    std::string uniqueId = deviceId + "_" + entity.id;
    std::string json = std::string("{\"name\":\"") + entity.name + "\",\"unique_id\":\"" + uniqueId +
                       "\",\"state_topic\":\"" + topic + "/state\",\"availability_topic\":\"" + statusTopic + "\"";
    entity.addConfig(json, topic);
    json += ",\"device\":{\"identifiers\":[\"" + deviceId + "\"],\"name\":\"" + deviceName + "\"}}";
    return publish(std::string("homeassistant/") + entity.component + "/" + uniqueId + "/config", json);
}

// Everything is retained, so that Home Assistant gets it when it starts.
bool HomeAssistant::publish(const std::string &topic, const std::string &message)
{
    if (topic.size() + message.size() + 10 > MQTT_OUTPUT_RINGBUF_SIZE)
    {
        printf("MQTT_OUTPUT_RINGBUF_SIZE is too small for %s\n", topic.c_str());
        return true; // it never will be sent, so don't hold up the rest
    }
    return mqtt.publish(topic.c_str(), message.c_str(), 1, true);
}
