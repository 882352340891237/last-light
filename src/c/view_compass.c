// The full-screen compass, and the guide to calibrating it.
#include "view_compass.h"
#include "compass.h"
#include "gfx.h"
#include "numbers.h"
#include "phone_data.h"
#include "row_parts.h"
#include "screen.h"
#include "timers.h"

// ---- The guide
// Pebble calibrates the compass by itself while an app uses it. All the guide does is to get you to tilt the watch
// every way, which is what that needs. It opens by itself when the compass asks for calibrating.

#define TILT_DIRECTIONS 16
#define ALL_TILTED 0xFFFF
#define GUIDE_TICK_MS 100
#define TILTED_MG 350  // about 20 degrees

static bool s_guide_is_open, s_guide_opened_itself;
static uint16_t s_tilted;                   // a bit for each direction the watch has been tilted
static int16_t s_tilt_x_mg, s_tilt_y_mg;    // now, for the moving dot
static AppTimer *s_guide_timer;

static void guide_tick(void *context) {
  s_guide_timer = NULL;
  AccelData reading;
  if (accel_service_peek(&reading) == 0) {
    s_tilt_x_mg = reading.x;
    s_tilt_y_mg = reading.y;
    if (reading.x * reading.x + reading.y * reading.y > TILTED_MG * TILTED_MG) {
      int32_t angle = atan2_lookup(reading.x, reading.y);  // clockwise from 12 o'clock
      s_tilted |= 1 << angle * TILT_DIRECTIONS / TRIG_MAX_ANGLE % TILT_DIRECTIONS;
    }
  }
  if (s_guide_opened_itself && heading_state() == HEADING_GOOD && s_tilted == ALL_TILTED)
    close_calibration_guide();
  else
    s_guide_timer = app_timer_register(GUIDE_TICK_MS, guide_tick, NULL);
  screen_redraw();
}

static void open_calibration_guide(bool by_itself) {
  if (s_guide_is_open) return;
  s_guide_is_open = true;
  s_guide_opened_itself = by_itself;
  s_tilted = 0;
  accel_data_service_subscribe(0, NULL);  // only to be able to peek
  s_guide_timer = app_timer_register(GUIDE_TICK_MS, guide_tick, NULL);
}

void close_calibration_guide(void) {
  if (!s_guide_is_open) return;
  s_guide_is_open = false;
  timer_stop(&s_guide_timer);
  accel_data_service_unsubscribe();
}

// ---- Drawing
// The dial turns, so that the way the watch points is always at the top. It's 199 pixels wide, so its middle is
// between two pixels: positions are worked out doubled, to stay in whole numbers.

#define CENTRE_X2 199
#define CENTRE 100
#define SCREEN_BOTTOM (SCREEN_HEIGHT - 1)

bool compass_view_tap(int x, int y) {
  if (abs(x - CENTRE) >= 45 || abs(y - 116) >= 45) return false;
  if (s_guide_is_open)
    close_calibration_guide();
  else
    open_calibration_guide(false);
  return true;
}

static GPoint dial_point(int radius, int degrees) {
  int32_t angle = (degrees % 360 + 360) % 360 * TRIG_MAX_ANGLE / 360;
  return GPoint(
      (CENTRE_X2 + 2 * radius * sin_lookup(angle) / TRIG_MAX_RATIO) / 2,
      (CENTRE_X2 - 2 * radius * cos_lookup(angle) / TRIG_MAX_RATIO) / 2);
}

static void draw_ring_pixel(int centre_x, int centre_y, int radius, int degrees, uint8_t colour) {
  int32_t angle = degrees * TRIG_MAX_ANGLE / 360;
  gfx_pixel(
      centre_x + radius * sin_lookup(angle) / TRIG_MAX_RATIO, centre_y - radius * cos_lookup(angle) / TRIG_MAX_RATIO,
      colour);
}

