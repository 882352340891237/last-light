#pragma once
#include <pebble.h>

// Weather numbers in the units picked in settings, as text.

enum { WIND_KMH = 1, WIND_MPH, WIND_KNOTS, WIND_MS };
enum { PRESSURE_HPA = 1, PRESSURE_INHG, PRESSURE_MMHG, PRESSURE_KPA };

#define NO_VALUE_TEXT "--"

int16_t temperature_shown_x10(void);  // now, in Celsius: real or feels like, as picked in settings; UNKNOWN
int to_shown_degrees(int celsius_x10);
void format_temperature(char *text, size_t size, int celsius_x10);  // "12°", "--°" for UNKNOWN
int to_shown_wind(int kmh);
const char *wind_unit_name(void);
void format_height(char *text, size_t size, int centimetres);  // of water: "1.2m", "3.9ft", "--" for UNKNOWN
int to_shown_elevation(int metres);

int pressure_unit(void);
const char *pressure_unit_name(void);
int pressure_trend(void);                       // 1 rising, -1 falling, over the last 3 hours
void format_pressure(char *text, size_t size);  // the number alone; "--" when it's unknown or old
const char *air_quality_word(int us_index);
void format_rain_chance(char *text, size_t size);  // "40%", "--%"

// When rain next starts or stops: "25m", "1h05", "now", "none" or "--". Returns "RAIN", or "DRY" when it's raining
// and the time is when it stops.
const char *format_rain_change(char *text, size_t size);
