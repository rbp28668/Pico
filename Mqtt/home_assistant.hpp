#ifndef HOME_ASSISTANT_HPP
#define HOME_ASSISTANT_HPP

#include <string>
#include <vector>

#include "mqtt.hpp"

/// @file
/// Makes a board appear in Home Assistant as a device with lights, sensors and so
/// on, using its MQTT discovery. They are all set up by the board: nothing has to
/// be configured in Home Assistant except MQTT itself.
///
/// Create the entities and add() them to a HomeAssistant, all before the MQTT
/// client connects, then call run() regularly after MqttClient::run(). Everything
/// must last as long as the MQTT client.
///
/// As well as what mqtt.hpp lists, set MQTT_OUTPUT_RINGBUF_SIZE to 1024 in
/// lwipopts.h, as the messages that describe the entities are long.

/// Something shown in Home Assistant. Ids may have letters, digits, _ and -, and
/// names mustn't contain quotes or backslashes. The strings aren't copied.
class HaEntity
{
public:
    virtual ~HaEntity() = default;

protected:
    HaEntity(const char *component, const char *id, const char *name)
        : component(component), id(id), name(name) {}

    bool known = false;   // has a state to publish
    bool changed = false; // since it was last published

    virtual std::string state() const = 0;
    /// Adds any extra settings, each starting with a comma. topic is the entity's own.
    virtual void addConfig(std::string &json, const std::string &topic) const {}
    virtual void subscribe(MqttClient &mqtt, const std::string &topic) {}
    /// Called if nothing was remembered from before a restart.
    virtual void nothingToRestore() {}

private:
    friend class HomeAssistant;
    const char *component;
    const char *id;
    const char *name;
};

/// An on/off sensor, such as movement or a door.
class HaBinarySensor : public HaEntity
{
public:
    /// deviceClass is one of Home Assistant's, e.g. "motion", or nullptr.
    HaBinarySensor(const char *id, const char *name, const char *deviceClass = nullptr)
        : HaEntity("binary_sensor", id, name), deviceClass(deviceClass) {}

    void set(bool on);

protected:
    std::string state() const override { return on ? "ON" : "OFF"; }
    void addConfig(std::string &json, const std::string &topic) const override;

private:
    const char *deviceClass;
    bool on = false;
};

/// A number.
class HaSensor : public HaEntity
{
public:
    /// Changes are published at most once every intervalMs.
    HaSensor(const char *id, const char *name, const char *unit = nullptr, u32_t intervalMs = 60 * 1000)
        : HaEntity("sensor", id, name), unit(unit), intervalMs(intervalMs) {}

    void set(float value);

protected:
    std::string state() const override;
    void addConfig(std::string &json, const std::string &topic) const override;

private:
    const char *unit;
    u32_t intervalMs;
    u32_t lastSet = 0; // ms
    float value = 0;
};

/// A light with colour and brightness, controlled from Home Assistant or by set().
/// It is restored after a restart from what the MQTT server remembers.
class HaLight : public HaEntity
{
public:
    HaLight(const char *id, const char *name) : HaEntity("light", id, name) {}

    /// The colour to show as 0xRRGGBB, including the brightness. 0 if off.
    uint32_t rgb() const;
    void set(uint32_t rgb);

protected:
    std::string state() const override;
    void addConfig(std::string &json, const std::string &topic) const override;
    void subscribe(MqttClient &mqtt, const std::string &topic) override;
    void nothingToRestore() override;

private:
    struct Listener : MqttClient::Receiver
    {
        HaLight &light;
        void (HaLight::*received)(const std::string &json);
        std::string data;

        Listener(HaLight &light, void (HaLight::*received)(const std::string &))
            : light(light), received(received) {}
        void OnPublish(const char *topic, u32_t tot_len) override { data.clear(); }
        void OnData(const u8_t *data, u16_t len, u8_t flags) override;
    };
    Listener commands{*this, &HaLight::onCommand};
    Listener states{*this, &HaLight::onState};

    bool on = false;
    int brightness = 255; // these are kept while it is off
    int r = 255, g = 255, b = 255;

    void onCommand(const std::string &json);
    void onState(const std::string &json);
    void apply(const std::string &json);
    void update();
};

class HomeAssistant
{
public:
    /// deviceId has to be different for each board, and follows the rules for
    /// entity ids. deviceName is what Home Assistant shows.
    HomeAssistant(MqttClient &mqtt, const char *deviceId, const char *deviceName);

    void add(HaEntity &entity);

    /// Publishes whatever is needed.
    void run();

private:
    static const u32_t RESTORE_MS = 3000; // time allowed for remembered states to arrive

    MqttClient &mqtt;
    std::string deviceId;
    std::string deviceName;
    std::string statusTopic;
    std::vector<HaEntity *> entities;

    bool connected = false;
    u32_t connectedAt = 0;   // ms
    size_t described = 0;    // how many entities have been, on this connection
    bool online = false;     // has been published on this connection
    bool restored = false;   // or given up waiting

    std::string topicFor(const HaEntity &entity) const { return deviceId + "/" + entity.id; }
    bool describe(const HaEntity &entity);
    bool publish(const std::string &topic, const std::string &message);
};

#endif
