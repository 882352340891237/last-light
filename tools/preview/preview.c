// The settings page's watch preview: the face's own code (src/c) built as WebAssembly by build.py, so that it draws
// exactly what the watch draws. This file stands in for the Pebble system: a frame buffer, the resources, a fixed
// moment (22 December 2026, 09:58 in the Falkland Islands) and made-up weather, tides, health and batteries.
// page.js writes the settings to line() as "KEY=1 KEY=b1,2,3 ...", calls one of the draw_ functions and reads fb().
#include <math.h>
#include <pebble.h>
#include "battery.h"
#include "face.h"
#include "gfx.h"
#include "health.h"
#include "holidays.h"
#include "icons.h"
#include "items.h"
#include "map.h"
#include "map_shading.h"
#include "message_keys.auto.h"
#include "phone_data.h"
#include "plugin_readings.h"
#include "resources.h"  // made by build.py
#include "rows.h"
#include "settings.h"
#include "time_zones.h"

#define EXPORT(name) __attribute__((export_name(name)))

// ---- Time

#define SAMPLE_TIME 1797944280  // the sun is over the middle of the South Atlantic
#define SECONDS_FROM_UTC (-3 * SECONDS_PER_HOUR)

static time_t s_now = SAMPLE_TIME;

time_t fake_time(time_t *time) {
  if (time) *time = s_now;
  return s_now;
}

struct tm *fake_localtime(const time_t *time) {
  time_t local = *time + SECONDS_FROM_UTC;
  return gmtime(&local);
}

time_t fake_mktime(struct tm *local) {
  local->tm_isdst = 0;
  return timegm(local) - SECONDS_FROM_UTC;
}

time_t time_start_of_today(void) {
  return (SAMPLE_TIME + SECONDS_FROM_UTC) / SECONDS_PER_DAY * SECONDS_PER_DAY - SECONDS_FROM_UTC;
}

// ---- Trigonometry

int32_t sin_lookup(int32_t angle) {  // remembered, because the map asks for the same angles over and over
  enum { NOT_ZERO = 100000 };
  static int32_t s_seen[TRIG_MAX_ANGLE];
  int32_t *seen = &s_seen[angle & (TRIG_MAX_ANGLE - 1)];
  if (!*seen) *seen = lround(sin(angle * 2 * M_PI / TRIG_MAX_ANGLE) * TRIG_MAX_RATIO) + NOT_ZERO;
  return *seen - NOT_ZERO;
}

int32_t cos_lookup(int32_t angle) { return sin_lookup(angle + TRIG_MAX_ANGLE / 4); }

int32_t atan2_lookup(int16_t y, int16_t x) {
  double radians = atan2(y, x);
  return (radians < 0 ? radians + 2 * M_PI : radians) * TRIG_MAX_ANGLE / (2 * M_PI);
}

// ---- The screen

static uint8_t s_frame_buffer[SCREEN_HEIGHT][SCREEN_WIDTH];
EXPORT("fb") uint8_t *frame_buffer(void) { return s_frame_buffer[0]; }

GBitmapDataRowInfo gbitmap_get_data_row_info(const GBitmap *bitmap, uint16_t y) {
  return (GBitmapDataRowInfo){.data = s_frame_buffer[y], .min_x = 0, .max_x = SCREEN_WIDTH - 1};
}

// ---- Resources

ResHandle resource_get_handle(uint32_t id) { return (ResHandle)(uintptr_t)id; }

size_t resource_size(ResHandle handle) { return RESOURCES[(uintptr_t)handle].size; }

size_t resource_load_byte_range(ResHandle handle, uint32_t start, uint8_t *buffer, size_t count) {
  size_t size = resource_size(handle);
  if (start >= size) return 0;
  if (start + count > size) count = size - start;
  memcpy(buffer, RESOURCES[(uintptr_t)handle].bytes + start, count);
  return count;
}

size_t resource_load(ResHandle handle, uint8_t *buffer, size_t size) {
  return resource_load_byte_range(handle, 0, buffer, size);
}

