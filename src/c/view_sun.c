// The sun and moon screen.
#include "view_sun.h"
#include <pebble.h>
#include "astro.h"
#include "dates.h"
#include "face.h"
#include "gfx.h"
#include "phone_data.h"
#include "row_parts.h"
#include "settings.h"
#include "sky.h"
#include "sun.h"
#include "time_format.h"
#include "views.h"

typedef struct { time_t rise, set; } Crossing;  // 0 when there's none

static Crossing sun_crossing(time_t noon, double altitude) {
  Crossing crossing = {0};
  if (g_place.known) {
    astro_sun_crossing(noon, place_latitude(), place_longitude(), altitude, &crossing.rise, &crossing.set);
  }
  return crossing;
}

// "05:32-06:10". On the 12-hour clock am or pm once if it's the same for both: "4:29-5:24am".
static void format_range(char *text, size_t size, time_t from, time_t to) {
  if (!from || !to) {
    snprintf(text, size, "--:--");
    return;
  }
  char first[10], second[10];
  format_time(first, sizeof first, from);
  format_time(second, sizeof second, to);
  int length = strlen(first);
  if (!g_settings.clock24 && !strcmp(first + length - 2, second + strlen(second) - 2)) length -= 2;
  snprintf(text, size, "%.*s-%s", length, first, second);
}

static void format_daylight(char *text, size_t size, Crossing daylight) {
  if (daylight.rise)
    format_hours_minutes(text, size, daylight.set - daylight.rise);
  else if (g_place.known)
    snprintf(text, size, abs((int)(place_latitude() - g_astro.sun_latitude)) < 90 ? "24h" : "0h");  // is it up at noon?
  else
    snprintf(text, size, "--");
}

static void draw_sun_lines(int *y, time_t noon) {
  enum { DAWN = -6, GOLDEN = 6 };  // degrees above the horizon
  char text[24];
  Crossing daylight = {0}, dawn = sun_crossing(noon, DAWN), golden = sun_crossing(noon, GOLDEN);
  if (g_place.known) sun_times_on(noon, &daylight.rise, &daylight.set);
  if (daylight.rise && !golden.rise) {  // a winter sun that stays this low is golden all day
    golden.rise = golden.set = daylight.rise + (daylight.set - daylight.rise) / 2;
  }
  format_time(text, sizeof text, dawn.rise);
  draw_list_line(y, "Dawn", text, LIGHT_GREY, WHITE);
  format_time(text, sizeof text, daylight.rise);
  draw_list_line(y, "Sunrise", text, WHITE, WHITE);
  format_range(text, sizeof text, daylight.rise, golden.rise);
  draw_list_line(y, "Golden AM", text, YELLOW, YELLOW);
  format_range(text, sizeof text, golden.set, daylight.set);
  draw_list_line(y, "Golden PM", text, ORANGE, ORANGE);
  format_time(text, sizeof text, daylight.set);
  draw_list_line(y, "Sunset", text, WHITE, WHITE);
  format_time(text, sizeof text, dawn.set);
  draw_list_line(y, "Dusk", text, LIGHT_GREY, WHITE);
  format_daylight(text, sizeof text, daylight);
  draw_list_line(y, "Daylight", text, LIGHT_GREY, WHITE);
}

static void draw_big_moon(int centre_x, int centre_y, int radius) {
  double edge = cos_degrees(g_astro.moon_elongation);  // where light and dark meet, across the disc: 1 new, -1 full
  bool lit_from_right = g_astro.moon_elongation < 180;
  if (g_place.latitude_e4 < 0) lit_from_right = !lit_from_right;  // upside down as seen from the south
  for (int dy = -radius; dy <= radius; dy++) {
    for (int dx = -radius; dx <= radius; dx++) {
      int inside = 0, lit = 0;
      for (int quarter = 0; quarter < 4; quarter++) {  // of the pixel
        double x = (dx + (quarter & 1 ? 0.25 : -0.25)) / radius, y = (dy + (quarter & 2 ? 0.25 : -0.25)) / radius;
        if (x * x + y * y > 1) continue;
        inside++;
        if ((lit_from_right ? x : -x) >= edge * square_root(1 - y * y)) lit++;
      }
      if (!inside || (inside < 4 && !lit)) continue;
      uint8_t colour = inside < 4 || lit < 2 ? DARK_GREY : lit < 4 ? LIGHT_GREY : WHITE;
      gfx_pixel(centre_x + dx, centre_y + dy, colour);
    }
  }
}

static void draw_moon_lines(int *y, time_t noon) {
  static const char *const PHASES[] = {"New",  "Waxing crescent", "First quarter", "Waxing gibbous",
                                       "Full", "Waning gibbous",  "Last quarter",  "Waning crescent"};
  char text[24], date[16];
  time_t rise = 0, set = 0;
  if (g_place.known) moon_rise_and_set(noon - SECONDS_PER_DAY / 2, 24 * 4, false, &rise, &set);
  if (!rise == !set) {
    format_range(text, sizeof text, rise, set);
    draw_list_line(y, "Moon", text, LIGHT_GREY, WHITE);
  } else {  // about once a month a day has only one of the two
    format_time(text, sizeof text, rise ? rise : set);
    draw_list_line(y, rise ? "Moonrise" : "Moonset", text, LIGHT_GREY, WHITE);
  }
  gfx_text(FONT_ROW, EDGE_LEFT * 4, *y, PHASES[(int)((g_astro.moon_elongation + 22.5) / 45) % 8], WHITE);
  time_t full_moon = next_moon_phase(time(NULL), 180);
  strcpy(date, "--");
  if (full_moon) format_short_date(date, sizeof date, full_moon);
  int lit_percent = (1 - cos_degrees(g_astro.moon_elongation)) * 50 + 0.5;
  snprintf(text, sizeof text, "%d%%  full %s", lit_percent, date);
  gfx_text(FONT_ROW, EDGE_LEFT * 4, *y + 18, text, LIGHT_GREY);
  draw_big_moon(180, *y + 14, 14);
}

void draw_sun_view(void) {
  draw_view_title("SUN & MOON");
  time_t noon = noon_in_days(time(NULL), 0);
  int y = 26;
  draw_sun_lines(&y, noon);
  draw_list_divider(&y);
  draw_moon_lines(&y, noon);
}
