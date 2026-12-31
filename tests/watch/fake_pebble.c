// A made-up Pebble Time 2 for tests: it runs the real watch program (src/c) on a computer.
//
// It reads a script from standard input, one command per line, and writes what the watch did to standard
// output: buzzes, tunes, messages to the phone, wakeups, the backlight. "shot NAME" adds a picture of the
// screen, as 200 x 228 bytes, to the file named on the command line. The program is only reached through the
// Pebble API, never through its own functions or variables, so the same script runs against any version of it.
//
// Usage: watch PICTURES SAVED < script. SAVED is the watch's flash storage: read at the start if it
// exists, written at the end. Commands before "start" set the watch up; see run_command() for all of them.
#include <pebble.h>
#include <math.h>
// keys.h, made by harness.py, lists KEY(NAME) for each message key and RESOURCE(id, "file") for each resource.

int watch_main(void);

#define SCREEN_WIDTH 200
#define SCREEN_HEIGHT 228
#define MAX_TIMERS 32
#define MAX_KEYS 512
#define INBOX_BYTES 2048

static FILE *s_pictures;
static uint8_t s_screen[SCREEN_HEIGHT][SCREEN_WIDTH];

// ---------------------------------------------------------------- time
static int64_t s_now_ms = 1797944280000;   // 22 December 2026, 12:58 UTC
static int32_t s_utc_offset = -3 * 3600;

time_t fake_time(time_t *out) {
  time_t now = s_now_ms / 1000;
  if (out) *out = now;
  return now;
}
struct tm *fake_localtime(const time_t *utc) {
  time_t local = *utc + s_utc_offset;
  struct tm *fields = gmtime(&local);
  fields->tm_gmtoff = s_utc_offset;
  return fields;
}
time_t fake_mktime(struct tm *local) { local->tm_isdst = 0; return timegm(local) - s_utc_offset; }
time_t time_start_of_today(void) { return (fake_time(NULL) + s_utc_offset) / 86400 * 86400 - s_utc_offset; }
uint16_t time_ms(time_t *seconds, uint16_t *ms) {
  if (seconds) *seconds = fake_time(NULL);
  if (ms) *ms = s_now_ms % 1000;
  return s_now_ms % 1000;
}

struct AppTimer { bool used; int64_t due_ms; AppTimerCallback callback; void *context; };
static AppTimer s_timers[MAX_TIMERS];
AppTimer *app_timer_register(uint32_t delay_ms, AppTimerCallback callback, void *context) {
  for (int i = 0; i < MAX_TIMERS; i++) {
    if (s_timers[i].used) continue;
    s_timers[i] = (AppTimer){true, s_now_ms + delay_ms, callback, context};
    return &s_timers[i];
  }
  puts("PROBLEM: too many timers");
  return NULL;
}
bool app_timer_reschedule(AppTimer *timer, uint32_t delay_ms) {
  if (!timer->used) puts("PROBLEM: rescheduled a timer that has gone off");
  timer->due_ms = s_now_ms + delay_ms;
  return timer->used;
}
void app_timer_cancel(AppTimer *timer) {
  if (!timer->used) puts("PROBLEM: cancelled a timer that has gone off");
  timer->used = false;
}

static TickHandler s_on_tick;
static TimeUnits s_tick_units = MINUTE_UNIT;
void tick_timer_service_subscribe(TimeUnits units, TickHandler handler) {
  if (units != s_tick_units) puts(units == SECOND_UNIT ? "ticks each second" : "ticks each minute");
  s_on_tick = handler;
  s_tick_units = units;
}
void tick_timer_service_unsubscribe(void) { s_on_tick = NULL; }

