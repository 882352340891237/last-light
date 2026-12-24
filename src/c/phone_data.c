// What the phone sends about where you are: weather, tides, sea and air, and its own battery.
#include "phone_data.h"
#include "message_values.h"
#include "numbers.h"
#include "saved.h"
#include "sky.h"

#define EXTRAS_FRESH_SECONDS (6 * SECONDS_PER_HOUR)
#define WEATHER_FRESH_SECONDS (3 * SECONDS_PER_HOUR)
#define MOVED_E4 100  // about 1 km

Place g_place = {
    .elevation = UNKNOWN,
    .elevation_gain = UNKNOWN,
    .tide_bearing = -1,
    .uv = -1,
    .wind = -1,
    .wind_from = -1,
    .rain = -1,
    .conditions = -1,
    .temperature_x10 = UNKNOWN,
    .feels_like_x10 = UNKNOWN,
};
int16_t g_tide_heights_cm[MAX_TIDES];
int16_t g_tide_distance_km_x10 = -1;
Forecast g_forecast = {.high_x10 = UNKNOWN, .low_x10 = UNKNOWN, .humidity = -1};
Extras g_extras = {UNKNOWN, UNKNOWN, UNKNOWN, UNKNOWN, UNKNOWN, -1, -1, 0, 0, 0};

bool g_phone_connected;
int8_t g_phone_percent = -1;
int16_t g_phone_minutes_left = -1;
bool g_phone_charging;

double place_latitude(void) { return g_place.latitude_e4 / 1e4; }

double place_longitude(void) { return g_place.longitude_e4 / 1e4; }

bool extras_are_fresh(void) { return g_extras.received_at && time(NULL) - g_extras.received_at < EXTRAS_FRESH_SECONDS; }

bool weather_is_stale(time_t now) { return !g_place.weather_at || now - g_place.weather_at > WEATHER_FRESH_SECONDS; }

int humidity_now(void) {
  if (g_forecast.humidity >= 0) return g_forecast.humidity;
  return extras_are_fresh() ? g_extras.humidity : -1;
}

void phone_battery_forget(void) {
  g_phone_percent = g_phone_minutes_left = -1;
  g_phone_charging = false;
}

static void forget_tide_heights(void) {
  for (int i = 0; i < MAX_TIDES; i++) g_tide_heights_cm[i] = UNKNOWN;
}

// Also run on what was saved, in case an older version let something through.
static void keep_weather_in_range(void) {
  g_place.temperature_x10 = in_range_or(g_place.temperature_x10, -900, 600, UNKNOWN);
  g_place.feels_like_x10 = in_range_or(g_place.feels_like_x10, -900, 700, UNKNOWN);
  g_place.uv = in_range_or(g_place.uv, -1, 20, -1);
  g_place.wind = in_range_or(g_place.wind, -1, 400, -1);
  g_place.wind_from = in_range_or(g_place.wind_from, -1, 359, -1);
  g_place.rain = in_range_or(g_place.rain, -1, 100, -1);
  g_place.conditions = in_range_or(g_place.conditions, -1, 8, -1);
}

void phone_data_load(void) {
  saved_read(SAVED_PLACE, &g_place, sizeof g_place);
  keep_weather_in_range();
  if (g_place.tide_count > MAX_TIDES) g_place.tide_count = 0;
  forget_tide_heights();
  saved_read(SAVED_TIDE_HEIGHTS, g_tide_heights_cm, sizeof g_tide_heights_cm);
  saved_read(SAVED_EXTRAS, &g_extras, sizeof g_extras);
  saved_read(SAVED_FORECAST, &g_forecast, sizeof g_forecast);
}

// The functions below each take one kind of news out of a message, and return whether g_place has to be saved.

