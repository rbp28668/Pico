#ifndef LETTERBOX_HPP
#define LETTERBOX_HPP

#include <atomic>
#include <cstdint>
#include <string>

// Latest readings, written by core 1 and read by core 0.
struct Letterbox {

    // mcp9808
    float primaryTemp;

    // bmp280
    float pressure;
    float temp2;

    // hdc1080
    float humidity;
    float temp3;

    // gy30
    float lux;

    // Number of complete sets of readings taken. Zero means there are none yet.
    std::atomic<uint32_t> samples;

    std::string json() const;
 };

 extern Letterbox letterbox;

#endif