static void advance(int64_t ms) {   // timers and ticks, in the order they fall due
  int64_t end = s_now_ms + ms;
  for (;;) {
    AppTimer *next = NULL;
    for (int i = 0; i < MAX_TIMERS; i++)
      if (s_timers[i].used && s_timers[i].due_ms <= end && (!next || s_timers[i].due_ms < next->due_ms)) next = &s_timers[i];
    int tick_ms = s_tick_units == SECOND_UNIT ? 1000 : 60000;
    int64_t tick = (s_now_ms / tick_ms + 1) * tick_ms;
    if (tick <= end && (!next || tick <= next->due_ms)) {
      s_now_ms = tick;
      time_t now = fake_time(NULL);
      struct tm fields = *fake_localtime(&now);
      if (s_on_tick) s_on_tick(&fields, now % 60 ? SECOND_UNIT : SECOND_UNIT | MINUTE_UNIT);
    } else if (next) {
      if (next->due_ms > s_now_ms) s_now_ms = next->due_ms;
      next->used = false;
      next->callback(next->context);
    } else break;
  }
  s_now_ms = end;
}

// ---------------------------------------------------------------- trigonometry, as the watch rounds it
int32_t sin_lookup(int32_t angle) { return (int32_t)lround(sin((angle & 65535) * 2 * M_PI / 65536) * 65535); }
int32_t cos_lookup(int32_t angle) { return sin_lookup(angle + 16384); }
int32_t atan2_lookup(int16_t y, int16_t x) {
  double angle = atan2(y, x);
  if (angle < 0) angle += 2 * M_PI;
  return (int32_t)(angle * 65536 / (2 * M_PI));
}

// ---------------------------------------------------------------- resources and storage
static const struct { uint32_t id; const char *path; } RESOURCES[] = {
#define KEY(name)
#define RESOURCE(id, path) {id, path},
#include "keys.h"
#undef KEY
#undef RESOURCE
};
static struct { uint8_t *data; size_t size; } s_resources[32];
static void load_resources(void) {
  for (size_t i = 0; i < ARRAY_LENGTH(RESOURCES); i++) {
    FILE *file = fopen(RESOURCES[i].path, "rb");
    if (!file) { fprintf(stderr, "can't read %s\n", RESOURCES[i].path); exit(2); }
    fseek(file, 0, SEEK_END);
    size_t size = ftell(file);
    rewind(file);
    uint8_t *data = malloc(size);
    if (fread(data, 1, size, file) != size) exit(2);
    fclose(file);
    s_resources[RESOURCES[i].id].data = data;
    s_resources[RESOURCES[i].id].size = size;
  }
}
ResHandle resource_get_handle(uint32_t id) { return (ResHandle)(uintptr_t)id; }
size_t resource_size(ResHandle handle) { return s_resources[(uintptr_t)handle].size; }
size_t resource_load_byte_range(ResHandle handle, uint32_t start, uint8_t *out, size_t count) {
  int id = (int)(uintptr_t)handle;
  if (start >= s_resources[id].size) return 0;
  if (start + count > s_resources[id].size) count = s_resources[id].size - start;
  memcpy(out, s_resources[id].data + start, count);
  return count;
}

static struct { bool used; int size; uint8_t data[PERSIST_DATA_MAX_LENGTH]; } s_saved[64];
bool persist_exists(uint32_t key) { return s_saved[key].used; }
int persist_get_size(uint32_t key) { return s_saved[key].used ? s_saved[key].size : E_DOES_NOT_EXIST; }
int persist_read_data(uint32_t key, void *out, size_t size) {
  if (!s_saved[key].used) return E_DOES_NOT_EXIST;
  if ((int)size > s_saved[key].size) size = s_saved[key].size;
  memcpy(out, s_saved[key].data, size);
  return size;
}
int persist_write_data(uint32_t key, const void *data, size_t size) {
  if (size > PERSIST_DATA_MAX_LENGTH) { printf("PROBLEM: %d bytes saved under key %d\n", (int)size, (int)key); size = PERSIST_DATA_MAX_LENGTH; }
  s_saved[key].used = true;
  s_saved[key].size = size;
  memcpy(s_saved[key].data, data, size);
  return size;
}
int32_t persist_read_int(uint32_t key) {
  int32_t value = 0;
  persist_read_data(key, &value, sizeof value);
  return value;
}
status_t persist_write_int(uint32_t key, int32_t value) { return persist_write_data(key, &value, sizeof value); }
status_t persist_delete(uint32_t key) { s_saved[key].used = false; return S_SUCCESS; }

