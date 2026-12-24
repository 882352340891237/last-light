// Checks calculations that pictures of screens can't show well: the units over their whole range against exact ones,
// and that the steadied compass heading always arrives. run.py builds and runs it.
#include <math.h>
#include <pebble.h>
#include "compass.h"
#include "settings.h"
#include "units.h"

void run_command(char *line);  // in fake_pebble.c

static int s_failures;

static void check(const char *what, int input, int result, int expected) {
  if (result == expected) return;
  printf("FAIL %s %d: %d, should be %d\n", what, input, result, expected);
  s_failures++;
}

static void check_temperatures(void) {
  g_settings.units = UNITS_METRIC;
  for (int tenths = -600; tenths < 600; tenths++) {
    check("tenths of a degree", tenths, to_shown_degrees(tenths), lround(tenths / 10.0));
  }
  // The phone sends Celsius. Every whole degree Fahrenheit must survive that, in the precision of the current
  // temperature (tenths) and of the forecast (halves).
  g_settings.units = UNITS_US;
  for (int fahrenheit = -60; fahrenheit <= 140; fahrenheit++) {
    double celsius = (fahrenheit - 32) * 5 / 9.0;
    check("degrees F now", fahrenheit, to_shown_degrees(lround(celsius * 10)), fahrenheit);
    if (fabs(celsius) < 63) {
      check("degrees F in the forecast", fahrenheit, to_shown_degrees(lround(celsius * 2) * 5), fahrenheit);
    }
  }
}

static void check_wind(void) {
  static const double METRES[] = {[WIND_KMH] = 1000, [WIND_MPH] = 1609.344, [WIND_KNOTS] = 1852, [WIND_MS] = 3600};
  for (int unit = WIND_KMH; unit <= WIND_MS; unit++) {
    g_settings.wind_unit = unit;
    for (int kmh = 0; kmh <= 300; kmh++) {
      check(wind_unit_name(), kmh, to_shown_wind(kmh), lround(kmh * 1000 / METRES[unit]));
    }
  }
}

static int turn_to(int degrees) {  // one reading; after that the watch lies still, and the system sends no more
  char reading[24], wait[] = "advance 3";
  snprintf(reading, sizeof reading, "compass %d %d", degrees, CompassStatusCalibrated);
  run_command(reading);
  run_command(wait);
  return compass_heading();
}

static int apart(int a, int b) { return abs((a - b + 540) % 360 - 180); }

static void check_heading(void) {
  compass_start();
  for (int start = 0; start < 360; start += 15) {
    for (int turn = -179; turn < 180; turn += 7) {
      int before = turn_to(start), target = (start + turn + 360) % 360, after = turn_to(target);
      if (apart(after, target) > 3) check("turned to", target, after, target);
      if (apart(before, target) < 2) check("held still at", target, after, before);
    }
  }
  compass_stop();
}

static void check_compass_filter(void) {  // the full compass is finer, also when the small one was open before it
  extern CompassHeading g_fake_heading_filter;
  open_small_compass();
  check("small compass filter", 0, g_fake_heading_filter, DEG_TO_TRIGANGLE(2));
  compass_start();
  check("full compass filter", 0, g_fake_heading_filter, DEG_TO_TRIGANGLE(1));
}

int main(void) {
  check_temperatures();
  check_wind();
  check_heading();
  check_compass_filter();
  return s_failures > 0;
}
