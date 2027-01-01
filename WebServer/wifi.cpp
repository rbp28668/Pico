 #include <stdio.h>
 
 #include "pico/stdlib.h"
 #include "pico/cyw43_arch.h"

#include "wifi.hpp"

 Wifi::Wifi() : _failed(false){
    if (cyw43_arch_init_with_country(CYW43_COUNTRY_UK)) {
        _failed = true;
    }
  }

 Wifi::~Wifi() {
    cyw43_arch_deinit();
  }
  
 bool Wifi::connect(const char* ssid, const char* pass, uint32_t timeout){
    _ssid = ssid;
    _password = pass;
    return cyw43_arch_wifi_connect_timeout_ms(ssid, pass, CYW43_AUTH_WPA2_AES_PSK, timeout) == 0;
}



WifiStation::WifiStation(){
    cyw43_arch_enable_sta_mode();
}

WifiStation::WifiStation(const char* hostname) : WifiStation() {
        cyw43_arch_lwip_begin();
        struct netif *n = &cyw43_state.netif[CYW43_ITF_STA];
        netif_set_hostname(n, hostname);
        netif_set_up(n);
        cyw43_arch_lwip_end();
}
 
bool WifiStation::run(){
    if(_ssid.empty()) return false; // connect() not called yet

    if(cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA) == CYW43_LINK_UP) {
        if(!_lost) return false;
        _lost = false;
        printf("WiFi reconnected\n");
        return true;
    }

    // Any other status means there's no usable connection. They can't be told apart
    // reliably, as the driver still reports "joining" after losing the network.
    if(!_lost) {
        _lost = true;
        _nextJoin = make_timeout_time_ms(FIRST_REJOIN_MS);
        printf("WiFi connection lost\n");
    } else if(time_reached(_nextJoin)) {
        printf("WiFi rejoining\n");
        cyw43_arch_wifi_connect_async(_ssid.c_str(), _password.c_str(), CYW43_AUTH_WPA2_AES_PSK);
        _nextJoin = make_timeout_time_ms(REJOIN_MS);
    }
    return false;
}

void WifiStation::restart(){
    _lost = false;
    cyw43_arch_deinit();
    cyw43_arch_init_with_country(CYW43_COUNTRY_UK);
    cyw43_arch_enable_sta_mode();
}

 WifiAccessPoint::WifiAccessPoint(const char * ssid, const char * password, uint32_t auth ){
    cyw43_arch_enable_ap_mode(ssid, password, auth);
 }