// ---------------------------------------------------------------- screen, window and buttons
static LayerUpdateProc s_draw;
static WindowHandlers s_window_handlers;
static ClickConfigProvider s_click_config;
static ClickHandler s_clicks[NUM_BUTTONS];
static bool s_closed;
static uint8_t s_fill_colour, s_stroke_colour;

Window *window_create(void) { return (Window *)1; }
void window_destroy(Window *window) { if (s_window_handlers.unload) s_window_handlers.unload(window); }
void window_set_background_color(Window *window, GColor colour) {}
void window_set_window_handlers(Window *window, WindowHandlers handlers) { s_window_handlers = handlers; }
void window_set_click_config_provider(Window *window, ClickConfigProvider provider) { s_click_config = provider; }
Layer *window_get_root_layer(const Window *window) { return (Layer *)1; }
void window_stack_push(Window *window, bool animated) {
  s_window_handlers.load(window);
  if (s_click_config) s_click_config(NULL);
}
Window *window_stack_pop(bool animated) { puts("closed"); s_closed = true; return NULL; }
void window_stack_pop_all(bool animated) { puts("closed"); s_closed = true; }
void window_single_click_subscribe(ButtonId button, ClickHandler handler) { s_clicks[button] = handler; }
void window_single_repeating_click_subscribe(ButtonId button, uint16_t interval_ms, ClickHandler handler) { s_clicks[button] = handler; }
GRect layer_get_bounds(const Layer *layer) { return GRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT); }
Layer *layer_create(GRect frame) { return (Layer *)2; }
void layer_destroy(Layer *layer) {}
void layer_add_child(Layer *parent, Layer *child) {}
void layer_set_update_proc(Layer *layer, LayerUpdateProc draw) { s_draw = draw; }
static bool s_needs_drawing = true;
void layer_mark_dirty(Layer *layer) { s_needs_drawing = true; }

GBitmap *graphics_capture_frame_buffer(GContext *ctx) { return (GBitmap *)s_screen; }
bool graphics_release_frame_buffer(GContext *ctx, GBitmap *buffer) { return true; }
GBitmapDataRowInfo gbitmap_get_data_row_info(const GBitmap *bitmap, uint16_t y) {
  return (GBitmapDataRowInfo){.data = s_screen[y], .min_x = 0, .max_x = SCREEN_WIDTH - 1};
}
void graphics_context_set_fill_color(GContext *ctx, GColor colour) { s_fill_colour = colour.argb; }
void graphics_context_set_stroke_color(GContext *ctx, GColor colour) { s_stroke_colour = colour.argb; }
void graphics_fill_rect(GContext *ctx, GRect rect, uint16_t radius, GCornerMask corners) {   // radius 0 or 4
  static const uint8_t CUT[4] = {3, 1, 1, 0};
  for (int row = 0; row < rect.size.h; row++) {
    int from_edge = row < rect.size.h - 1 - row ? row : rect.size.h - 1 - row;
    int cut = radius && from_edge < 4 ? CUT[from_edge] : 0, y = rect.origin.y + row;
    if (y < 0 || y >= SCREEN_HEIGHT) continue;
    for (int x = cut; x < rect.size.w - cut; x++) s_screen[y][rect.origin.x + x] = s_fill_colour;
  }
}
void graphics_draw_line(GContext *ctx, GPoint from, GPoint to) {   // level lines only
  if (from.y >= 0 && from.y < SCREEN_HEIGHT) for (int x = from.x; x <= to.x; x++) s_screen[from.y][x] = s_stroke_colour;
}

