// How full the watch's and the phone's batteries are, and how long they should last.
#include "battery.h"
#include "numbers.h"
#include "phone_data.h"
#include "saved.h"
#include "screen.h"
#include "settings.h"

// A shorter or smaller measurement than this says little about the rest of the charge.
#define SHORTEST_MEASUREMENT (6 * SECONDS_PER_HOUR)
#define SMALLEST_DROP 5  // per cent

BatteryChargeState g_watch_battery;

// Saved as it stands in memory: don't change the fields.
static struct {
  int32_t start_time;  // when the watch last came off the charger, 0 while it's on it
  uint8_t start_percent;
  int32_t percent_a_day_x10;  // kept through a charge, so there's an estimate right after it too
} s_log;

static bool is_charging(const BatteryChargeState *state) { return state->is_charging || state->is_plugged; }

void battery_load(void) {
  saved_read(SAVED_BATTERY_LOG, &s_log, sizeof s_log);
  g_watch_battery = battery_state_service_peek();
  battery_changed(g_watch_battery);
}

void battery_changed(BatteryChargeState state) {
  time_t now = time(NULL);
  bool was_charging = is_charging(&g_watch_battery);
  g_watch_battery = state;
  if (is_charging(&state)) {
    s_log.start_time = 0;
  } else if (!s_log.start_time || was_charging || state.charge_percent > s_log.start_percent) {
    s_log.start_time = now;
    s_log.start_percent = state.charge_percent;
  } else {
    int32_t seconds = now - s_log.start_time;
    int drop = s_log.start_percent - state.charge_percent;
    if (seconds >= SHORTEST_MEASUREMENT && drop >= SMALLEST_DROP) {
      s_log.percent_a_day_x10 = (int64_t)drop * 10 * SECONDS_PER_DAY / seconds;
    }
  }
  persist_write_data(SAVED_BATTERY_LOG, &s_log, sizeof s_log);
  screen_redraw();
}

static int watch_hours_left(void) {
  return s_log.percent_a_day_x10 > 0 ? g_watch_battery.charge_percent * 24 * 10 / s_log.percent_a_day_x10 : -1;
}

static void time_left_text(bool charging, int hours, char *text, size_t size) {
  if (charging)
    snprintf(text, size, "chg");
  else if (hours < 0)
    snprintf(text, size, "--");
  else if (hours < 24)
    snprintf(text, size, "%dh", hours);
  else
    snprintf(text, size, "%dd", MIN(hours / 24, 99));
}

void battery_text(int which, char *text, size_t size) {
  switch (which) {
  case TOP_LEFT_WATCH_BATTERY: snprintf(text, size, "%d", g_watch_battery.charge_percent); break;
  case TOP_LEFT_WATCH_TIME: time_left_text(is_charging(&g_watch_battery), watch_hours_left(), text, size); break;
  case TOP_LEFT_PHONE_TIME:
    time_left_text(g_phone_charging, g_phone_minutes_left < 0 ? -1 : g_phone_minutes_left / 60, text, size);
    break;
  case TOP_LEFT_PHONE_BATTERY: snprintf(text, size, g_phone_percent < 0 ? "--" : "%d", g_phone_percent); break;
  }
}