static bool receive_location(DictionaryIterator *message) {
  int32_t latitude, longitude;
  if (!message_int(message, MESSAGE_KEY_LAT, &latitude) || !message_int(message, MESSAGE_KEY_LON, &longitude)) {
    return false;
  }
  if (abs(latitude) > 900000 || abs(longitude) > 1800000) return false;
  bool moved = !g_place.known || abs(latitude - g_place.latitude_e4) > MOVED_E4 ||
               abs(longitude - g_place.longitude_e4) > MOVED_E4;
  g_place.latitude_e4 = latitude;
  g_place.longitude_e4 = longitude;
  g_place.known = 1;
  if (moved) sky_events_expire();
  return true;
}

static bool receive_weather(DictionaryIterator *message) {
  if (!message_int(message, MESSAGE_KEY_WX_TIME, &g_place.weather_at)) return false;
  const struct {
    uint32_t key;
    int16_t *value;
  } PARTS[] = {
      {MESSAGE_KEY_WX_TEMP, &g_place.temperature_x10}, {MESSAGE_KEY_WX_FEELS, &g_place.feels_like_x10},
      {MESSAGE_KEY_WX_UV, &g_place.uv},                {MESSAGE_KEY_WX_WIND, &g_place.wind},
      {MESSAGE_KEY_WX_WDIR, &g_place.wind_from},       {MESSAGE_KEY_WX_RAIN, &g_place.rain},
      {MESSAGE_KEY_WX_COND, &g_place.conditions},
  };
  for (size_t i = 0; i < ARRAY_LENGTH(PARTS); i++) {
    message_int16(message, PARTS[i].key, INT16_MIN, INT16_MAX, UNKNOWN, PARTS[i].value);
  }
  keep_weather_in_range();
  return true;
}

static bool receive_tides(DictionaryIterator *message) {
  bool changed = false;
  int32_t number;
  const Tuple *tuple = message_bytes(message, MESSAGE_KEY_TIDE_TIMES);
  if (tuple) {
    int count = MIN(tuple->length / (int)sizeof g_place.tide_times[0], MAX_TIDES);
    memcpy(g_place.tide_times, tuple->value->data, count * sizeof g_place.tide_times[0]);
    g_place.tide_count = count;
    g_place.tide_is_high = message_int(message, MESSAGE_KEY_TIDE_KINDS, &number) ? (uint32_t)number : 0;
    g_place.tide_stale = 0;
    changed = true;
  }
  if ((tuple = message_bytes(message, MESSAGE_KEY_TIDE_CM))) {
    forget_tide_heights();
    memcpy(g_tide_heights_cm, tuple->value->data, MIN(tuple->length / 2 * 2, sizeof g_tide_heights_cm));
    persist_write_data(SAVED_TIDE_HEIGHTS, g_tide_heights_cm, sizeof g_tide_heights_cm);
  }
  message_int16(message, MESSAGE_KEY_TIDE_KM10, 0, 29999, -1, &g_tide_distance_km_x10);
  changed |= message_int16(message, MESSAGE_KEY_TIDE_BRG, 0, 359, -1, &g_place.tide_bearing);
  if (message_int(message, MESSAGE_KEY_TIDE_STALE, &number)) {
    enum { NO_SEA_NEARBY = 2 };
    if (number == NO_SEA_NEARBY) g_place.tide_count = 0;
    g_place.tide_stale = number == NO_SEA_NEARBY ? 0 : number;
    changed = true;
  }
  return changed;
}

// The phone always sends the extras together.
static void receive_extras(DictionaryIterator *message) {
  if (!message_int16(message, MESSAGE_KEY_PRESS10, 8000, 11000, UNKNOWN, &g_extras.pressure_x10)) return;
  message_int16(message, MESSAGE_KEY_SEA_T10, -100, 400, UNKNOWN, &g_extras.sea_temperature_x10);
  message_int16(message, MESSAGE_KEY_WAVE_CM, 0, 3000, UNKNOWN, &g_extras.wave_height_cm);
  message_int16(message, MESSAGE_KEY_PTREND10, -300, 300, UNKNOWN, &g_extras.pressure_change_x10);
  message_int16(message, MESSAGE_KEY_DEW10, -600, 400, UNKNOWN, &g_extras.dew_point_x10);
  message_int16(message, MESSAGE_KEY_AQI, 0, 999, -1, &g_extras.air_quality);
  int16_t humidity;
  if (message_int16(message, MESSAGE_KEY_HUM, 0, 100, -1, &humidity)) g_extras.humidity = humidity;
  message_int(message, MESSAGE_KEY_RAIN_AT, &g_extras.rain_at);
  message_int(message, MESSAGE_KEY_RAIN_END, &g_extras.rain_end);
  g_extras.received_at = time(NULL);
  persist_write_data(SAVED_EXTRAS, &g_extras, sizeof g_extras);
}

