// Flicks, taps, swipes and buttons.
#include "input.h"
#include "app_grid.h"
#include "auto_close.h"
#include "build_mode.h"
#include "clocks.h"
#include "compass.h"
#include "face.h"
#include "gen_layout.h"
#include "seconds.h"
#include "settings.h"
#include "time_box.h"
#include "view_compass.h"
#include "view_world.h"
#include "views.h"

// ---- Flicks

// The only way into the views on the face: Pebble keeps touch and buttons to apps. So a flick also closes them.
static void on_flick(AccelAxisType axis, int32_t direction) {
  auto_close_restart();
  seconds_flicked();
  if (g_settings.flick_views[0] == VIEW_NONE) return;  // it was only for the seconds
  if (anything_is_open() && g_settings.flick_views[0] != VIEW_NEXT)
    close_everything();
  else
    open_view(g_settings.flick_views[0]);
}

// ---- Touch

#define TAP_LIMIT 12    // a finger that moved less than this tapped
#define SWIPE_LENGTH 30

static bool is_between(int value, int start, int length) { return value >= start && value < start + length; }

static void tap_in_view(int x, int y) {
  switch (g_view) {
  case VIEW_APP_GRID: app_grid_tap(x, y); break;
  case VIEW_SKY: open_view(VIEW_SKY_MAP); break;
  case VIEW_SKY_MAP: open_view(VIEW_SKY); break;
  case VIEW_STOPWATCH:
  case VIEW_TIMER:
    if (!clocks_tap(x, y)) close_view();
    break;
  case VIEW_COMPASS:
    if (compass_view_tap(x, y))
      open_view(VIEW_COMPASS);  // starts its time again
    else
      close_view();
    break;
  default: close_view();
  }
}

static void tap_on_row(int y) {
  static const uint8_t VIEW_OF_ROW[ROW_COUNT] = {
      [ROW_SUN] = VIEW_SUN,
      [ROW_WEATHER] = VIEW_WEATHER,
      [ROW_TIDES] = VIEW_TIDES,
      [ROW_HEALTH] = VIEW_HEALTH,
      [ROW_LAST_WEEK] = VIEW_CALENDAR,
      [ROW_THIS_WEEK] = VIEW_CALENDAR,
      [ROW_NEXT_WEEK] = VIEW_CALENDAR,
      [ROW_STATUS] = VIEW_HEALTH,
      [ROW_WEATHER_GRAPH] = VIEW_WEATHER,
      [ROW_WEATHER_GRAPH_TALL] = VIEW_WEATHER,
  };
  int kind = row_kind_at(y);
  if (kind >= 0) open_view(VIEW_OF_ROW[kind]);
}

static void tap_on_face(int x, int y) {
  if (g_compass_on && x < PLATE_SIZE && is_between(y, g_map_block_y, PLATE_SIZE))
    open_view(VIEW_COMPASS);
  else if (is_between(y, g_map_block_y + MAP_Y, MAP_H) && x >= MAP_X)
    open_view(g_settings.gestures[GESTURE_TAP_MAP]);
  else if (is_between(y, g_time_box_y + 1, time_box_height() - 1))
    open_view(g_settings.gestures[GESTURE_TAP_TIME]);
  else if (g_settings.tap_rows)
    tap_on_row(y);
}

static void on_touch(const TouchEvent *event, void *context) {
  static int s_start_x, s_start_y;
  static bool s_is_down;
  auto_close_restart();
  if (event->type == TouchEvent_Touchdown) {
    s_start_x = event->x;
    s_start_y = event->y;
    s_is_down = true;
    return;
  }
  if (event->type != TouchEvent_Liftoff || !s_is_down) return;
  s_is_down = false;
  int dx = event->x - s_start_x, dy = event->y - s_start_y;
  if (abs(dx) < TAP_LIMIT && abs(dy) < TAP_LIMIT) {
    if (g_view != VIEW_NONE)
      tap_in_view(s_start_x, s_start_y);
    else
      tap_on_face(s_start_x, s_start_y);
  } else if (abs(dy) >= SWIPE_LENGTH && abs(dx) < abs(dy)) {
    open_view(g_settings.gestures[dy < 0 ? GESTURE_UP : GESTURE_DOWN]);
  } else if (abs(dx) >= SWIPE_LENGTH && abs(dy) < abs(dx)) {
    if (dx > 0 && g_view != VIEW_NONE)
      open_previous_view();
    else
      open_view(g_settings.gestures[dx < 0 ? GESTURE_LEFT : GESTURE_RIGHT]);
  }
}

// ---- What to listen to

static bool uses_touch(void) {
  if (LL_APP || g_settings.tap_rows) return true;
  for (int i = 0; i < GESTURE_COUNT; i++) {
    if (g_settings.gestures[i] != VIEW_NONE) return true;
  }
  return false;
}

void apply_input_settings(void) {
  static bool s_flick_is_on, s_touch_is_on;
  bool flick_opens_view = g_settings.flick_views[0] != VIEW_NONE;
  bool want_flick = flick_opens_view || seconds_need_flicks();
  // Today only apps get touch. If a later firmware gives it to watchfaces, this turns it on there by itself.
  bool want_touch = uses_touch() && touch_service_is_enabled();
  if (want_flick && !s_flick_is_on) accel_tap_service_subscribe(on_flick);
  if (!want_flick && s_flick_is_on) accel_tap_service_unsubscribe();
  if (want_touch && !s_touch_is_on) touch_service_subscribe(on_touch, NULL);
  if (!want_touch && s_touch_is_on) touch_service_unsubscribe();
  s_flick_is_on = want_flick;
  s_touch_is_on = want_touch;
  if (!flick_opens_view && !want_touch) {  // there would be no way to close them
    close_view();
    close_small_compass();
  }
}

// ---- Buttons
// Up, Down and Select work on world time (west, east, UTC) and on the timer (more, less, minutes or seconds).

#define HOLD_REPEAT_MS 150

static void on_up(ClickRecognizerRef recognizer, void *context) {
  auto_close_restart();
  if (g_view == VIEW_WORLD) world_step(-1);
  if (g_view == VIEW_TIMER) timer_change(1);
}

static void on_down(ClickRecognizerRef recognizer, void *context) {
  auto_close_restart();
  if (g_view == VIEW_WORLD) world_step(1);
  if (g_view == VIEW_TIMER) timer_change(-1);
}

static void on_select(ClickRecognizerRef recognizer, void *context) {
  auto_close_restart();
  if (g_view == VIEW_WORLD) world_go_to_utc();
  if (g_view == VIEW_TIMER) timer_switch_field();
}

static void on_back(ClickRecognizerRef recognizer, void *context) {
  if (anything_is_open())
    close_everything();
  else
    window_stack_pop(true);
}

void set_up_buttons(void *context) {
  window_single_repeating_click_subscribe(BUTTON_ID_UP, HOLD_REPEAT_MS, on_up);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, HOLD_REPEAT_MS, on_down);
  window_single_click_subscribe(BUTTON_ID_SELECT, on_select);
  window_single_click_subscribe(BUTTON_ID_BACK, on_back);
}