// ---------------------------------------------------------------- sensors
static BatteryChargeState s_battery = {.charge_percent = 80};
static BatteryStateHandler s_on_battery;
BatteryChargeState battery_state_service_peek(void) { return s_battery; }
void battery_state_service_subscribe(BatteryStateHandler handler) { s_on_battery = handler; }
void battery_state_service_unsubscribe(void) { s_on_battery = NULL; }

static bool s_connected = true;
static ConnectionHandlers s_on_connection;
bool connection_service_peek_pebble_app_connection(void) { return s_connected; }
void connection_service_subscribe(ConnectionHandlers handlers) { s_on_connection = handlers; }
void connection_service_unsubscribe(void) {}

static AccelTapHandler s_on_flick;
void accel_tap_service_subscribe(AccelTapHandler handler) { s_on_flick = handler; }
void accel_tap_service_unsubscribe(void) { s_on_flick = NULL; }
static bool s_light_is_on;
static BacklightHandler s_on_backlight;
void backlight_service_subscribe(BacklightHandler handler) { s_on_backlight = handler; }
void backlight_service_unsubscribe(void) { s_on_backlight = NULL; }
bool light_is_on(void) { return s_light_is_on; }
static AccelDataHandler s_on_tilt;
static AccelData s_tilt = {.z = -1000};
void accel_data_service_subscribe(uint32_t samples, AccelDataHandler handler) { s_on_tilt = handler; }
void accel_data_service_unsubscribe(void) { s_on_tilt = NULL; }
int accel_service_set_sampling_rate(AccelSamplingRate rate) { return 0; }
int accel_service_peek(AccelData *out) { *out = s_tilt; return 0; }

static CompassHeadingHandler s_on_compass;
void compass_service_subscribe(CompassHeadingHandler handler) { puts("compass on"); s_on_compass = handler; }
void compass_service_unsubscribe(void) { if (s_on_compass) puts("compass off"); s_on_compass = NULL; }
CompassHeading g_fake_heading_filter;   // for calculations.c
int compass_service_set_heading_filter(CompassHeading filter) { g_fake_heading_filter = filter; return 0; }

static bool s_has_touch;
static TouchServiceHandler s_on_touch;
bool touch_service_is_enabled(void) { return s_has_touch; }
void touch_service_subscribe(TouchServiceHandler handler, void *context) { s_on_touch = handler; }
void touch_service_unsubscribe(void) { s_on_touch = NULL; }

static struct { int steps, usual_steps, sleep, deep_sleep, metres, kcal, active_seconds, heart_rate, still_minutes; bool asleep; } s_health =
  {8432, 7000, 27120, 5400, 6120, 312, 2820, 64, 15, false};
static HealthEventHandler s_on_health;
bool health_service_events_subscribe(HealthEventHandler handler, void *context) { s_on_health = handler; return true; }
bool health_service_events_unsubscribe(void) { return true; }
HealthValue health_service_peek_current_value(HealthMetric metric) { return s_health.heart_rate; }
HealthActivityMask health_service_peek_current_activities(void) { return s_health.asleep ? HealthActivitySleep : 0; }
HealthValue health_service_sum_today(HealthMetric metric) {
  switch (metric) {
    case HealthMetricStepCount: return s_health.steps;
    case HealthMetricSleepSeconds: return s_health.sleep;
    case HealthMetricSleepRestfulSeconds: return s_health.deep_sleep;
    case HealthMetricWalkedDistanceMeters: return s_health.metres;
    case HealthMetricActiveKCalories: return s_health.kcal;
    case HealthMetricActiveSeconds: return s_health.active_seconds;
    default: return 0;
  }
}
HealthValue health_service_sum(HealthMetric metric, time_t from, time_t to) { return 27000 + (from / 86400 % 7) * 300; }
HealthValue health_service_sum_averaged(HealthMetric metric, time_t from, time_t to, HealthServiceTimeScope scope) { return s_health.usual_steps; }
uint32_t health_service_get_minute_history(HealthMinuteData *out, uint32_t max, time_t *from, time_t *to) {
  uint32_t count = (*to - *from) / 60;
  if (count > max) count = max;
  memset(out, 0, count * sizeof *out);
  for (uint32_t i = 0; i < count; i++) {
    time_t minute = *from + i * 60;
    int hour = (minute + s_utc_offset) / 3600 % 24;
    out[i].steps = hour < 6 ? 0 : (hour * 7 % 5) * 3 + (minute / 60 % 9 == 0 ? 12 : 0);
    if (minute == *to - (s_health.still_minutes + 1) * 60) out[i].steps = 45;   // the last walk
    out[i].heart_rate_bpm = 55 + hour * 3 % 40;
  }
  return count;
}

