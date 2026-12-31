// Opening, closing and moving between the full-screen views.
#include "views.h"
#include "app_grid.h"
#include "build_mode.h"
#include "buzz.h"
#include "clocks.h"
#include "compass.h"
#include "gfx.h"
#include "row_parts.h"
#include "screen.h"
#include "seconds.h"
#include "settings.h"
#include "time_format.h"
#include "timers.h"
#include "view_calendar.h"
#include "view_compass.h"
#include "view_health.h"
#include "view_sky.h"
#include "view_sky_map.h"
#include "view_sun.h"
#include "view_tides.h"
#include "view_weather.h"
#include "view_world.h"

uint8_t g_view;
bool g_weeks_shown;
static AppTimer *s_view_timer, *s_weeks_timer;

// ---- The order that VIEW_NEXT and swiping back go through

static const uint8_t ROTATION[] = {VIEW_WORLD,   VIEW_CALENDAR, VIEW_SUN,     VIEW_SKY,
                                   VIEW_WEATHER, VIEW_HEALTH,   VIEW_TIDES,   VIEW_COMPASS,
                                   VIEW_SKY_MAP, VIEW_STOPWATCH, VIEW_TIMER,  VIEW_APP_GRID};
#define APP_ONLY_VIEWS 3  // the last ones: they need touch, which Pebble keeps from watchfaces
#define ROTATION_LENGTH ((int)ARRAY_LENGTH(ROTATION) - (LL_APP ? 0 : APP_ONLY_VIEWS))

static bool needs_touch(int view) { return view == VIEW_STOPWATCH || view == VIEW_TIMER || view == VIEW_APP_GRID; }

static int place_in_rotation(void) {  // -1 on the face
  for (int i = 0; i < ROTATION_LENGTH; i++) {
    if (g_view == ROTATION[i]) return i;
  }
  return -1;
}

// ---- The backlight
// It stays on for as long as a view normally does after your last touch, button or flick. A view that stays open
// longer than that (the app's first one, a running stopwatch or timer) doesn't keep it on.

static AppTimer *s_light_timer;
static time_t s_used_at;

// When the app closes by itself, that also ends the view, so there's one time to set and not two.
static bool closes_with_app(void) { return LL_APP && g_settings.app_close_secs; }

static uint32_t view_ms(void) {
  if (closes_with_app()) return g_settings.app_close_secs * 1000;
  return (g_settings.view_secs ? g_settings.view_secs : 60) * 1000;
}

static void stop_light(void *context) {
  s_light_timer = NULL;
  light_enable(false);  // hands it back to the system
}

static void keep_light_on(void) {
  if (!g_settings.view_light) return;
  light_enable(true);
  timer_restart(&s_light_timer, view_ms(), stop_light);
}

bool view_was_just_used(void) { return time(NULL) - s_used_at < (time_t)(view_ms() / 1000); }

// ---- The weeks

static void hide_weeks(void *context) {
  s_weeks_timer = NULL;
  g_weeks_shown = false;
  screen_redraw();
}

static void show_weeks(void) {
  g_weeks_shown = true;
  timer_restart(&s_weeks_timer, g_settings.compass_secs * 1000, hide_weeks);
  screen_redraw();
}

// ---- Opening and closing

static bool follows_compass(int view) { return view == VIEW_COMPASS || view == VIEW_SKY_MAP; }

static void on_view_timer(void *context) {
  s_view_timer = NULL;
  if (follows_compass(g_view)) {
    close_calibration_guide();
    compass_stop();
  }
  sky_map_follow_tilt(false);
  g_view = VIEW_NONE;
  seconds_update();
  if (s_light_timer) {
    timer_stop(&s_light_timer);
    stop_light(NULL);
  }
  screen_redraw();
}

void close_view(void) {
  if (g_view == VIEW_NONE) return;
  timer_stop(&s_view_timer);
  on_view_timer(NULL);
}

void close_everything(void) {
  close_view();
  close_small_compass();
  if (g_weeks_shown) {
    timer_stop(&s_weeks_timer);
    hide_weeks(NULL);
  }
}

bool anything_is_open(void) { return g_view != VIEW_NONE || g_compass_on || g_weeks_shown; }

void keep_view_open(void) {
  if (closes_with_app())
    timer_stop(&s_view_timer);
  else
    timer_restart(&s_view_timer, view_ms(), on_view_timer);
  screen_redraw();
}

static void open_full_screen(int view) {
  if (view == VIEW_WORLD && g_view != VIEW_WORLD) world_go_home();
  if (g_view == VIEW_COMPASS && view != VIEW_COMPASS) close_calibration_guide();
  if (follows_compass(view) && !follows_compass(g_view)) compass_start();
  if (follows_compass(g_view) && !follows_compass(view)) compass_stop();
  sky_map_follow_tilt(view == VIEW_SKY_MAP);
  g_view = view;
  seconds_update();
  s_used_at = time(NULL);
  keep_light_on();
  keep_view_open();
  clocks_keep_ticking();
}

void open_view(int view) {
  if (view == VIEW_NEXT) {
    int next = place_in_rotation() + 1;
    if (next == ROTATION_LENGTH) {
      close_everything();
      return;
    }
    view = ROTATION[next];
  }
  switch (view) {
  case VIEW_WEEKS:  // this and the small compass are part of the face
    close_view();
    show_weeks();
    break;
  case VIEW_SMALL_COMPASS:
    close_view();
    open_small_compass();
    break;
  case VIEW_BUZZ_TIME: buzz_the_time(); break;
  default:
    if (view > VIEW_NONE && view < VIEW_COUNT && (LL_APP || !needs_touch(view))) open_full_screen(view);
  }
}

void open_previous_view(void) {
  int place = place_in_rotation();
  if (place > 0)
    open_view(ROTATION[place - 1]);
  else
    close_everything();
}

void open_start_view(int view) {
  open_view(view);
  timer_stop(&s_view_timer);
  timer_stop(&s_weeks_timer);
  small_compass_stay_open();
}

// ---- Drawing

void draw_view_title(const char *title) {
  gfx_text(FONT_ROW, EDGE_LEFT * 4, 3, title, WHITE);
  char now[8];
  format_clock(now, sizeof now, time(NULL));
  draw_right_text(FONT_ROW, EDGE_RIGHT, 3, now, LIGHT_GREY);
  for (int i = 0; i < ROTATION_LENGTH; i++) {
    int x0 = i * (SCREEN_WIDTH + 2) / ROTATION_LENGTH, x1 = (i + 1) * (SCREEN_WIDTH + 2) / ROTATION_LENGTH - 3;
    gfx_hline(x0, x1, 20, i == place_in_rotation() ? WHITE : DARK_GREY);
  }
}

void draw_view(void) {
  switch (g_view) {
  case VIEW_WORLD: draw_world_view(); break;
  case VIEW_SUN: draw_sun_view(); break;
  case VIEW_WEATHER: draw_weather_view(); break;
  case VIEW_HEALTH: draw_health_view(); break;
  case VIEW_TIDES: draw_tides_view(); break;
  case VIEW_CALENDAR: draw_calendar_view(); break;
  case VIEW_APP_GRID: app_grid_draw(); break;
  case VIEW_COMPASS: draw_compass_view(); break;
  case VIEW_SKY: draw_sky_view(); break;
  case VIEW_SKY_MAP: draw_sky_map_view(); break;
  case VIEW_STOPWATCH: draw_stopwatch_view(); break;
  case VIEW_TIMER: draw_timer_view(); break;
  }
}
