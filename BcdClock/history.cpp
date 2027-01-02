#include "history.hpp"

History::History()
: minute(0), lastMinute(0) {
    for(int i=0; i<24; ++i) hours[i] = 0;
}

void History::add(bool active, time_t localTime) {

    minute <<= 1;
    minute &= ~0xF000000000000000; // 60 bits only
    minute |= active ? 1 : 0;      // and fold in this one.

    if(localTime == 0) return;

    time_t now = localTime / 60;
    if(now != lastMinute) {
        // Clear what was recorded at this time yesterday, along with any minutes
        // skipped, e.g. when the clocks go forward.
        time_t first = lastMinute + 1;
        if(first > now) first = now;    // the clocks have gone back
        if(now - first >= MINUTES_PER_DAY) first = now - MINUTES_PER_DAY + 1;
        for(time_t m = first; m <= now; ++m) {
            int ofDay = m % MINUTES_PER_DAY;
            hours[ofDay / 60] &= ~bit(ofDay % 60);
        }
        lastMinute = now;
    }

    if(active) {
        int ofDay = now % MINUTES_PER_DAY;
        hours[ofDay / 60] |= bit(ofDay % 60);
    }
}
