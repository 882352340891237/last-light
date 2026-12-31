// The world time screen: a map with a city for every time zone in use, one of them picked, and its time.
#include "view_world.h"
#include <pebble.h>
#include "dates.h"
#include "face.h"
#include "gen_layout.h"
#include "gfx.h"
#include "map.h"
#include "numbers.h"
#include "row_parts.h"
#include "rows.h"
#include "settings.h"
#include "time_box.h"
#include "time_format.h"
#include "time_zones.h"
#include "views.h"

#define MAP_HEIGHT (BIG_MAP_HEIGHT - 2)
#define TIME_BOX_Y (BIG_MAP_HEIGHT - 1)

// ---- Which city is picked

static const City UTC = {.code = "UTC", .name = "UTC", .latitude_e2 = 5148};  // Greenwich
static int s_picked;
static bool s_picked_utc;

static const City *picked_city(void) { return s_picked_utc ? &UTC : city_at(s_picked); }

static int local_offset(time_t now) { return localtime(&now)->tm_gmtoff / SECONDS_PER_MINUTE; }

static void pick(int city) {
  s_picked = city;
  s_picked_utc = false;
}

void world_go_home(void) {
  time_t now = time(NULL);
  int cities[MAX_CITIES], count = zones_in_use(cities);
  s_picked_utc = false;
  for (int i = 0; i < count; i++) {
    if (city_offset(city_at(cities[i]), now) == local_offset(now)) pick(cities[i]);
  }
}

void world_go_to_utc(void) {
  s_picked_utc = true;
  open_view(VIEW_WORLD);
}

void world_step(int direction) {
  time_t now = time(NULL);
  int cities[MAX_CITIES], count = zones_in_use(cities), offset = city_offset(picked_city(), now);
  int next = direction > 0 ? 0 : count - 1;  // past the date line, on from the other end
  for (int i = 0; i < count; i++) {
    int candidate = city_offset(city_at(cities[i]), now);
    if (direction > 0 && candidate > offset) {
      next = i;
      break;
    }
    if (direction < 0 && candidate < offset) next = i;
  }
  pick(cities[next]);
  open_view(VIEW_WORLD);
}

// ---- The map

// The part of the map whose clocks show this offset now.
static uint8_t s_zone[(MAP_W * MAP_H + 7) / 8];

static void find_zone(int offset) {
  time_zone_patterns_refresh();
  ResHandle file = resource_get_handle(RESOURCE_ID_TZMAP);
  int map_at = g_settings.map_projection == MAP_ROBINSON ? TZ_ROBINSON_MAP_AT : TZ_FLAT_MAP_AT;
  uint8_t patterns[MAP_W];
  memset(s_zone, 0, sizeof s_zone);
  for (int y = 0; y < MAP_H; y++) {
    resource_load_byte_range(file, map_at + y * MAP_W, patterns, MAP_W);
    for (int x = 0; x < MAP_W; x++) {
      int pixel = y * MAP_W + x;
      bool is_in_zone = patterns[x] < TZ_PATTERN_COUNT && time_zone_pattern_offset(patterns[x]) == offset;
      if (is_in_zone) s_zone[pixel / 8] |= 1 << pixel % 8;
    }
  }
}

static bool is_in_zone(int x, int y) {
  int pixel = y * MAP_H / MAP_HEIGHT * MAP_W + x * MAP_W / SCREEN_WIDTH;
  return s_zone[pixel / 8] >> pixel % 8 & 1;
}

static uint8_t one_step_lighter(uint8_t colour) {
  int red = colour >> 4 & 3, green = colour >> 2 & 3, blue = colour & 3;
  return 0xC0 | MIN(red + 1, 3) << 4 | MIN(green + 1, 3) << 2 | MIN(blue + 1, 3);
}

static bool is_at_zone_edge(int x, int y) {
  return (x > 0 && !is_in_zone(x - 1, y)) || (x < SCREEN_WIDTH - 1 && !is_in_zone(x + 1, y)) ||
         (y > 0 && !is_in_zone(x, y - 1)) || (y < MAP_HEIGHT - 1 && !is_in_zone(x, y + 1));
}