static time_t s_alarm;
bool alarm_service_peek_next(time_t *out) { *out = s_alarm; return s_alarm != 0; }
static bool s_quiet;
bool quiet_time_is_active(void) { return s_quiet; }

// ---------------------------------------------------------------- what the watch does to you
void light_enable(bool on) { static bool lit; if (on != lit) printf("light %s\n", on ? "on" : "off"); lit = on; }
void vibes_short_pulse(void) { puts("buzz short"); }
void vibes_enqueue_custom_pattern(VibePattern pattern) {
  printf("buzz");
  for (uint32_t i = 0; i < pattern.num_segments; i++) printf(" %d", (int)pattern.durations[i]);
  puts("");
}
bool speaker_is_muted(void) { return false; }
bool speaker_play_notes(const SpeakerNote *notes, uint32_t count, uint8_t volume) {
  printf("tune at %d:", volume);
  for (uint32_t i = 0; i < count; i++) printf(" %d/%d", notes[i].midi_note, notes[i].duration_ms);
  puts("");
  return true;
}
static WakeupHandler s_on_wakeup;
static bool s_woken;
void wakeup_service_subscribe(WakeupHandler handler) { s_on_wakeup = handler; }
WakeupId wakeup_schedule(time_t when, int32_t cookie, bool notify) { printf("wakeup in %d s\n", (int)(when - fake_time(NULL))); return 7; }
void wakeup_cancel(WakeupId id) { printf("wakeup %d cancelled\n", (int)id); }
AppLaunchReason launch_reason(void) { return s_woken ? APP_LAUNCH_WAKEUP : APP_LAUNCH_USER; }

// ---------------------------------------------------------------- messages
#define KEY(name) uint32_t MESSAGE_KEY_##name = __COUNTER__ + 1;
#define RESOURCE(id, path)
#include "keys.h"
#undef KEY
static const struct { const char *name; const uint32_t *key; } KEYS[] = {
#define KEY(name) {#name, &MESSAGE_KEY_##name},
#include "keys.h"
#undef KEY
#undef RESOURCE
};
static union { Tuple tuple; uint8_t bytes[INBOX_BYTES]; } s_inbox[MAX_KEYS];
static bool s_in_message[MAX_KEYS];
static AppMessageInboxReceived s_on_message;
AppMessageInboxReceived app_message_register_inbox_received(AppMessageInboxReceived handler) { s_on_message = handler; return NULL; }
AppMessageResult app_message_open(uint32_t inbox, uint32_t outbox) { return APP_MSG_OK; }
AppMessageResult app_message_outbox_begin(DictionaryIterator **out) { *out = (DictionaryIterator *)1; return APP_MSG_OK; }
AppMessageResult app_message_outbox_send(void) { return APP_MSG_OK; }
DictionaryResult dict_write_uint8(DictionaryIterator *message, uint32_t key, uint8_t value) {
  for (size_t i = 0; i < ARRAY_LENGTH(KEYS); i++) if (*KEYS[i].key == key) printf("to phone: %s=%d\n", KEYS[i].name, value);
  return DICT_OK;
}
Tuple *dict_find(const DictionaryIterator *message, uint32_t key) { return s_in_message[key] ? &s_inbox[key].tuple : NULL; }

