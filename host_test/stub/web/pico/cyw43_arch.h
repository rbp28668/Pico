// The little that the web server and NTP client need from the WiFi driver.

#pragma once

inline void cyw43_arch_poll() {}
inline void cyw43_arch_lwip_check() {}
inline void cyw43_arch_lwip_begin() {}
inline void cyw43_arch_lwip_end() {}
