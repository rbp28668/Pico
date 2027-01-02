// BcdClock's timekeeping: the clock and NTP client in a simulated main loop, with
// an NTP server, a network that takes time and a crystal that isn't quite right.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>

#include "check.hpp"
#include "../BcdClock/clock.hpp"

// ---------------------------------------------- Stand-ins for lwIP's UDP ---

static udp_recv_fn receive;
static void* receiveArg;
static bool requested;
static udp_pcb fakePcb;

extern "C" {
udp_pcb* udp_new_ip_type(u8_t) { return &fakePcb; }
void udp_recv(udp_pcb*, udp_recv_fn fn, void* arg) { receive = fn; receiveArg = arg; }
err_t udp_sendto(udp_pcb*, pbuf*, const ip_addr_t*, u16_t) { requested = true; return ERR_OK; }
pbuf* pbuf_alloc(pbuf_layer, u16_t length, pbuf_type) {
    pbuf* p = (pbuf*)calloc(1, sizeof(pbuf) + length);
    p->payload = p + 1;
    p->len = p->tot_len = length;
    return p;
}
u8_t pbuf_free(pbuf* p) { free(p); return 1; }
u8_t pbuf_get_at(const pbuf* p, u16_t i) { return ((u8_t*)p->payload)[i]; }
u16_t pbuf_copy_partial(const pbuf* p, void* to, u16_t length, u16_t from) {
    memcpy(to, (u8_t*)p->payload + from, length);
    return length;
}
err_t dns_gethostbyname(const char*, ip_addr_t* address, dns_found_callback, void*) {
    IP_ADDR4(address, 192, 168, 1, 1);
    return ERR_OK;
}
char* ipaddr_ntoa(const ip_addr_t*) { static char s[] = "server"; return s; }
}

// ------------------------------------------------------------- Simulation ---

struct Simulation {
    // Settings
    double ppm = 0;             // how fast the crystal is, parts per million
    double roundTrip = 0.03;    // least network delay, seconds. Up to half as much again at random.
    double lost = 0;            // proportion of replies lost
    bool online = true;
    bool duplicates = false;    // send each reply twice
    double serverError = 0;     // seconds

    // Results, in seconds ahead of the true time
    double least, most;
    double longestTick, shortestTick;

    Clock clock;
    NtpClient ntp{&clock};
    std::mt19937 random{1};
    double startTime;
    uint64_t startUs;
    absolute_time_t lastTick = 0;
    double replyAt = -1;        // true time
    double sentAt = 0;
    int delay = 0;

    Simulation() {
        startTime = 1735689600 + chance();
        startUs = now_us;
    }

    double chance() { return std::uniform_real_distribution<double>(0, 1)(random); }
    double trueTime() { return startTime + (now_us - startUs) / (1e6 + ppm); }
    void clearResults() { least = 1e9; most = -1e9; longestTick = 0; shortestTick = 1e9; }

    void checkForRequest() {
        if (!requested) return;
        requested = false;
        if (!online || chance() < lost) return;
        double out = roundTrip / 2 * (1 + chance() / 2);
        double back = roundTrip / 2 * (1 + chance() / 2);
        sentAt = trueTime() + out;
        replyAt = sentAt + back;
    }

    void reply() {
        pbuf* p = pbuf_alloc(PBUF_TRANSPORT, 48, PBUF_RAM);
        u8_t* data = (u8_t*)p->payload;
        data[0] = 0x1c;         // a server's reply
        data[1] = 2;
        double time = sentAt + serverError;
        uint32_t words[] = {(uint32_t)((uint64_t)time + 2208988800u), (uint32_t)((time - floor(time)) * 4294967296.0)};
        for (int i = 0; i < 8; ++i) data[40 + i] = words[i / 4] >> (24 - i % 4 * 8);
        ip_addr_t from;
        IP_ADDR4(&from, 192, 168, 1, 1);
        receive(receiveArg, &fakePcb, p, &from, 123);
    }

    // As the loop in main.cpp.
    void run(double seconds) {
        clearResults();
        double end = trueTime() + seconds;
        if (ntp.getState() == NtpClient::State::STARTUP) ntp.bind("server");
        while (trueTime() < end) {
            absolute_time_t next = clock.tick();
            if (clock.isSet()) {
                double error = clock.now() - trueTime();
                least = std::min(least, error);
                most = std::max(most, error);
                double length = (now_us - lastTick) / 1e6;
                longestTick = std::max(longestTick, length);
                shortestTick = std::min(shortestTick, length);
            }
            lastTick = now_us;

            if (++delay == 600) {
                ntp.request();
                delay = 0;
            }
            checkForRequest();
            while (now_us < next) {
                now_us = std::min<uint64_t>(next, now_us + 1000);
                if (replyAt >= 0 && trueTime() >= replyAt) {
                    replyAt = -1;
                    reply();
                    if (duplicates) reply();
                }
            }
        }
    }

    bool within(double limit) const { return least >= -limit && most <= limit; }
    std::string range() const {
        char s[60];
        snprintf(s, sizeof(s), ": %+.3f to %+.3f s", least, most);
        return s;
    }
};

static const double HOUR = 3600;

int main() {
    quiet();        // the clock prints each adjustment

    {
        Simulation s;
        check(!s.clock.isSet(), "not set to start with");
        s.run(5);
        check(s.clock.isSet(), "set by the first reply");
        s.run(590);
        check(s.within(0.02), "right from the first reply" + s.range());
    }
    for (double ppm : {-50, 0, 50}) {
        for (double roundTrip : {0.02, 0.2}) {
            Simulation s;
            s.ppm = ppm;
            s.roundTrip = roundTrip;
            s.run(5);
            s.run(24 * HOUR);
            char name[80];
            snprintf(name, sizeof(name), "crystal %+.0f ppm, round trip %.0f ms", ppm, roundTrip * 1000);
            check(s.within(0.05 + roundTrip / 4), name + s.range());
            check(s.longestTick < 1.001 && s.shortestTick > 0.999, std::string(name) + ": ticks steadily");
        }
    }
    {
        Simulation s;
        s.ppm = 30;
        s.lost = 0.5;
        s.run(60);
        s.run(24 * HOUR);
        check(s.within(0.15), "half of the replies lost" + s.range());
    }
    {
        Simulation s;
        s.ppm = 30;
        s.run(24 * HOUR);
        s.online = false;
        s.run(24 * HOUR);
        check(s.within(0.5), "a day without internet" + s.range());
        s.online = true;
        s.run(HOUR);
        s.run(HOUR);
        check(s.within(0.05), "and back to normal after it" + s.range());
    }
    {
        Simulation s;
        s.duplicates = true;
        s.run(5);
        s.run(6 * HOUR);
        check(s.within(0.05), "replies arriving twice" + s.range());
    }
    {
        // A server that is suddenly 3 seconds different, then an hour.
        Simulation s;
        s.run(HOUR);
        s.serverError = 3;
        s.run(HOUR);
        check(s.longestTick < 1.02 && s.shortestTick > 0.98, "a change of 3 seconds is made gradually");
        s.run(HOUR);
        check(s.least > 2.95 && s.most < 3.05, "and completely" + s.range());
        s.serverError = 3600;
        s.run(700);
        s.run(HOUR);
        check(s.least > 3599.95 && s.most < 3600.05, "a change of an hour is made at once" + s.range());
    }

    return summary();
}