static void draw_zone(int offset) {
  int style = g_settings.world_zone_style;
  if (style == ZONE_PLAIN) return;
  find_zone(offset);
  for (int y = 0; y < MAP_HEIGHT; y++) {
    for (int x = 0; x < SCREEN_WIDTH; x++) {
      if (!is_in_zone(x, y)) continue;
      if (style != ZONE_LIT && (x + y) % 2 == 0 && is_at_zone_edge(x, y))
        gfx_pixel(x, y, WHITE);
      else if (style != ZONE_DOTTED)
        gfx_pixel(x, y, one_step_lighter(gfx_get(x, y)));
    }
  }
}

static void draw_world_map(const City *picked) {
  int cities[MAX_CITIES], count = zones_in_use(cities);
  static MapDot dots[MAX_CITIES];  // not on the stack, which is small
  for (int i = 0; i < count; i++) {
    const City *city = city_at(cities[i]);
    dots[i] = (MapDot){.latitude_e2 = city->latitude_e2, .longitude_e2 = city->longitude_e2};
  }
  MapPicture picture = {
      .frame = GRect(0, 0, SCREEN_WIDTH, MAP_HEIGHT),
      .astro = &g_astro,
      .has_cross = true,
      .latitude = picked->latitude_e2 / 100.0,
      .longitude = picked->longitude_e2 / 100.0,
      .dots = dots,
      .dot_count = count,
  };
  map_draw(&picture);
}

// ---- The time box

static void draw_time_there(const City *city, time_t shifted, bool is_away) {
  struct tm there = *gmtime(&shifted);
  draw_time_box_for(TIME_BOX_Y, &there);
  if (is_away) {  // which city it is goes in place of the date's first piece
    enum { GAP = 8 };
    int y = TIME_BOX_Y + BOX_DATE_Y;
    gfx_fill(1, TIME_BOX_Y + BOX_LINE_Y + 1, SCREEN_WIDTH - 2, TIME_BOX_Y + BOX_H - 3, WHITE);
    char date[12], name[sizeof city->name];
    snprintf(date, sizeof date, "%s %d", DAYS[there.tm_wday], there.tm_mday);
    draw_right_text(FONT_DATE, BOX_TEXT_RIGHT, y, date, BLACK);
    int room_q = (BOX_TEXT_RIGHT - BOX_TEXT_LEFT - GAP) * 4 - gfx_text_width_q(FONT_DATE, date);
    snprintf(name, sizeof name, "%s", city->name);
    for (int length = strlen(name); length > 0 && gfx_text_width_q(FONT_DATE, name) > room_q; length--) {
      name[length - 1] = 0;
    }
    gfx_text(FONT_DATE, BOX_TEXT_LEFT * 4, y, name, BLACK);
  }
  recolour_time_box(TIME_BOX_Y, BOX_H);
}

// ---- The rows

static void format_offset(char *text, size_t size, int offset) {  // "UTC+5:30"
  int minutes = abs(offset);
  int length = snprintf(text, size, "UTC%c%d", offset < 0 ? '-' : '+', minutes / 60);
  if (minutes % 60) snprintf(text + length, size - length, ":%02d", minutes % 60);
}

static void draw_city_at_home(int y, const City *city, int offset) {
  char text[24];
  format_offset(text, sizeof text, offset);
  strcat(text, "  +0h");
  // beside a long name, without "UTC" or then without the difference
  int room_q = (EDGE_RIGHT - EDGE_LEFT - 6) * 4 - gfx_text_width_q(FONT_ROW, city->name);
  char *shown = text;
  if (gfx_text_width_q(FONT_ROW, shown) > room_q) shown += strlen("UTC");
  if (gfx_text_width_q(FONT_ROW, shown) > room_q) *strchr(shown, ' ') = 0;
  draw_label_and_value(y, city->name, shown, WHITE, WHITE);
}

