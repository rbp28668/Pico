#include "clock.hpp"

Clock::Clock()
: hasTime(false), t(0), _now(0), t0(0), ntp0(0), ticksPerSec(1000000), correction(0), correctionTicks(0), remainder(0)
{
}

void Clock::onNtp(uint64_t ntpUs)
{
    absolute_time_t arrived = get_absolute_time();

    if(!hasTime){
        set(arrived, ntpUs);
        return;
    }

    measureCrystal(arrived, ntpUs);

    // The time shown, including how far through the second it is.
    int64_t shownUs = int64_t(_now + 1) * 1000000 - absolute_time_diff_us(arrived, t);
    int64_t error = shownUs - int64_t(ntpUs);   // +ve if we're ahead.
    printf("Clock is ahead by %lld uS, crystal %d ticks per second\n", (long long)error, int(ticksPerSec));

    if(error > MAX_CORRECTION_US || error < -MAX_CORRECTION_US){
        set(arrived, ntpUs);
    } else {
        // If we're ahead want to make each "second" a little bit longer.
        correction = float(error) / CORRECTION_TICKS;
        correctionTicks = CORRECTION_TICKS;
    }
}

/// @brief Sets the time, rather than adjusting it gradually.
void Clock::set(absolute_time_t arrived, uint64_t ntpUs)
{
    // As though the second before has just ended, so that the next tick starts
    // this one, and it ends at the right moment.
    _now = time_t(ntpUs / 1000000) - 1;
    t = arrived - ntpUs % 1000000;
    correctionTicks = 0;

    t0 = arrived;
    ntp0 = ntpUs;
    hasTime = true;
}

/// @brief Updates ticksPerSec from the time since the last measurement.
void Clock::measureCrystal(absolute_time_t arrived, uint64_t ntpUs)
{
    int64_t ntpDiff = ntpUs - ntp0;
    if(ntpDiff < MIN_MEASURE_US) return;    // carry on measuring

    int64_t timerDiff = absolute_time_diff_us(t0, arrived);
    float difference = float(timerDiff - ntpDiff) * 1000000 / float(ntpDiff); // from 1000000

    // Any more must be a change in the server's time or a very slow reply.
    if(difference < MAX_CRYSTAL_ERROR && difference > -MAX_CRYSTAL_ERROR){
        // Use recursive averaging so that this averages out jitter in the NTP value.
        ticksPerSec += (1000000 + difference - ticksPerSec) / 11;
    }

    t0 = arrived;
    ntp0 = ntpUs;
}

absolute_time_t Clock::tick()
{
    float length = ticksPerSec - 1000000 + remainder;   // less 1000000 to keep the precision
    if(correctionTicks > 0){
        length += correction;
        --correctionTicks;
    }
    int whole = int(length);
    remainder = length - whole;

    t = delayed_by_us(t, 1000000 + whole);
    ++ _now;
    return t;
}

time_t Clock::now() const{
    return _now;
}
