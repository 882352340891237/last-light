#pragma once
#include <pebble.h>

// Positions in degrees. Angles use the NOAA solar equations and a low-precision lunar theory,
// good to a small fraction of a map pixel (one pixel is about 2.4 degrees).
typedef struct {
  double sun_dec, sun_lon;      // sub-solar point
  double moon_dec, moon_lon;    // sub-lunar point
  double moon_elong;            // elongation of the moon from the sun, 0..360 (0 = new, 180 = full)
  double pl_dec[5], pl_lon[5];  // the point under each planet: Mercury, Venus, Mars, Jupiter, Saturn
} AstroState;

void astro_compute(time_t t, AstroState *out);
// Fills pl_dec and pl_lon (kept apart from astro_compute, which the sky view calls hundreds of times).
void astro_planets(time_t t, AstroState *out);
// Sunrise and sunset (UTC seconds) on the day whose local noon is local_noon, at lat/lon (degrees).
// Returns false if the sun doesn't rise or set that day (polar day or night).
bool astro_sun_events(time_t local_noon, double lat, double lon, time_t *rise, time_t *set);
// The same for the sun crossing another altitude (degrees): +6 golden hour, -6 civil twilight.
bool astro_sun_alt_events(time_t local_noon, double lat, double lon, double alt, time_t *rise, time_t *set);

double astro_eot(time_t t);       // equation of time, minutes (sun fast when positive)
time_t astro_next_season(time_t t, int *kind);   // next equinox or solstice after t; kind 0 March, 1 June, 2 September, 3 December
double astro_moon_km(time_t t);   // earth-moon distance, km

double a_sin(double deg);
double a_cos(double deg);
double a_atan2(double y, double x);   // degrees
double a_asin(double x);              // degrees
double a_sqrt(double x);
double a_fmod360(double d);
