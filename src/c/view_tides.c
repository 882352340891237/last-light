// The tide screen.
#include "view_tides.h"
#include <pebble.h>
#include "gfx.h"
#include "items.h"
#include "numbers.h"
#include "phone_data.h"
#include "row_parts.h"
#include "settings.h"
#include "tides.h"
#include "time_format.h"
#include "units.h"
#include "views.h"

// ---- The graph: from two hours ago to a day from now

#define GRAPH_TOP 52
#define GRAPH_BOTTOM 124
#define GRAPH_WIDTH (EDGE_RIGHT - EDGE_LEFT)
#define HOURS_BEFORE 2
#define HOURS_AFTER 24
#define GRAPH_SECONDS ((HOURS_BEFORE + HOURS_AFTER) * SECONDS_PER_HOUR)

static int graph_x(time_t start, time_t when) {
  return EDGE_LEFT + (int)((int64_t)(when - start) * GRAPH_WIDTH / GRAPH_SECONDS);
}

static void draw_curve(time_t start) {
  enum { PARTS = 100 };  // where the tide is small, whole centimetres would make steps in the curve
  int lowest = INT16_MAX, highest = INT16_MIN, last_y = -1;
  for (int i = 0; i < g_place.tide_count; i++) {
    int level = tide_level_at(g_place.tide_times[i], PARTS);
    lowest = MIN(lowest, level);
    highest = MAX(highest, level);
  }
  for (int i = 0; i <= GRAPH_WIDTH; i++) {
    time_t when = start + (int64_t)i * GRAPH_SECONDS / GRAPH_WIDTH;
    if (when < g_place.tide_times[0] || when > g_place.tide_times[g_place.tide_count - 1]) {
      last_y = -1;
      continue;
    }
    int height = (tide_level_at(when, PARTS) - lowest) * (GRAPH_BOTTOM - GRAPH_TOP) / MAX(highest - lowest, 1);
    int x = EDGE_LEFT + i, y = GRAPH_BOTTOM - height;
    gfx_vline(x, y, GRAPH_BOTTOM, DARK_BLUE);
    if (last_y >= 0)
      gfx_line(x - 1, last_y, x, y, LIGHT_BLUE);
    else
      gfx_pixel(x, y, LIGHT_BLUE);
    last_y = y;
  }
}

static void draw_hours(time_t start) {
  enum { TICK_HOURS = 3, LABEL_HOURS = 6 };
  struct tm *local = localtime(&start);
  time_t tick = start - (local->tm_hour % TICK_HOURS) * SECONDS_PER_HOUR - local->tm_min * SECONDS_PER_MINUTE -
                local->tm_sec;
  for (; tick <= start + GRAPH_SECONDS; tick += TICK_HOURS * SECONDS_PER_HOUR) {
    int x = graph_x(start, tick), hour = localtime(&tick)->tm_hour;
    if (tick < start) continue;
    gfx_vline(x, GRAPH_BOTTOM + 1, GRAPH_BOTTOM + 3, LIGHT_GREY);
    if (hour % LABEL_HOURS) continue;
    char text[6];
    format_hour(text, sizeof text, hour);
    int width_q = gfx_text_width_q(FONT_SMALL, text);
    int x_q = MIN(MAX(x * 4 - width_q / 2, EDGE_LEFT * 4), EDGE_RIGHT * 4 - width_q);
    gfx_text(FONT_SMALL, x_q, GRAPH_BOTTOM + 6, text, LIGHT_GREY);
  }
}

// ---- How far the water is, and which way from here, with north up

static void draw_way_to_water(void) {
  enum { Y = 29, ARROW_SPACE = 16 };
  bool has_bearing = g_place.tide_bearing >= 0;
  char text[12] = "";
  if (g_tide_distance_km_x10 >= 0) {
    bool is_us = g_settings.units == UNITS_US;
    int tenths = is_us ? g_tide_distance_km_x10 * 1000 / 1609 : g_tide_distance_km_x10;
    const char *unit = is_us ? "mi" : "km";
    if (tenths < 100)
      snprintf(text, sizeof text, "%d.%d %s", tenths / 10, tenths % 10, unit);
    else
      snprintf(text, sizeof text, "%d %s", tenths / 10, unit);
  }
  int text_x = EDGE_RIGHT - 2 - gfx_text_width_q(FONT_SMALL, text) / 4;
  gfx_text(FONT_SMALL, text_x * 4, Y, text, WHITE);
  if (has_bearing) draw_arrow(text_x - ARROW_SPACE - 1, Y - 1, (g_place.tide_bearing + 180) % 360, WHITE);
}

// ---- The next four highs and lows

// The date only goes with the day when every line has room for it: not beside "p." or a height with two digits before
// the point.
static bool has_room_for_dates(void) {
  int two_digits_cm = g_settings.units == UNITS_US ? 304 : 995;
  for (int i = 0; i < g_place.tide_count; i++) {
    if (g_tide_heights_cm[i] != UNKNOWN && abs(g_tide_heights_cm[i]) >= two_digits_cm) return false;
  }
  return g_settings.clock24;
}

static void draw_next_tides(time_t now) {
  enum { LINES = 4, LINE_PITCH = 17 };
  bool with_dates = has_room_for_dates();
  for (int i = 0, y = 143; i < g_place.tide_count && y < 143 + LINES * LINE_PITCH; i++) {
    time_t when = g_place.tide_times[i];
    if (when < now) continue;
    bool is_high = g_place.tide_is_high >> i & 1;
    char at[10], height[10] = "", text[24];
    format_time_tight(at, sizeof at, when);
    if (g_tide_heights_cm[i] != UNKNOWN) format_height(height, sizeof height, g_tide_heights_cm[i]);
    snprintf(text, sizeof text, "%s %s %s", is_high ? "HI" : "LO", at, height);
    gfx_text(FONT_ROW, EDGE_LEFT * 4, y, text, is_high ? WHITE : LIGHT_GREY);
    if (with_dates)
      format_short_date(text, sizeof text, when);
    else
      strcpy(text, DAYS[localtime(&when)->tm_wday]);
    draw_right_text(FONT_ROW, EDGE_RIGHT, y, text, LIGHT_GREY);
    y += LINE_PITCH;
  }
}

void draw_tides_view(void) {
  draw_view_title("TIDES");
  if (g_place.tide_count < 2) {
    const char *why = !g_place.known       ? "Needs your location"
                      : g_place.tide_stale ? "Tides are out of date"
                                           : "No sea nearby";
    gfx_text(FONT_ROW, EDGE_LEFT * 4, 80, why, LIGHT_GREY);
    return;
  }
  time_t now = time(NULL), start = now - HOURS_BEFORE * SECONDS_PER_HOUR;
  draw_curve(start);
  gfx_vline(graph_x(start, now), GRAPH_TOP - 6, GRAPH_BOTTOM + 2, WHITE);
  draw_way_to_water();
  draw_hours(start);
  draw_next_tides(now);
  static const uint8_t WATER_NOW[] = {ITEM_TIDE_HEIGHT, ITEM_SEA_TEMPERATURE, ITEM_WAVES};
  draw_items(WATER_NOW, ARRAY_LENGTH(WATER_NOW), 211);
}
