// Stands in for the WiFi driver, for test_wifi.cpp, which supplies the
// functions that are only declared here.

#pragma once

#include "pico/stdlib.h"

enum { CYW43_ITF_STA = 0 };
enum { CYW43_COUNTRY_UK = 1, CYW43_AUTH_WPA2_AES_PSK = 2 };
enum { CYW43_LINK_BADAUTH = -3, CYW43_LINK_NONET, CYW43_LINK_FAIL, CYW43_LINK_DOWN,
       CYW43_LINK_JOIN, CYW43_LINK_NOIP, CYW43_LINK_UP };

struct netif {};
struct cyw43_t { struct netif netif[2]; };
inline cyw43_t cyw43_state;

int cyw43_tcpip_link_status(cyw43_t*, int itf);
int cyw43_arch_wifi_connect_async(const char* ssid, const char* password, uint32_t auth);
int cyw43_arch_wifi_connect_timeout_ms(const char* ssid, const char* password, uint32_t auth, uint32_t timeout);

inline int cyw43_arch_init_with_country(uint32_t) { return 0; }
inline void cyw43_arch_deinit() {}
inline void cyw43_arch_enable_sta_mode() {}
inline void cyw43_arch_enable_ap_mode(const char*, const char*, uint32_t) {}
inline void cyw43_arch_lwip_begin() {}
inline void cyw43_arch_lwip_end() {}
inline void netif_set_hostname(struct netif*, const char*) {}
inline void netif_set_up(struct netif*) {}