static void receive(char *text) {   // KEY=5  KEY=hex:0a0b  KEY=text:Hello_there (_ is a space)
  memset(s_in_message, 0, sizeof s_in_message);
  for (char *part = strtok(text, " "); part; part = strtok(NULL, " ")) {
    char *value = strchr(part, '=');
    *value++ = 0;
    uint32_t key = 0;
    for (size_t i = 0; i < ARRAY_LENGTH(KEYS); i++) if (!strcmp(KEYS[i].name, part)) key = *KEYS[i].key;
    if (!key) { printf("PROBLEM: no message key %s\n", part); continue; }
    Tuple *tuple = &s_inbox[key].tuple;
    uint8_t *bytes = s_inbox[key].bytes + offsetof(Tuple, value);
    s_in_message[key] = true;
    tuple->key = key;
    if (!strncmp(value, "hex:", 4)) {
      int count = strlen(value + 4) / 2;
      for (int i = 0; i < count; i++) { unsigned byte; sscanf(value + 4 + 2 * i, "%2x", &byte); bytes[i] = byte; }
      tuple->type = TUPLE_BYTE_ARRAY; tuple->length = count;
    } else if (!strncmp(value, "text:", 5)) {
      strcpy((char *)bytes, value + 5);
      for (uint8_t *c = bytes; *c; c++) if (*c == '_') *c = ' ';
      tuple->type = TUPLE_CSTRING; tuple->length = strlen(value + 5) + 1;
    } else { tuple->type = TUPLE_INT; tuple->length = 4; *(int32_t *)bytes = atoi(value); }
  }
  if (s_on_message) s_on_message((DictionaryIterator *)1, NULL);
}

// ---------------------------------------------------------------- the script
static void touch(TouchEventType type, int x, int y) {
  TouchEvent event = {.type = type, .x = x, .y = y};
  if (s_on_touch) s_on_touch(&event, NULL);
}

