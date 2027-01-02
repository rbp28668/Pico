#ifndef CLOCK_HPP
#define CLOCK_HPP

#include "pico/time.h"
#include "ntp_client.hpp"

/// @brief Keeps time between NTP replies.
/// The seconds tick continuously. Each reply adjusts the length of the ticks, for
/// two separate reasons:
///  - to match the speed of this board's crystal, measured between replies
///  - to remove any error in the time, spread over the next CORRECTION_TICKS
class Clock : public NtpClient::Callback{

    static const int CORRECTION_TICKS = 500;        // must be less than the time between replies
    static const int64_t MAX_CORRECTION_US = 10 * 1000000;  // set the time if it's further out than this
    static const int64_t MIN_MEASURE_US = 300 * 1000000;    // too short and the network delay matters

    static const int MAX_CRYSTAL_ERROR = 200;       // parts per million, well beyond a real crystal's

    bool hasTime;           // Set true by the first NTP packet

    absolute_time_t t;      // when the current second ends
    time_t _now;            // the current second, reported as the time

    absolute_time_t t0;     // PicoTime and NTP time at the start of the current
    uint64_t ntp0;          // measurement of the crystal

    float ticksPerSec;      // PicoTime microseconds in a real second. Will be near
                            // 1000000 but not exactly due to crystal tolerances etc.

    float correction;       // added to each tick...
    int correctionTicks;    // ...for this many more
    float remainder;        // part of a microsecond to carry over to the next tick

    void set(absolute_time_t arrived, uint64_t ntpUs);
    void measureCrystal(absolute_time_t arrived, uint64_t ntpUs);

    public:

    Clock();
    virtual void onNtp(uint64_t ntpUs);

    /// @brief Starts the next second.
    /// @return when it ends, which is when to call this again.
    absolute_time_t tick();

    time_t now() const;
    bool isSet() const { return hasTime;}   // false until the time is known
};

#endif