// ---- Health

HealthValue health_service_peek_current_value(HealthMetric metric) { return 64; }

HealthValue health_service_sum_today(HealthMetric metric) { return metric == HealthMetricStepCount ? 8432 : 27120; }

HealthValue health_service_sum(HealthMetric metric, time_t start, time_t end) {
  return metric == HealthMetricStepCount ? 8432 : 27000;
}

HealthValue health_service_sum_averaged(
    HealthMetric metric, time_t start, time_t end, HealthServiceTimeScope scope) {
  return metric == HealthMetricStepCount ? 7000 : 27000;
}

// ---- The seconds, instead of seconds.c: always there when they're on, because the picture stands still

bool seconds_are_shown(void) { return g_settings.seconds != SECONDS_OFF; }

// ---- The settings, as a message from the phone

#define RESOURCE(id, path)  // keys.h has these too; the preview has its resources from build.py
#define KEY(name) uint32_t MESSAGE_KEY_##name = __COUNTER__ + 1;
#include "keys.h"
#undef KEY
static const struct {
  const char *name;
  uint32_t *key;
} KEYS[] = {
#define KEY(name) {#name, &MESSAGE_KEY_##name},
#include "keys.h"
};

#define LONGEST_VALUE 240
static union {
  Tuple tuple;
  uint8_t room[sizeof(Tuple) + LONGEST_VALUE + 1];
} s_values[ARRAY_LENGTH(KEYS) + 2];
static bool s_is_sent[ARRAY_LENGTH(KEYS) + 2];

Tuple *dict_find(const DictionaryIterator *message, const uint32_t key) {
  return s_is_sent[key] ? &s_values[key].tuple : NULL;
}

static uint32_t find_key(const char *name) {
  for (size_t i = 0; i < ARRAY_LENGTH(KEYS); i++) {
    if (!strcmp(KEYS[i].name, name)) return *KEYS[i].key;
  }
  return 0;
}

static void read_value(Tuple *tuple, char *text) {  // "12", "b1,2,3" for bytes, "c65,66" for the letters of a text
  if (*text != 'b' && *text != 'c') {
    tuple->type = TUPLE_INT;
    tuple->length = 4;
    tuple->value->int32 = atoi(text);
    return;
  }
  tuple->type = *text == 'c' ? TUPLE_CSTRING : TUPLE_BYTE_ARRAY;
  int length = 0;
  while ((*text == 'b' || *text == 'c' || *text == ',') && length < LONGEST_VALUE) {
    tuple->value->data[length++] = strtol(text + 1, &text, 10);
  }
  tuple->value->data[length] = 0;
  tuple->length = length;
}

static char s_line[4096];
EXPORT("line") char *line(void) { return s_line; }

extern int g_preview_day_of_year;  // in map_shading.c

static void receive_line(void) {
  memset(s_is_sent, 0, sizeof s_is_sent);
  for (char *word = strtok(s_line, " "); word; word = strtok(NULL, " ")) {
    char *text = strchr(word, '=');
    if (!text) continue;
    *text++ = 0;
    if (!strcmp(word, "DOY")) {  // today's day of the year: the map shows this season's snow at the sample moment
      g_preview_day_of_year = atoi(text);
      continue;
    }
    uint32_t key = find_key(word);
    if (!key) continue;
    s_is_sent[key] = true;
    s_values[key].tuple.key = key;
    read_value(&s_values[key].tuple, text);
  }
  settings_load();  // nothing is saved here, so this sets the defaults
  DictionaryIterator *message = (DictionaryIterator *)s_values;
  settings_receive(message);
  plugin_readings_receive(message);
}

// ---- The sample data

static void set_sample_clouds(void) {  // made-up weather systems
  enum { ROWS_OF_CELLS = 14, COLUMNS = 36 };
  uint8_t cells[ROWS_OF_CELLS * COLUMNS];
  for (int y = 0; y < ROWS_OF_CELLS; y++) {
    for (int x = 0; x < COLUMNS; x++) {
      double wave = sin(x * .55 + y * .9) + sin(x * .23 - y * .6 + 1) + sin(y * 1.1 + x * .11 + 2);
      cells[y * COLUMNS + x] = wave > 2.2 ? 255 : wave < -.6 ? 0 : (wave + .6) * 91;
    }
  }
  map_shading_receive_clouds(cells, sizeof cells);
}