// WX_HOURLY: the first hour (int32, UTC), then a temperature for each hour (int8), then a rain chance for each (uint8).
static void receive_forecast(DictionaryIterator *message) {
  message_int16(message, MESSAGE_KEY_WX_HI, -900, 700, UNKNOWN, &g_forecast.high_x10);
  message_int16(message, MESSAGE_KEY_WX_LO, -900, 700, UNKNOWN, &g_forecast.low_x10);
  int16_t humidity;
  if (message_int16(message, MESSAGE_KEY_WX_HUM, -1, 100, -1, &humidity)) g_forecast.humidity = humidity;
  const Tuple *tuple = message_bytes(message, MESSAGE_KEY_WX_HOURLY);
  if (!tuple || tuple->length < sizeof g_forecast.start) return;
  const uint8_t *hours = tuple->value->data + sizeof g_forecast.start;
  int count = MIN((tuple->length - (int)sizeof g_forecast.start) / 2, FORECAST_HOURS);
  memcpy(&g_forecast.start, tuple->value->data, sizeof g_forecast.start);
  memset(g_forecast.temperature_x2, TEMPERATURE_UNKNOWN_X2, sizeof g_forecast.temperature_x2);
  memset(g_forecast.rain, RAIN_UNKNOWN, sizeof g_forecast.rain);
  memcpy(g_forecast.temperature_x2, hours, count);
  memcpy(g_forecast.rain, hours + count, count);
  for (int i = 0; i < FORECAST_HOURS; i++) {
    if (g_forecast.rain[i] > 100) g_forecast.rain[i] = RAIN_UNKNOWN;
  }
  persist_write_data(SAVED_FORECAST, &g_forecast, sizeof g_forecast);
}

static bool receive_elevation(DictionaryIterator *message) {
  bool changed = message_int16(message, MESSAGE_KEY_ELEV, -500, 9000, UNKNOWN, &g_place.elevation);
  if (changed) g_place.elevation_at = time(NULL);
  return message_int16(message, MESSAGE_KEY_ELEV_GAIN, 0, 20000, UNKNOWN, &g_place.elevation_gain) || changed;
}

// PHONE_BAT is 0 to 100, plus 128 while charging, or -1.
static bool receive_phone_battery(DictionaryIterator *message) {
  int32_t number;
  bool changed = false;
  if (message_int(message, MESSAGE_KEY_PHONE_BAT, &number)) {
    g_phone_percent = number < 0 ? -1 : in_range_or(number & 127, 0, 100, -1);
    g_phone_charging = number >= 0 && (number & 128);
    changed = true;
  }
  return message_int16(message, MESSAGE_KEY_PHONE_LEFT, 0, 30000, -1, &g_phone_minutes_left) || changed;
}

void phone_data_receive(DictionaryIterator *message) {
  bool changed = receive_location(message);
  changed |= receive_weather(message);
  changed |= receive_tides(message);
  changed |= message_int16(message, MESSAGE_KEY_DECL, -1800, 1800, 0, &g_place.declination_x10);
  receive_extras(message);
  receive_forecast(message);
  changed |= receive_phone_battery(message);
  changed |= receive_elevation(message);
  if (changed) persist_write_data(SAVED_PLACE, &g_place, sizeof g_place);
}
