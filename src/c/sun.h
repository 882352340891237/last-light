#pragma once
#include <pebble.h>

// The sun where you are. All of it needs g_place.known.

bool sun_times_on(time_t noon, time_t *rise, time_t *set);  // false on a day without a sunrise or sunset
// The first sunrise or sunset after now, looking at days_ahead days after today; 0 for none.
time_t next_sun_event(time_t now, int days_ahead, bool *is_rise);
double sun_altitude(void);  // degrees
// Works without a place too, as day.
bool is_night_here(void);
// How long this day or night still lasts ("4h05"), and whether it's day.
bool sun_countdown(char *text, size_t size);
