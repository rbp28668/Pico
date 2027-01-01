// The MQTT client, and Weather's use of it, against a small broker. Both run on
// the real lwIP, connected by its loopback interface.

#include <cstring>
#include <functional>
#include <vector>

#include "check.hpp"
#include "lwip/init.h"
#include "lwip/netif.h"
#include "lwip/tcp.h"
#include "lwip/timeouts.h"
#include "../Mqtt/mqtt.hpp"
#include "../Weather/letterbox.hpp"
#include "../Weather/weather_publisher.hpp"

Letterbox letterbox;

static u32_t now = 0;       // ms
extern "C" u32_t sys_now() { return now; }

static void runFor(int ms) {
    for (int i = 0; i < ms; i += 10) {
        now += 10;
        netif_poll_all();
        sys_check_timeouts();
    }
}

// ----------------------------------------------------------------- Broker ---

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
        client = nullptr;
    }

private:
    tcp_pcb* client = nullptr;
    std::string input;

    err_t accept(tcp_pcb* pcb) {
        client = pcb;
        input.clear();
        tcp_arg(pcb, this);
        tcp_recv(pcb, [](void* arg, tcp_pcb* pcb, pbuf* p, err_t) { return ((Broker*)arg)->receive(pcb, p); });
        tcp_err(pcb, [](void* arg, err_t) { ((Broker*)arg)->client = nullptr; });
        return ERR_OK;
    }

    void send(const std::string& data) {
        tcp_write(client, data.data(), data.size(), TCP_WRITE_FLAG_COPY);
        tcp_output(client);
    }

    err_t receive(tcp_pcb* pcb, pbuf* p) {
        if (!p) {
            tcp_close(pcb);
            client = nullptr;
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
                break;
            }
            case 8: {   // SUBSCRIBE
                if (ignoreSubscriptions) break;
                pos = 2;
                std::string topic = takeString(body, pos);
                subscriptions.push_back(topic);
                send(std::string("\x90\x03", 2) + body.substr(0, 2) + (char)(topic == refuseTopic ? 0x80 : 1));
                break;
            }
        }
    }
};
static Broker broker;

// Records what a subscription receives.
struct Recorder : MqttClient::Receiver {
    std::string topic, data;
    int started = 0, finished = 0;
    std::vector<int> results;
    std::function<void()> onStart;

    void OnPublish(const char* t, u32_t) override {
        topic = t;
        data.clear();
        ++started;
        if (onStart) onStart();
    }
    void OnData(const u8_t* d, u16_t length, u8_t flags) override {
        data.append((const char*)d, length);
        if (flags & MQTT_DATA_FLAG_LAST) ++finished;
    }
    void OnRequest(err_t result) override { results.push_back(result); }
};

// ------------------------------------------------------------------ Tests ---

static void testTopics() {
    auto matches = MqttClient::topicMatches;
    check(matches("a/b", "a/b") && !matches("a/b", "a/c") && !matches("a/b", "a/bc") && !matches("a", "a/b") &&
          !matches("a/b", "a"), "plain topics");
    check(matches("a/+/c", "a/x/c") && !matches("a/+", "a/x/c") && matches("+/b", "/b") && matches("a/+", "a/"), "+ wildcard");
    check(matches("a/#", "a/x/c") && matches("a/#", "a") && matches("#", "x/y"), "# wildcard");
}

