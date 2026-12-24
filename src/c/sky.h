#pragma once
#include <pebble.h>

// Events in the sky, worked out on the watch.

enum { MARCH_EQUINOX, JUNE_SOLSTICE, SEPTEMBER_EQUINOX, DECEMBER_SOLSTICE };

// A time is 0 when there's none, or none within about a month.
typedef struct {
  int equation_of_time_seconds;  // how far the sun is ahead of the clock
  int solar_minute_of_day;
  time_t solar_noon;
  const char *sun_sign;
  int season;  // the next to start
  time_t season_at;
  int moon_age_days_x10;
  time_t new_moon, full_moon, perigee;
  bool is_supermoon;  // the full moon above
  // Fishing (solunar) times, from an hour ago: the moon at its highest or lowest, and moonrise or moonset.
  time_t major[2], minor[2];
} SkyEvents;

const SkyEvents *sky_events(void);  // worked out again every ten minutes
void sky_events_expire(void);       // you've moved
bool is_solstice(int season);

time_t next_moon_phase(time_t from, double elongation);  // 0 new, 180 full; 0 for none in 32 days
// The first moonrise and moonset in this many quarters of an hour, 0 for none. With only_first, only the first of
// the two: each step takes the watch some milliseconds.
void moon_rise_and_set(time_t from, int quarters, bool only_first, time_t *rise, time_t *set);

// Where something is from where you are, from the place on Earth it's right above. All in degrees.
void altitude_and_azimuth(double under_latitude, double under_longitude, double *altitude, double *azimuth);
