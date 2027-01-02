#ifndef HISTORY_HPP
#define HISTORY_HPP

#include <stdint.h>
#include <time.h>

/// @brief Records movement over the last minute and the last 24 hours.
/// Each 60 bit value has the oldest or earliest in its top bit (bit 59), so
/// that it reads from left to right.
class History {

  static const int MINUTES_PER_DAY = 24 * 60;

  uint64_t minute;      // 1 bit per second
  uint64_t hours[24];   // by hour of the day, 1 bit per minute
  time_t lastMinute;    // last one recorded in hours, in minutes since 1970. 0 for none.

  static uint64_t bit(int minuteOfHour) { return uint64_t(1) << (59 - minuteOfHour); }

  public:
  History();

  /// @brief Call once a second.
  /// @param active is true if there's movement.
  /// @param localTime is the time as shown on the clock, or 0 if it's not known
  /// yet, in which case this only counts towards the last minute.
  void add(bool active, time_t localTime);

  uint64_t current() const { return minute;}
  const uint64_t* past() const { return hours;}

};

#endif