static void set_sample_battery(void) {  // 8 per cent used in 22.5 hours, so it lasts for another 9 days
  s_now = SAMPLE_TIME - 45 * SECONDS_PER_HOUR / 2;
  battery_changed((BatteryChargeState){.charge_percent = 88});
  s_now = SAMPLE_TIME;
  battery_changed((BatteryChargeState){.charge_percent = 80});
}

static void set_sample_data(void) {
  g_phone_connected = true;
  g_phone_percent = 87;
  g_phone_minutes_left = 1500;
  g_place = (Place){
      .known = 1,
      .latitude_e4 = -516930,  // Stanley, Falkland Islands
      .longitude_e4 = -578500,
      .temperature_x10 = 180,
      .feels_like_x10 = 160,
      .uv = 7,
      .wind = 12,
      .wind_from = 225,
      .rain = 40,
      .conditions = 1,
      .weather_at = SAMPLE_TIME,
      .tide_count = 8,
      .tide_bearing = -1,
      .tide_is_high = 0x55,
      .elevation = 42,
      .elevation_at = SAMPLE_TIME,
  };
  for (int i = 0; i < g_place.tide_count; i++) {
    g_place.tide_times[i] = SAMPLE_TIME - 8 * SECONDS_PER_HOUR + i * 22350;
    g_tide_heights_cm[i] = i & 1 ? 40 : 320;
  }
  g_forecast = (Forecast){
      .start = SAMPLE_TIME - SAMPLE_TIME % SECONDS_PER_HOUR, .high_x10 = 210, .low_x10 = 140, .humidity = 60};
  for (int i = 0; i < FORECAST_HOURS; i++) {
    g_forecast.temperature_x2[i] = 2 * (20 - abs(i % 24 - 4) / 3);
    g_forecast.rain[i] = i > 8 && i < 15 ? 60 : 5;
  }
  set_sample_clouds();
}

static void prepare(void) {
  static bool s_is_ready;
  if (!s_is_ready) {
    s_is_ready = true;
    gfx_init();
    g_icon_hook = swap_for_3d_icon;
    set_sample_battery();
  }
  receive_line();
  set_sample_data();
  memset(s_frame_buffer, BLACK, sizeof s_frame_buffer);
  gfx_begin((GBitmap *)s_frame_buffer);
  g_sun_x = SUN_NOT_SHOWN;  // or a row on its own would be lit by the sun of whichever map was drawn last
}

// ---- What the page asks for

// The pop-ups in the last draw_face(), so that the page can put a button on each: item, x and y of its text, width.
static uint8_t s_popups[8][4];
static int s_popup_count;
EXPORT("pops") uint8_t *popups(void) { return s_popups[0]; }
EXPORT("npops") int popup_count(void) { return s_popup_count; }

void preview_popup_drawn(int item, int x, int y, int width) {  // called by popups.c
  uint8_t popup[4] = {item, x, y, width};
  memcpy(s_popups[s_popup_count++ & 7], popup, sizeof popup);
}

EXPORT("draw_face") void draw_whole_face(void) {
  prepare();
  s_popup_count = 0;
  apply_map_settings();
  refresh_map(true);
  draw_face();
}

// For a test: page_face.js has its own copy of the rules for this.
EXPORT("row_kind_at") int drawn_row_kind_at(int y) { return row_kind_at(y); }

EXPORT("draw_one_row") void draw_one_row(int kind) {  // at the top of the screen
  prepare();
  draw_row_kind(2, kind, kind == ROW_WEATHER_GRAPH_TALL, false);
}

EXPORT("draw_one_item") void draw_one_item(int id) {  // at the top left
  prepare();
  draw_items((uint8_t[]){id}, 1, 2);
}
