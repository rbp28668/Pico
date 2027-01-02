// An MQTT server for the tests, which the code being tested connects to through
// the real lwIP and its loopback interface.

#pragma once

#include <map>
#include <string>
#include <vector>

#include "lwip/apps/mqtt.h"
#include "lwip/init.h"
#include "lwip/netif.h"
#include "lwip/tcp.h"
#include "lwip/timeouts.h"

inline u32_t now = 0;       // ms
extern "C" u32_t sys_now() { return now; }

inline void runFor(int ms) {
    for (int i = 0; i < ms; i += 10) {
        now += 10;
        netif_poll_all();
        sys_check_timeouts();
    }
}

// Just enough of an MQTT server for the tests, for one client at a time.
class Broker {
public:
    // What it has received
    int connects = 0;
    std::string user, password;
    std::vector<std::string> subscriptions;
    std::vector<std::string> published;     // topic=message

    // How it should behave
    uint8_t connectResult = 0;              // 5 refuses the login
    std::string refuseTopic;                // subscription to refuse
    bool ignoreSubscriptions = false;

    // Whether to act as a real server does: remember retained messages, pass
    // messages on to subscribers, and publish the will if the client disappears.
    // Otherwise it only records what it receives.
    bool real = false;
    std::map<std::string, std::string> retained;
    bool slow = false;      // hold back retained messages until sendHeld()

    void sendHeld() {
        for (const std::string& topic : held) publish(topic, retained[topic]);
        held.clear();
    }

    // Something published by another client, such as Home Assistant.
    void fromOthers(const std::string& topic, const std::string& message, int qos = 0) {
        if (client) deliver(topic, message, qos);
    }

    void listen() {
        tcp_pcb* listener = tcp_new();
        tcp_bind(listener, IP_ADDR_ANY, MQTT_PORT);
        listener = tcp_listen(listener);
        tcp_arg(listener, this);
        tcp_accept(listener, [](void* arg, tcp_pcb* pcb, err_t) { return ((Broker*)arg)->accept(pcb); });
    }

    void publish(const std::string& topic, const std::string& message, int qos = 0) {
        std::string body;
        body += (char)(topic.size() >> 8);
        body += (char)topic.size();
        body += topic;
        if (qos) body += std::string("\x00\x07", 2);    // packet id
        body += message;

        std::string header(1, (char)(0x30 | qos << 1));
        size_t length = body.size();
        do {
            uint8_t b = length % 128;
            length /= 128;
            header += (char)(length ? b | 128 : b);
        } while (length);
        send(header + body);
    }

    // Breaks the connection, as if the server had crashed.
    void drop() {
        tcp_arg(client, nullptr);
        tcp_recv(client, nullptr);
        tcp_err(client, nullptr);
        tcp_abort(client);
        lost();
    }

private:
    tcp_pcb* client = nullptr;
    std::string input;
    std::vector<std::string> wanted;        // subscriptions on this connection
    std::vector<std::string> held;          // topics
    std::string willTopic, will;
    bool willRetained = false;

    void lost() {
        client = nullptr;
        if (real && willRetained && !willTopic.empty()) retained[willTopic] = will;
    }

    static bool matches(const std::string& subscription, const std::string& topic) {
        return subscription == topic;       // no wildcards
    }

    void deliver(const std::string& topic, const std::string& message, int qos = 0) {
        for (const std::string& s : wanted) if (matches(s, topic)) publish(topic, message, qos);
    }

    err_t accept(tcp_pcb* pcb) {
        client = pcb;
        input.clear();
        wanted.clear();
        tcp_arg(pcb, this);
        tcp_recv(pcb, [](void* arg, tcp_pcb* pcb, pbuf* p, err_t) { return ((Broker*)arg)->receive(pcb, p); });
        tcp_err(pcb, [](void* arg, err_t) { ((Broker*)arg)->lost(); });
        return ERR_OK;
    }

    void send(const std::string& data) {
        tcp_write(client, data.data(), data.size(), TCP_WRITE_FLAG_COPY);
        tcp_output(client);
    }

    err_t receive(tcp_pcb* pcb, pbuf* p) {
        if (!p) {
            tcp_close(pcb);
            lost();
            return ERR_OK;
        }
        for (pbuf* q = p; q; q = q->next) input.append((char*)q->payload, q->len);
        tcp_recved(pcb, p->tot_len);
        pbuf_free(p);
        while (takePacket()) {}
        return ERR_OK;
    }

    // Handles the first packet of the input, if it has all arrived.
    bool takePacket() {
        size_t length = 0, scale = 1, i = 1;
        uint8_t b;
        do {
            if (i >= input.size()) return false;
            b = input[i++];
            length += (b & 127) * scale;
            scale *= 128;
        } while (b & 128);
        if (input.size() < i + length) return false;

        uint8_t type = input[0];
        std::string body = input.substr(i, length);
        input.erase(0, i + length);
        handle(type, body);
        return true;
    }

    static std::string takeString(const std::string& body, size_t& pos) {
        size_t length = (uint8_t)body[pos] << 8 | (uint8_t)body[pos + 1];
        std::string s = body.substr(pos + 2, length);
        pos += 2 + length;
        return s;
    }

    void handle(uint8_t type, const std::string& body) {
        size_t pos = 0;
        switch (type >> 4) {
            case 1: {   // CONNECT
                ++connects;
                takeString(body, pos);      // protocol name
                ++pos;                      // level
                uint8_t flags = body[pos];
                pos += 3;                   // flags and keep alive
                takeString(body, pos);      // client name
                willTopic.clear();
                willRetained = flags & 0x20;
                if (flags & 0x04) { willTopic = takeString(body, pos); will = takeString(body, pos); }
                if (flags & 0x80) user = takeString(body, pos);
                if (flags & 0x40) password = takeString(body, pos);
                send(std::string("\x20\x02\x00", 3) + (char)connectResult);
                break;
            }
            case 3: {   // PUBLISH
                int qos = (type >> 1) & 3;
                std::string topic = takeString(body, pos);
                std::string id;
                if (qos) { id = body.substr(pos, 2); pos += 2; }
                published.push_back(topic + "=" + body.substr(pos));
                if (qos == 1) send(std::string("\x40\x02", 2) + id);
                if (real) {
                    if (type & 1) retained[topic] = body.substr(pos);
                    deliver(topic, body.substr(pos));
                }
                break;
            }
            case 8: {   // SUBSCRIBE
                if (ignoreSubscriptions) break;
                pos = 2;
                std::string topic = takeString(body, pos);
                subscriptions.push_back(topic);
                send(std::string("\x90\x03", 2) + body.substr(0, 2) + (char)(topic == refuseTopic ? 0x80 : 1));
                wanted.push_back(topic);
                if (real && retained.count(topic)) held.push_back(topic);
                if (!slow) sendHeld();
                break;
            }
        }
    }
};
inline Broker broker;
