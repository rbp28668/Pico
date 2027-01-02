
extern "C" {
#include <cyw43.h>
#include "lwip/apps/mdns.h"
}
#include "pico/multicore.h"
#include "../WebServer/wifi.hpp"
#include "../WebServer/server.hpp"
#include "../WebServer/webserver.hpp"
#include "neopixel_webapp.hpp"
#include "../WebServer/teapot.hpp"
#include "index.hpp"

WifiStation station;
Webserver webserver;
NeopixelWebapp webapp;
Teapot teapot; // respondes to /coffee with 418...
IndexPage indexPage;

// TODO GET /favicon.ico HTTP/1.1


extern void run_neopixel();

extern unsigned int checkCode();

int main() {

    stdio_init_all();
    printf("\n\nNeoPixel Startup\n");

    // start neopixels on cpu 1
    multicore_launch_core1(run_neopixel);

    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);

    uint8_t mac[6];
    if(cyw43_wifi_get_mac(&cyw43_state, CYW43_ITF_STA, mac) == 0){
        printf("MAC ADDR: " );
        for(int i=0;i<5;++i) printf("%02.2x:",mac[i]);
        printf("%2.2x\n",mac[5]);
    }
  
    const char* ssid = PICO_WIFI_SSID;
    const char* password = PICO_WIFI_PASSWORD;

    mdns_resp_init();

    while(true) {
        if(station.connect(ssid, password, 30000)) {

            webserver.addApplication(&webapp);
            webserver.addApplication(&teapot);
            webserver.addApplication(&indexPage);

            TcpServer server(&webserver);
            if(server.open(80)){
                // So that it can be found as <host name>.local
                mdns_resp_add_netif(netif_default, CYW43_HOST_NAME);
                mdns_resp_announce(netif_default);

                while(true) {
                    cyw43_arch_poll();
                    if(station.run()) {
                        mdns_resp_announce(netif_default); // back again
                    }
                }
            }
            server.close();
        }
        printf("NeoPixel Restart\n");
        sleep_ms(1000);
        station.restart();
    }
}