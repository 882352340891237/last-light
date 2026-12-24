// Weather numbers in the units picked in settings, as text.
#include "units.h"
#include "phone_data.h"
#include "settings.h"

static bool is_us(void) { return g_settings.units == UNITS_US; }

int16_t temperature_shown_x10(void) {
  bool feels_like = g_settings.show_feels_like && g_place.feels_like_x10 != UNKNOWN;
  return feels_like ? g_place.feels_like_x10 : g_place.temperature_x10;
}

int to_shown_degrees(int celsius_x10) {
  enum { AS_UNITS, CELSIUS, FAHRENHEIT };
  bool is_fahrenheit = g_settings.temp_unit == AS_UNITS ? is_us() : g_settings.temp_unit == FAHRENHEIT;
  int degrees_x10 = is_fahrenheit ? celsius_x10 * 9 / 5 + 320 : celsius_x10;
  return (degrees_x10 + (degrees_x10 >= 0 ? 5 : -5)) / 10;
}

void format_temperature(char *text, size_t size, int celsius_x10) {
  if (celsius_x10 == UNKNOWN)
    snprintf(text, size, "--°");
  else
    snprintf(text, size, "%d°", to_shown_degrees(celsius_x10));
}

static int wind_unit(void) {
  if (g_settings.wind_unit) return g_settings.wind_unit;
  return is_us() ? WIND_MPH : WIND_KMH;
}

int to_shown_wind(int kmh) {
  switch (wind_unit()) {
  case WIND_MPH: return (kmh * 100000 + 80467) / 160934;
  case WIND_KNOTS: return (kmh * 1000 + 926) / 1852;
  case WIND_MS: return (kmh * 10 + 18) / 36;
  default: return kmh;
  }
}

const char *wind_unit_name(void) {
  static const char *const NAMES[] = {[WIND_KMH] = "km/h", [WIND_MPH] = "mph", [WIND_KNOTS] = "kn", [WIND_MS] = "m/s"};
  return NAMES[wind_unit()];
}

void format_height(char *text, size_t size, int centimetres) {
  if (centimetres == UNKNOWN) {
    snprintf(text, size, NO_VALUE_TEXT);
    return;
  }
  int tenths = is_us() ? (abs(centimetres) * 1000 + 1524) / 3048 : (abs(centimetres) + 5) / 10;
  const char *sign = centimetres < 0 && tenths ? "-" : "";  // by hand: -4 / 10 is a plain 0
  snprintf(text, size, "%s%d.%d%s", sign, tenths / 10, tenths % 10, is_us() ? "ft" : "m");
}

int to_shown_elevation(int metres) { return is_us() ? metres * 3281 / 1000 : metres; }

int pressure_unit(void) {
  if (g_settings.pressure_unit) return g_settings.pressure_unit;
  return is_us() ? PRESSURE_INHG : PRESSURE_HPA;
}

const char *pressure_unit_name(void) {
  static const char *const NAMES[] = {
      [PRESSURE_HPA] = "hPa", [PRESSURE_INHG] = "inHg", [PRESSURE_MMHG] = "mmHg", [PRESSURE_KPA] = "kPa"};
  return NAMES[pressure_unit()];
}

int pressure_trend(void) {
  enum { STEADY_X10 = 10 };  // less than 1 hPa in 3 hours is noise
  if (g_extras.pressure_change_x10 == UNKNOWN) return 0;
  return g_extras.pressure_change_x10 >= STEADY_X10 ? 1 : g_extras.pressure_change_x10 <= -STEADY_X10 ? -1 : 0;
}

void format_pressure(char *text, size_t size) {
  int hpa_x10 = g_extras.pressure_x10;
  if (hpa_x10 == UNKNOWN || !extras_are_fresh()) {
    snprintf(text, size, NO_VALUE_TEXT);
    return;
  }
  int inhg_x100 = (hpa_x10 * 2953 + 5000) / 10000, kpa_x10 = (hpa_x10 + 50) / 100;
  switch (pressure_unit()) {
  case PRESSURE_INHG: snprintf(text, size, "%d.%02d", inhg_x100 / 100, inhg_x100 % 100); break;
  case PRESSURE_MMHG: snprintf(text, size, "%d", (hpa_x10 * 750 + 5000) / 10000); break;
  case PRESSURE_KPA: snprintf(text, size, "%d.%d", kpa_x10 / 10, kpa_x10 % 10); break;
  default: snprintf(text, size, "%d", (hpa_x10 + 5) / 10);
  }
}

const char *air_quality_word(int us_index) {
  return us_index <= 50    ? "good"
         : us_index <= 100 ? "moderate"
         : us_index <= 150 ? "poor"
         : us_index <= 200 ? "unhealthy"
         : us_index <= 300 ? "very bad"
                           : "hazardous";
}

void format_rain_chance(char *text, size_t size) {
  if (g_place.rain >= 0)
    snprintf(text, size, "%d%%", g_place.rain);
  else
    snprintf(text, size, "--%%");
}

const char *format_rain_change(char *text, size_t size) {
  enum { FRESH_SECONDS = 2 * SECONDS_PER_HOUR };  // it only looks six hours ahead, so it's no use for long
  time_t now = time(NULL);
  bool is_dry = g_extras.rain_at > now, is_raining = !is_dry && (g_extras.rain_end > now || !g_extras.rain_end);
  if (!extras_are_fresh() || now - g_extras.received_at > FRESH_SECONDS || g_extras.rain_at < 0)
    snprintf(text, size, NO_VALUE_TEXT);
  else if (!g_extras.rain_at || (!is_dry && !is_raining))
    snprintf(text, size, "none");
  else if (is_raining && !g_extras.rain_end)
    snprintf(text, size, "now");  // for all of the six hours
  else {
    int minutes = ((is_dry ? g_extras.rain_at : g_extras.rain_end) - now + 59) / 60;
    if (minutes < 60)
      snprintf(text, size, "%dm", minutes);
    else
      snprintf(text, size, "%dh%02d", minutes / 60, minutes % 60);
    return is_dry ? "RAIN" : "DRY";
  }
  return "RAIN";
}