static void testClient(const ip_addr_t* address) {
    const std::string TOO_LONG(MQTT_OUTPUT_RINGBUF_SIZE, 'a');
    MqttClient client("pico");
    Recorder numbered[8], wildcard;

    check(!client.publish("x", "y") && !client.isConnected(), "publish refused before connecting");
    for (int i = 0; i < 8; ++i) client.subscribe(("t/" + std::to_string(i)).c_str(), &numbered[i]);
    client.subscribe("t/+", &wildcard);
    check(!client.subscribe("", &wildcard) && !client.subscribe(TOO_LONG.c_str(), &wildcard), "bad topics refused");

    client.setCredentials("bob", "secret");
    check(client.connect(address) && client.isConnecting() && !client.isConnected(), "connect starts");
    runFor(3000);
    check(client.isConnected() && !client.isConnecting(), "connected");
    check(broker.user == "bob" && broker.password == "secret", "login sent");
    check(broker.subscriptions.size() == 9, "more subscriptions than lwIP allows at a time all sent once");
    check(numbered[7].results == std::vector<int>{ERR_OK}, "subscription result reported");

    broker.publish("t/3", "hello", 1);
    runFor(500);
    check(numbered[3].topic == "t/3" && numbered[3].data == "hello" && numbered[3].finished == 1, "message reaches its receiver");
    check(wildcard.data == "hello" && wildcard.finished == 1, "and the wildcard one");
    check(numbered[2].started == 0, "and no other");

    const std::string LONG(1000, 'z');
    broker.publish("t/1", LONG);
    runFor(500);
    check(numbered[1].data == LONG && numbered[1].finished == 1, "long message in parts");
    broker.publish("t/2", "");
    runFor(500);
    check(numbered[2].finished == 1 && numbered[2].data.empty(), "empty message");

    Recorder late;
    bool subscribed = false;
    numbered[4].onStart = [&] {
        if (!subscribed) client.subscribe("t/4", &late);
        subscribed = true;
    };
    broker.publish("t/4", "first");
    runFor(500);
    check(late.started == 0 && numbered[4].data == "first", "subscribing from a callback");
    broker.publish("t/4", "second");
    runFor(500);
    check(late.data == "second", "takes effect from the next message");

    check(client.publish("out", "1", 0) && client.publish("out", "2", 1, true) && client.publishData("bin", "a\0b", 3), "publish accepted");
    runFor(1000);
    check(broker.published == std::vector<std::string>{"out=1", "out=2", std::string("bin=a\0b", 7)}, "published, including binary");
    check(!client.publish("x", "y", 3), "bad QoS refused");
    check(!client.publish("x", TOO_LONG.c_str()), "message that's too long refused");

    int accepted = 0;
    for (int i = 0; i < 10; ++i) accepted += client.publish("f", "x");
    check(accepted == 4, "reports when too many are waiting");
    runFor(1000);
    broker.published.clear();
    accepted = 0;
    for (int i = 0; i < 200; ++i) {
        accepted += client.publish("g", "x");
        runFor(50);
    }
    check(accepted == 200 && broker.published.size() == 200, "200 messages, none lost");

    broker.subscriptions.clear();
    broker.drop();
    runFor(1000);
    check(!client.isConnected() && !client.isConnecting() && !client.publish("x", "y"), "lost connection noticed");
    check(client.connect(address), "reconnect starts");
    runFor(3000);
    check(client.isConnected() && broker.subscriptions.size() == 10, "subscriptions repeated on reconnecting");
    broker.publish("t/5", "again");
    runFor(500);
    check(numbered[5].data == "again", "messages arrive after reconnecting");

    Recorder refused;
    broker.refuseTopic = "no";
    client.subscribe("no", &refused);
    runFor(500);
    check(refused.results == std::vector<int>{ERR_ABRT}, "refused subscription reported");

    Recorder slow;
    broker.ignoreSubscriptions = true;
    client.subscribe("slow", &slow);
    runFor(40000);
    check(!slow.results.empty() && slow.results[0] == ERR_TIMEOUT, "unanswered subscription times out");
    broker.ignoreSubscriptions = false;
    runFor(40000);
    check(!slow.results.empty() && slow.results.back() == ERR_OK, "and is retried");

    Recorder queued;
    while (client.publish("h", "x")) {}
    client.subscribe("queued", &queued);
    runFor(1000);
    check(queued.results == std::vector<int>{ERR_OK}, "subscription waits for room among the messages being sent");

    client.disconnect();
    runFor(500);
    check(!client.isConnected(), "disconnect");
    broker.connectResult = 5;
    client.connect(address);
    runFor(2000);
    check(!client.isConnected() && !client.isConnecting(), "refused login noticed");
    broker.connectResult = 0;
    client.connect(address);
    runFor(2000);
    check(client.isConnected(), "connects after that");
    check(!client.connect(address) && client.isConnected() && !client.isConnecting(), "connect does nothing while connected");

    // Destroyed while connected here, and while connecting below. The address
    // sanitiser reports any callback to a client that has gone.
}

static void testWeather() {
    // Never destroyed, as begin() requires.
    static MqttClient client("weather");
    static WeatherPublisher publisher(client, "weather");

    auto loop = [&](int ms) {
        for (int i = 0; i < ms; i += 10) {
            client.run();
            publisher.run();
            runFor(10);
        }
    };
    auto newReading = [] { letterbox.samples = letterbox.samples + 1; };

    broker.published.clear();
    int connects = broker.connects;
    loop(20000);
    check(broker.connects == connects && !client.isConnecting(), "nothing happens without begin()");

    client.begin("127.0.0.1");
    loop(3000);
    check(client.isConnected(), "begin() connects");
    check(broker.published.empty(), "nothing published before the first reading");

    // About as long as the message can get.
    letterbox.pressure = 1013.25f;
    letterbox.humidity = 45.5f;
    letterbox.lux = 54612.5f;
    letterbox.primaryTemp = -10.0625f;
    letterbox.temp2 = -10.12f;
    letterbox.temp3 = -10.25f;
    newReading();
    loop(500);
    check(broker.published == std::vector<std::string>{
          "weather={\"pressure\" : 1013.25,\"humidity\" : 45.5,\"lux\" : 54612.5,"
          "\"temperature\" : -10.0625,\"temp2\" : -10.12,\"temp3\" : -10.25}"}, "first reading published at once");

    for (int i = 0; i < 300; ++i) {
        newReading();
        loop(1000);
    }
    check(broker.published.size() == 6, "then once a minute");
    size_t before = broker.published.size();
    loop(300000);
    check(broker.published.size() <= before + 1, "stops if there are no new readings");

    connects = broker.connects;
    before = broker.published.size();
    broker.drop();
    loop(1000);
    newReading();
    loop(8000);
    check(client.isConnected() && broker.connects == connects + 1 && broker.published.size() == before + 1, "reconnects and carries on");

    connects = broker.connects;
    broker.connectResult = 5;
    broker.drop();
    loop(60000);
    int tries = broker.connects - connects;
    check(!client.isConnected() && tries >= 5 && tries <= 13, "refused login retried every few seconds: " + std::to_string(tries) + " in a minute");
    broker.connectResult = 0;
    loop(8000);
    check(client.isConnected(), "and recovers");

    client.begin("no-such-host");
    loop(100);
    check(!client.isConnected() && !client.isConnecting(), "begin() with a new server drops the old one");
    loop(60000);
    check(!client.isConnected(), "unknown host is survived");
    client.begin("127.0.0.1");
    loop(40000);
    check(client.isConnected(), "and a good one then works");

    client.disconnect();
    loop(20000);
    check(!client.isConnected(), "disconnect() stays disconnected");
}

int main() {
    quiet();      // the client prints its progress
    lwip_init();
    broker.listen();
    ip_addr_t address;
    IP_ADDR4(&address, 127, 0, 0, 1);

    testTopics();
    testClient(&address);
    runFor(1000);
    {
        MqttClient client("short-lived");
        client.connect(&address);
    }
    runFor(2000);
    testWeather();

    return summary();
}
