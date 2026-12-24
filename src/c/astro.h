#pragma once
#include <pebble.h>

// Where the sun, the moon and the planets are, in degrees. A pixel of the map is about 2 degrees, so all of this is
// simplified, but good enough for sunrise to the minute (tools/astro-check.py compares it with a real almanac).

enum { PLANETS = 5 };  // Mercury, Venus, Mars, Jupiter, Saturn

typedef struct {
  // the places on Earth that each is right above
  double sun_latitude, sun_longitude;
  double moon_latitude, moon_longitude;
  double planet_latitude[PLANETS], planet_longitude[PLANETS];
  double moon_elongation;  // how far it is past the sun: 0 new, 90 first quarter, 180 full
} AstroState;

void astro_compute(time_t when, AstroState *state);  // all but the planets, which take longer
void astro_planets(time_t when, AstroState *state);

// When the sun rises above an altitude and sets below it, on the day with this noon. False if it doesn't on that day.
bool astro_sun_crossing(time_t noon, double latitude, double longitude, double altitude, time_t *rise, time_t *set);
#define SUNRISE_ALTITUDE (-0.833)  // half its width, and the air bending its light

double astro_equation_of_time(time_t when);                // minutes that a sundial is ahead of the clock
time_t astro_next_season(time_t after, int *season);       // 0 for the March equinox, then on through the year
double astro_moon_km(time_t when);                         // from Earth, within some hundreds of km
double astro_sidereal_degrees(time_t when);                // the right ascension that is right above longitude 0

// The watch works with doubles in software, which is slow, so these go through Pebble's integer tables.
double sin_degrees(double degrees);
double cos_degrees(double degrees);
double asin_degrees(double value);
double atan2_degrees(double y, double x);  // -180 to 180
double square_root(double value);          // 0 for a negative one
double wrap_360(double degrees);           // 0 up to 360
double wrap_180(double degrees);           // -180 up to 180
