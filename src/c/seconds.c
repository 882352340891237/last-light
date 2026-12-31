// When the big time shows its seconds, and the tick for it.
#include "seconds.h"
#include "screen.h"
#include "settings.h"
#include "timers.h"
#include "views.h"

// The backlight alone wouldn't do: Pebble leaves it off in bright light, even after a flick, and it can be switched off
// altogether. So a flick shows the seconds by itself, for as long as Pebble's longest light.
#define SHOWN_AFTER_FLICK_MS (8 * 1000)

static void (*s_on_minute)(struct tm *now);
static time_t s_minute;  // of the last call of s_on_minute, counted from 1970
static TimeUnits s_tick_units;
static bool s_follows_light;
static AppTimer *s_flick_timer;

bool seconds_are_shown(void) {
  if (g_view != VIEW_NONE) return false;  // the time is covered
  switch (g_settings.seconds) {
  case SECONDS_ALWAYS: return true;
  case SECONDS_ON_FLICK: return s_flick_timer || light_is_on();
  default: return false;
  }
}

static void on_tick(struct tm *now, TimeUnits changed) {
  // Not from `changed`: that's about the tick before, and there is none after switching from minutes to seconds.
  time_t minute = time(NULL) / 60;
  if (minute != s_minute) {
    s_minute = minute;
    s_on_minute(now);
  }
  if (s_tick_units == SECOND_UNIT) screen_redraw_seconds();
}

static void on_backlight(bool is_on) { seconds_update(); }

void seconds_update(void) {
  bool want_light = g_settings.seconds == SECONDS_ON_FLICK;
  if (want_light && !s_follows_light) backlight_service_subscribe(on_backlight);
  if (!want_light && s_follows_light) backlight_service_unsubscribe();
  s_follows_light = want_light;

  TimeUnits units = seconds_are_shown() ? SECOND_UNIT : MINUTE_UNIT;
  if (units == s_tick_units) return;
  s_tick_units = units;
  tick_timer_service_subscribe(units, on_tick);
  screen_redraw();
}

static void on_flick_timer(void *context) {
  s_flick_timer = NULL;
  seconds_update();
}

bool seconds_need_flicks(void) { return g_settings.seconds == SECONDS_ON_FLICK; }

void seconds_flicked(void) {
  if (!seconds_need_flicks()) return;
  timer_restart(&s_flick_timer, SHOWN_AFTER_FLICK_MS, on_flick_timer);
  seconds_update();
}

void seconds_init(void (*on_minute)(struct tm *now)) {
  s_minute = time(NULL) / 60;
  s_on_minute = on_minute;
  seconds_update();
}

void seconds_deinit(void) {
  tick_timer_service_unsubscribe();
  if (s_follows_light) backlight_service_unsubscribe();
}