void run_command(char *line) {
  char name[32] = "", text[64] = "";
  int used = 0, a = 0, b = 0, c = 0, d = 0;
  sscanf(line, "%31s %n", name, &used);
  char *rest = line + used;
  int count = sscanf(rest, "%d %d %d %d", &a, &b, &c, &d);
  #define IS(word) (!strcmp(name, word))
  if (IS("message")) receive(rest);
  else if (IS("advance")) advance((int64_t)(atof(rest) * 1000));
  else if (IS("time")) s_now_ms = atoll(rest) * 1000;                     // unix seconds
  else if (IS("utc_offset")) s_utc_offset = a * 60;                       // minutes
  else if (IS("battery")) {                                               // percent, charging
    s_battery = (BatteryChargeState){.charge_percent = a, .is_charging = b, .is_plugged = b};
    if (s_on_battery) s_on_battery(s_battery);
  } else if (IS("connected")) {
    s_connected = a;
    if (s_on_connection.pebble_app_connection_handler) s_on_connection.pebble_app_connection_handler(a);
  } else if (IS("steps")) { s_health.steps = a; if (s_on_health) s_on_health(HealthEventMovementUpdate, NULL); }
  else if (IS("sleep")) { s_health.sleep = a; s_health.deep_sleep = b; if (s_on_health) s_on_health(HealthEventSleepUpdate, NULL); }
  else if (IS("heart")) { s_health.heart_rate = a; if (s_on_health) s_on_health(HealthEventHeartRateUpdate, NULL); }
  else if (IS("walk")) { s_health.metres = a; s_health.kcal = b; s_health.active_seconds = c; }
  else if (IS("still")) s_health.still_minutes = a;
  else if (IS("asleep")) s_health.asleep = a;
  else if (IS("alarm")) s_alarm = a ? fake_time(NULL) + a : 0;            // seconds from now, 0 none
  else if (IS("quiet")) s_quiet = a;
  else if (IS("has_touch")) s_has_touch = a;
  else if (IS("woken")) s_woken = a;
  else if (IS("cut_settings")) {                                          // to so many bytes, as an older version saved them
    s_saved[1].size = a;
    if (b) persist_write_int(8, a); else persist_delete(8);               // the first versions didn't save the length
  } else if (IS("wakeup")) { if (s_on_wakeup) s_on_wakeup(7, 1); }
  else if (IS("compass")) {                                               // heading in degrees, CompassStatus
    CompassHeadingData heading = {.magnetic_heading = TRIG_MAX_ANGLE - DEG_TO_TRIGANGLE(a), .compass_status = b};
    if (s_on_compass) s_on_compass(heading);
  } else if (IS("tilt")) {                                                // x, y, z in thousandths of g, samples
    s_tilt = (AccelData){.x = a, .y = b, .z = c};
    for (int i = 0; i < d; i++) if (s_on_tilt) s_on_tilt(&s_tilt, 1);
  } else if (IS("flick")) { if (s_on_flick) s_on_flick(ACCEL_AXIS_X, 1); else puts("flick ignored"); }
  else if (IS("backlight")) { s_light_is_on = a; if (s_on_backlight) s_on_backlight(a); }
  else if (IS("tap")) { touch(TouchEvent_Touchdown, a, b); touch(TouchEvent_Liftoff, a, b); }
  else if (IS("swipe")) { touch(TouchEvent_Touchdown, a, b); touch(TouchEvent_Liftoff, c, d); }
  else if (IS("press")) {
    ButtonId button = !strncmp(rest, "up", 2) ? BUTTON_ID_UP : !strncmp(rest, "down", 4) ? BUTTON_ID_DOWN : !strncmp(rest, "select", 6) ? BUTTON_ID_SELECT : BUTTON_ID_BACK;
    if (s_clicks[button]) s_clicks[button](NULL, NULL);
  } else if (IS("shot")) {
    sscanf(rest, "%63s", text);
    if (s_needs_drawing) { s_needs_drawing = false; s_draw(NULL, (GContext *)1); }
    fwrite(s_screen, 1, sizeof s_screen, s_pictures);
    printf("shot %s\n", text);
  } else if (count >= -1 && *name && *name != '#') printf("PROBLEM: unknown command %s\n", name);
}

static bool read_command(char *line, size_t size, const char *stop) {
  if (s_closed || !fgets(line, size, stdin)) return false;
  line[strcspn(line, "\n")] = 0;
  return strcmp(line, stop) != 0;
}

void app_event_loop(void) {
  static char line[8192];
  while (read_command(line, sizeof line, "stop")) run_command(line);
  if (s_closed && fgets(line, sizeof line, stdin) && strncmp(line, "stop", 4)) printf("PROBLEM: closed before %s", line);
}

int main(int argc, char **argv) {
  static char line[8192];
  s_pictures = fopen(argv[1], "wb");
  load_resources();
  FILE *saved = fopen(argv[2], "rb");
  if (saved) { if (fread(s_saved, 1, sizeof s_saved, saved) != sizeof s_saved) return 2; fclose(saved); }
  while (read_command(line, sizeof line, "start")) run_command(line);
  watch_main();
  for (size_t key = 0; key < ARRAY_LENGTH(s_saved); key++) {   // the layout of saved data must not change: updates read it
    if (!s_saved[key].used) continue;
    uint32_t sum = 2166136261u;
    for (int i = 0; i < s_saved[key].size; i++) sum = (sum ^ s_saved[key].data[i]) * 16777619u;
    printf("saved %d: %d bytes, %08x\n", (int)key, s_saved[key].size, (unsigned)sum);
  }
  saved = fopen(argv[2], "wb");
  fwrite(s_saved, 1, sizeof s_saved, saved);
  fclose(saved);
  fclose(s_pictures);
  return 0;
}
