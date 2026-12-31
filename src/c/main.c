// Last Light: a watchface, and the same code as an app (build_mode.h). This file starts everything up and passes on
// what the system says. docs/code-map.md says what is in which file.
#include <pebble.h>
#include "app_grid.h"
#include "auto_close.h"
#include "battery.h"
#include "build_mode.h"
#include "buzz.h"
#include "clocks.h"
#include "face.h"
#include "gfx.h"
#include "health.h"
#include "holidays.h"
#include "icons.h"
#include "input.h"
#include "map.h"
#include "messages.h"
#include "phone_data.h"
#include "plugin_readings.h"
#include "saved.h"
#include "screen.h"
#include "seconds.h"
#include "settings.h"
#include "time_zones.h"
#include "timers.h"
#include "views.h"

// ---- The connection to the phone

#define SETTLE_MS (10 * 1000)  // a drop shorter than this doesn't buzz
static AppTimer *s_settle_timer;
static bool s_was_connected;  // as of the last buzz
static time_t s_connection_lost_at;

static void on_settle_timer(void *context) {
  s_settle_timer = NULL;
  if (g_phone_connected == s_was_connected) return;
  s_was_connected = g_phone_connected;
  if (g_settings.disconnect_buzz && !quiet_time_is_active()) vibes_short_pulse();
}

static void on_connection_change(bool is_connected) {
  if (g_phone_connected && !is_connected) s_connection_lost_at = time(NULL);
  g_phone_connected = is_connected;
  timer_restart(&s_settle_timer, SETTLE_MS, on_settle_timer);
  if (is_connected) say_hello();
  screen_redraw();
}

// ---- Each minute

static void on_minute(struct tm *now) {
  chime(now);
  move_reminder();
  // After an hour out of reach the phone's battery is anyone's guess. It's sent again when the phone is back.
  if (!g_phone_connected && time(NULL) - s_connection_lost_at >= SECONDS_PER_HOUR) phone_battery_forget();
  refresh_map(false);
  screen_redraw();
}

// ---- Starting and stopping

static Window *s_window;

static void on_window_load(Window *window) { screen_create(window); }
static void on_window_unload(Window *window) { screen_destroy(); }

static void load_saved(void) {
  saved_check_version();
  settings_load();
  phone_data_load();
  cities_load();
  holidays_load();
  plugin_readings_load();
  app_grid_load();
}

static void init(void) {
  load_saved();
  gfx_init();
  g_icon_hook = swap_for_3d_icon;
  apply_map_settings();
  refresh_map(true);
  g_phone_connected = s_was_connected = connection_service_peek_pebble_app_connection();
  battery_load();
  s_window = window_create();
  // Pebble would fill the window before each drawing, and screen.c counts on the last picture still being there.
  window_set_background_color(s_window, GColorClear);
  window_set_window_handlers(s_window, (WindowHandlers){.load = on_window_load, .unload = on_window_unload});
  if (LL_APP) window_set_click_config_provider(s_window, set_up_buttons);
  window_stack_push(s_window, false);
  seconds_init(on_minute);
  battery_state_service_subscribe(battery_changed);
  connection_service_subscribe((ConnectionHandlers){.pebble_app_connection_handler = on_connection_change});
  health_service_events_subscribe(health_event, NULL);
  apply_input_settings();
  messages_init();
  auto_close_restart();
  if (LL_APP) open_start_view(g_settings.app_start);
  clocks_init();  // last, because a timer that ended while the app was closed opens its own view
}

static void deinit(void) {
  light_enable(false);
  seconds_deinit();
  battery_state_service_unsubscribe();
  connection_service_unsubscribe();
  accel_tap_service_unsubscribe();
  touch_service_unsubscribe();
  health_service_events_unsubscribe();
  compass_service_unsubscribe();
  window_destroy(s_window);
  gfx_deinit();
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