static void draw_city_away(int y, int offset, int ahead) {  // the time box has its name
  char offset_text[12], ahead_text[16];
  format_offset(offset_text, sizeof offset_text, offset);
  int minutes = abs(ahead);
  const char *way = ahead > 0 ? "ahead" : "behind";
  if (!ahead)
    snprintf(ahead_text, sizeof ahead_text, "same time");
  else if (minutes % 60)
    snprintf(ahead_text, sizeof ahead_text, "%d:%02d %s", minutes / 60, minutes % 60, way);
  else
    snprintf(ahead_text, sizeof ahead_text, "%dh %s", minutes / 60, way);
  draw_label_and_value(y, offset_text, ahead_text, WHITE, WHITE);
}

static void draw_clock_change(int y, const City *city) {
  char text[24] = "No DST";
  if (city->change_at && city->later_offset != city->offset) {
    time_t change_there = city->change_at + city->later_offset * SECONDS_PER_MINUTE;
    struct tm *date = gmtime(&change_there);
    const char *state = city->later_offset < city->offset ? "on" : "off";
    snprintf(text, sizeof text, "DST %s till %d %s", state, date->tm_mday, MONTHS[date->tm_mon]);
  }
  draw_label_and_value(y, text, "", WHITE, WHITE);
}

static void draw_two_cities(int y, int first) {  // of your own ones, leaving out the picked one
  int column = 0;
  for (int i = 0; i < own_city_count() && column < 2; i++) {
    if (i == s_picked && !s_picked_utc) continue;
    if (first-- > 0) continue;
    const City *city = city_at(i);
    time_t now = time(NULL), shifted = now + city_offset(city, now) * SECONDS_PER_MINUTE;
    struct tm *there = gmtime(&shifted);
    char code[4], text[8];
    snprintf(code, sizeof code, "%.3s", city->code);
    format_minute_of_day(text, sizeof text, there->tm_hour * 60 + there->tm_min);
    const char *half = am_pm(there->tm_hour, true);
    int left = column ? 103 : EDGE_LEFT, right = column ? EDGE_RIGHT : 97;
    int half_width_q = gfx_text_width_q(FONT_SMALL, half);
    gfx_text(FONT_ROW, left * 4, y, code, WHITE);
    gfx_text(FONT_SMALL, right * 4 - half_width_q, y + 3, half, LIGHT_GREY);
    gfx_text(FONT_ROW, right * 4 - half_width_q - gfx_text_width_q(FONT_ROW, text), y, text, WHITE);
    column++;
  }
}

static void draw_world_rows(const City *city, int offset, int ahead, bool is_away) {
  enum { ROWS = 3, FIRST_Y = BIG_MAP_HEIGHT + BOX_H + 2 };
  const uint8_t *rows = g_settings.world_rows;
  bool has_weather_row = rows[1] == ROW_WEATHER || rows[2] == ROW_WEATHER;
  if (is_away)
    draw_city_away(FIRST_Y, offset, ahead);
  else
    draw_city_at_home(FIRST_Y, city, offset);
  for (int row = 1; row < ROWS; row++) {  // the first one, always the city, isn't a setting any more
    int y = FIRST_Y + row * ROW_H;
    bool is_tall = rows[row] == ROW_WEATHER_GRAPH_TALL && row + 1 < ROWS && rows[row + 1] != ROW_STATUS;
    switch (rows[row]) {
    case WORLD_ROW_CLOCK_CHANGE: draw_clock_change(y, city); break;
    case WORLD_ROW_CITIES_1: draw_two_cities(y, 0); break;
    case WORLD_ROW_CITIES_2: draw_two_cities(y, 2); break;
    default: draw_row_kind(y, rows[row], is_tall, has_weather_row);
    }
    if (is_tall) row++;
  }
}

void draw_world_view(void) {
  if (s_picked >= city_count()) s_picked = 0;
  const City *city = picked_city();
  time_t now = time(NULL);
  int offset = city_offset(city, now), ahead = offset - local_offset(now);
  bool is_away = s_picked_utc || ahead;
  draw_world_map(city);
  if (is_away) draw_zone(offset);
  draw_time_there(city, now + offset * SECONDS_PER_MINUTE, is_away);
  draw_world_rows(city, offset, ahead, is_away);
}
