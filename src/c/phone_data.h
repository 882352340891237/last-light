#pragma once
#include <pebble.h>

// What the phone sends about where you are: weather, tides, sea and air, and its own battery. All of it but the
// phone's battery is saved, so the watch still has it after a restart or away from the phone.

#define UNKNOWN INT16_MIN
#define MAX_TIDES 28  // about a week of highs and lows
#define FORECAST_HOURS 48
#define TEMPERATURE_UNKNOWN_X2 (-128)
#define RAIN_UNKNOWN 255

// Saved as it stands in memory: don't change the fields.
typedef struct {
  int32_t latitude_e4, longitude_e4;  // degrees x 10,000, as exact as the phone has it: it never leaves the watch
  uint8_t known;
  int16_t temperature_x10, feels_like_x10;  // Celsius; UNKNOWN
  int16_t uv, wind, wind_from, rain;        // wind in km/h, rain in per cent; -1 unknown
  int16_t conditions;                       // see weather_icon(); -1 unknown
  int32_t weather_at;
  uint8_t tide_count;
  uint8_t tide_stale;
  int16_t tide_bearing;               // from you to the water the tides are for; -1 unknown
  int16_t elevation, elevation_gain;  // metres; UNKNOWN
  int32_t elevation_at;
  int32_t tide_times[MAX_TIDES];
  uint32_t tide_is_high;    // one bit for each of tide_times
  int16_t declination_x10;  // degrees east x 10 from true to magnetic north
} Place;
_Static_assert(sizeof(Place) <= PERSIST_DATA_MAX_LENGTH, "Place must fit one saved item");
extern Place g_place;
double place_latitude(void);  // degrees
double place_longitude(void);
extern int16_t g_tide_heights_cm[MAX_TIDES];  // for each of g_place.tide_times; UNKNOWN
extern int16_t g_tide_distance_km_x10;        // to the water the tides are for; -1 unknown

typedef struct {
  int32_t start;
  int8_t temperature_x2[FORECAST_HOURS];  // Celsius x 2, so whole degrees Fahrenheit survive the trip
  uint8_t rain[FORECAST_HOURS];
  int16_t high_x10, low_x10;  // today's; UNKNOWN
  int8_t humidity;            // -1 unknown
} Forecast;
extern Forecast g_forecast;

typedef struct {
  int16_t sea_temperature_x10, wave_height_cm, pressure_x10, pressure_change_x10, dew_point_x10;  // UNKNOWN
  int16_t air_quality;  // US index; -1 unknown
  int8_t humidity;      // -1 unknown
  int32_t rain_at;      // when it next starts to rain, 0 not in the next six hours, -1 unknown
  int32_t rain_end;
  int32_t received_at;
} Extras;
extern Extras g_extras;

extern bool g_phone_connected;
extern int8_t g_phone_percent;        // -1 unknown
extern int16_t g_phone_minutes_left;  // -1 unknown
extern bool g_phone_charging;

void phone_data_load(void);
void phone_data_receive(DictionaryIterator *message);
void phone_battery_forget(void);
bool extras_are_fresh(void);
bool weather_is_stale(time_t now);
int humidity_now(void);  // per cent, -1 unknown
