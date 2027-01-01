// WifiStation::run(): rejoining the network after losing it.

#include <cstring>
#include <vector>

#include "check.hpp"
#include "pico/cyw43_arch.h"
#include "../WebServer/wifi.hpp"

static int linkStatus = CYW43_LINK_DOWN;
static std::vector<uint64_t> joins;     // when rejoining was tried, us
static bool sameLogin = true;

int cyw43_tcpip_link_status(cyw43_t*, int) { return linkStatus; }

int cyw43_arch_wifi_connect_async(const char* ssid, const char* password, uint32_t auth) {
    joins.push_back(now_us);
    sameLogin = sameLogin && !strcmp(ssid, "network") && !strcmp(password, "secret") && auth == CYW43_AUTH_WPA2_AES_PSK;
    return 0;
}

int cyw43_arch_wifi_connect_timeout_ms(const char*, const char*, uint32_t, uint32_t) {
    linkStatus = CYW43_LINK_UP;
    return 0;
}

static WifiStation station;
static int reconnections = 0;

static void runFor(int seconds) {
    for (int i = 0; i < seconds * 100; ++i) {
        sleep_ms(10);
        if (station.run()) ++reconnections;
    }
}

int main() {
    quiet();        // it prints each change
    runFor(60);
    check(joins.empty(), "does nothing before connect()");

    {
        // The strings needn't outlast the call.
        char ssid[] = "network", password[] = "secret";
        station.connect(ssid, password);
        ssid[0] = password[0] = 'x';
    }
    runFor(60);
    check(joins.empty() && reconnections == 0, "does nothing while connected");

    linkStatus = CYW43_LINK_JOIN;
    runFor(3);
    linkStatus = CYW43_LINK_UP;
    runFor(1);
    check(joins.empty() && reconnections == 1, "a brief drop recovers without rejoining");

    // The driver goes on reporting this after losing the network.
    linkStatus = CYW43_LINK_JOIN;
    uint64_t lost = now_us;
    runFor(100);
    check(joins.size() == 4, "keeps trying to rejoin");
    check(joins.size() > 1 && joins[0] - lost >= 5000000 && joins[0] - lost < 5100000, "first try after 5 seconds");
    check(joins.size() > 1 && joins[1] - joins[0] >= 30000000 && joins[1] - joins[0] < 30100000, "then every 30 seconds");
    check(sameLogin, "uses the original network and password");

    for (int status : {CYW43_LINK_BADAUTH, CYW43_LINK_NONET, CYW43_LINK_FAIL, CYW43_LINK_DOWN, CYW43_LINK_NOIP}) {
        size_t before = joins.size();
        linkStatus = status;
        runFor(60);
        check(joins.size() == before + 2, "keeps trying with link status " + std::to_string(status));
    }

    reconnections = 0;
    linkStatus = CYW43_LINK_UP;
    size_t before = joins.size();
    runFor(600);
    check(reconnections == 1, "reports reconnecting once");
    check(joins.size() == before, "stops trying once connected");

    linkStatus = CYW43_LINK_DOWN;
    runFor(6);
    check(joins.size() == before + 1, "handles losing it again");

    return summary();
}