// The window under the dial, sunk into the plate: the direction and the heading, or what the compass is doing.
static void draw_lcd(int heading) {
  enum { X0 = 34, Y0 = 201, X1 = 165, Y1 = 224, TEXT_Y = Y0 + 6 };
  fill_rounded(X0 - 2, Y0 - 1, X1 + 2, Y1 + 1, 4, DARK_GREY);
  gfx_hline(X0, X1, Y1 + 1, WHITE);
  gfx_vline(X1 + 2, Y0 + 2, Y1 - 2, WHITE);
  fill_rounded(X0, Y0 + 1, X1, Y1, 3, BLACK);
  fill_rounded(X0 + 1, Y0 + 2, X1 - 1, Y1 - 1, 2, WHITE);
  const char *message = NULL;
  switch (heading_state()) {
  case HEADING_NONE: message = "NO COMPASS"; break;
  case HEADING_UNRELIABLE: message = "CALIBRATING"; break;
  case HEADING_LEARNING: message = s_guide_is_open ? "STILL LEARNING" : NULL; break;
  case HEADING_GOOD: message = s_guide_is_open ? "CALIBRATED" : NULL; break;
  }
  if (message) {
    draw_centred_text(FONT_ROW, (X0 + X1 + 1) / 2, TEXT_Y, message, BLACK);
    return;
  }
  static const char *const DIRECTIONS[] = {"N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
                                           "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};
  gfx_text(FONT_ROW, (X0 + 7) * 4, TEXT_Y, DIRECTIONS[(heading * 2 + 22) / 45 % 16], BLACK);
  char text[6];
  snprintf(text, sizeof text, "%d", heading);
  draw_right_text(FONT_LCD, X1 - 16, Y0 + 5, text, BLACK);
  for (int degrees = 0; degrees < 360; degrees += 20) {
    draw_ring_pixel(X1 - 10, Y0 + 7, 2, degrees, BLACK);  // the degree sign, which this font hasn't got
  }
}

// A flat-head screw, sunk in the plate and lit from the top left.
static void draw_screw(int centre_x, int centre_y, int slot_degrees) {
  enum { RADIUS = 7, RADIUS_X10 = RADIUS * 10 };
  int32_t angle = DEG_TO_TRIGANGLE(slot_degrees);
  int slot_x = sin_lookup(angle) >> 8, slot_y = -cos_lookup(angle) >> 8;  // 256 = 1
  for (int y = -RADIUS - 1; y <= RADIUS + 1; y++) {
    for (int x = -RADIUS - 1; x <= RADIUS + 1; x++) {
      int squared = x * x + y * y;
      if (squared >= (RADIUS + 1) * (RADIUS + 1)) continue;
      int distance_x10 = integer_sqrt(squared * 100);
      int facing = (-x - y) * 1000 / (MAX(distance_x10, 10) * 14 / 10);  // 100 is straight at the light
      uint8_t colour = LIGHT_GREY;
      if (distance_x10 > RADIUS_X10 - 1)
        colour = facing > -20 ? BLACK : DARK_GREY;  // the hole
      else if (distance_x10 > RADIUS_X10 - 12)
        colour = facing > 25 ? WHITE : facing < -45 ? DARK_GREY : LIGHT_GREY;  // the rim
      int across_x100 = (x * slot_y - y * slot_x) * 100 / 256;                 // pixels from the slot's middle
      int from_light_x100 = slot_y - slot_x > 0 ? -across_x100 : across_x100;
      if (distance_x10 < RADIUS_X10 - 6 && abs(across_x100) <= 105)
        colour = BLACK;
      else if (distance_x10 < RADIUS_X10 - 10 && from_light_x100 > 105 && from_light_x100 <= 205)
        colour = WHITE;  // the slot's lit edge
      gfx_pixel(centre_x + x, centre_y + y, colour);
    }
  }
}

static void draw_plate(void) {
  // the dial and its edges: diameters, squared
  enum { DIAL = 185 * 185, DIAL_EDGE = 187 * 187, LIP_INSIDE = 193 * 193, LIP_OUTSIDE = 195 * 195 };
  gfx_fill(0, 0, SCREEN_WIDTH - 1, SCREEN_BOTTOM, LIGHT_GREY);
  gfx_hline(0, SCREEN_WIDTH - 1, 0, WHITE);
  gfx_vline(0, 0, SCREEN_BOTTOM, WHITE);
  gfx_vline(SCREEN_WIDTH - 1, 1, SCREEN_BOTTOM, DARK_GREY);
  gfx_hline(1, SCREEN_WIDTH - 1, SCREEN_BOTTOM, DARK_GREY);
  for (int y = 0; y < SCREEN_WIDTH; y++) {
    int dy = 2 * y - CENTRE_X2;
    for (int x = 0; x < SCREEN_WIDTH; x++) {
      int dx = 2 * x - CENTRE_X2, squared = dx * dx + dy * dy;
      bool is_top_left = dx + dy < 0;
      if (squared <= DIAL) {  // the rest of the dial in one go: pixel by pixel is slow
        int right = (CENTRE_X2 + integer_sqrt(DIAL - dy * dy)) / 2;
        gfx_hline(x, right, y, BLACK);
        x = right;
      } else if (squared <= DIAL_EDGE) {
        gfx_pixel(x, y, is_top_left ? DARK_GREY : WHITE);
      } else if (squared > LIP_INSIDE && squared <= LIP_OUTSIDE) {
        gfx_pixel(x, y, is_top_left ? WHITE : DARK_GREY);
      }
    }
  }
  draw_screw(11, 11, 20);
  draw_screw(188, 11, 75);
  draw_screw(11, 216, 130);
  draw_screw(188, 216, 50);
}

static void draw_ticks(int heading) {
  enum { OUTER = 91 };
  for (int degrees = 0; degrees < 360; degrees += 5) {
    int length = degrees % 30 == 0 ? 9 : degrees % 10 == 0 ? 6 : 3;
    GPoint outer = dial_point(OUTER, degrees - heading), inner = dial_point(OUTER - length, degrees - heading);
    gfx_line(outer.x, outer.y, inner.x, inner.y, degrees % 30 == 0 ? WHITE : LIGHT_GREY);
  }
}

// A point of the north arrow: so far ahead of the middle and so far to its right.
static GPoint arrow_point(int heading, int ahead, int right) {
  int32_t angle = DEG_TO_TRIGANGLE((360 - heading) % 360);
  int sine = sin_lookup(angle), cosine = cos_lookup(angle);
  return GPoint(
      (CENTRE_X2 + 2 * (ahead * sine + right * cosine) / TRIG_MAX_RATIO) / 2,
      (CENTRE_X2 + 2 * (-ahead * cosine + right * sine) / TRIG_MAX_RATIO) / 2);
}

static void draw_dial(int heading) {
  for (int degrees = 0; degrees < 360; degrees += 30) {
    char text[4] = "N";
    if (degrees) snprintf(text, sizeof text, "%d", degrees);
    GPoint point = dial_point(70, degrees - heading);
    draw_centred_text(FONT_SMALL, point.x, point.y - 4, text, degrees ? LIGHT_GREY : RED);
  }
  GPoint tip = arrow_point(heading, 52, 0), tail = arrow_point(heading, 29, 0);
  fill_triangle(tip, arrow_point(heading, 29, -11), tail, RED);
  fill_triangle(tip, tail, arrow_point(heading, 29, 11), GColorDarkCandyAppleRedARGB8);
  static const char *const LETTERS[] = {"E", "S", "W"};
  for (int i = 0; i < 3; i++) {
    GPoint point = dial_point(40, 90 * (i + 1) - heading);
    draw_centred_text(FONT_DATE, point.x, point.y - 7, LETTERS[i], WHITE);
  }
  draw_centred_text(FONT_SMALL, CENTRE, CENTRE - 10, g_place.known ? "TRUE" : "MAG", LIGHT_GREY);
  draw_centred_text(FONT_SMALL, CENTRE, CENTRE + 2, "NORTH", LIGHT_GREY);
}

// A ring that fills as the watch is tilted each way, and a dot for how it's held now.
static void draw_guide(void) {
  enum { RING_RADIUS = 26, RING_Y = CENTRE + 18, DOT_REACH = RING_RADIUS - 6 };
  draw_centred_text(FONT_ROW, CENTRE, CENTRE - 44, "TILT ALL", WHITE);
  draw_centred_text(FONT_ROW, CENTRE, CENTRE - 29, "THE WAY ROUND", WHITE);
  for (int i = 0; i < TILT_DIRECTIONS; i++) {
    uint8_t colour = s_tilted & 1 << i ? GREEN : DARK_GREY;
    for (int degrees = i * 360 / TILT_DIRECTIONS + 3; degrees < (i + 1) * 360 / TILT_DIRECTIONS - 2; degrees++) {
      for (int inset = 0; inset < 3; inset++) {
        draw_ring_pixel(CENTRE, RING_Y, RING_RADIUS - inset, degrees, colour);
      }
    }
  }
  int dx = s_tilt_x_mg * DOT_REACH / 1000, dy = -s_tilt_y_mg * DOT_REACH / 1000;
  int squared = dx * dx + dy * dy, limit = DOT_REACH * DOT_REACH;
  if (squared > limit) {  // a shake: keep the dot inside the ring
    int too_far = MAX(integer_sqrt(squared / limit), 1);
    dx /= too_far;
    dy /= too_far;
  }
  gfx_fill(CENTRE + dx - 2, RING_Y + dy - 2, CENTRE + dx + 2, RING_Y + dy + 2, WHITE);
}

void draw_compass_view(void) {
  if (heading_state() == HEADING_UNRELIABLE) open_calibration_guide(true);
  int heading = compass_heading();
  draw_plate();
  draw_ticks(heading);
  if (!s_guide_is_open) draw_dial(heading);
  for (int row = 0; row < 16; row++) {  // the fixed mark at the top
    int half_width = 6 * (15 - row) / 15;
    gfx_hline(CENTRE - half_width, CENTRE + half_width, 7 + row, RED);
  }
  if (s_guide_is_open) draw_guide();
  draw_lcd(heading);
}
