
#ifndef WIFI_H
#define WIFI_H

#include <string>
#include "pico/stdlib.h"

class Wifi {

    protected:
    bool _failed;
    std::string _ssid;      // as last given to connect()
    std::string _password;
    Wifi(); //

    public: 
    ~Wifi();

    bool connect(const char* ssid, const char* pass, uint32_t timeout = 30000);
 };

 class WifiStation : public Wifi {
    static const uint32_t FIRST_REJOIN_MS = 5 * 1000;   // in case the link recovers by itself
    static const uint32_t REJOIN_MS = 30 * 1000;        // allows time to join and get an address

    bool _lost = false;
    absolute_time_t _nextJoin;

    public:
    WifiStation();
    WifiStation(const char* hostname);

    // Call regularly from the main loop, once connected, to rejoin the network whenever
    // the connection is lost. It doesn't wait for the network. Returns true once each
    // time the connection comes back, e.g. to announce the board on the network again.
    bool run();

    void restart();
 };

 class WifiAccessPoint : public Wifi {
    public:
    WifiAccessPoint(const char * ssid, const char *	password, uint32_t 	auth );
 };

 #endif
