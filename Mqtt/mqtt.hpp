#ifndef MQTT_CLIENT_HPP
#define MQTT_CLIENT_HPP

#include <cstddef>
#include <list>
#include <string>

#include "lwip/apps/mqtt.h"

/// @brief MQTT client for publishing and subscribing, using lwIP's MQTT app.
///
/// A project using this needs to:
///  - compile Mqtt/mqtt.cpp and link pico_lwip_mqtt
///  - allow for an extra timer in lwipopts.h, e.g.
///      #define MEMP_NUM_SYS_TIMEOUT (LWIP_NUM_SYS_TIMEOUT_INTERNAL + 1)
///  - set LWIP_DNS to 1 if begin() is given host names rather than IP addresses
///  - keep servicing lwIP, e.g. by calling cyw43_arch_poll() in its main loop
///
/// lwIP limits message sizes: MQTT_OUTPUT_RINGBUF_SIZE (default 256) must hold an
/// outgoing topic and payload, and MQTT_VAR_HEADER_BUFFER_LEN (default 128) the
/// longest incoming topic plus 8. Both can be raised in lwipopts.h.
///
/// All calls and callbacks belong in the same context as lwIP. Don't destroy the
/// client from one of its callbacks.
class MqttClient
{
public:
    /// @brief Implement this to receive messages for a subscription. It must
    /// outlive the client.
    class Receiver
    {
    public:
        virtual ~Receiver() = default;

        /// A message is arriving: its topic (only valid during the call) and the
        /// total length of its data.
        virtual void OnPublish(const char *topic, u32_t tot_len) {}

        /// The message's data, in one or more parts. flags has MQTT_DATA_FLAG_LAST
        /// set for the last part, which can be empty.
        virtual void OnData(const u8_t *data, u16_t len, u8_t flags) = 0;

        /// Result of the subscription: ERR_OK if the server accepted it, ERR_ABRT
        /// if it refused, ERR_TIMEOUT if it didn't answer (it will be retried).
        virtual void OnRequest(err_t err) {}
    };

    explicit MqttClient(const char *clientName);
    ~MqttClient();

    MqttClient(const MqttClient &) = delete;
    MqttClient &operator=(const MqttClient &) = delete;

    /// Sets the login to use from the next connect().
    void setCredentials(const char *user, const char *password);

    /// Sets a message for the server to publish if the connection is lost, from the
    /// next connect(). Up to 255 characters each.
    void setWill(const char *topic, const char *message, bool retain = false);

    /// Connects to a server, given by host name or IP address, and stays connected.
    /// run() does the work, so call that regularly from the main loop. WiFi must be
    /// up. Once this is used the client must not be destroyed, as a host name lookup
    /// can't be cancelled.
    void begin(const char *host, u16_t port = MQTT_PORT);

    /// Connects if necessary, after begin(). Waits a few seconds between attempts.
    void run();

    /// An alternative to begin() and run(), for managing the connection directly.
    /// Starts connecting, returning true if that has begun. It finishes later, when
    /// isConnected() becomes true. If the connection fails or is lost, both
    /// isConnected() and isConnecting() are false: call connect() again to retry.
    bool connect(const ip_addr_t *ip_addr, u16_t port = MQTT_PORT);

    /// Disconnects, and stops run() from reconnecting.
    void disconnect();

    bool isConnected() const;
    bool isConnecting() const { return connecting; }

    /// Queues a message to send. The topic and message are copied. Returns false if
    /// not connected, if too many messages are waiting, or if it is too long.
    bool publish(const char *topic, const char *message, u8_t qos = 1, bool retain = false);
    bool publishData(const char *topic, const void *data, u16_t len, u8_t qos = 1, bool retain = false);

    /// Subscribes to a topic, which may contain the + and # wildcards. This can be
    /// called before connecting, and is repeated after each reconnection. Returns
    /// false if the topic is empty or too long, or the QoS is not 0 to 2.
    bool subscribe(const char *topic, Receiver *receiver, u8_t qos = 1);

    /// True if a topic matches a subscription that may contain wildcards.
    static bool topicMatches(const char *subscription, const char *topic);

private:
    struct Subscription
    {
        MqttClient *owner;
        std::string topic;
        Receiver *receiver;
        u8_t qos;
        bool requested; // sent to the server on this connection
        bool receiving; // matches the message now arriving
    };

    mqtt_client_t *client = nullptr;
    bool connecting = false;
    std::string name;

    // For begin() and run()
    std::string host;
    u16_t port = MQTT_PORT;
    bool resolving = false;
    bool attempted = false;
    u32_t lastAttempt = 0; // ms

    std::string user;
    std::string password;
    std::string willTopic;
    std::string willMessage;
    bool willRetain = false;
    std::list<Subscription> subscriptions; // a list so that entries don't move

    void requestSubscriptions();

    // Callbacks from lwIP
    static void resolvedCallback(const char *name, const ip_addr_t *ip_addr, void *arg);
    static void connectionCallback(mqtt_client_t *client, void *arg, mqtt_connection_status_t status);
    static void incomingPublishCallback(void *arg, const char *topic, u32_t tot_len);
    static void incomingDataCallback(void *arg, const u8_t *data, u16_t len, u8_t flags);
    static void publishedCallback(void *arg, err_t err);
    static void subscribedCallback(void *arg, err_t err);
};

#endif
