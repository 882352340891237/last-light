// The heading, held steady, and the small compass over the corner of the map.
#include "compass.h"
#include "face.h"
#include "gen_layout.h"
#include "gfx.h"
#include "icons.h"
#include "numbers.h"
#include "phone_data.h"
#include "row_parts.h"
#include "screen.h"
#include "settings.h"
#include "timers.h"

// ---- The heading

#define FULL_CIRCLE_X10 3600
#define HOLD_STILL_X10 30  // smaller changes are only the sensor wandering
#define REAL_TURN_X10 200  // larger ones are followed at once
#define STEP_MS 150

static bool s_is_listening, s_has_reading;
static CompassHeadingData s_reading;
static int s_steady_x10;  // degrees x 10, clockwise from magnetic north
static AppTimer *s_step_timer;

// Moves the steady heading halfway to the last reading. The system sends nothing more once the watch is still, so a
// timer takes the rest of the steps.
static void step_heading(void *context) {
  s_step_timer = NULL;
  if (!s_is_listening || !s_has_reading) return;
  // Pebble's headings go anticlockwise
  int target = (int64_t)(TRIG_MAX_ANGLE - s_reading.magnetic_heading) * FULL_CIRCLE_X10 / TRIG_MAX_ANGLE;
  int turn = (target % FULL_CIRCLE_X10 - s_steady_x10 + FULL_CIRCLE_X10 * 3 / 2) % FULL_CIRCLE_X10 - FULL_CIRCLE_X10 / 2;
  if (abs(turn) < HOLD_STILL_X10) return;
  int step = abs(turn) > REAL_TURN_X10 ? turn : turn / 2;
  s_steady_x10 = (s_steady_x10 + step + FULL_CIRCLE_X10) % FULL_CIRCLE_X10;
  if (abs(turn - step) >= HOLD_STILL_X10) s_step_timer = app_timer_register(STEP_MS, step_heading, NULL);
  screen_redraw();
}

static void on_heading(CompassHeadingData reading) {
  bool is_first = !s_has_reading;
  if (is_first || reading.compass_status != s_reading.compass_status) screen_redraw();
  s_reading = reading;
  s_has_reading = true;
  if (is_first) {
    int clockwise = TRIG_MAX_ANGLE - reading.magnetic_heading;
    s_steady_x10 = (int64_t)clockwise * FULL_CIRCLE_X10 / TRIG_MAX_ANGLE % FULL_CIRCLE_X10;
    return;
  }
  timer_stop(&s_step_timer);
  step_heading(NULL);
}

static void listen(int filter_degrees) {
  if (!s_is_listening) {
    s_is_listening = true;
    s_has_reading = false;
    // Don't use compass_service_peek() to have a heading at once: in PebbleOS it starts a timer that stops the compass
    // for good after 11 seconds. The first reading comes soon enough by itself.
    compass_service_subscribe(on_heading);
  }
  compass_service_set_heading_filter(DEG_TO_TRIGANGLE(filter_degrees));  // after subscribing, which resets it
}

HeadingState heading_state(void) {
  if (!s_has_reading) return HEADING_NONE;
  switch (s_reading.compass_status) {
  case CompassStatusDataInvalid: return HEADING_UNRELIABLE;
  case CompassStatusCalibrating: return HEADING_LEARNING;
  case CompassStatusCalibrated: return HEADING_GOOD;
  default: return HEADING_NONE;
  }
}

bool compass_has_heading(void) { return heading_state() >= HEADING_LEARNING; }

int unreliable_heading(void) {
  int declination_x10 = g_place.declination_x10;
  int declination = (declination_x10 + (declination_x10 >= 0 ? 5 : -5)) / 10;
  return ((s_steady_x10 + 5) / 10 + declination + 720) % 360;
}

int compass_heading(void) { return compass_has_heading() ? unreliable_heading() : 0; }

// ---- The small compass

bool g_compass_on;
static AppTimer *s_close_timer;

static void hide_small_compass(void) {
  g_compass_on = false;
  timer_stop(&s_close_timer);
}

static void on_close_timer(void *context) {
  s_close_timer = NULL;
  close_small_compass();
}

void open_small_compass(void) {
  g_compass_on = true;
  listen(2);
  timer_restart(&s_close_timer, g_settings.compass_secs * 1000, on_close_timer);
  screen_redraw();
}

void close_small_compass(void) {
  if (g_compass_on) compass_stop();
}

void small_compass_stay_open(void) { timer_stop(&s_close_timer); }

void compass_start(void) {
  hide_small_compass();
  listen(1);
}

void compass_stop(void) {
  hide_small_compass();
  s_is_listening = false;
  compass_service_unsubscribe();
  screen_redraw();
}

static GPoint point_on_dial(GPoint centre, int radius, int degrees) {
  int32_t angle = (degrees + 360) % 360 * TRIG_MAX_ANGLE / 360;
  return GPoint(
      centre.x + radius * sin_lookup(angle) / TRIG_MAX_RATIO, centre.y - radius * cos_lookup(angle) / TRIG_MAX_RATIO);
}

void draw_small_compass(void) {
  // The plate covers the map and the row under it. A smaller one goes over the map alone when the time is what's
  // under the map, to leave most of the time readable.
  bool is_over_time = !g_settings.big_map && g_time_box_y == g_map_block_y + map_block_height();
  int size = is_over_time ? PLATE_SMALL_SIZE : PLATE_SIZE, radius = is_over_time ? PLATE_SMALL_R : PLATE_R;
  int middle = is_over_time ? PLATE_SMALL_CX : PLATE_CX;
  int y = MIN(g_map_block_y, SCREEN_HEIGHT - size);
  GPoint centre = GPoint(middle, y + middle);
  gfx_icon(is_over_time ? IC_PLATE_SMALL : IC_PLATE, 0, y);
  light_compass_plate(0, y, size, centre, radius);
  int heading = compass_heading();
  for (int degrees = 0; degrees < 360; degrees += 30) {
    GPoint outer = point_on_dial(centre, radius - 1, degrees - heading);
    GPoint inner = point_on_dial(centre, radius - 4, degrees - heading);
    gfx_line(outer.x, outer.y, inner.x, inner.y, WHITE);
  }
  static const char *const LETTERS[] = {"N", "E", "S", "W"};
  for (int i = 0; i < 4; i++) {
    GPoint point = point_on_dial(centre, radius - 12, i * 90 - heading);
    draw_centred_text(FONT_ROW, point.x, point.y - 6, LETTERS[i], i == 0 ? RED : WHITE);
  }
  char text[6];
  switch (heading_state()) {
  case HEADING_NONE: strcpy(text, "--"); break;
  case HEADING_UNRELIABLE: strcpy(text, "CAL"); break;
  case HEADING_LEARNING: snprintf(text, sizeof text, "~%d", heading); break;
  case HEADING_GOOD: snprintf(text, sizeof text, "%d", heading); break;
  }
  draw_centred_text(FONT_ROW, centre.x, centre.y - 6, text, WHITE);
}
