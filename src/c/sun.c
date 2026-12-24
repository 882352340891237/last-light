// The sun where you are.
#include "sun.h"
#include "astro.h"
#include "dates.h"
#include "face.h"
#include "phone_data.h"

bool sun_times_on(time_t noon, time_t *rise, time_t *set) {
  return astro_sun_crossing(noon, place_latitude(), place_longitude(), SUNRISE_ALTITUDE, rise, set);
}

time_t next_sun_event(time_t now, int days_ahead, bool *is_rise) {
  time_t next = 0;
  // From yesterday: when the watch is set to another time zone than you're in, its days don't match the sun's.
  for (int day = -1; day <= days_ahead; day++) {
    time_t rise, set;
    if (!sun_times_on(noon_in_days(now, day), &rise, &set)) continue;
    if (rise > now && (!next || rise < next)) {
      next = rise;
      *is_rise = true;
    }
    if (set > now && (!next || set < next)) {
      next = set;
      *is_rise = false;
    }
  }
  return next;
}

double sun_altitude(void) {
  double latitude = place_latitude(), hour_angle = place_longitude() - g_astro.sun_longitude;
  return asin_degrees(
      sin_degrees(latitude) * sin_degrees(g_astro.sun_latitude) + cos_degrees(latitude) * cos_degrees(g_astro.sun_latitude) * cos_degrees(hour_angle));
}

// The sun's upper edge sets when its middle is this far below the horizon: half its width, and the air bending light.
#define SUNSET_ALTITUDE (-0.833)

bool is_night_here(void) { return g_place.known && sun_altitude() < SUNSET_ALTITUDE; }

bool sun_countdown(char *text, size_t size) {
  time_t now = time(NULL);
  bool is_rise;
  time_t next = g_place.known ? next_sun_event(now, 2, &is_rise) : 0;
  if (!next) {  // no place, or a polar day or night
    snprintf(text, size, "-h--");
    return !is_night_here();
  }
  int minutes = (next - now + 59) / 60;
  snprintf(text, size, "%dh%02d", minutes / 60, minutes % 60);
  return !is_rise;
}
