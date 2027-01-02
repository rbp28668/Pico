#include "mqtt.hpp"

#include <cstdio>
#include <cstring>

#include "lwip/dns.h"
#include "lwip/sys.h"

namespace
{
    const u16_t KEEP_ALIVE_SECONDS = 60; // so that a dead connection is noticed
    const u32_t RETRY_MS = 5000;
}

MqttClient::MqttClient(const char *clientName) : name(clientName)
{
}

MqttClient::~MqttClient()
{
    if (client)
    {
        mqtt_disconnect(client);
        mqtt_client_free(client);
    }
}

void MqttClient::setCredentials(const char *user, const char *password)
{
    this->user = user ? user : "";
    this->password = password ? password : "";
}

void MqttClient::setWill(const char *topic, const char *message, bool retain)
{
    willTopic = topic ? topic : "";
    willMessage = message ? message : "";
    willRetain = retain;
}

void MqttClient::begin(const char *host, u16_t port)
{
    disconnect();
    this->host = host;
    this->port = port;
    attempted = false;
}

void MqttClient::run()
{
    if (host.empty() || resolving || connecting || isConnected())
        return;

    u32_t now = sys_now();
    if (attempted && now - lastAttempt < RETRY_MS)
        return;
    attempted = true;
    lastAttempt = now;

    ip_addr_t address;
    err_t err = dns_gethostbyname(host.c_str(), &address, resolvedCallback, this);
    if (err == ERR_OK)
        connect(&address, port); // an IP address, or a name already looked up
    else if (err == ERR_INPROGRESS)
        resolving = true;
    else
        printf("MQTT can't look up %s: %d\n", host.c_str(), err);
}

void MqttClient::resolvedCallback(const char *name, const ip_addr_t *ip_addr, void *arg)
{
    MqttClient *self = static_cast<MqttClient *>(arg);
    if (!self->resolving || self->host != name)
        return; // no longer wanted

    self->resolving = false;
    if (ip_addr)
        self->connect(ip_addr, self->port);
    else
        printf("MQTT can't find %s\n", name);
}

bool MqttClient::connect(const ip_addr_t *ip_addr, u16_t port)
{
    if (!client)
    {
        client = mqtt_client_new();
        if (!client)
            return false;
        mqtt_set_inpub_callback(client, incomingPublishCallback, incomingDataCallback, this);
    }

    mqtt_connect_client_info_t info;
    memset(&info, 0, sizeof(info));
    info.client_id = name.c_str();
    info.client_user = user.empty() ? nullptr : user.c_str();
    info.client_pass = password.empty() ? nullptr : password.c_str();
    info.keep_alive = KEEP_ALIVE_SECONDS;
    if (!willTopic.empty())
    {
        info.will_topic = willTopic.c_str();
        info.will_msg = willMessage.c_str();
        info.will_qos = 1;
        info.will_retain = willRetain;
    }

    // lwIP copies what it needs from info
    err_t err = mqtt_client_connect(client, ip_addr, port, connectionCallback, this, &info);
    if (err != ERR_OK)
    {
        printf("MQTT connect failed: %d\n", err);
        return false;
    }
    connecting = true;
    return true;
}

void MqttClient::disconnect()
{
    host.clear();
    resolving = false;
    connecting = false;
    if (client)
        mqtt_disconnect(client);
}

bool MqttClient::isConnected() const
{
    return client && mqtt_client_is_connected(client);
}

bool MqttClient::publish(const char *topic, const char *message, u8_t qos, bool retain)
{
    size_t len = strlen(message);
    return len <= 0xFFFF && publishData(topic, message, (u16_t)len, qos, retain);
}

bool MqttClient::publishData(const char *topic, const void *data, u16_t len, u8_t qos, bool retain)
{
    if (!isConnected() || qos > 2)
        return false;
    return mqtt_publish(client, topic, data, len, qos, retain, publishedCallback, this) == ERR_OK;
}

bool MqttClient::subscribe(const char *topic, Receiver *receiver, u8_t qos)
{
    // The request adds up to 10 bytes to the topic, and has to fit lwIP's buffer
    size_t len = strlen(topic);
    if (len == 0 || len + 10 > MQTT_OUTPUT_RINGBUF_SIZE || !receiver || qos > 2)
        return false;

    subscriptions.push_back({this, topic, receiver, qos, false, false});
    requestSubscriptions();
    return true;
}

// Sends any subscriptions the server hasn't been asked for on this connection. lwIP
// only allows a few requests at once, so this is called again as each one finishes.
void MqttClient::requestSubscriptions()
{
    if (!isConnected())
        return;

    for (Subscription &s : subscriptions)
    {
        if (s.requested)
            continue;
        if (mqtt_subscribe(client, s.topic.c_str(), s.qos, subscribedCallback, &s) != ERR_OK)
            return;
        s.requested = true;
    }
}

bool MqttClient::topicMatches(const char *subscription, const char *topic)
{
    const char *s = subscription;
    const char *t = topic;
    while (*s)
    {
        if (*s == '#')
            return true;
        if (*s == '+')
        {
            while (*t && *t != '/')
                ++t;
            ++s;
        }
        else if (*s == *t)
        {
            ++s;
            ++t;
        }
        else
        {
            // "a/#" also matches "a" itself
            return *t == 0 && strcmp(s, "/#") == 0;
        }
    }
    return *t == 0;
}

void MqttClient::connectionCallback(mqtt_client_t *, void *arg, mqtt_connection_status_t status)
{
    MqttClient *self = static_cast<MqttClient *>(arg);
    self->connecting = false;

    // Neither the server nor lwIP remembers anything from an earlier connection
    for (Subscription &s : self->subscriptions)
    {
        s.requested = false;
        s.receiving = false;
    }

    if (status == MQTT_CONNECT_ACCEPTED)
    {
        printf("MQTT connected\n");
        self->requestSubscriptions();
    }
    else
    {
        printf("MQTT disconnected: %d\n", status);
    }
}

void MqttClient::incomingPublishCallback(void *arg, const char *topic, u32_t tot_len)
{
    MqttClient *self = static_cast<MqttClient *>(arg);

    // The data arrives separately without its topic, so note who it is for. Do this
    // before calling any receiver, in case one adds a subscription.
    for (Subscription &s : self->subscriptions)
        s.receiving = topicMatches(s.topic.c_str(), topic);

    for (Subscription &s : self->subscriptions)
        if (s.receiving)
            s.receiver->OnPublish(topic, tot_len);
}

void MqttClient::incomingDataCallback(void *arg, const u8_t *data, u16_t len, u8_t flags)
{
    MqttClient *self = static_cast<MqttClient *>(arg);
    for (Subscription &s : self->subscriptions)
        if (s.receiving)
            s.receiver->OnData(data, len, flags);
}

void MqttClient::publishedCallback(void *arg, err_t err)
{
    if (err != ERR_OK)
        printf("MQTT publish failed: %d\n", err);

    // A request has finished, so there may now be room for a waiting subscription
    static_cast<MqttClient *>(arg)->requestSubscriptions();
}

void MqttClient::subscribedCallback(void *arg, err_t err)
{
    Subscription *s = static_cast<Subscription *>(arg);
    if (err == ERR_TIMEOUT)
        s->requested = false; // ask again
    s->receiver->OnRequest(err);
    s->owner->requestSubscriptions();
}
