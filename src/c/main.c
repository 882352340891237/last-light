// Last Light: a world day/night map watchface for the Pebble Time 2 (emery, 200x228, 64 colours).
// Layout after mgerb's "Last Time" (GPL-3.0); see README.md for credits and AGENTS.md for a map of the code.
//
// This file owns everything on screen except the map pixels: settings (Settings struct, saved with
// persist_*), phone data (Data struct), the face layout (rows, time box, top-left block), the full-screen
// views, the compass, the battery estimate and the AppMessage handler that receives settings and data
// from src/pkjs/index.js. The draw path is: canvas update -> gfx_begin(framebuffer) -> map_draw() ->
// rows and text via gfx_* -> gfx_end(). Nothing here allocates per frame.
//
// TOUCH: Pebble firmware currently gives touch events to watch apps only. The face still subscribes
// to the touch service whenever touch_service_is_enabled() says yes (see apply_inputs), so if a firmware
// update ever allows touch on watchfaces, the tap and swipe settings start working with no code change.
// Until then the face uses a wrist flick (accel tap) to open one chosen view.
#include <pebble.h>
#include "gfx.h"
#include "astro.h"
#include "map.h"
#include "gen_layout.h"
#include "gen_tzmap.h"
// The companion app is this same code built as a watch app (its project adds app_mode.h):
// screens stay open, touch works, and the buttons step through the screens.
#if __has_include("app_mode.h")
#include "app_mode.h"
#endif
#ifndef LL_APP
#define LL_APP 0
#endif
// the big map fills what the time box and three rows leave
#define BIG_MAP_HEIGHT (228 - BOX_H - 3 * ROW_H)

#define SCREEN_WIDTH 200
#define EDGE_LEFT 2  // edge padding
#define EDGE_RIGHT 197
#define ICON_GAP_Q 8  // icon-to-text gap, quarter pixels (2 px)
#define ROW_CAP_HEIGHT 13  // cap height of the row font

// ---------------------------------------------------------------- settings and data
typedef struct {
  uint8_t compass;  // bit 0: wrist flick shows the compass
  uint8_t compass_secs;
  uint8_t units;  // 0 metric, 1 US (°F and mph)
  uint8_t app_start;  // companion app: screen it opens on (A_*), 0 = the face
  uint8_t map_style, map_projection, map_border, map_rounded, relief, snow;
  uint8_t twilight_line;  // solid line through the middle of twilight
  uint8_t rows[4];  // what each row shows: see ROW_* (row 0 = the row above the time box)
  uint8_t gestures[6];  // action for: tap the map, tap the time, swipe up, down, left, right (A_*)
  uint8_t tap_rows;  // tap a row to open its full view
  uint8_t view_secs;  // how long a view stays open
  uint8_t world_rows[3];  // the world time screen's three rows (ROW_* or WROW_*)
  uint8_t big_map;  // 0 normal; 1 full-width map on top (the top-left items move to a status row); 2 huge Robinson (two
                    // rows fewer)
  uint8_t cloud_style;  // 0 dithered, 1 light veil, 2 checkered, 3 soft
  uint8_t view_light;  // keep the backlight on while a view is open
  uint8_t flick_views[4];  // views a wrist flick steps through, in order (A_*; 0 = end)
  uint8_t night;  // night darkness, 0 lightest to 5 (navy)
  uint8_t clouds;  // cloud cover on the map
  uint8_t map_position, time_position;  // where the map block and the time box sit in the top-to-bottom order (0..5)
  uint8_t old_top_left_1,
      old_top_left_2;  // older top-left setting: migrated into tla/tlb on load, kept so saved settings still line up
  uint8_t tide_graph;  // tide row: 0 wave icons, 1 small tide curve between the times
  uint8_t show_feels_like;
  uint8_t clock24;
  uint8_t disconnect_buzz;
  int16_t second_offset_now;  // second time zone: offset in minutes now,
  int16_t second_offset_later;  // the offset after its next daylight-saving change,
  int32_t second_change_at;  // and when that change happens (0 = none); the phone refreshes all three daily
  uint16_t step_goal;
  uint16_t sleep_goal;  // minutes
  // ---- append new settings here: an older saved copy is then a prefix of this struct and still loads
  uint8_t cross;  // 0 off, 1 crosshair, 2 crosshair with a straight up-down line (Robinson)
  uint8_t top_left_1,
      top_left_2;  // top-left lines 1 and 2: 0 watch battery, 1 watch time left, 2 phone battery, 3 phone time left
  uint8_t sun_row_middle;  // middle of the sun row: 0 second time, 1 daylight (or night) left
  uint8_t hourly_buzz;  // chime (not in Quiet Time): 0 off, 1 short buzz on the hour, 2 double buzz, 3 one buzz per
                        // hour (1-12), 4 short buzz every quarter, double on the hour
  uint8_t status_third;  // third item on the battery row: 0 other battery, 1 steps, 2 second time, 3 temperature, 4
                         // next sunrise or sunset, 5 nothing, 6 UV, 7 wind, 8 rain chance, 9 next tide, 10 last night's
                         // sleep, 11 daylight left, 12 sunrise, 13 sunset
  uint8_t
      app_close_secs;  // companion app: seconds with no touch or button before it closes back to the face (0 = never)
  uint8_t custom_rows[4][4];  // custom rows 1-4: up to four items each (IT_*), 0 = empty slot
  uint8_t
      unused_corners[4];  // Robinson map corners (top left, top right, bottom left, bottom right): an item each (IT_*)
  uint8_t unused_ocean[3];  // flat map: items along the Southern Ocean at the bottom (left, middle, right)
  uint8_t date_left, date_right;  // date row: left and right slots (DP_* date pieces, or DATE_SLOT_ITEM + IT_*)
  uint8_t big_status;  // big and huge maps: 1 = the last row turns into the status row when no row shows it
  uint8_t map_items[8];  // items shown in pop-ups over the map, in the order they fill its spaces (IT_*, 0 = none)
  uint8_t popup_order;  // fill order of the map's spaces: 0 left to right, 1 right to left (both bottom to top), 2 left
                        // stack first, 3 right stack first, 4 smart
  uint8_t popup_style;  // 0 black pop-ups, 1 no background with white text, 2 no background with black text
  uint8_t old_popup_join;  // 1 = fill the 2 px gaps between neighbouring pop-ups with black
  uint8_t popup_box_size;  // black boxes: 0 roomy (5 px sides, 2 px above, 1 below), 1 compact (3 px sides, 1 and 1), 2
                           // joined (no gaps)
  uint8_t popup_small_corners;  // 0 round corners (3, 1, 1 px cut), 1 small (1 px); the map's rounded corners match
  uint8_t icon_style;  // 0 3D (lit from the sun), 1 flat
  uint8_t grey_labels;  // 1: HI, LO, UV, units and the small row icons in grey
  uint8_t time_box_colour;  // time box colour: 0 white, 1 pale yellow, 2 peach, 3 mint, 4 LCD olive, 5 sky blue, 6
                            // grey, 7 black
  uint8_t time_box_follows_sun;  // 1: the box follows the sun (your colour by day, pale yellow in golden hour, black at
                                 // night)
  uint8_t time_box_ink;  // time box text: 0 auto (black, white on a black box), 1 black, 2 white, 3 grey, 4 red, 5
                         // blue, 6 green, 7 orange
  uint8_t world_zone_style;  // world time, after stepping to another zone: 0 dotted outline of the real zone, 1 zone
                             // lit up, 2 nothing, 3 both (default)
  uint8_t
      show_tide_heights;  // 1: the tide row shows the height after each time (and drops its little chart to make room)
  int32_t countdown_date;  // countdown to a date: yyyymmdd, 0 = none
  char countdown_name[8];  // its short name ("TRIP")
  uint8_t unused_planets;  // no longer used; stays so saved settings still line up
  uint8_t health_chart;  // health view chart: 0 steps each hour, 1 heart rate each hour
  uint8_t wind_unit;  // 0 as Units, 1 km/h, 2 mph, 3 knots, 4 m/s
  uint8_t pressure_unit;  // 0 as Units, 1 hPa, 2 inHg, 3 mmHg
  uint8_t date_format;  // dates with a month: 0 Fri 9 Jan, 1 Fri Jan 9, 2 Fri 9/1, 3 Fri 1/9, 4 Fri 01-09
  uint8_t buzz_length;  // buzzes: 0 normal, 1 strong (longer), 2 gentle (shorter)
  uint8_t buzz_speed;  // gaps between buzzes: 0 normal, 1 slow, 2 fast
  uint8_t chime_tune;  // 0 off, 1 Westminster on the hour, 2 Westminster quarters, 3 cuckoo, 4 two beeps
  uint8_t chime_volume;  // speaker volume, 10-100
  uint8_t
      face_colour;  // rows and top left background: 0 black, 1 as the time box, 2.. the time box colours (BOX_COL + 2)
  uint8_t face_ink;  // their text: 0 automatic, then as BOX_INK
  uint8_t seasons;  // sea ice and seasonal land colours (dry grass, autumn leaves) on the map
  uint8_t temp_unit;  // 0 as Units, 1 °C, 2 °F
  uint8_t
      move_reminder_choice;  // buzz after this long without moving: 0 off, 1 30 min, 2 45 min, 3 1 h, 4 90 min, 5 2 h
} Settings;

typedef struct {
  int32_t latitude_e4, longitude_e4;
  uint8_t known;
  int16_t temperature_x10, feels_like_x10;
  int16_t uv, wind, wind_from, rain;  // -1 = unknown
  int16_t conditions;
  int32_t weather_at;
  uint8_t tide_count;
  uint8_t tide_stale;
  int16_t tide_bearing;  // bearing from you to the sea point the tides come from, -1 unknown
  int16_t elevation, elevation_gain;  // metres from the phone's GPS; INT16_MIN unknown
  int32_t elevation_at;  // when elev was measured
  int32_t tide_times[28];
  uint32_t tide_is_high;  // bit i set = tide_times[i] is a high tide
  int16_t declination_x10;  // magnetic declination at the location, tenths of a degree east (from the phone)
} Place;
_Static_assert(sizeof(Place) <= PERSIST_DATA_MAX_LENGTH, "Data must fit one persist key");

typedef struct {
  char code[4];
  char name[12];
  int16_t latitude_e2, longitude_e2, off, off2;
  int32_t next;
} WorldCity;
typedef struct {
  uint8_t n;
  WorldCity c[6];
} OwnCities;
// The original Casio world-time cities (49 with UTC), sent by the phone and kept in chunks of 9 per key.
#define MAX_MORE_CITIES 49
#define CITIES_PER_KEY 9
typedef struct {
  uint8_t n;
  WorldCity c[MAX_MORE_CITIES];
} MoreCities;
_Static_assert(sizeof(OwnCities) <= PERSIST_DATA_MAX_LENGTH, "World must fit one persist key");
static OwnCities g_own_cities;
// hourly forecast from the phone's weather plugin
typedef struct {
  int32_t start;
  int8_t temperature_x2[48] /* half degrees C, -128 unknown */;
  uint8_t rain[48];
  int16_t high_x10, low_x10;
  int8_t hum;
} Forecast;
static Forecast g_forecast = {.high_x10 = INT16_MIN, .low_x10 = INT16_MIN, .hum = -1};
static int16_t g_tide_heights_cm[28];  // tide heights in cm (INT16_MIN unknown), same order as tide_times
static bool s_test_hold_tides;  // emulator tests only: keep injected tides
// Extras from Open-Meteo, hourly (INT16_MIN / -1 / 0 = unknown): sea temperature and waves, pressure and its
// change over 3 hours, humidity and dew point, US air quality index, and when rain starts and stops (unix time).
typedef struct {
  int16_t sea_temperature_x10, wave_height_cm, pressure_x10, pressure_change_x10, dew_point_x10, aqi;
  int8_t hum;
  int32_t rain_at, rain_end, t;
} Extras;
static Extras g_extras = {INT16_MIN, INT16_MIN, INT16_MIN, INT16_MIN, INT16_MIN, -1, -1, 0, 0, 0};

typedef struct {
  int32_t anchor_t;
  uint8_t anchor_pct;  // first reading after the last charge
  int32_t rate_pct_per_day_x10;  // last good estimate
} BatteryLog;

enum {
  SAVED_SETTINGS = 1,
  SAVED_PLACE = 2,
  SAVED_BATTERY_LOG = 3,
  SAVED_VERSION = 4,
  SAVED_OWN_CITIES = 5,
  SAVED_OLD_FORECAST = 6 /* whole degrees */,
  SAVED_TIDE_HEIGHTS = 7,
  SAVED_SETTINGS_LENGTH = 8,
  SAVED_EXTRAS = 9,
  SAVED_CLOCKS = 10,
  SAVED_FORECAST = 11,
  SAVED_HOLIDAYS = 12,
  SAVED_READINGS = 13,
  SAVED_MORE_CITIES_COUNT = 19,
  SAVED_MORE_CITIES = 20,
  SAVED_GRID_NAMES = 30
};
// bytes of Settings that hold settings (the last field's end, not the padded size); update with each new field
#define SETTINGS_LEN ((int)(offsetof(Settings, move_reminder_choice) + 1))
#define DATA_VERSION 1

static const Settings DEFAULT_SETTINGS = {
    .cross = 1,
    .top_left_1 = 0,
    .top_left_2 = 1,
    .sun_row_middle = 0,
    .hourly_buzz = 0,
    .status_third = 0,
    .compass = 0,
    .compass_secs = 10,
    .map_style = 2,
    .map_projection = 0,
    .map_border = 0,
    .map_rounded = 1,
    .relief = 2,
    .snow = 1,
    .seasons = 1,
    .twilight_line = 1,
    .rows = {1, 3, 2, 4},
    .gestures = {3, LL_APP ? 9 /* VIEW_APP_GRID */ : 0, 1, 4, 11 /* VIEW_NEXT */, 6},
    .tap_rows = 1,
    .view_secs = 60,
    .view_light = 1,
    .flick_views = {0},
    .night = 4,
    .clouds = 0,
    .cloud_style = 0,
    .big_map = 0,
    .world_rows = {20, 23, 8 /* ROW_STATUS */},
    .world_zone_style = 3,
    .map_position = 0,
    .time_position = 2,
    .old_top_left_1 = 0,
    .old_top_left_2 = 0,
    .tide_graph = 1,
    .show_feels_like = 0,
    .clock24 = 1,
    .disconnect_buzz = 1,
    .second_offset_now = 0,
    .second_offset_later = 0,
    .second_change_at = 0,
    .step_goal = 8000,
    .sleep_goal = 480,
    .chime_volume = 50,
    .app_start = 2 /* VIEW_SMALL_COMPASS */,
    .app_close_secs = 30,
    .date_left = 1 /* DATE_WEEKDAY_SHORT */,
    .date_right = 3 /* DATE_ISO */,
    .big_status = 1,
    .popup_order = 4 /* smart */,
    .popup_style = 1 /* outlined text */,
    .custom_rows =
        {{1, 5, 7, 6}, {9, 10, 11, 12}, {13, 17, 14, 0}, {18, 8, 16, 0}},  // see IT_* in the custom rows section
};
static Settings g_settings;  // starts as DEFAULT_SETTINGS (see init)
#define LAUNCH_N 9
static char s_grid_names[LAUNCH_N][16];  // app grid names (companion app)
static Place g_place = {
    .elevation = INT16_MIN,
    .elevation_gain = INT16_MIN,
    .tide_bearing = -1,
    .uv = -1,
    .wind = -1,
    .wind_from = -1,
    .rain = -1,
    .conditions = -1,
    .temperature_x10 = INT16_MIN,
    .feels_like_x10 = INT16_MIN};
static BatteryLog s_battery_log;

static Window *s_win;
static Layer *s_canvas;
static AstroState g_astro;
static time_t s_map_time;
static bool g_phone_connected;
static BatteryChargeState g_watch_battery;
static bool s_compass_on;
static bool s_hello_ok;  // the phone has answered since launch or reconnect
static AppTimer *s_compass_timer;
static CompassHeadingData s_heading;
static bool s_have_heading;

// ---------------------------------------------------------------- helpers
static void apply_map_options(void) {
  MapOptions o = {
      .proj = g_settings.map_projection,
      .style = g_settings.map_style,
      .border = g_settings.map_border,
      .rounded = g_settings.map_rounded,
      .small_corners = g_settings.popup_small_corners,
      .relief = g_settings.relief,
      .snow = g_settings.snow,
      .seasons = g_settings.seasons,
      .line = g_settings.twilight_line == 1 || (g_settings.twilight_line == 2 && g_settings.map_style == 1),
      .dark = g_settings.night,
      .clouds = g_settings.clouds,
      .cross = g_settings.cross};
  g_cloud_style = g_settings.cloud_style;
  map_set_options(&o);
}

static void refresh_map(bool force) {
  time_t now = time(NULL);
  astro_compute(now, &g_astro);
  if (force || now - s_map_time >= 300 || now < s_map_time) {
    map_update(now, &g_astro);
    s_map_time = now;
  }
}

static void format_minute_of_day(char *b, size_t n, int m) {  // minutes since midnight as a clock time
  int h = m / 60;
  if (g_settings.clock24)
    snprintf(b, n, "%02d:%02d", h, m % 60);
  else
    snprintf(b, n, "%2d:%02d", h % 12 ? h % 12 : 12, m % 60);
}
static void format_clock(char *buf, size_t n, time_t t, bool lead_blank) {
  struct tm *tm = localtime(&t);
  if (g_settings.clock24) {
    snprintf(buf, n, "%02d:%02d", tm->tm_hour, tm->tm_min);
  } else {
    int h = tm->tm_hour % 12;
    if (h == 0) h = 12;
    if (h < 10)
      snprintf(buf, n, lead_blank ? "!%d:%02d" : " %d:%02d", h, tm->tm_min);
    else
      snprintf(buf, n, "%d:%02d", h, tm->tm_min);
  }
}

// ---------------------------------------------------------------- row layout
// A part is an icon or a string; an item is up to 5 parts; a row spreads its items evenly.
typedef struct {
  int16_t icon;
  int8_t font;
  const char *text;
  uint8_t colour;
  int8_t space;
} Part;
typedef struct {
  Part p[5];
  int n;
} PartGroup;

static int part_width_q(const Part *p) {
  if (p->space) return p->space;
  if (p->icon >= 0) return gfx_icon_w(p->icon) * 4;
  return gfx_text_width_q(p->font, p->text);
}

static int group_width_q(const PartGroup *it) {
  int w = 0;
  for (int i = 0; i < it->n; i++) w += part_width_q(&it->p[i]) + ICON_GAP_Q;
  return it->n ? w - ICON_GAP_Q : 0;
}

static int draw_group(int x_q, int cap, const PartGroup *it) {
  for (int i = 0; i < it->n; i++) {
    const Part *p = &it->p[i];
    int x = x_q >> 2;
    if (p->space) {
    } else if (p->icon >= 0) {
      int h = gfx_icon_h(p->icon);
      if (p->colour)
        gfx_icon_tinted(p->icon, x, cap + (ROW_CAP_HEIGHT - h) / 2, p->colour);
      else
        gfx_icon(p->icon, x, cap + (ROW_CAP_HEIGHT - h) / 2);
    } else {
      int cy = p->font == FONT_SMALL ? cap + (ROW_CAP_HEIGHT - gfx_glyph_h(FONT_SMALL, 'U')) / 2
                                     : cap;  // small text centred on the row
      gfx_text(p->font, x * 4, cy, p->text, p->colour ? p->colour : WHITE);
    }
    x_q += part_width_q(p) + ICON_GAP_Q;
  }
  return x_q - ICON_GAP_Q;
}

static void draw_row(int cap, PartGroup *items, int n) {
  int sum = 0;
  for (int i = 0; i < n; i++) sum += group_width_q(&items[i]);
  int gap = n > 1 ? ((EDGE_RIGHT - EDGE_LEFT) * 4 - sum) / (n - 1) : 0;
  int x = EDGE_LEFT * 4;
  for (int i = 0; i < n; i++) {
    draw_group(x, cap, &items[i]);
    x += group_width_q(&items[i]) + gap;
  }
}

#define ICON(id) ((Part){.icon = (id), .font = 0, .text = NULL, .colour = 0, .space = 0})
#define ICONC(id, c) ((Part){.icon = (id), .font = 0, .text = NULL, .colour = (c), .space = 0})
#define TEXT(f, s) ((Part){.icon = -1, .font = (f), .text = (s), .colour = 0, .space = 0})
#define TEXTC(f, s, c) ((Part){.icon = -1, .font = (f), .text = (s), .colour = (c), .space = 0})
#define SPACE(n) ((Part){.icon = -1, .font = 0, .text = NULL, .colour = 0, .space = (n) * 4})
#define SPACEQ(q) \
  ((Part){.icon = -1, .font = 0, .text = NULL, .colour = 0, .space = (q) ? (q) : 1})  // quarter px, may be negative

// ---------------------------------------------------------------- pieces
static int light_direction(int x, int y);
static bool icons_are_3d(void) { return !g_settings.icon_style && g_gfx_force < 0; }
static void draw_battery_icon(int x, int y, int pct, bool charging) {
  if (icons_are_3d()) {  // the casing's sunny sides white, the far sides grey; the level shaded across
    int32_t a = light_direction(x + 3, y + 6) * TRIG_MAX_ANGLE / 16;
    int sn = sin_lookup(a) * 100 / TRIG_MAX_RATIO, cs = cos_lookup(a) * 100 / TRIG_MAX_RATIO;
    uint8_t l = sn > 38 ? LIGHT_GREY : WHITE, rt = sn < -38 ? LIGHT_GREY : WHITE, tp = cs < -38 ? LIGHT_GREY : WHITE,
            bt = cs > 38 ? LIGHT_GREY : WHITE;
    gfx_hline(x + 2, x + 4, y, tp);
    gfx_hline(x + 1, x + 5, y + 1, tp);
    gfx_hline(x + 1, x + 5, y + 11, bt);
    gfx_vline(x, y + 1, y + 11, l);
    gfx_vline(x + 6, y + 1, y + 11, rt);
    int h = (8 * pct + 50) / 100;
    if (h < 1) h = 1;
    static const uint8_t tone[3][3] = {
        {0xC8, GREEN, 0xEE}, {0xE8, YELLOW, 0xFE}, {0xE0, RED, 0xFA}};  // dark, base, light
    const uint8_t *t = tone[pct > 30 ? 0 : pct > 15 ? 1 : 2];
    uint8_t c0 = sn > 38 ? t[0] : sn < -38 ? t[2] : t[1], c2 = sn > 38 ? t[2] : sn < -38 ? t[0] : t[1];
    gfx_vline(x + 2, y + 10 - h, y + 9, c0);
    gfx_vline(x + 3, y + 10 - h, y + 9, t[1]);
    gfx_vline(x + 4, y + 10 - h, y + 9, c2);
    if (charging)
      gfx_line(x + 4, y + 3, x + 2, y + 6, YELLOW), gfx_line(x + 2, y + 6, x + 4, y + 6, YELLOW),
          gfx_line(x + 4, y + 6, x + 2, y + 9, YELLOW);
    return;
  }
  gfx_hline(x + 2, x + 4, y, WHITE);
  gfx_hline(x, x + 6, y + 1, WHITE);
  gfx_hline(x, x + 6, y + 11, WHITE);
  gfx_vline(x, y + 1, y + 11, WHITE);
  gfx_vline(x + 6, y + 1, y + 11, WHITE);
  int h = (8 * pct + 50) / 100;
  if (h < 1) h = 1;
  uint8_t c = pct > 30 ? GREEN : pct > 15 ? YELLOW : RED;
  gfx_fill(x + 2, y + 10 - h, x + 4, y + 9, c);
  if (charging)
    gfx_line(x + 4, y + 3, x + 2, y + 6, YELLOW), gfx_line(x + 2, y + 6, x + 4, y + 6, YELLOW),
        gfx_line(x + 4, y + 6, x + 2, y + 9, YELLOW);
}

static int8_t g_phone_percent = -1;  // from the phone, -1 = unknown
static int16_t g_phone_minutes_left = -1;  // phone battery time left in minutes, -1 = unknown
static bool g_phone_charging;

// Phone battery: a small smartphone (8 x 12), so it never looks like the watch's own battery. The level is
// in the number beside it; a yellow bolt on the screen while charging. Colours in one place:
#define PHONE_BODY BLACK
#define PHONE_EDGE LIGHT_GREY
static void draw_phone_icon(int x, int y, int pct, bool charging) {
  (void)pct;
  gfx_fill(x + 1, y + 1, x + 6, y + 10, PHONE_BODY);
  gfx_hline(x + 1, x + 6, y, PHONE_EDGE);
  gfx_hline(x + 1, x + 6, y + 11, PHONE_EDGE);
  gfx_vline(x, y + 1, y + 10, PHONE_EDGE);
  gfx_vline(x + 7, y + 1, y + 10, PHONE_EDGE);
  gfx_fill(x + 2, y + 2, x + 5, y + 9, 0xDB);  // light blue screen, darker on its right and bottom edges
  gfx_hline(x + 2, x + 5, y + 9, 0xC6);
  gfx_vline(x + 5, y + 3, y + 9, 0xC6);
  if (charging)
    gfx_line(x + 4, y + 3, x + 2, y + 6, YELLOW), gfx_line(x + 2, y + 6, x + 4, y + 6, YELLOW),
        gfx_line(x + 4, y + 6, x + 3, y + 8, YELLOW);
}
static void format_hours_left(char *buf, size_t n, int32_t hours) {
  if (hours < 24)
    snprintf(buf, n, "%dh", (int)hours);
  else
    snprintf(buf, n, "%dd", (int)(hours / 24 > 99 ? 99 : hours / 24));
}
static void format_phone_time_left(char *b, size_t n) {
  if (g_phone_charging)
    snprintf(b, n, "chg");
  else if (g_phone_minutes_left < 0)
    snprintf(b, n, "--");
  else
    format_hours_left(b, n, g_phone_minutes_left / 60);
}
static void format_watch_time_left(char *buf, size_t n);
// one top-left line's number: 0 watch battery, 1 watch time left, 2 phone battery, 3 phone time left
static void top_left_text(int what, char *b, size_t n) {
  if (what == 0)
    snprintf(b, n, "%d", g_watch_battery.charge_percent);
  else if (what == 1)
    format_watch_time_left(b, n);
  else if (what == 2) {
    if (g_phone_percent < 0)
      snprintf(b, n, "--");
    else
      snprintf(b, n, "%d", g_phone_percent);
  } else
    format_phone_time_left(b, n);
}

static void format_watch_time_left(char *buf, size_t n) {
  if (g_watch_battery.is_charging || g_watch_battery.is_plugged) {
    snprintf(buf, n, "chg");
    return;
  }
  int32_t rate = s_battery_log.rate_pct_per_day_x10;
  if (rate <= 0) {
    snprintf(buf, n, "--");
    return;
  }
  format_hours_left(buf, n, (int32_t)g_watch_battery.charge_percent * 240 / rate);
}

// ---------------------------------------------------------------- layout
// The screen is a stack of six pieces: the map block (64 px), the time box (96 px) and four rows (17 px each),
// 228 px in all. Settings choose where the map and the time box go; the rows fill the other places in order.
static int s_block_y = 0, s_box_y = 81, s_row_cap[4] = {66, 179, 196, 212};
static int map_block_height(void);
static int big_map_mode(void);
static int row_kind_shown(int i);
static void compute_layout(void) {
  int kind[6], k = 0;
  for (int i = 0; i < 6; i++) kind[i] = -1;
  kind[g_settings.map_position] = 4;
  int pt = g_settings.time_position;
  while (kind[pt] != -1) pt = (pt + 1) % 6;
  kind[pt] = 5;
  for (int i = 0; i < 6; i++)
    if (kind[i] == -1) kind[i] = k++;
  int y = 0;
  for (int i = 0; i < 6; i++) {
    if (kind[i] == 4) {
      s_block_y = y;
      y += map_block_height();
    } else if (kind[i] == 5) {
      s_box_y = y;
      y += BOX_H;
    } else if (g_settings.big_map && kind[i] == 3)
      s_row_cap[3] = -100;  // the big map takes the 4th row's place
    else if (big_map_mode() == 2 && kind[i] == 2)
      s_row_cap[2] = -100;  // the huge map takes the 3rd row's too
    else {
      s_row_cap[kind[i]] = y + 2;
      y += ROW_H;
    }
  }
  // a row at the very top or bottom sits 1 px nearer the edge, matching the map's 2 px edge padding
  for (int r = 0; r < 4; r++) {
    if (s_row_cap[r] == 2) s_row_cap[r] = 1;
    if (s_row_cap[r] == 228 - ROW_H + 2) s_row_cap[r] += 1;
  }
  g_map_y = s_block_y + MAP_Y;
}

#define TOP_LEFT_WIDTH 46  // width of the top-left items' column (left of the small map)
static void draw_popup_box(int x0, int y0, int x1, int y1);
// The top-left items: battery, line 2 and heart rate, spread down a block bh tall. boxes: on black
// pop-ups, for the true-shape Robinson whose ocean reaches under them.
// The column is narrow, so a time left is cut to 2 characters: 9h, <d (under a day), 1d-9d, 1w-9w
// (whole weeks from 10 days), ch (charging).
static void shorten_top_left(char *b, size_t n) {
  int v = atoi(b), len = strlen(b);
  if (!strcmp(b, "chg"))
    snprintf(b, n, "ch");
  else if (len && b[len - 1] == 'h' && v >= 10)
    snprintf(b, n, "<d");
  else if (len && b[len - 1] == 'd' && v >= 10)
    snprintf(b, n, "%dw", v / 7 > 9 ? 9 : v / 7);
}
static void draw_top_left_at(int bh, bool boxes, int ox, int oy) {
  int step = TL_ROWS == 3 ? (bh - 10) / 3 : (bh - 10) / 2;
  int c0 = s_block_y + (bh - (TL_ROWS - 1) * step - 12) / 2 + 1 + oy;
  const int caps[3] = {c0, c0 + step, c0 + 2 * step};
  static char b0[12], b1[12], b2[12];
  top_left_text(g_settings.top_left_1, b0, sizeof b0);
  top_left_text(g_settings.top_left_2, b1, sizeof b1);
  if (g_settings.top_left_1 == 1 || g_settings.top_left_1 == 3) shorten_top_left(b0, sizeof b0);
  if (g_settings.top_left_2 == 1 || g_settings.top_left_2 == 3) shorten_top_left(b1, sizeof b1);
  HealthValue hr = health_service_peek_current_value(HealthMetricHeartRateBPM);
  if (hr > 0)
    snprintf(b2, sizeof b2, "%d", (int)hr);
  else
    snprintf(b2, sizeof b2, "--");
  // In line with the rows below, from the left edge. A 3-character number (battery 100, heart rate
  // 100+) drops its icon and starts at the edge; a heart rate then shows in red instead.
  const char *bs[3] = {b0, b1, b2};
  bool wide[3];
  for (int i = 0; i < 3; i++) wide[i] = strlen(bs[i]) >= 3;
  int dx = ox, tx[3];
  for (int i = 0; i < 3; i++) tx[i] = wide[i] ? 2 + dx : 13 + dx;
  if (boxes)
    for (int i = 0; i < TL_ROWS; i++)
      draw_popup_box(dx, caps[i] - 2, tx[i] + gfx_text_width_q(FONT_ROW, bs[i]) / 4 + 2, caps[i] + 12);
  if (!wide[0]) {
    if (g_settings.top_left_1 >= 2)
      draw_phone_icon(3 + dx, caps[0], g_phone_percent, g_phone_charging);
    else
      draw_battery_icon(3 + dx, caps[0], g_watch_battery.charge_percent, g_watch_battery.is_charging);
  }
  gfx_text(FONT_ROW, tx[0] * 4, caps[0], b0, WHITE);
  // line 2: a battery level gets the battery icon; a time left keeps the Bluetooth icon (hidden while disconnected)
  if (!wide[1]) {
    if (g_settings.top_left_2 == 0)
      draw_battery_icon(3 + dx, caps[1], g_watch_battery.charge_percent, g_watch_battery.is_charging);
    else if (g_settings.top_left_2 == 2)
      draw_phone_icon(3 + dx, caps[1], g_phone_percent, g_phone_charging);
    else if (g_phone_connected)
      gfx_icon(IC_BT, 3 + dx, caps[1]);
  }
  gfx_text(FONT_ROW, tx[1] * 4, caps[1], b1, WHITE);
  if (TL_ROWS < 3) return;
  if (!wide[2]) gfx_icon(IC_HEART, 2 + dx, caps[2] + 1);
  gfx_text(FONT_ROW, tx[2] * 4, caps[2], b2, wide[2] ? RED : WHITE);
}
// Over the map (true-shape Robinson) they follow the pop-up look: black boxes, or text with an outline.
static void draw_top_left_in(int bh, bool over_map) {
  if (over_map && g_settings.popup_style) {  // always white with a black outline (their icons are white)
    g_gfx_force = BLACK;
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++)
        if (dx || dy) draw_top_left_at(bh, false, dx, dy);
    g_gfx_force = -1;
  }
  draw_top_left_at(bh, over_map && !g_settings.popup_style, 0, 0);
}
static void draw_top_left(void) { draw_top_left_in(MAP_H + MAP_Y + 1, false); }

static const char *const DAYS[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *const MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                     "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
// The temperature to show, in tenths of a degree C (feels-like when that's picked and known), or INT16_MIN.
static int16_t shown_temperature_x10(void) {
  return g_settings.show_feels_like && g_place.feels_like_x10 != INT16_MIN ? g_place.feels_like_x10
                                                                           : g_place.temperature_x10;
}
static int wind_icon(void) {  // calm to strong; unknown shows the light breeze
  int w = g_place.wind;
  return IC_WIND0 + (w < 0 ? 1 : w < 6 ? 0 : w < 20 ? 1 : w < 39 ? 2 : 3);
}
static void format_sleep(char *b, size_t n, int32_t secs) {
  if (secs > 0)
    snprintf(b, n, "%dh%02d", (int)(secs / 3600), (int)(secs % 3600 / 60));
  else
    snprintf(b, n, "-h--");
}
static struct {
  int32_t steps, steps_avg, sleep, sleep_avg;
  time_t at;
  bool dirty;
} g_health = {.dirty = true};
// 0 small map; 1 big; 2 huge Robinson; 3 big Robinson at its true shape, on the right (flat maps use 1 instead)
static int big_map_mode(void) {
  return g_settings.map_projection && g_settings.big_map >= 2 ? g_settings.big_map : g_settings.big_map ? 1 : 0;
}
#define TRUE_SHAPE_MAP_WIDTH             \
  ((BIG_MAP_HEIGHT - 2) * SCREEN_WIDTH / \
   (BIG_MAP_HEIGHT + ROW_H - 2))  // width of the true-shape map: the huge map's shape at the big map's height
static int map_block_height(void) {
  int m = big_map_mode();
  return m == 2 ? BIG_MAP_HEIGHT + ROW_H : m ? BIG_MAP_HEIGHT : MAP_Y + MAP_H + 1;
}
static void map_draw_big(int y) {
  map_draw(&g_astro, g_place.known, g_place.latitude_e4 / 1e4, g_place.longitude_e4 / 1e4);  // fills the cache
  bool mark = g_place.known && g_settings.cross;
  if (big_map_mode() == 2) {
    int sx0, sw = map_row_span(MAP_H / 2, &sx0);  // the outline's widest row (the equator)
    map_draw_scaled_crop(
        0, y, SCREEN_WIDTH, map_block_height() - 2, sx0, sw, &g_astro, mark, g_place.latitude_e4 / 1e4,
        g_place.longitude_e4 / 1e4);
  } else if (big_map_mode() == 3) {
    int sx0, sw = map_row_span(MAP_H / 2, &sx0);
    gfx_fill(
        0, y, SCREEN_WIDTH - TRUE_SHAPE_MAP_WIDTH - 1, y + BIG_MAP_HEIGHT - 3,
        BLACK);  // open ocean on the left for pop-ups
    map_draw_scaled_crop(
        SCREEN_WIDTH - TRUE_SHAPE_MAP_WIDTH, y, TRUE_SHAPE_MAP_WIDTH, BIG_MAP_HEIGHT - 2, sx0, sw, &g_astro, mark,
        g_place.latitude_e4 / 1e4, g_place.longitude_e4 / 1e4);
  } else
    map_draw_scaled(
        0, y, SCREEN_WIDTH, BIG_MAP_HEIGHT - 2, &g_astro, mark, g_place.latitude_e4 / 1e4, g_place.longitude_e4 / 1e4);
}

enum {
  ROW_EMPTY,
  ROW_SUN,
  ROW_WEATHER,
  ROW_TIDE,
  ROW_HEALTH,
  ROW_LAST_WEEK,
  ROW_THIS_WEEK,
  ROW_NEXT_WEEK,
  ROW_STATUS,
  ROW_WXGRAPH,
  ROW_WXGRAPH2,
  ROW_CUSTOM1,
  ROW_CUSTOM2,
  ROW_CUSTOM3,
  ROW_CUSTOM4,
  ROW_N
};  // WXGRAPH2 takes its slot and the one below
enum { WROW_CITY = 20, WROW_CITIES1, WROW_CITIES2, WROW_DST };  // extra rows only the world time screen offers
// What row i shows. With a big or huge map the top-left battery, Bluetooth and heart rate have no room,
// so unless a row already shows them, the lowest row becomes the status row (setting, on by default).
// The status row has the highest priority: if you picked it for a row the map has taken, it moves to
// the lowest row still showing instead of disappearing.
static int row_kind_shown(int i) {
  int last = -1;
  bool lost = false;
  for (int j = 0; j < 4; j++) {
    if (s_row_cap[j] < 0) {
      if (g_settings.rows[j] == ROW_STATUS) lost = true;
      continue;
    }
    if (g_settings.rows[j] == ROW_STATUS) return g_settings.rows[i];
    if (last < 0 || s_row_cap[j] > s_row_cap[last]) last = j;
  }
  bool want = lost || (g_settings.big_map && g_settings.big_status &&
                       big_map_mode() != 3);  // the true-shape Robinson keeps the top-left items
  return want && i == last ? ROW_STATUS : g_settings.rows[i];
}
static bool s_weeks_shown;  // swipe-up calendar showing
static AppTimer *s_weeks_timer;

static int second_offset(time_t now) {
  return (g_settings.second_change_at && now >= g_settings.second_change_at) ? g_settings.second_offset_later
                                                                             : g_settings.second_offset_now;
}

// Countdown for the middle of the sun row: "DAY" and the time to sunset while the sun is up, "NGT" and the
// time to sunrise while it's down. As 8h12, so it can't be read as a clock time.
static bool is_night_here(time_t now);
static void sun_countdown(time_t now, char *lb, char *val) {
  strcpy(lb, "DAY");
  strcpy(val, "-h--");
  if (!g_place.known) return;
  double lat = g_place.latitude_e4 / 1e4, lon = g_place.longitude_e4 / 1e4;
  time_t best = 0;
  bool up = false;
  for (int d = -1; d <= 2; d++) {  // the next sunrise or sunset, over a few days
    struct tm noon = *localtime(&now);
    noon.tm_mday += d;
    noon.tm_hour = 12;
    noon.tm_min = 0;
    noon.tm_sec = 0;
    time_t r, s;
    if (!astro_sun_events(mktime(&noon), lat, lon, &r, &s)) continue;
    if (r > now && (!best || r < best)) {
      best = r;
      up = false;
    }
    if (s > now && (!best || s < best)) {
      best = s;
      up = true;
    }
  }
  if (!best) {
    if (is_night_here(now)) strcpy(lb, "NGT");
    return;
  }  // polar day or night
  if (!up) strcpy(lb, "NGT");
  int m = (int)((best - now + 59) / 60);
  snprintf(val, 8, "%dh%02d", m / 60, m % 60);
}

static void draw_sun_row(int cap) {
  static char sr[8], ss[8], ut[8];
  time_t now = time(NULL);
  bool ok = false;
  if (g_place.known) {
    struct tm *lt = localtime(&now);
    struct tm noon = *lt;
    noon.tm_hour = 12;
    noon.tm_min = 0;
    noon.tm_sec = 0;
    time_t ln = mktime(&noon);
    time_t rise, set;
    if (astro_sun_events(ln, g_place.latitude_e4 / 1e4, g_place.longitude_e4 / 1e4, &rise, &set)) {
      format_clock(sr, sizeof sr, rise, false);
      format_clock(ss, sizeof ss, set, false);
      ok = true;
    }
  }
  if (!ok) {
    strcpy(sr, "--:--");
    strcpy(ss, "--:--");
  }
  time_t u = now + second_offset(now) * 60;
  struct tm *g = gmtime(&u);
  format_minute_of_day(ut, sizeof ut, g->tm_hour * 60 + g->tm_min);
  PartGroup mid = {.p = {ICON(IC_GLOBE), TEXT(FONT_ROW, ut)}, .n = 2};
  if (g_settings.sun_row_middle) {
    static char lb[4];
    sun_countdown(now, lb, ut);
    mid = (PartGroup){.p = {TEXT(FONT_SMALL, lb), TEXT(FONT_ROW, ut)}, .n = 2};
  }
  PartGroup it[3] = {
      {.p = {ICON(IC_SUN_UP), TEXT(FONT_ROW, sr)}, .n = 2},
      mid,
      {.p = {ICON(IC_SUN_DOWN), TEXT(FONT_ROW, ss)}, .n = 2},
  };
  draw_row(cap, it, 3);
}

// The time and date box at y (its white background is drawn first). tm is the time to show,
// local for the face, a city's for the world time screen.
static void draw_date_row(int y, const struct tm *tm);  // see the date row section below
static void draw_time_box_tm(int y, struct tm *tm) {
  char t[8];
  int h = tm->tm_hour;
  if (g_settings.clock24)
    snprintf(t, sizeof t, "%02d:%02d", h, tm->tm_min);
  else
    snprintf(
        t, sizeof t, "%c%d:%02d", (h % 12 ? h % 12 : 12) < 10 ? '!' : '1', (h % 12 ? h % 12 : 12) % 10, tm->tm_min);
  int right = gfx_text_ink_right(FONT_TIME, "88:88");
  gfx_text(FONT_TIME, (195 - right) * 4, y + BOX_TIME_Y, t, BLACK);
  if (!g_settings.clock24)
    gfx_text(FONT_ROW, 4 * 4, y + BOX_TIME_Y + 1, h < 12 ? "AM" : "PM", BLACK);  // the same size as the rows' text
  draw_date_row(y, tm);
}
static void draw_time_box(void) {
  time_t now = time(NULL);
  draw_time_box_tm(s_box_y, localtime(&now));
}
// the box's white background with 4 px rounded corners and the line above the date, in the frame buffer
static void draw_time_box_background(int y) {
  gfx_fill(0, y + 1, SCREEN_WIDTH - 1, y + BOX_H - 2, WHITE);
  static const uint8_t cut[4] = {3, 1, 1, 0};  // pixels cut from each corner row (radius 4)
  for (int r = 0; r < 4; r++)
    for (int k = 0; k < cut[r]; k++) {
      gfx_pixel(k, y + 1 + r, BLACK);
      gfx_pixel(SCREEN_WIDTH - 1 - k, y + 1 + r, BLACK);
      gfx_pixel(k, y + BOX_H - 2 - r, BLACK);
      gfx_pixel(SCREEN_WIDTH - 1 - k, y + BOX_H - 2 - r, BLACK);
    }
  gfx_hline(0, SCREEN_WIDTH - 1, y + BOX_LINE_Y, BLACK);
}

// Time box colour. The box is drawn black on white; this repaints its greys as a mix of the chosen ink and
// paper, leaving coloured pixels and the black corners alone.
static const uint8_t PAPERS[8] = {0xFF, 0xFE, 0xF9, 0xDE, 0xE9, 0xDB, 0xEA, 0xC0};  // the time box colours
static const uint8_t INKS[8] = {0, 0xC0, 0xFF, 0xD5, 0xF0, 0xC3, 0xC4, 0xF8};  // 0 = automatic
static uint8_t time_box_paper(void) {
  uint8_t p = PAPERS[g_settings.time_box_colour & 7];
  if (g_settings.time_box_follows_sun && g_place.known) {
    double lat = g_place.latitude_e4 / 1e4, lon = g_place.longitude_e4 / 1e4;
    double alt = a_asin(
        a_sin(lat) * a_sin(g_astro.sun_dec) + a_cos(lat) * a_cos(g_astro.sun_dec) * a_cos(lon - g_astro.sun_lon));
    if (alt <= -4)
      p = 0xC0;
    else if (alt <= 6)
      p = 0xFE;  // night, then golden hour
  }
  return p;
}
// Repaints the greys in a rectangle as a mix of ink (for white) and paper (for black); colours stay as drawn.
// skip: a rectangle left alone (x0, y0, x1, y1), or NULL.
static void recolour_greys(
    int x0, int y0, int x1, int y1, uint8_t paper, uint8_t ink, const int *skip, const int *skip2) {
  for (int yy = y0; yy <= y1; yy++)
    for (int x = x0; x <= x1; x++) {
      if (skip && x >= skip[0] && x <= skip[2] && yy >= skip[1] && yy <= skip[3]) continue;
      if (skip2 && x >= skip2[0] && x <= skip2[2] && yy >= skip2[1] && yy <= skip2[3]) continue;
      uint8_t c = gfx_get(x, yy), lv = c & 3;
      if (((c >> 4) & 3) != lv || ((c >> 2) & 3) != lv) continue;  // a colour: leave it
      uint8_t o = 0xC0;
      for (int sh = 0; sh <= 4; sh += 2) {
        int a = (paper >> sh) & 3, b = (ink >> sh) & 3;
        o |= (uint8_t)((a * 3 + (b - a) * lv + 1) / 3) << sh;
      }
      gfx_pixel(x, yy, o);
    }
}
static bool is_light_colour(uint8_t c) { return ((c >> 4) & 3) + ((c >> 2) & 3) + (c & 3) >= 5; }
static void recolour_time_box(int y) {
  uint8_t paper = time_box_paper();
  uint8_t ink = INKS[g_settings.time_box_ink & 7];
  if (!ink || ink == paper) ink = paper == 0xC0 ? 0xFF : 0xC0;  // auto, or a text colour that would vanish on this box
  if (paper == 0xFF && ink == 0xC0) return;  // black on white: as drawn
  static const uint8_t cut[4] = {3, 1, 1, 0};
  for (int yy = y + 1; yy <= y + BOX_H - 2; yy++) {
    int e = yy - (y + 1) < 4 ? cut[yy - (y + 1)] : y + BOX_H - 2 - yy < 4 ? cut[y + BOX_H - 2 - yy] : 0;
    recolour_greys(
        e, yy, SCREEN_WIDTH - 1 - e, yy, ink, paper, NULL,
        NULL);  // the box is drawn black on white, so ink and paper swap
  }
}
// The rows and the top left: drawn white on black, then repainted in the chosen colours (setting FACE_COL).
static void recolour_face(const int *map) {
  if (!g_settings.face_colour && !g_settings.face_ink) return;
  uint8_t paper = g_settings.face_colour == 1 ? time_box_paper()
                  : g_settings.face_colour    ? PAPERS[(g_settings.face_colour - 2) & 7]
                                              : 0xC0;
  uint8_t ink = INKS[g_settings.face_ink & 7];
  if (!ink || ink == paper) ink = is_light_colour(paper) ? 0xC0 : 0xFF;
  int box[4] = {0, s_box_y, SCREEN_WIDTH - 1, s_box_y + BOX_H - 1};
  if (!is_light_colour(paper)) {
    recolour_greys(0, 0, SCREEN_WIDTH - 1, 227, paper, ink, map, box);
    return;
  }
  // On a light background, pale coloured pixels (the sun icons, peach and yellow) would fade into it, so
  // the black next to them becomes an outline in the text colour. Rows are read before they're repainted.
  static uint8_t prev[SCREEN_WIDTH], cur[SCREEN_WIDTH], next[SCREEN_WIDTH];
  for (int x = 0; x < SCREEN_WIDTH; x++) {
    prev[x] = BLACK;
    cur[x] = gfx_get(x, 0);
  }
#define PALE(c) (((((c) >> 4) & 3) != ((c) & 3) || (((c) >> 2) & 3) != ((c) & 3)) && is_light_colour(c))
  for (int y = 0; y <= 227; y++) {
    for (int x = 0; x < SCREEN_WIDTH; x++) next[x] = y < 227 ? gfx_get(x, y + 1) : BLACK;
    recolour_greys(0, y, SCREEN_WIDTH - 1, y, paper, ink, map, box);
    for (int x = 0; x < SCREEN_WIDTH; x++) {
      if (cur[x] != BLACK) continue;
      if ((x >= map[0] && x <= map[2] && y >= map[1] && y <= map[3]) || (y >= box[1] && y <= box[3])) continue;
      if ((x > 0 && PALE(cur[x - 1])) || (x < SCREEN_WIDTH - 1 && PALE(cur[x + 1])) || PALE(prev[x]) || PALE(next[x]))
        gfx_pixel(x, y, ink);
    }
    memcpy(prev, cur, SCREEN_WIDTH);
    memcpy(cur, next, SCREEN_WIDTH);
  }
#undef PALE
}

static bool is_night_here(time_t now) {
  if (!g_place.known) return false;
  double up =
      a_sin(g_place.latitude_e4 / 1e4) * a_sin(g_astro.sun_dec) +
      a_cos(g_place.latitude_e4 / 1e4) * a_cos(g_astro.sun_dec) * a_cos(g_place.longitude_e4 / 1e4 - g_astro.sun_lon);
  return up < -0.0145;
}

static int weather_icon(void) {
  bool night = is_night_here(time(NULL));
  switch (g_place.conditions) {
  case 0: return night ? IC_WX_NIGHT : IC_WX_SUN;
  case 1: return night ? IC_WX_PARTLY_NIGHT : IC_WX_PARTLY;
  case 2: return IC_WX_CLOUDY;
  case 3: return IC_WX_RAIN;
  case 4: return IC_WX_HEAVY_RAIN;
  case 5: return IC_WX_SNOW;
  case 6: return IC_WX_HEAVY_SNOW;
  case 7: return IC_WX_SLEET;
  default: return IC_WX_UNKNOWN;
  }
}

static bool compass_has_heading(void);
static int compass_heading(void);
static void wind_arrow(int x, int cap, int from_deg, uint8_t c) {
  // While the small compass shows, the arrows turn with the watch and point the real way.
  if (s_compass_on && compass_has_heading()) from_deg = (from_deg - compass_heading() + 720) % 360;
  // points the way the wind blows (from + 180), snapped to 8 directions and drawn from mirror-symmetric
  // 9x9 sprites (a rotated line arrow rasterises lopsided)
  static const uint16_t up[9] = {0x010, 0x038, 0x054, 0x092, 0x010, 0x010, 0x010, 0x010, 0x010};
  static const uint16_t ne[9] = {0x00F, 0x003, 0x005, 0x009, 0x010, 0x020, 0x040, 0x080, 0x100};
  int s = ((((from_deg + 180) % 360) + 22) / 45) % 8;
  const uint16_t *m = (s & 1) ? ne : up;
  int turns = s / 2, x0 = x, y0 = cap + (ROW_CAP_HEIGHT - 9) / 2;
  for (int yy = 0; yy < 9; yy++)
    for (int xx = 0; xx < 9; xx++) {
      if (!((m[yy] >> (8 - xx)) & 1)) continue;
      int px = xx, py = yy;
      for (int t = 0; t < turns; t++) {
        int tmp = px;
        px = 8 - py;
        py = tmp;
      }  // quarter turn clockwise
      gfx_pixel(x0 + px, y0 + py, c);
    }
}

// temperatures arrive in tenths of °C, the hourly graph in half °C (so whole °F come back exactly); wind in km/h
static int round_div10(int v) { return (v >= 0 ? v + 5 : v - 5) / 10; }
static bool uses_fahrenheit(void) {
  return g_settings.temp_unit ? g_settings.temp_unit == 2 : g_settings.units;
}  // temperatures in °F
static int shown_degrees(int t10) { return uses_fahrenheit() ? round_div10(t10 * 9 / 5 + 320) : round_div10(t10); }
static int shown_degrees_from_half(int c2) {
  return uses_fahrenheit() ? round_div10(c2 * 9 + 320) : round_div10(c2 * 5);
}
static int wind_unit_shown(void) {
  return g_settings.wind_unit ? g_settings.wind_unit : g_settings.units ? 2 : 1;
}  // 1 km/h, 2 mph, 3 knots, 4 m/s
static int shown_wind_speed(int kmh) {
  int u = wind_unit_shown();
  return u == 2   ? (kmh * 100000 + 80467) / 160934
         : u == 3 ? (kmh * 1000 + 926) / 1852
         : u == 4 ? (kmh * 10 + 18) / 36
                  : kmh;
}
static const char *wind_unit_name(void) {
  static const char *const N[] = {"", "km/h", "mph", "kn", "m/s"};
  return N[wind_unit_shown()];
}

// Rain likely soon: 50 % or more in any of the next three hours of the hourly forecast.
static bool rain_is_soon(void) {
#if __has_include("test_rain.h")
  return true;  // emulator test builds only
#endif
  if (!g_forecast.start) return false;
  int i0 = (int)((time(NULL) - g_forecast.start) / 3600);
  for (int i = i0; i < i0 + 3; i++)
    if (i >= 0 && i < 48 && g_forecast.rain[i] != 255 && g_forecast.rain[i] >= 50) return true;
  return false;
}

static void draw_weather_row(int cap) {
  static char tb[10], uvb[8], wb[8], rb[8];
  time_t now = time(NULL);
  bool stale = !g_place.weather_at || now - g_place.weather_at > 3 * 3600;
  uint8_t col = stale ? LIGHT_GREY : WHITE;
  uint8_t icol = stale ? LIGHT_GREY : 0;
  int16_t t10 = shown_temperature_x10();
  bool gl = g_settings.grey_labels;  // "Grey labels": the degree sign, UV, % and the small icons in grey
  if (t10 == INT16_MIN)
    strcpy(tb, gl ? "--" : "--°");
  else
    snprintf(tb, sizeof tb, gl ? "%d" : "%d°", shown_degrees(t10));
  if (g_place.uv >= 0)
    snprintf(uvb, sizeof uvb, "%d", g_place.uv);
  else
    strcpy(uvb, "-");
  if (g_place.wind >= 0)
    snprintf(wb, sizeof wb, "%d", shown_wind_speed(g_place.wind));
  else
    strcpy(wb, "--");
  if (g_place.rain >= 0)
    snprintf(rb, sizeof rb, gl ? "%d" : "%d%%", g_place.rain);
  else
    strcpy(rb, gl ? "--" : "--%");
  uint8_t lc = gl ? LIGHT_GREY : col, li = gl ? LIGHT_GREY : icol;
  bool arrow = g_place.wind_from >= 0 && g_place.wind >= 1;
  PartGroup it[4];
  // feels-like has no label (the setting says which it is); if the row is too wide the arrow goes
  for (int pass = 0; pass < 2; pass++) {
    int k = 0;
    it[0] = (PartGroup){.p = {ICONC(weather_icon(), icol), TEXTC(FONT_ROW, tb, col)}, .n = 2};
    if (gl) it[0].p[it[0].n++] = TEXTC(FONT_ROW, "°", lc);
    it[1] = (PartGroup){.p = {TEXTC(FONT_SMALL, "UV", lc), TEXTC(FONT_ROW, uvb, col)}, .n = 2};
    it[2] = (PartGroup){.p = {ICONC(wind_icon(), li), TEXTC(FONT_ROW, wb, col)}, .n = 2};
    if (arrow) it[2].p[it[2].n++] = SPACE(10);
    it[3] = (PartGroup){
        .p =
            {ICONC(
                 IC_UMBRELLA, stale            ? icol
                              : rain_is_soon() ? 0xDB
                                               : icol),
             TEXTC(FONT_ROW, rb, col)},
        .n = 2};
    if (gl) it[3].p[it[3].n++] = TEXTC(FONT_ROW, "%", lc);
    int sum = 0;
    for (k = 0; k < 4; k++) sum += group_width_q(&it[k]);
    if (sum + 3 * 4 * 4 <= (EDGE_RIGHT - EDGE_LEFT) * 4) break;  // keep at least 4 px between items
    arrow = false;
  }
  // draw, remembering where the wind item lands so the arrow can follow its number
  int sum = 0;
  for (int i = 0; i < 4; i++) sum += group_width_q(&it[i]);
  int gap = ((EDGE_RIGHT - EDGE_LEFT) * 4 - sum) / 3, x = EDGE_LEFT * 4;
  for (int i = 0; i < 4; i++) {
    int end = draw_group(x, cap, &it[i]);
    if (i == 2 && arrow) wind_arrow((end >> 2) - 9, cap, g_place.wind_from, col);
    x += group_width_q(&it[i]) + gap;
  }
}

// Mini tide chart: 24 hours starting 2 hours before the last high or low, so you see the water turn.
// It jumps forward when the next high or low passes. Ticks every 6 hours by the clock, white line = now.
#define TIDE_LEAD (2 * 3600)
#define TIDE_SPAN (24 * 3600)
static int tide_height_at(int i) {
  if (g_tide_heights_cm[i] != INT16_MIN) return g_tide_heights_cm[i];
  return ((g_place.tide_is_high >> i) & 1) ? 100 : 0;  // no heights yet: a plain wave
}
static int tide_level_at(time_t t) {  // cm, half-cosine between extremes
  int n = g_place.tide_count;
  if (t <= g_place.tide_times[0]) return tide_height_at(0);
  for (int i = 0; i + 1 < n; i++) {
    time_t t0 = g_place.tide_times[i], t1 = g_place.tide_times[i + 1];
    if (t > t1 || t1 <= t0) continue;
    int32_t ang = (int32_t)((int64_t)(t - t0) * (TRIG_MAX_ANGLE / 2) / (t1 - t0));
    int h0 = tide_height_at(i), h1 = tide_height_at(i + 1);
    return h0 + (int)((int64_t)(h1 - h0) * (TRIG_MAX_RATIO - cos_lookup(ang)) / (2 * TRIG_MAX_RATIO));
  }
  return tide_height_at(n - 1);
}
// ---------------------------------------------------------------- dates: Easter, a few holidays, your countdown
static void easter(int y, int *mon, int *day) {  // Western Easter Sunday (Anonymous Gregorian algorithm); mon 1-12
  int a = y % 19, b = y / 100, c = y % 100, d = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3;
  int h = (19 * a + b - d - g + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7,
      m = (a + 11 * h + 22 * l) / 451;
  *mon = (h + l - 7 * m + 114) / 31;
  *day = (h + l - 7 * m + 114) % 31 + 1;
}
static time_t day_noon(int y, int mon, int d) {  // local noon on that day
  struct tm t = {.tm_year = y - 1900, .tm_mon = mon - 1, .tm_mday = d, .tm_hour = 12};
  return mktime(&t);
}
// Public holidays for where the watch is, from the phone (holidays.js), kept on the watch so they last
// while the phone is away. Between from and until (yyyymmdd) the list is the whole truth: a day not in it
// isn't a holiday. Outside that range, or with no list, the four below are used.
typedef struct {
  uint32_t from, until;
  uint8_t n;
  struct {
    uint8_t y, m, d;
    char name[9];
  } e[20];
} HolList;
static HolList s_holidays;
void holidays_receive(
    const uint8_t *b,
    int len) {  // the HOLS message: from, until (u32 little-endian), n, then n x (y-2000, m, d, 8-letter name)
  memset(&s_holidays, 0, sizeof s_holidays);
  if (len >= 9) {
    s_holidays.from = b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24;
    s_holidays.until = b[4] | b[5] << 8 | b[6] << 16 | (uint32_t)b[7] << 24;
    int n = b[8];
    if (n > 20) n = 20;
    if (len < 9 + n * 11) n = (len - 9) / 11;
    for (int k = 0; k < n; k++) {
      const uint8_t *e = b + 9 + k * 11;
      s_holidays.e[k].y = e[0];
      s_holidays.e[k].m = e[1];
      s_holidays.e[k].d = e[2];
      memcpy(s_holidays.e[k].name, e + 3, 8);
      s_holidays.e[k].name[8] = 0;
    }
    s_holidays.n = n;
  }
  persist_write_data(SAVED_HOLIDAYS, &s_holidays, sizeof s_holidays);
}
// Readings from Pebble plugins (and the user's Pebble favourites), as the phone sends them: item ids from
// FIRST_PLUGIN_ITEM up are picked in settings like any other item; the phone keeps which plugin each one means.
#define FIRST_PLUGIN_ITEM 200
#define PLUGIN_ITEMS_END 245
#define MAX_READINGS 12
typedef struct {
  uint8_t id;
  char lab[6];
  char txt[12];
} PluginReading;
static PluginReading s_readings[MAX_READINGS];
static void readings_receive(const uint8_t *b, int len) {  // n x 19 bytes: id, label (5 bytes), text (11 bytes), 0s
  memset(s_readings, 0, sizeof s_readings);
  for (int k = 0; k < MAX_READINGS && (k + 1) * 19 <= len; k++) {
    const uint8_t *e = b + k * 19;
    s_readings[k].id = e[0];
    memcpy(s_readings[k].lab, e + 1, 5);
    memcpy(s_readings[k].txt, e + 6, 11);
  }
  persist_write_data(SAVED_READINGS, s_readings, sizeof s_readings);
}
// Which holiday falls on this day: 0 none, else its short name. Day of the year is enough for the fixed ones.
static const char *holiday_name_on(int y, int mon, int d) {
  uint32_t v = (uint32_t)(y * 10000 + mon * 100 + d);
  if (s_holidays.from && v >= s_holidays.from && v <= s_holidays.until) {
    for (int k = 0; k < s_holidays.n; k++)
      if (s_holidays.e[k].y + 2000 == y && s_holidays.e[k].m == mon && s_holidays.e[k].d == d)
        return s_holidays.e[k].name;
    return NULL;
  }
  if (mon == 1 && d == 1) return "NEW YR";
  if (mon == 12 && d == 25) return "XMAS";
  int em, ed;
  easter(y, &em, &ed);
  time_t e = day_noon(y, em, ed), t = day_noon(y, mon, d);
  int k = (int)((t - e + (t > e ? 43200 : -43200)) / 86400);
  if (k == 0) return "EASTER";
  if (k == -2) return "GOOD FRI";
  return NULL;
}
static bool countdown_on(int y, int mon, int d) {
  return g_settings.countdown_date && g_settings.countdown_date == y * 10000 + mon * 100 + d;
}
// The next holiday from today (today included): its name and the day.
static const char *next_holiday(time_t *when) {
  time_t now = time(NULL);
  struct tm d = *localtime(&now);
  now = day_noon(
      d.tm_year + 1900, d.tm_mon + 1, d.tm_mday);  // from noon, so a 23-hour day can't skip a date (Easter can be one)
  for (int k = 0; k < 370; k++) {
    time_t t = now + (time_t)k * 86400;
    struct tm *q = localtime(&t);
    const char *h = holiday_name_on(q->tm_year + 1900, q->tm_mon + 1, q->tm_mday);
    if (h) {
      *when = t;
      return h;
    }
  }
  return NULL;
}

// ---------------------------------------------------------------- extras: formatting shared by rows and views
static bool extras_are_fresh(void) { return g_extras.t && time(NULL) - g_extras.t < 6 * 3600; }
static void format_height(
    char *b, size_t n, int cm) {  // "1.2m" or "3.9ft"; the sign by hand, because -40 / 100 is just 0
  if (cm == INT16_MIN) {
    snprintf(b, n, "--");
    return;
  }
  int t =
      g_settings.units ? (abs(cm) * 1000 + 1524) / 3048 : (abs(cm) + 5) / 10;  // tenths of a foot or a metre, rounded
  snprintf(b, n, "%s%d.%d%s", cm < 0 && t ? "-" : "", t / 10, t % 10, g_settings.units ? "ft" : "m");
}
static int pressure_trend(void) {
  return g_extras.pressure_change_x10 == INT16_MIN ? 0
         : g_extras.pressure_change_x10 >= 10      ? 1
         : g_extras.pressure_change_x10 <= -10     ? -1
                                                   : 0;
}  // 1 hPa or more in 3 h
static int pressure_unit(void) {
  return g_settings.pressure_unit ? g_settings.pressure_unit : g_settings.units ? 2 : 1;
}  // 1 hPa, 2 inHg, 3 mmHg, 4 kPa
static void format_pressure(char *b, size_t n, bool unit) {  // "1013" hPa, or "29.92" inHg; in rows + rising, - falling
  if (g_extras.pressure_x10 == INT16_MIN || !extras_are_fresh()) {
    snprintf(b, n, "--");
    return;
  }
  const char *tr = unit ? "" : pressure_trend() > 0 ? "+" : pressure_trend() < 0 ? "-" : "";
  int pu = pressure_unit();
  if (pu == 2) {
    int h = (g_extras.pressure_x10 * 2953 + 5000) / 10000;
    snprintf(b, n, "%d.%02d%s%s", h / 100, h % 100, unit ? " inHg" : "", tr);
  } else if (pu == 3)
    snprintf(b, n, "%d%s%s", (int)((g_extras.pressure_x10 * 750 + 5000) / 10000), unit ? " mmHg" : "", tr);
  else if (pu == 4) {
    int k = (g_extras.pressure_x10 + 50) / 100;
    snprintf(b, n, "%d.%d%s%s", k / 10, k % 10, unit ? " kPa" : "", tr);
  } else
    snprintf(b, n, "%d%s%s", (g_extras.pressure_x10 + 5) / 10, unit ? " hPa" : "", tr);
}
// When rain starts or stops: lab is RAIN (starts in ...) or DRY (stops in ...).
static const char *format_rain_in(char *b, size_t n) {
  time_t now = time(NULL);
  if (!extras_are_fresh() || now - g_extras.t > 2 * 3600 || g_extras.rain_at < 0) {
    snprintf(b, n, "--");
    return "RAIN";
  }  // a six-hour forecast dates quickly
  if (!g_extras.rain_at) {
    snprintf(b, n, "none");
    return "RAIN";
  }
  int m;
  const char *lab = "RAIN";
  if (g_extras.rain_at > now)
    m = (g_extras.rain_at - now + 59) / 60;
  else if (g_extras.rain_end > now) {
    m = (g_extras.rain_end - now + 59) / 60;
    lab = "DRY";
  } else if (!g_extras.rain_end) {
    snprintf(b, n, "now");
    return "RAIN";
  } else {
    snprintf(b, n, "none");
    return "RAIN";
  }
  if (m < 60)
    snprintf(b, n, "%dm", m);
  else
    snprintf(b, n, "%dh%02d", m / 60, m % 60);
  return lab;
}
static const char *air_quality_word(int a) {
  return a <= 50    ? "good"
         : a <= 100 ? "moderate"
         : a <= 150 ? "poor"
         : a <= 200 ? "unhealthy"
         : a <= 300 ? "very bad"
                    : "hazardous";
}
static bool tide_rising(time_t now) {
  for (int i = 0; i < g_place.tide_count; i++)
    if (g_place.tide_times[i] >= now) return (g_place.tide_is_high >> i) & 1;
  return true;
}
static bool tide_heights_known(void) {
  for (int i = 0; i < g_place.tide_count; i++)
    if (g_tide_heights_cm[i] != INT16_MIN) return true;
  return false;
}

static void draw_tide_graph(int x0, int x1, int cap, uint8_t col) {
  int w = x1 - x0;
  if (w < 16 || g_place.tide_count < 2) return;
  time_t now = time(NULL);
  int p = -1;
  for (int i = 0; i < g_place.tide_count; i++)
    if (g_place.tide_times[i] <= now) p = i;
  time_t ts = (p >= 0 ? g_place.tide_times[p] : now) - TIDE_LEAD;
  int top = cap, bot = cap + ROW_CAP_HEIGHT - 2;  // axis on bot + 1
  int lo = INT32_MAX, hi = INT32_MIN;
  for (int x = 0; x <= w; x++) {
    int v = tide_level_at(ts + (time_t)((int64_t)x * TIDE_SPAN / w));
    if (v < lo) lo = v;
    if (v > hi) hi = v;
  }
  if (hi - lo < 10) hi = lo + 10;
  int prev = -1;
  for (int x = 0; x <= w; x++) {
    int v = tide_level_at(ts + (time_t)((int64_t)x * TIDE_SPAN / w));
    int y = bot - (v - lo) * (bot - top) / (hi - lo);
    if (y < bot) gfx_vline(x0 + x, y + 1, bot, g_place.tide_stale ? DARK_GREY : 0xC1 /* (0,0,85) */);
    if (prev >= 0)
      gfx_line(x0 + x - 1, prev, x0 + x, y, col);
    else
      gfx_pixel(x0 + x, y, col);
    prev = y;
  }
  gfx_hline(x0, x1, bot + 1, LIGHT_GREY);
  struct tm *lt = localtime(&ts);
  int32_t first = (6 - lt->tm_hour % 6) * 3600 - lt->tm_min * 60 - lt->tm_sec;
  if (first >= 6 * 3600) first -= 6 * 3600;
  for (int32_t d = first; d <= TIDE_SPAN; d += 6 * 3600)
    gfx_vline(x0 + (int)((int64_t)d * w / TIDE_SPAN), bot + 1, bot + 3, LIGHT_GREY);
  if (now >= ts && now <= ts + TIDE_SPAN)
    gfx_vline(x0 + (int)((int64_t)(now - ts) * w / TIDE_SPAN), top, bot + 1, WHITE);
}
static void draw_tide_row(int cap) {
  static char hb[8], lb[8];
  time_t now = time(NULL);
  int hi = -1, lo = -1;
  for (int i = 0; i < g_place.tide_count; i++) {
    if (g_place.tide_times[i] < now) continue;
    bool h = (g_place.tide_is_high >> i) & 1;
    if (h && hi < 0) hi = i;
    if (!h && lo < 0) lo = i;
  }
  bool stale = g_place.tide_stale || hi < 0 || lo < 0;
  uint8_t col = stale ? LIGHT_GREY : WHITE;
  if (hi >= 0)
    format_clock(hb, sizeof hb, g_place.tide_times[hi], false);
  else
    strcpy(hb, "--:--");
  if (lo >= 0)
    format_clock(lb, sizeof lb, g_place.tide_times[lo], false);
  else
    strcpy(lb, "--:--");
  // the same inked gap between the word and the time for both, whatever the letters' side bearings
  int gh = 5 * 4 - (gfx_text_width_q(FONT_ROW, "HI") - gfx_text_ink_right(FONT_ROW, "HI") * 4) -
           gfx_text_ink_left(FONT_ROW, hb) * 4 - 2 * ICON_GAP_Q;
  int gl = 5 * 4 - (gfx_text_width_q(FONT_ROW, "LO") - gfx_text_ink_right(FONT_ROW, "LO") * 4) -
           gfx_text_ink_left(FONT_ROW, lb) * 4 - 2 * ICON_GAP_Q;
  if (g_settings.show_tide_heights && tide_heights_known()) {
    // heights instead of the chart: the next two tides in the order they come, each with its height
    static char t0b[8], t1b[8], h0b[10], h1b[10];  // time in the row font, height after it in the small one
    int k = 0;
    char *outs[2] = {t0b, t1b}, *hts[2] = {h0b, h1b};
    bool hs[2] = {true, false};
    for (int i = 0; i < g_place.tide_count && k < 2; i++) {
      if (g_place.tide_times[i] < now) continue;
      format_clock(outs[k], 8, g_place.tide_times[i], false);
      format_height(hts[k], 10, g_tide_heights_cm[i]);
      if (g_tide_heights_cm[i] == INT16_MIN) hts[k][0] = 0;
      hs[k] = (g_place.tide_is_high >> i) & 1;  // a wave icon says high or low, to leave room for the height
      k++;
    }
    for (; k < 2; k++) {
      strcpy(outs[k], "--:--");
      hts[k][0] = 0;
    }
    PartGroup g[3] = {
        {.p =
             {ICONC(hs[0] ? IC_TIDE_HI : IC_TIDE_LO, stale ? LIGHT_GREY : 0), TEXTC(FONT_ROW, t0b, col),
              TEXTC(FONT_SMALL, h0b, g_settings.grey_labels ? LIGHT_GREY : col)},
         .n = 3},
        {.p =
             {ICONC(hs[1] ? IC_TIDE_HI : IC_TIDE_LO, stale ? LIGHT_GREY : 0), TEXTC(FONT_ROW, t1b, col),
              TEXTC(FONT_SMALL, h1b, g_settings.grey_labels ? LIGHT_GREY : col)},
         .n = 3},
        {.p = {SPACE(9)}, .n = 1},
    };
    bool ar = g_place.tide_bearing >= 0;
// big tides in feet are wide: the arrow goes first, then the unit
#define TOO_WIDE (group_width_q(&g[0]) + group_width_q(&g[1]) + (ar ? 9 * 4 : 0) > (EDGE_RIGHT - EDGE_LEFT) * 4)
    if (TOO_WIDE) ar = false;
    if (TOO_WIDE)
      for (int i = 0; i < 2; i++) hts[i][strcspn(hts[i], "mf")] = 0;
#undef TOO_WIDE
    draw_row(cap, g, ar ? 3 : 2);
    if (ar) wind_arrow(EDGE_RIGHT - 8, cap, (g_place.tide_bearing + 180) % 360, col);
    return;
  }
  if (g_settings.tide_graph) {
    // chart on the left, then the next two tides in the order they come
    int n0 = -1, n1 = -1;
    for (int i = 0; i < g_place.tide_count; i++)
      if (g_place.tide_times[i] >= now) {
        if (n0 < 0)
          n0 = i;
        else if (n1 < 0)
          n1 = i;
      }
    bool h0 = n0 >= 0 && ((g_place.tide_is_high >> n0) & 1);
    const char *w0 = n0 < 0 ? "HI" : h0 ? "HI" : "LO", *w1 = n0 < 0 ? "LO" : h0 ? "LO" : "HI";
    char *b0 = (n0 >= 0 && h0) || n0 < 0 ? hb : lb, *b1 = b0 == hb ? lb : hb;
    int g0 = b0 == hb ? gh : gl, g1 = b1 == hb ? gh : gl;
    PartGroup g[2] = {
        {.p = {TEXTC(FONT_ROW, w0, g_settings.grey_labels ? LIGHT_GREY : col), SPACEQ(g0), TEXTC(FONT_ROW, b0, col)},
         .n = 3},
        {.p = {TEXTC(FONT_ROW, w1, g_settings.grey_labels ? LIGHT_GREY : col), SPACEQ(g1), TEXTC(FONT_ROW, b1, col)},
         .n = 3},
    };
    int wr = group_width_q(&g[1]), wl = group_width_q(&g[0]);
    bool ar = g_place.tide_bearing >= 0;
    int xr = EDGE_RIGHT * 4 - (ar ? 11 * 4 : 0) - wr, xl = xr - 7 * 4 - wl;
    if (ar) wind_arrow(EDGE_RIGHT - 8, cap, (g_place.tide_bearing + 180) % 360, col);  // points toward the water
    draw_group(xl, cap, &g[0]);
    draw_group(xr, cap, &g[1]);
    draw_tide_graph(EDGE_LEFT, xl / 4 - 5, cap, stale ? LIGHT_GREY : 0xDB /* (85,170,255) */);
    return;
  }
  PartGroup it[3] = {
      {.p =
           {ICONC(IC_TIDE_HI, stale ? LIGHT_GREY : 0), TEXTC(FONT_ROW, "HI", g_settings.grey_labels ? LIGHT_GREY : col),
            SPACEQ(gh), TEXTC(FONT_ROW, hb, col)},
       .n = 4},
      {.p =
           {ICONC(IC_TIDE_LO, stale ? LIGHT_GREY : 0), TEXTC(FONT_ROW, "LO", g_settings.grey_labels ? LIGHT_GREY : col),
            SPACEQ(gl), TEXTC(FONT_ROW, lb, col)},
       .n = 4},
      {.p = {SPACE(9)}, .n = 1},
  };
  bool ar = g_place.tide_bearing >= 0;
  draw_row(cap, it, ar ? 3 : 2);
  if (ar) wind_arrow(EDGE_RIGHT - 8, cap, (g_place.tide_bearing + 180) % 360, col);
}

static void bar(int x, int y, int w, int h, int filled_1000, int usual_1000, uint8_t fg) {
  if (filled_1000 > 1000) filled_1000 = 1000;
  if (usual_1000 > 1000) usual_1000 = 1000;
  int fx = x + w * filled_1000 / 1000;
  if (icons_are_3d() && (fg == WHITE || fg == GREEN) && h >= 3) {
    // 3D style: one pixel taller, no outline. A dark grey track with rounded ends, the fill with a soft
    // shaded edge (two rows) on the side away from the sun, and a grey mark for your average.
    h++;
    int32_t a = light_direction(x + w / 2, y + h / 2) * TRIG_MAX_ANGLE / 16;
    bool up = cos_lookup(a) >= 0;
    uint8_t shade = fg == WHITE ? LIGHT_GREY : 0xC8;
    for (int k = 0; k <= h; k++) {
      int x0 = x + (k == 0 || k == h), x1 = x + w - (k == 0 || k == h);
      gfx_hline(x0, x1, y + k, DARK_GREY);
      int f1 = fx < x1 ? fx : x1;
      if (f1 >= x0) gfx_hline(x0, f1, y + k, (up ? k >= h - 1 : k <= 1) ? shade : fg);
    }
    if (usual_1000 < 0) return;
    int tx = x + w * usual_1000 / 1000;
    gfx_vline(tx, y - 2, y - 1, LIGHT_GREY);
    gfx_vline(tx, y + h + 1, y + h + 2, LIGHT_GREY);
    gfx_vline(tx, y, y + h, tx <= fx ? DARK_GREY : LIGHT_GREY);
    return;
  }
  gfx_hline(x, x + w, y, fg);
  gfx_hline(x, x + w, y + h, fg);
  gfx_vline(x, y, y + h, fg);
  gfx_vline(x + w, y, y + h, fg);
  gfx_fill(x, y, fx, y + h, fg);
  if (usual_1000 < 0) return;
  int tx = x + w * usual_1000 / 1000;
  if (usual_1000 > filled_1000) {
    gfx_vline(tx, y - 2, y + h + 2, fg);
  } else {
    gfx_vline(tx, y, y + h, BLACK);
    gfx_vline(tx, y - 2, y - 1, fg);
    gfx_vline(tx, y + h + 1, y + h + 2, fg);
  }
}

// Health numbers are cached: queried again only after a health event or every 5 minutes, not on
// every redraw (heart-rate changes redraw often).

static void health_refresh(void) {
  time_t start = time_start_of_today(), now = time(NULL);
  if (!g_health.dirty && now - g_health.at < 300 && now >= g_health.at) return;
  g_health.steps = (int32_t)health_service_sum_today(HealthMetricStepCount);
  g_health.steps_avg = (int32_t)health_service_sum_averaged(
      HealthMetricStepCount, start, start + SECONDS_PER_DAY, HealthServiceTimeScopeDailyWeekdayOrWeekend);
  // Last night is the day's own total: the system counts a night towards the day you wake up. A sum over any
  // other hours is no good, because the system spreads each day's total evenly over that day.
  g_health.sleep = (int32_t)health_service_sum_today(HealthMetricSleepSeconds);
  // Its own average of the sleep comes out wrong or even negative, so average the last week's totals here, once a day.
  static time_t avg_day;
  if (avg_day != start) {
    int32_t sum = 0, days = 0;
    for (int k = 1; k <= 7; k++) {
      int32_t v = (int32_t)health_service_sum(
          HealthMetricSleepSeconds, start - k * SECONDS_PER_DAY, start - (k - 1) * SECONDS_PER_DAY);
      if (v > 0) {
        sum += v;
        days++;
      }
    }
    g_health.sleep_avg = days ? sum / days : 0;
    avg_day = start;
  }
  g_health.at = now;
  g_health.dirty = false;
}

static void draw_health_row(int cap) {
  static char sb[8], lb[8];
  health_refresh();
  int32_t steps = g_health.steps, avg = g_health.steps_avg;
  if (steps >= 10000)
    snprintf(sb, sizeof sb, "%d.%dk", (int)(steps / 1000), (int)((steps % 1000) / 100));
  else
    snprintf(sb, sizeof sb, "%d", (int)steps);
  int32_t sl = g_health.sleep, sl_avg = g_health.sleep_avg;
  if (sl > 0)
    snprintf(lb, sizeof lb, "%dh%02d", (int)(sl / 3600), (int)((sl % 3600) / 60));
  else
    strcpy(lb, "-h--");
  int bh = 6, by = cap + (ROW_CAP_HEIGHT - 1 - bh) / 2;
  // steps: icon + number at the left edge, bar to x = 92
  PartGroup st = {.p = {ICONC(IC_WALK, g_settings.grey_labels ? LIGHT_GREY : 0), TEXT(FONT_ROW, sb)}, .n = 2};
  int end = draw_group(EDGE_LEFT * 4, cap, &st) >> 2;
  int bx = end + 3 > 52 ? end + 3 : 52;
  int goal = g_settings.step_goal;
  bar(bx, by, 92 - bx, bh, steps * 1000 / goal, avg > 0 ? avg * 1000 / goal : -1, steps >= goal ? GREEN : WHITE);
  // sleep: icon at x = 103, bar to the right edge
  PartGroup sp = {.p = {ICONC(IC_SLEEP, g_settings.grey_labels ? LIGHT_GREY : 0), TEXT(FONT_ROW, lb)}, .n = 2};
  end = draw_group(103 * 4, cap, &sp) >> 2;
  bx = end + 3 > 156 ? end + 3 : 156;
  int sgoal = g_settings.sleep_goal * 60;
  bar(bx, by, EDGE_RIGHT - bx, bh, sl * 1000 / sgoal, sl_avg > 0 ? sl_avg * 1000 / sgoal : -1,
      sl >= sgoal ? GREEN : WHITE);
}

static void draw_calendar_row(int cap, int week) {  // week: -1 last, 0 this, 1 next
  time_t now = time(NULL);
  struct tm tm = *localtime(&now);
  int wd = (tm.tm_wday + 6) % 7;  // Monday = 0
  int first = -wd + week * 7;
  // step whole days from local noon, so a 23- or 25-hour day (daylight saving) can't skip or repeat a date
  tm.tm_hour = 12;
  tm.tm_min = 0;
  tm.tm_sec = 0;
  time_t noon = mktime(&tm);
  for (int c = 0; c < 7; c++) {
    time_t d = noon + (first + c) * SECONDS_PER_DAY;
    struct tm dt = *localtime(&d);
    char b[4];
    snprintf(b, sizeof b, "%d", dt.tm_mday);
    int cx4 = EDGE_LEFT * 4 + ((EDGE_RIGHT - EDGE_LEFT) * 4 * (2 * c + 1)) / 14;
    bool today = (first + c) == 0;
    uint8_t col = c >= 5 ? LIGHT_GREY : WHITE;
    if (today) {
      int x0 = (cx4 >> 2) - 12, x1 = (cx4 >> 2) + 12;
      gfx_fill(x0 + 1, cap - 2, x1 - 1, cap + ROW_CAP_HEIGHT + 1, WHITE);
      gfx_vline(x0, cap - 1, cap + ROW_CAP_HEIGHT, WHITE);
      gfx_vline(x1, cap - 1, cap + ROW_CAP_HEIGHT, WHITE);
      col = BLACK;
    }
    gfx_text(FONT_ROW, cx4 - gfx_text_width_q(FONT_ROW, b) / 2, cap, b, col);
    // holidays (red) and your countdown day (orange) get a dot as on the full-screen calendar; the rows sit
    // too close for one underneath, so it goes at the top right of the number
    int y = dt.tm_year + 1900, mo = dt.tm_mon + 1, dd = dt.tm_mday;
    uint8_t dc = countdown_on(y, mo, dd) ? ORANGE : holiday_name_on(y, mo, dd) ? RED : 0;
    if (dc) {
      int dx = (cx4 + gfx_text_width_q(FONT_ROW, b) / 2) >> 2;
      gfx_fill(dx + 2, cap, dx + 3, cap + 1, dc);
    }
  }
}

static int s_shown_heading_x10 = -1;  // the steadied heading, see on_compass()
// Unavailable (-1) means no reading at all; DataInvalid means it needs calibrating.
static bool compass_has_heading(void) { return s_have_heading && s_heading.compass_status >= CompassStatusCalibrating; }
// True north: the magnetic heading plus the local declination the phone worked out (world magnetic model).
static int compass_heading(void) {
  if (!compass_has_heading()) return 0;
  return ((s_shown_heading_x10 + 5) / 10 + (g_place.declination_x10 + (g_place.declination_x10 >= 0 ? 5 : -5)) / 10 +
          720) %
         360;
}
// The plate is lit from the sun as it sits on the map: the outer ring's arcs are bright on the sun's
// side and dark on the far side, the dial's edge the other way round, and the rivets face it. With no
// sun on screen the light comes from the top left. 16 directions; it keeps the last one while the sun
// is right behind the middle of the plate, so it doesn't flicker.
static int s_plate_light = 14;  // 0..15 clockwise from up; 14 = top left
// Direction (0..15, clockwise from up) from a point to the sun marker; top left with no sun on screen.
static int light_direction(int x, int y) {
  if (g_sun_sx <= -1000) return 14;
  int dx = g_sun_sx - x, dy = g_sun_sy - y;
  if (!dx && !dy) return 0;
  return (int)((atan2_lookup(dx, -dy) + TRIG_MAX_ANGLE / 32) * 16 / TRIG_MAX_ANGLE) % 16;
}
static void draw_plate_shading(int x0, int y0, int size, int cx, int cy, int r) {
  if (g_sun_sx > -1000) {
    int dx = g_sun_sx - cx, dy = g_sun_sy - cy;
    if (dx * dx + dy * dy > 16) {
      int32_t a = atan2_lookup(dx, -dy);  // clockwise from up
      s_plate_light = (int)((a + TRIG_MAX_ANGLE / 32) * 16 / TRIG_MAX_ANGLE) % 16;
    }
  } else
    s_plate_light = 14;
  int32_t ang = s_plate_light * TRIG_MAX_ANGLE / 16;
  int lx = sin_lookup(ang) >> 8, ly = -cos_lookup(ang) >> 8;  // light direction, 256 = 1
  int ring2 = (2 * r + 3) * (2 * r + 3), e_in = (2 * r - 1) * (2 * r - 1),
      e_out = (2 * r + 1) * (2 * r + 1);  // radii doubled
  for (int y = y0 + 2; y < y0 + size - 2; y++)
    for (int x = x0 + 2; x < x0 + size - 2; x++) {
      int px = x - x0, py = y - y0, ex = px < size - px ? px : size - 1 - px, ey = py < size - py ? py : size - 1 - py;
      if (ex < 9 && ey < 9) continue;  // rivet corners
      int dx = x - cx, dy = y - cy, d4 = 4 * (dx * dx + dy * dy);
      uint8_t c = gfx_get(x, y);
      int cr = (c >> 4) & 3, cg = (c >> 2) & 3, cb = c & 3;
      bool lit = dx * lx + dy * ly > 0;
      if (d4 > ring2 && cr <= 1 && cg <= 1 && cb <= 1)
        gfx_pixel(x, y, lit ? WHITE : DARK_GREY);  // the ring's own pixels
      else if (d4 >= e_in && d4 <= e_out && cr >= 2 && cr == cg && cg == cb)
        gfx_pixel(x, y, lit ? DARK_GREY : WHITE);  // the dial's edge
    }
  int rv[2] = {5, size - 7};
  for (int k = 0; k < 4; k++) {
    int rx = x0 + rv[k & 1], ry = y0 + rv[k >> 1];
    for (int j = -2; j <= 2; j++)
      for (int i = -2; i <= 2; i++) {
        int e2 = i * i + j * j;
        if (e2 > 5) continue;
        uint8_t c = LIGHT_GREY;
        if (e2) {  // q = (i, j) . light / |(i, j)|: bright above 0.45, dark below 0.1
          int q = (i * lx + j * ly) * 100, e100 = e2 == 1 ? 256 : e2 == 2 ? 362 : e2 == 4 ? 512 : 572;
          c = q > 45 * e100 ? WHITE : q < 10 * e100 ? DARK_GREY : LIGHT_GREY;
        }
        gfx_pixel(rx + i, ry + j, c);
      }
  }
}
// ---- icon style: 3D icons are lit from the sun on the map (16 directions), flat ones are the plain sprites.
#include "gen_icons3d.h"
static int swap_for_3d_icon(int id, int x, int y, uint8_t tuple_int) {
  if (g_settings.icon_style) return -1;
  int set;
  switch (id) {
  case IC_HEART: set = IC3D_HEART; break;
  case IC_UMBRELLA: set = tuple_int == 0xDB ? IC3D_UMBRELLA_BLUE : IC3D_UMBRELLA; break;
  case IC_SUN_UP: set = IC3D_SUN_UP; break;
  case IC_SUN_DOWN: set = IC3D_SUN_DOWN; break;
  case IC_WX_SUN: set = IC3D_WX_SUN; break;
  case IC_GLOBE: set = IC3D_GLOBE; break;
  case IC_BT: set = IC3D_BT; break;
  case IC_WALK: set = IC3D_WALK; break;
  case IC_SLEEP: set = IC3D_SLEEP; break;
  case IC_TIDE_HI: set = IC3D_TIDE_HI; break;
  case IC_TIDE_LO: set = IC3D_TIDE_LO; break;
  case IC_WX_NIGHT: set = IC3D_WX_NIGHT; break;
  case IC_WX_PARTLY: set = IC3D_WX_PARTLY; break;
  case IC_WX_PARTLY_NIGHT: set = IC3D_WX_PARTLY_NIGHT; break;
  case IC_WX_CLOUDY: set = IC3D_WX_CLOUDY; break;
  case IC_WX_RAIN: set = IC3D_WX_RAIN; break;
  case IC_WX_HEAVY_RAIN: set = IC3D_WX_HEAVY_RAIN; break;
  case IC_WX_SLEET: set = IC3D_WX_SLEET; break;
  case IC_WX_SNOW: set = IC3D_WX_SNOW; break;
  case IC_WX_HEAVY_SNOW: set = IC3D_WX_HEAVY_SNOW; break;
  case IC_WX_UNKNOWN: set = IC3D_WX_UNKNOWN; break;
  default: return -1;
  }
  if (tuple_int && !(id == IC_UMBRELLA && tuple_int == 0xDB))
    return -1;  // greyed, black or other tinted icons stay flat
  return set + light_direction(x + gfx_icon_w(id) / 2, y + gfx_icon_h(id) / 2);
}
static void draw_compass(void) {
  // The plate covers the map block and the row under it (87 px). If the time box sits right under
  // the map block instead, a smaller plate keeps most of the time showing.
  int block_h = map_block_height();
  bool small = !g_settings.big_map && s_box_y == s_block_y + block_h;
  int size = small ? PLATE_SMALL_SIZE : PLATE_SIZE;
  int py = s_block_y + size > 228 ? 228 - size : s_block_y;  // keep the whole plate on screen
  gfx_icon(small ? IC_PLATE_SMALL : IC_PLATE, 0, py);
  int cx = small ? PLATE_SMALL_CX : PLATE_CX, cy = py + cx, r = small ? PLATE_SMALL_R : PLATE_R;
  draw_plate_shading(0, py, size, cx, cy, r);
  int heading = compass_heading();
  for (int i = 0; i < 360; i += 30) {
    int32_t a = (int32_t)((i - heading + 360) % 360) * TRIG_MAX_ANGLE / 360;
    int s = sin_lookup(a), c = cos_lookup(a);
    gfx_line(
        cx + (r - 1) * s / TRIG_MAX_RATIO, cy - (r - 1) * c / TRIG_MAX_RATIO, cx + (r - 4) * s / TRIG_MAX_RATIO,
        cy - (r - 4) * c / TRIG_MAX_RATIO, WHITE);
  }
  static const char *lab[4] = {"N", "E", "S", "W"};
  for (int k = 0; k < 4; k++) {
    int32_t a = (int32_t)((k * 90 - heading + 360) % 360) * TRIG_MAX_ANGLE / 360;
    int x = cx + (r - 12) * sin_lookup(a) / TRIG_MAX_RATIO, y = cy - (r - 12) * cos_lookup(a) / TRIG_MAX_RATIO;
    gfx_text(FONT_ROW, x * 4 - gfx_text_width_q(FONT_ROW, lab[k]) / 2, y - 6, lab[k], k == 0 ? RED : WHITE);
  }
  char b[6];
  if (!s_have_heading || s_heading.compass_status == CompassStatusUnavailable)
    strcpy(b, "--");
  else if (s_heading.compass_status == CompassStatusDataInvalid)
    strcpy(b, "CAL");
  else
    snprintf(
        b, sizeof b, s_heading.compass_status == CompassStatusCalibrating ? "~%d" : "%d", heading);  // ~ still learning
  gfx_text(FONT_ROW, cx * 4 - gfx_text_width_q(FONT_ROW, b) / 2, cy - 6, b, WHITE);
}

// ---------------------------------------------------------------- full-screen views (opened by taps and swipes)
// The numbers are saved in settings, so add new ones just before VIEW_COUNT. App only: VIEW_APP_GRID (the app grid),
// VIEW_STOPWATCH, VIEW_TIMER. No screen of their own: VIEW_NEXT (the next view in turn), VIEW_BUZZ_TIME (buzzes the
// time).
enum {
  VIEW_NONE,
  VIEW_WEEKS,
  VIEW_SMALL_COMPASS,
  VIEW_WORLD,
  VIEW_SUN,
  VIEW_WEATHER,
  VIEW_HEALTH,
  VIEW_TIDES,
  VIEW_CALENDAR,
  VIEW_APP_GRID,
  VIEW_COMPASS,
  VIEW_NEXT,
  VIEW_SKY,
  VIEW_BUZZ_TIME,
  VIEW_STOPWATCH,
  VIEW_TIMER,
  VIEW_SKY_MAP,
  VIEW_COUNT
};
static uint8_t s_view;  // VIEW_WORLD .. VIEW_CALENDAR while a view is open
static AppTimer *s_view_timer;
static int s_world_sel;
static MoreCities s_more_cities;
#define WORLD_MAX (6 + MAX_MORE_CITIES + TZ_NPAT)  // your six, the Casio cities, one per time zone pattern
static uint8_t s_extra_city_index[MAX_MORE_CITIES];  // Casio cities that aren't already one of the six chosen cities
static int s_extra_city_count;
static int16_t s_pts[2 * WORLD_MAX];
static void index_more_cities(void) {
  s_extra_city_count = 0;
  for (int i = 0; i < s_more_cities.n; i++) {
    bool dup = false;
    for (int j = 0; j < g_own_cities.n; j++)
      if (!strncmp(g_own_cities.c[j].code, s_more_cities.c[i].code, 3)) dup = true;
    if (!dup) s_extra_city_index[s_extra_city_count++] = i;
  }
}
// Time zone patterns (resources/data/tzmap.bin, made by tools/gen_tzmap.py): every distinct set of UTC
// offsets and daylight-saving changes in the real time zone map, with the best-known city in each. They give
// the world time screen a city for every offset in use and the zone's real outline on the map.
static int16_t s_tz_off[TZ_NPAT];  // offset now (minutes) of each pattern
static WorldCity s_gen[TZ_NPAT];  // its city, with this year's offsets
static time_t s_tz_at;
static void tz_refresh(time_t now) {
  if (s_tz_at && now >= s_tz_at && now - s_tz_at < 60) return;
  s_tz_at = now;
  ResHandle h = resource_get_handle(RESOURCE_ID_TZMAP);
  for (int p = 0; p < TZ_NPAT; p++) {
    uint8_t b[3 + 6 * 16], at[2], cb[16];
    resource_load_byte_range(h, TZ_PAT_AT + 2 * p, at, 2);
    int pos = at[0] | at[1] << 8;
    resource_load_byte_range(h, pos, b, 3);
    int n = b[2] < 16 ? b[2] : 16, cur = (int16_t)(b[0] | b[1] << 8), nxt = 0, off2 = cur;
    if (n) resource_load_byte_range(h, pos + 3, b + 3, 6 * n);
    for (int i = 0; i < n; i++) {
      const uint8_t *q = b + 3 + 6 * i;
      int32_t t = (int32_t)(q[0] | q[1] << 8 | q[2] << 16 | (uint32_t)q[3] << 24);
      int o = (int16_t)(q[4] | q[5] << 8);
      if (t <= now)
        cur = o;
      else {
        nxt = t;
        off2 = o;
        break;
      }
    }
    s_tz_off[p] = cur;
    resource_load_byte_range(h, TZ_CITY_AT + 16 * p, cb, 16);
    WorldCity *k = &s_gen[p];
    memset(k, 0, sizeof *k);
    k->code[0] = '~';
    k->code[1] = 'a' + p / 26;
    k->code[2] = 'a' + p % 26;  // never a real code, so never famous
    memcpy(k->name, cb, 11);
    static const char *const REN[][2] = {// names cut short by the 11-letter field, or better known another way
                                         {"Tel Aviv-Ya", "Tel Aviv"},  {"Rangoon", "Yangon"},
                                         {"Petropavlov", "Kamchatka"}, {"Yuzhno Sakh", "Sakhalin"},
                                         {"Ponta Delga", "Azores"},    {"Maitri Stat", "Maitri"},
                                         {"Waitangi", "Chatham Is"},   {"Alofi", "Niue"}};
    for (unsigned r = 0; r < sizeof REN / sizeof REN[0]; r++)
      if (!strcmp(k->name, REN[r][0])) {
        strncpy(k->name, REN[r][1], sizeof k->name - 1);
        break;
      }
    if (!k->name[0]) {  // open ocean: named by its offset
      int a = cur < 0 ? -cur : cur;
      if (a % 60)
        snprintf(k->name, sizeof k->name, "UTC%c%d:%02d", cur < 0 ? '-' : '+', a / 60, a % 60);
      else
        snprintf(k->name, sizeof k->name, "UTC%c%d", cur < 0 ? '-' : '+', a / 60);
    }
    k->latitude_e2 = (int16_t)(cb[12] | cb[13] << 8);
    k->longitude_e2 = (int16_t)(cb[14] | cb[15] << 8);
    k->off = cur;
    k->off2 = off2;
    k->next = nxt;
  }
}
// The world screen steps through the six chosen cities first, then the rest of the Casio cities, then the
// time zone patterns' cities (only used for offsets that none of the others cover).
// Marks every place on the map whose clocks show UTC + off right now: a dotted outline, or the area lit up
// (setting WZONE). Uses the real time zone borders, so the shape changes as daylight saving starts and ends.
static void tz_zone_draw(int x0, int y0, int w, int h, int off) {
  if (g_settings.world_zone_style == 2) return;
  tz_refresh(time(NULL));
  static uint8_t mask[(MAP_W * MAP_H + 7) / 8];
  ResHandle hd = resource_get_handle(RESOURCE_ID_TZMAP);
  uint8_t row[MAP_W];
  for (int sy = 0; sy < MAP_H; sy++) {
    resource_load_byte_range(hd, (g_settings.map_projection ? TZ_ROB : TZ_FLAT) + sy * MAP_W, row, MAP_W);
    for (int sx = 0; sx < MAP_W; sx++) {
      int i = sy * MAP_W + sx;
      bool in = row[sx] < TZ_NPAT && s_tz_off[row[sx]] == off;
      if (in)
        mask[i >> 3] |= 1 << (i & 7);
      else
        mask[i >> 3] &= ~(1 << (i & 7));
    }
  }
#define TZM(x, y) \
  ((mask[((y) * MAP_H / h * MAP_W + (x) * MAP_W / w) >> 3] >> (((y) * MAP_H / h * MAP_W + (x) * MAP_W / w) & 7)) & 1)
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      if (!TZM(x, y)) continue;
      if (g_settings.world_zone_style & 1) {  // highlight (1 or 3): each colour channel one step lighter
        uint8_t c = gfx_get(x0 + x, y0 + y), o = 0xC0;
        for (int sh = 0; sh <= 4; sh += 2) {
          int v = (c >> sh) & 3;
          o |= (v < 3 ? v + 1 : 3) << sh;
        }
        gfx_pixel(x0 + x, y0 + y, o);
      }
      if (g_settings.world_zone_style != 1) {  // dotted outline just inside the zone's edge (0 or 3)
        bool edge = (x > 0 && !TZM(x - 1, y)) || (x < w - 1 && !TZM(x + 1, y)) || (y > 0 && !TZM(x, y - 1)) ||
                    (y < h - 1 && !TZM(x, y + 1));
        if (edge && !((x + y) & 1)) gfx_pixel(x0 + x, y0 + y, WHITE);
      }
    }
#undef TZM
}
static int world_count(void) { return g_own_cities.n + s_extra_city_count + TZ_NPAT; }
static const WorldCity *world_city(int i) {
  if (i < g_own_cities.n) return &g_own_cities.c[i];
  i -= g_own_cities.n;
  if (i < s_extra_city_count) return &s_more_cities.c[s_extra_city_index[i]];
  i -= s_extra_city_count;
  if (i < TZ_NPAT) {
    tz_refresh(time(NULL));
    return &s_gen[i];
  }
  return NULL;
}

static int rotation_index(void);
// A view's title on the left and the current time on the right; the line under them is split into seven,
// one part for each view in turn, with this view's part lit to show where you are.
// "Rotate through all views": each use opens the next view in this order; after the last, back to the face.
static const uint8_t ROTATION[] = {VIEW_WORLD,   VIEW_CALENDAR,  VIEW_SUN,   VIEW_SKY,
                                   VIEW_WEATHER, VIEW_HEALTH,    VIEW_TIDES, VIEW_COMPASS,
                                   VIEW_SKY_MAP, VIEW_STOPWATCH, VIEW_TIMER, VIEW_APP_GRID};
#define ROT_N \
  ((int)sizeof ROTATION - (LL_APP ? 0 : 3))  // the stopwatch, timer and app grid come last, and only in the app
// Title at the left, the time at the right and the position marker (one part per view) under them.
static void view_title(const char *left) {
  gfx_text(FONT_ROW, EDGE_LEFT * 4, 3, left, WHITE);
  char t[8];
  format_clock(t, sizeof t, time(NULL), false);
  gfx_text(FONT_ROW, EDGE_RIGHT * 4 - gfx_text_width_q(FONT_ROW, t), 3, t, LIGHT_GREY);
  int k = rotation_index(), n = ROT_N;  // one part per view in the rotation
  for (int i = 0; i < n; i++) {
    int x0 = i * (SCREEN_WIDTH + 2) / n, x1 = (i + 1) * (SCREEN_WIDTH + 2) / n - 3;
    gfx_hline(x0, x1, 20, i == k ? WHITE : DARK_GREY);
  }
}
static void draw_label_and_value(
    int cap, const char *l, const char *r, uint8_t cl, uint8_t cr) {  // label left, value right
  int wr = gfx_text_width_q(FONT_ROW, r),
      room = (EDGE_RIGHT - EDGE_LEFT - 6) * 4 - wr;  // keep at least 6 px between them
  if (gfx_text_width_q(FONT_ROW, l) <= room)
    gfx_text(FONT_ROW, EDGE_LEFT * 4, cap, l, cl);
  else {  // a long value: the label goes small, and loses its end if it still doesn't fit
    char t[24];
    strncpy(t, l, sizeof t - 1);
    t[sizeof t - 1] = 0;
    for (int n = strlen(t); n > 0 && gfx_text_width_q(FONT_SMALL, t) > room; n--) t[n - 1] = 0;
    gfx_text(FONT_SMALL, EDGE_LEFT * 4, cap + 3, t, cl);
  }
  gfx_text(FONT_ROW, EDGE_RIGHT * 4 - wr, cap, r, cr);
}
static void format_short_date(char *b, size_t n, time_t t) {
  struct tm *tm = localtime(&t);
  snprintf(b, n, "%s %d", DAYS[tm->tm_wday], tm->tm_mday);
}

// World clocks: big map with the chosen city marked, its time, and the other cities below.
// ---- weather graph rows: the next 24 hours, temperature line over rain bars, a tick every 6 clock hours
static void draw_weather_graph(int x0, int x1, int top, int bot, bool labels, bool stale) {
  time_t now = time(NULL);
  uint8_t ax = stale ? DARK_GREY : LIGHT_GREY, tc = stale ? LIGHT_GREY : ORANGE, rc = stale ? DARK_GREY : 0xC7;
  gfx_hline(x0, x1, bot + 1, ax);
  int i0 = g_forecast.start ? (int)((now - g_forecast.start) / 3600) : -1;
  if (i0 < 0 || i0 >= 48) return;
  int n = 24, tmin = 127, tmax = -128;
  for (int i = 0; i < n && i0 + i < 48; i++) {
    int8_t v = g_forecast.temperature_x2[i0 + i];
    if (v == -128) continue;
    if (v < tmin) tmin = v;
    if (v > tmax) tmax = v;
  }
  int w = x1 - x0;
  for (int i = 0; i < n && i0 + i < 48; i++) {  // rain chance as bars, full height = 100 %
    uint8_t rp = g_forecast.rain[i0 + i];
    if (rp == 255 || !rp) continue;
    int xa = x0 + i * w / n, xb = x0 + (i + 1) * w / n - 1, h = rp * (bot - top) / 100;
    if (h) gfx_fill(xa, bot - h + 1, xb, bot, rc);
  }
  // ticks at 00, 06, 12 and 18 local time
  for (int i = 0; i <= n; i++) {
    time_t t = g_forecast.start + (time_t)(i0 + i) * 3600;
    if (localtime(&t)->tm_hour % 6) continue;
    int x = x0 + i * w / n;
    if (x <= x1) gfx_vline(x, bot + 1, bot + 3, ax);
  }
  if (tmax < tmin) return;
  int lo = tmin, hi = tmax;
  if (hi - lo < 8) {
    int m = (hi + lo) / 2;
    lo = m - 4;
    hi = m + 4;
  }  // at least 4 degrees tall
  int px = -1, py = 0, inset = labels ? 6 : 1;
  for (int i = 0; i < n && i0 + i < 48; i++) {
    int8_t v = g_forecast.temperature_x2[i0 + i];
    if (v == -128) {
      px = -1;
      continue;
    }
    int x = x0 + i * w / (n - 1);
    int y = bot - inset - (v - lo) * (bot - top - 2 * inset) / (hi - lo);
    if (px >= 0) gfx_line(px, py, x, y, tc);
    px = x;
    py = y;
  }
  if (labels) {
    char b[8];
    // high and low at the right end, on a black patch so the curve and bars never run through them
    snprintf(b, sizeof b, "%d°", shown_degrees_from_half(tmax));
    int lw = gfx_text_width_q(FONT_SMALL, b) / 4;
    gfx_fill(x1 - lw - 1, top, x1, top + 8, BLACK);
    gfx_text(FONT_SMALL, (x1 + 1) * 4 - gfx_text_width_q(FONT_SMALL, b), top - 2, b, tc);
    snprintf(b, sizeof b, "%d°", shown_degrees_from_half(tmin));
    lw = gfx_text_width_q(FONT_SMALL, b) / 4;
    gfx_fill(x1 - lw - 1, bot - 9, x1, bot, BLACK);
    gfx_text(FONT_SMALL, (x1 + 1) * 4 - gfx_text_width_q(FONT_SMALL, b), bot - 10, b, tc);
  }
}

// tall = two rows high: current temperature with today's rain chance under it, then a taller graph with high and low
static bool s_weather_row_shown;  // a weather row is also on screen: the graph leaves out what it repeats
static void draw_weather_graph_row(int cap, bool tall) {
  static char tb[10], rb[8];
  time_t now = time(NULL);
  bool stale = !g_place.weather_at || now - g_place.weather_at > 3 * 3600;
  uint8_t col = stale ? LIGHT_GREY : WHITE;
  int16_t t10 = shown_temperature_x10();
  if (t10 == INT16_MIN)
    strcpy(tb, "--°");
  else
    snprintf(tb, sizeof tb, "%d°", shown_degrees(t10));
  // fixed slot wide enough for "-12°" so the graph never jumps
  uint8_t ic = stale ? LIGHT_GREY : 0;
  PartGroup a = {.p = {ICONC(weather_icon(), ic), TEXTC(FONT_ROW, tb, col)}, .n = 2};
  PartGroup wmax = {.p = {ICONC(weather_icon(), ic), TEXTC(FONT_ROW, "-88°", col)}, .n = 2};
  if (s_weather_row_shown) {
    draw_weather_graph(EDGE_LEFT, EDGE_RIGHT, cap, tall ? cap + 26 : cap + 9, tall, stale);
    return;
  }  // full width
  draw_group(EDGE_LEFT * 4, cap, &a);
  int gx0 = (EDGE_LEFT * 4 + group_width_q(&wmax)) / 4 + 4;
  if (!tall) {
    draw_weather_graph(gx0, EDGE_RIGHT, cap, cap + 9, false, stale);
    return;
  }
  if (g_place.rain >= 0)
    snprintf(rb, sizeof rb, "%d%%", g_place.rain);
  else
    strcpy(rb, "--%");
  PartGroup b = {.p = {ICONC(IC_UMBRELLA, ic), TEXTC(FONT_ROW, rb, col)}, .n = 2};
  draw_group(EDGE_LEFT * 4, cap + 17, &b);
  draw_weather_graph(gx0, EDGE_RIGHT, cap, cap + 26, true, stale);
}

// How far the moon is above where it rises and sets, in degrees (its edge, with the air bending its light).
static double moon_up(const AstroState *a, double lat, double lon) {
  return a_asin(a_sin(lat) * a_sin(a->moon_dec) + a_cos(lat) * a_cos(a->moon_dec) * a_cos(lon - a->moon_lon)) - 0.13;
}
static double moon_alt(time_t t, double lat, double lon) {
  AstroState a;
  astro_compute(t, &a);
  return moon_up(&a, lat, lon);
}
// Clock times on the full-screen views: on the 12-hour clock they say "am" or "pm", or "a." or "p." where room is tight
static const char *am_pm(int hour, bool tight) {
  return g_settings.clock24 ? "" : tight ? (hour < 12 ? "a." : "p.") : (hour < 12 ? "am" : "pm");
}
static void format_time_am_pm(char *b, size_t n, time_t t, bool tight) {
  format_clock(b, n, t, false);
  if (b[0] == ' ') memmove(b, b + 1, strlen(b));  // no gap in front of a 12-hour time here
  strncat(b, am_pm(localtime(&t)->tm_hour, tight), n - strlen(b) - 1);
}
static void format_time(char *b, size_t n, time_t t) { format_time_am_pm(b, n, t, false); }
static void format_hour(char *b, size_t n, int h) {  // an hour under a graph: 06, or 6am
  if (g_settings.clock24)
    snprintf(b, n, "%02d", h);
  else
    snprintf(b, n, "%d%s", h % 12 ? h % 12 : 12, am_pm(h, false));
}
static void format_time_or_dashes(char *b, size_t n, bool ok, time_t t) {
  if (ok)
    format_time(b, n, t);
  else
    snprintf(b, n, "--:--");
}
static void format_time_tight(char *b, size_t n, bool ok, time_t t) {
  if (ok)
    format_time_am_pm(b, n, t, true);
  else
    snprintf(b, n, "--:--");
}
// ---- sky: solar time, seasons, the moon's age, perigee and solunar times, worked out on the watch and
// kept for ten minutes (seasons for the day). Used by the Sky view and the sky row items.
typedef struct {
  time_t at, noon, season, newmoon, fullmoon, perigee, major[2], minor[2];
  int eot_s, solar_min, season_kind,
      sign;  // season_kind 0 March equinox, 1 June solstice, 2 September equinox, 3 December solstice
  int age_x10;  // moon age, tenths of a day
  bool super;  // the next full moon is near perigee
} Sky;
static Sky s_sky;
static const char *ZODIAC_SIGNS[12] = {"Capricorn", "Aquarius", "Pisces", "Aries", "Taurus",  "Gemini",
                                       "Cancer",    "Leo",      "Virgo",  "Libra", "Scorpio", "Sagittarius"};
static double wrap180(double a) {
  a = a_fmod360(a);
  return a > 180 ? a - 360 : a;
}
// The next time the moon's elongation reaches an angle (0 new, 180 full); 0 if not in 32 days.
static time_t next_phase(time_t from, double elong) {
  AstroState a;
  astro_compute(from, &a);
  double e = wrap180(a.moon_elong - elong);
  time_t t = from;
  for (int step = 86400, n = 32;; step = 3600, n = 24) {  // find the day, then the hour in it
    double e1 = e;
    for (; n > 0; n--) {
      astro_compute(t + step, &a);
      e1 = wrap180(a.moon_elong - elong);
      if (e < 0 && e1 >= 0 && e1 < 90) break;
      e = e1;
      t += step;
    }
    if (!n) return 0;
    if (step == 3600) return t + (time_t)(3600 * -e / (e1 - e));
  }
}
static const Sky *sky_events(void) {
  time_t now = time(NULL);
  if (s_sky.at && now >= s_sky.at && now - s_sky.at < 600) return &s_sky;
  bool newday = !s_sky.at || localtime(&s_sky.at)->tm_yday != localtime(&now)->tm_yday;
  s_sky.at = now;
  double lat = g_place.latitude_e4 / 1e4, lon = g_place.longitude_e4 / 1e4;
  struct tm tm = *localtime(&now);
  tm.tm_hour = 12;
  tm.tm_min = 0;
  tm.tm_sec = 0;
  time_t ln = mktime(&tm), day0 = ln - 12 * 3600;
  double eot = astro_eot(now);
  s_sky.eot_s = (int)(eot * 60);
  time_t u0 = ln - ln % 86400;  // solar noon: the sun over your meridian
  s_sky.noon = u0 + (time_t)((720 - 4 * lon - astro_eot(ln)) * 60);
  if (s_sky.noon - ln > 43200)
    s_sky.noon -= 86400;
  else if (ln - s_sky.noon > 43200)
    s_sky.noon += 86400;
  s_sky.solar_min = ((int)((now % 86400) / 60 + 4 * lon + eot) % 1440 + 1440) % 1440;  // minutes into the solar day
  static const uint8_t SIGN_DAY[12] = {20, 19, 21, 20, 21, 21,
                                       23, 23, 23, 23, 22, 22};  // first day of the next sign in each month
  s_sky.sign = (tm.tm_mon + (tm.tm_mday >= SIGN_DAY[tm.tm_mon] ? 1 : 0)) % 12;
  if (newday) {
    s_sky.season = astro_next_season(day0, &s_sky.season_kind);  // from midnight, so one that's today still counts
    // new and full moon, and perigee (to six hours) in the next 32 days
    s_sky.newmoon = next_phase(now, 0);
    s_sky.fullmoon = next_phase(now, 180);
    double k0 = astro_moon_km(now), k1 = astro_moon_km(now + 21600);
    s_sky.perigee = 0;
    for (int i = 2; i <= 32 * 4 && !s_sky.perigee; i++) {
      double k2 = astro_moon_km(now + i * 21600);
      if (k1 < k0 && k1 <= k2) s_sky.perigee = now + (i - 1) * 21600;
      k0 = k1;
      k1 = k2;
    }
    s_sky.super = s_sky.fullmoon && astro_moon_km(s_sky.fullmoon) < 362000;  // the usual "supermoon" line
  }
  s_sky.age_x10 = (int)(g_astro.moon_elong / 360 * 295.3);
  // solunar: the next two majors (the moon's upper and lower transits) and minors (moonrise and moonset),
  // from an hour ago, so a day with only one of each still shows two (the second can be tomorrow)
  s_sky.major[0] = s_sky.major[1] = s_sky.minor[0] = s_sky.minor[1] = 0;
  if (g_place.known) {
    time_t t0 = (now - 3600) / 900 * 900;
    AstroState c;
    astro_compute(t0, &c);
    double h0 = wrap180(lon - c.moon_lon), m0 = moon_alt(t0, lat, lon);
    int nmaj = 0, nmin = 0;
    for (int i = 1; i <= 144 && (nmaj < 2 || nmin < 2); i++) {
      time_t t = t0 + i * 900;
      astro_compute(t, &c);
      double h1 = wrap180(lon - c.moon_lon), m1 = moon_up(&c, lat, lon);
      if (nmaj < 2 && ((h0 < 0 && h1 >= 0 && h1 - h0 < 90) ||
                       (h0 > 90 && h1 < -90))) {  // upper transit, or lower (wrapping past 180)
        double to = h0 < 0 ? -h0 : 180 - h0, all = wrap180(h1 - h0);
        s_sky.major[nmaj++] = t - 900 + (time_t)(900 * to / all);
      }
      if (nmin < 2 && ((m0 < 0) != (m1 < 0))) s_sky.minor[nmin++] = t - (time_t)(900 * m1 / (m1 - m0));
      h0 = h1;
      m0 = m1;
    }
  }
  return &s_sky;
}
static void format_date(char *b, size_t n, time_t t) {  // "Fri 9 Jan"
  if (!t) {
    snprintf(b, n, "--");
    return;
  }
  struct tm *q = localtime(&t);
  switch (g_settings.date_format) {
  case 1: snprintf(b, n, "%s %s %d", DAYS[q->tm_wday], MONTHS[q->tm_mon], q->tm_mday); break;
  case 2: snprintf(b, n, "%s %d/%d", DAYS[q->tm_wday], q->tm_mday, q->tm_mon + 1); break;
  case 3: snprintf(b, n, "%s %d/%d", DAYS[q->tm_wday], q->tm_mon + 1, q->tm_mday); break;
  case 4: snprintf(b, n, "%s %02d-%02d", DAYS[q->tm_wday], q->tm_mon + 1, q->tm_mday); break;
  default: snprintf(b, n, "%s %d %s", DAYS[q->tm_wday], q->tm_mday, MONTHS[q->tm_mon]);
  }
}
static void format_days_until(char *b, size_t n, time_t t) {  // "3d", "today" as "0d"; "--" unknown
  if (!t) {
    snprintf(b, n, "--");
    return;
  }
  time_t now = time(NULL);
  struct tm a = *localtime(&now), z = *localtime(&t);
  a.tm_hour = z.tm_hour = 12;
  a.tm_min = z.tm_min = a.tm_sec = z.tm_sec = 0;
  snprintf(b, n, "%dd", (int)((mktime(&z) - mktime(&a) + 43200) / 86400));
}
static void format_equation_of_time(char *b, size_t n, int s) {
  int a = s < 0 ? -s : s;
  snprintf(b, n, "%c%dm%02d", s < 0 ? '-' : '+', a / 60, a % 60);
}
static void draw_sky_view(void) {
  char b[24], t1[10], t2[10];
  view_title("SKY");
  const Sky *k = sky_events();
  bool have = g_place.known;
  int cap = 26;
  format_time_or_dashes(t1, sizeof t1, have, k->noon);
  draw_label_and_value(cap, "Solar noon", t1, LIGHT_GREY, WHITE);
  cap += 18;
  if (have) {
    format_minute_of_day(t1, sizeof t1, k->solar_min);
    strcat(t1, am_pm(k->solar_min / 60, false));
  } else
    strcpy(t1, "--:--");
  draw_label_and_value(cap, "Solar time", t1, LIGHT_GREY, WHITE);
  cap += 18;
  format_equation_of_time(b, sizeof b, k->eot_s);
  draw_label_and_value(cap, "Sun vs clock", b, LIGHT_GREY, WHITE);
  cap += 18;
  static const char *SEAS[4] = {"Equinox", "Solstice", "Equinox", "Solstice"};
  format_date(b, sizeof b, k->season);
  draw_label_and_value(cap, SEAS[k->season_kind & 3], b, LIGHT_GREY, WHITE);
  cap += 18;
  draw_label_and_value(cap, "Sun sign", ZODIAC_SIGNS[k->sign], LIGHT_GREY, WHITE);
  cap += 18;
  cap += 3;
  gfx_hline(0, SCREEN_WIDTH - 1, cap - 4, DARK_GREY);  // clear of the tails of g and y above it
  snprintf(b, sizeof b, "%d.%d days", k->age_x10 / 10, k->age_x10 % 10);
  draw_label_and_value(cap, "Moon age", b, LIGHT_GREY, WHITE);
  cap += 18;
  format_date(b, sizeof b, k->newmoon);
  draw_label_and_value(cap, "New moon", b, LIGHT_GREY, WHITE);
  cap += 18;
  if (k->super) {
    format_date(b, sizeof b, k->fullmoon);
    draw_label_and_value(cap, "Supermoon", b, YELLOW, WHITE);
  }  // the next full moon, close to us
  else {
    format_date(b, sizeof b, k->perigee);
    draw_label_and_value(cap, "Perigee", b, LIGHT_GREY, WHITE);
  }
  cap += 18;
  cap += 3;
  gfx_hline(0, SCREEN_WIDTH - 1, cap - 4, DARK_GREY);  // clear of the tails of g and y above it
  format_time_tight(t1, sizeof t1, k->major[0] != 0, k->major[0]);
  format_time_tight(t2, sizeof t2, k->major[1] != 0, k->major[1]);
  snprintf(b, sizeof b, "%s %s", t1, t2);
  draw_label_and_value(cap, "Major", b, LIGHT_GREY, WHITE);
  cap += 18;
  format_time_tight(t1, sizeof t1, k->minor[0] != 0, k->minor[0]);
  format_time_tight(t2, sizeof t2, k->minor[1] != 0, k->minor[1]);
  snprintf(b, sizeof b, "%s %s", t1, t2);
  draw_label_and_value(cap, "Minor", b, LIGHT_GREY, WHITE);
  if (LL_APP) {  // the button to the sky map (the face opens it from a flick or swipe setting instead)
    const char *m = "Tap for the sky map";
    gfx_text(FONT_SMALL, (SCREEN_WIDTH * 4 - gfx_text_width_q(FONT_SMALL, m)) / 2, 216, m, LIGHT_GREY);
  }
}

// ---------------------------------------------------------------- sky map
// The sky above you right now, as a round star chart: the middle is straight up, the edge is the horizon,
// and everything sits on the side of the screen that points its way, like a compass. Held flat, the way
// the top of the watch points is at the top. Face down above your head it lines up with the real sky: PebbleOS
// tilt-compensates the heading and turns it 180 degrees when the watch is face down (ecompass service.c),
// so there the reported heading is the way the bottom of the watch points.
// Sun, moon, the five bright planets, the brightest stars and five constellations.
#include "gen_sky.h"
static void horizontal_position(
    double lat, double lon, double dec, double slon, double *alt, double *az) {  // from the point under it
  double h = lon - slon;
  *alt = a_asin(a_sin(lat) * a_sin(dec) + a_cos(lat) * a_cos(dec) * a_cos(h));
  *az = a_fmod360(a_atan2(-a_cos(dec) * a_sin(h), a_cos(lat) * a_sin(dec) - a_sin(lat) * a_cos(dec) * a_cos(h)));
}
// Three ways to show it, picked by how you hold the watch: flat (face up) the round chart turned like a
// compass; on its side the sky ahead of you down to the horizon; face down above your head the round chart
// lined up with the sky behind the watch.
enum { LAID_FLAT, HELD_UP, HELD_OVERHEAD };
static int s_hold;
#define DISC_X 100
#define DISC_Y 118
#define DISC_RADIUS 98
#define HORIZON_Y 192  // ahead: the horizon line
#define AHEAD_TOP_Y 24  // ahead: 75 degrees up
#define AHEAD_DEGREES 120  // ahead: degrees across
static int s_facing;  // the way you face, degrees
// Where a point would be in the current view, even below the horizon (for the moon's lit side).
static void project(double alt, double az, double *x, double *y) {
  if (s_hold == HELD_UP) {
    double da = a_fmod360(az - s_facing + 540) - 180;
    *x = SCREEN_WIDTH / 2 + da * SCREEN_WIDTH / AHEAD_DEGREES;
    *y = HORIZON_Y - alt * (HORIZON_Y - AHEAD_TOP_Y) / 75;
    return;
  }
  double r = DISC_RADIUS * (90 - alt) / 90, t = az - s_facing, dx = r * a_sin(t), dy = -r * a_cos(t);
  if (s_hold == HELD_OVERHEAD) dy = -dy;  // face down, PebbleOS reports the heading turned 180 (see the note above)
  *x = DISC_X + dx;
  *y = DISC_Y + dy;
}
static bool project_to_pixel(double alt, double az, int *x, int *y) {
  if (s_hold == HELD_UP) {
    double da = a_fmod360(az - s_facing + 540) - 180;
    if (alt < 0 || alt > 75 || da < -AHEAD_DEGREES / 2 || da > AHEAD_DEGREES / 2) return false;
    *x = SCREEN_WIDTH / 2 + (int)(da * SCREEN_WIDTH / AHEAD_DEGREES);
    *y = HORIZON_Y - (int)(alt * (HORIZON_Y - AHEAD_TOP_Y) / 75);
    return true;
  }
  if (alt < 0) return false;
  double r = DISC_RADIUS * (90 - alt) / 90, t = az - s_facing;
  int dx = (int)(r * a_sin(t)), dy = -(int)(r * a_cos(t));
  if (s_hold == HELD_OVERHEAD) dy = -dy;  // face down, PebbleOS reports the heading turned 180 (see the note above)
  *x = DISC_X + dx;
  *y = DISC_Y + dy;
  return true;
}
// Tilt only picks the view, and only once the watch has clearly been held the new way for half a second
// (5 samples at 10 Hz). Within a view, tilting changes nothing: the flat and above-you views always show
// the whole sky and turn only with the compass.
static void on_tilt(AccelData *d, uint32_t n) {
  static int cand = -1, cnt;
  if (!n || d->did_vibrate) return;
  int z = d->z, m = -1;
  if (z < -600)
    m = LAID_FLAT;
  else if (z > 600)
    m = HELD_OVERHEAD;
  else if (z > -300 && z < 300)
    m = HELD_UP;  // in between: keep it
  if (m < 0 || m == s_hold) {
    cand = -1;
    return;
  }
  if (m != cand) {
    cand = m;
    cnt = 0;
  }
  if (++cnt >= 5) {
    s_hold = m;
    cand = -1;
    layer_mark_dirty(s_canvas);
  }
}
static bool s_tilt_sensor_on;
static void sky_map_set_tilt_sensor(bool on) {
  if (on == s_tilt_sensor_on) return;
  s_tilt_sensor_on = on;
  if (on) {
    accel_data_service_subscribe(1, on_tilt);
    accel_service_set_sampling_rate(ACCEL_SAMPLING_10HZ);
  } else
    accel_data_service_unsubscribe();
}
static int16_t s_taken[96][4];
static int s_taken_count;
static bool is_free(int x0, int y0, int x1, int y1) {
  if (x0 < 1 || x1 > SCREEN_WIDTH - 2 || y0 < 23) return false;
  for (int i = 0; i < s_taken_count; i++)
    if (x0 < s_taken[i][2] && s_taken[i][0] < x1 && y0 < s_taken[i][3] && s_taken[i][1] < y1) return false;
  return true;
}
static void reserve(int x0, int y0, int x1, int y1) {
  if (s_taken_count < 96) {
    int16_t *b = s_taken[s_taken_count++];
    b[0] = x0;
    b[1] = y0;
    b[2] = x1;
    b[3] = y1;
  }
}
// A label beside a point (right, left, below, above), only where it doesn't cover another label or a body.
static void draw_label(int font, int x, int y, int gap, const char *t, uint8_t c) {
  int w = gfx_text_width_q(font, t) / 4, h = font == FONT_SMALL ? 10 : 13;
  // right, left, below, above, then the four corners
  int tx[8] = {x + gap, x - gap - w, x - w / 2, x - w / 2, x + gap - 2, x - gap - w + 2, x + gap - 2, x - gap - w + 2};
  int ty[8] = {y - h / 2, y - h / 2, y + gap, y - gap - h, y + gap - 3, y + gap - 3, y - gap - h + 3, y - gap - h + 3};
  for (int i = 0; i < 8; i++)
    if (is_free(tx[i], ty[i] - 1, tx[i] + w, ty[i] + h + 1)) {
      reserve(tx[i], ty[i] - 1, tx[i] + w, ty[i] + h + 1);
      gfx_text(font, tx[i] * 4, ty[i], t, c);
      return;
    }
  if (font == FONT_ROW) draw_label(FONT_SMALL, x, y, gap, t, c);  // a planet's name in the small letters before none
}
static void draw_disc(int x, int y, int r, uint8_t c) {
  for (int dy = -r; dy <= r; dy++)
    for (int dx = -r; dx <= r; dx++)
      if (dx * dx + dy * dy <= r * r + r) gfx_pixel(x + dx, y + dy, c);
}
static void draw_skymap_view(void) {
  static const char *const DIR8[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  time_t now = time(NULL);
  // Any reading is used, even while the compass still needs calibrating (it says so in the corner), so
  // the chart always turns with the watch.
  bool have = g_place.known, head = s_have_heading && s_heading.compass_status != CompassStatusUnavailable,
       ahead = s_hold == HELD_UP;
  double lat = g_place.latitude_e4 / 1e4, lon = g_place.longitude_e4 / 1e4;
  s_facing = head ? ((s_shown_heading_x10 + 5) / 10 +
                     (g_place.declination_x10 + (g_place.declination_x10 >= 0 ? 5 : -5)) / 10 + 720) %
                        360
                  : (lat < 0 ? 0 : 180);  // no compass: face the equator
  static time_t at;
  static AstroState as;
  if (!at || now - at >= 60 || now < at) {
    astro_compute(now, &as);
    astro_planets(now, &as);
    at = now;
  }
  double sun_alt, sun_az;
  horizontal_position(lat, lon, as.sun_dec, as.sun_lon, &sun_alt, &sun_az);
  view_title(ahead ? "SKY AHEAD" : "SKY MAP");
  if (!have) {
    const char *m = "Needs your location";
    gfx_text(FONT_ROW, (SCREEN_WIDTH * 4 - gfx_text_width_q(FONT_ROW, m)) / 2, 110, m, LIGHT_GREY);
    return;
  }
  uint8_t sky = sun_alt > 0 ? 0xC6 : sun_alt > -12 ? 0xC2 : 0xC1;  // dark blue at night, lighter in twilight and day
  if (ahead) {  // sky fading to the horizon, then the ground
    for (int y = 22; y < HORIZON_Y;
         y++) {  // black overhead, a dithered band, then the sky's colour down to the horizon
      int k = (y - 22) * 4 / (HORIZON_Y - 22);
      for (int x = 0; x < SCREEN_WIDTH; x++)
        gfx_pixel(x, y, k == 0 ? BLACK : k == 1 ? (((x + y) & 1) ? 0xC1 : BLACK) : k == 2 ? 0xC1 : sky);
    }
    gfx_fill(0, HORIZON_Y, SCREEN_WIDTH - 1, 227, 0xC4);
    gfx_hline(0, SCREEN_WIDTH - 1, HORIZON_Y, 0xD9);
  } else {
    for (int dy = -DISC_RADIUS; dy <= DISC_RADIUS; dy++) {
      int dx = 0;
      while ((dx + 1) * (dx + 1) + dy * dy <= DISC_RADIUS * DISC_RADIUS) dx++;
      gfx_hline(DISC_X - dx, DISC_X + dx, DISC_Y + dy, sky);
      gfx_pixel(DISC_X - dx, DISC_Y + dy, 0xD6);
      gfx_pixel(DISC_X + dx, DISC_Y + dy, 0xD6);
    }
    for (int dx = -DISC_RADIUS; dx <= DISC_RADIUS; dx++) {  // the rim's top and bottom
      int dy = 0;
      while ((dy + 1) * (dy + 1) + dx * dx <= DISC_RADIUS * DISC_RADIUS) dy++;
      gfx_pixel(DISC_X + dx, DISC_Y - dy, 0xD6);
      gfx_pixel(DISC_X + dx, DISC_Y + dy, 0xD6);
    }
  }
  s_taken_count = 0;
  // N E S W first, so nothing else takes their place: on the rim, or along the horizon when looking ahead
  for (int d = 0; d < 360; d += 45) {
    if (!ahead && d % 90) continue;
    int x, y;
    const char *t = DIR8[d / 45];
    int w = gfx_text_width_q(FONT_ROW, t) / 4;
    if (ahead) {
      double da = a_fmod360(d - s_facing + 540) - 180;
      if (da < -AHEAD_DEGREES / 2 || da > AHEAD_DEGREES / 2) continue;
      x = SCREEN_WIDTH / 2 + (int)(da * SCREEN_WIDTH / AHEAD_DEGREES);
      y = HORIZON_Y + 12;
    } else {
      double t2 = d - s_facing;
      int dx = (int)(DISC_RADIUS * a_sin(t2)), dy = -(int)(DISC_RADIUS * a_cos(t2));
      if (s_hold == HELD_OVERHEAD) dy = -dy;  // face down, PebbleOS reports the heading turned 180 (see the note above)
      x = DISC_X + dx;
      y = DISC_Y + dy;
      if (x - w / 2 - 2 < 0) x = w / 2 + 2;
      if (x + w / 2 + 2 > SCREEN_WIDTH - 1) x = SCREEN_WIDTH - 3 - w / 2;
      if (y + 7 > 227) y = 220;
      gfx_fill(x - w / 2 - 2, y - 7, x + w / 2 + 1, y + 6, BLACK);  // a gap in the rim
    }
    gfx_text(FONT_ROW, (x - w / 2) * 4, y - 5, t, d ? WHITE : RED);
    reserve(x - w / 2 - 2, y - 7, x + w / 2 + 2, y + 7);
  }
  // where everything is: the stars from their place in the sky and the time, the rest from astro
  double gmst = a_fmod360(280.46061837 + 360.98564736629 * ((now - 946728000) / 86400.0));
  enum { NS = sizeof SKY_STARS / sizeof SKY_STARS[0] };
  static int16_t sx[NS], sy[NS];
  static bool up[NS];
  for (int i = 0; i < NS; i++) {
    double alt, az, sl = a_fmod360(SKY_STARS[i].ra / 100.0 - gmst + 540) - 180;
    horizontal_position(lat, lon, SKY_STARS[i].dec / 100.0, sl, &alt, &az);
    int x, y;
    up[i] = project_to_pixel(alt, az, &x, &y);
    sx[i] = x;
    sy[i] = y;
    if (up[i] && SKY_STARS[i].mag < 25) reserve(x - 1, y - 1, x + 3, y + 3);  // keep names off the brighter stars
  }
  struct {
    const char *name;
    double dec, slon;
    uint8_t c;
    int r;
  } B[7] = {
      {"Sun", as.sun_dec, as.sun_lon, YELLOW, 6},
      {"Moon", as.moon_dec, as.moon_lon, LIGHT_GREY, 6},
      {"Mercury", as.pl_dec[0], as.pl_lon[0], LIGHT_GREY, 3},
      {"Venus", as.pl_dec[1], as.pl_lon[1], PALE_YELLOW, 4},
      {"Mars", as.pl_dec[2], as.pl_lon[2], 0xF4, 4},
      {"Jupiter", as.pl_dec[3], as.pl_lon[3], 0xF9, 5},
      {"Saturn", as.pl_dec[4], as.pl_lon[4], 0xFD, 4}};
  int bx[7], by[7];
  bool bup[7];
  for (int i = 0; i < 7; i++) {
    double alt, az;
    horizontal_position(lat, lon, B[i].dec, B[i].slon, &alt, &az);
    bup[i] = project_to_pixel(alt, az, &bx[i], &by[i]);
    if (bup[i])
      reserve(bx[i] - B[i].r - 1, by[i] - B[i].r - 1, bx[i] + B[i].r + 1, by[i] + B[i].r + 1);  // keep labels off them
  }
  for (unsigned i = 0; i < sizeof SKY_LINES / sizeof SKY_LINES[0]; i++) {  // constellation lines
    int a = SKY_LINES[i][0], b = SKY_LINES[i][1];
    if (up[a] && up[b]) gfx_line(sx[a], sy[a], sx[b], sy[b], 0xD6);
  }
  for (int i = 0; i < NS; i++) {  // stars: bigger for brighter
    if (!up[i]) continue;
    int m = SKY_STARS[i].mag, x = sx[i], y = sy[i];
    gfx_pixel(x, y, m < 25 ? WHITE : LIGHT_GREY);
    if (m < 15) {
      gfx_pixel(x + 1, y, WHITE);
      gfx_pixel(x, y + 1, WHITE);
      gfx_pixel(x + 1, y + 1, WHITE);
    }
    if (m < 5) {
      gfx_pixel(x - 1, y, WHITE);
      gfx_pixel(x, y - 1, WHITE);
      gfx_pixel(x + 2, y, WHITE);
      gfx_pixel(x, y + 2, WHITE);
    }
  }
  for (int i = 0; i < 7; i++) {  // the sun, moon and planets
    if (!bup[i]) continue;
    int x = bx[i], y = by[i], r = B[i].r;
    if (i == 6) gfx_line(x - r - 4, y + 2, x + r + 4, y - 2, 0xE9);  // Saturn's ring
    draw_disc(x, y, r + 1, BLACK);
    draw_disc(x, y, r, B[i].c);
    if (i == 5) gfx_hline(x - r + 1, x + r - 1, y, 0xE4);  // Jupiter's band
    if (i == 1) {  // the moon's phase, tilted as in the real sky, with a curved edge
      // The lit side faces the sun along the great circle through both (not a straight line on the chart,
      // which the round projection bends): take a point 2 degrees from the moon towards the sun and see
      // which way it lies from the moon in this view.
      double salt, saz, malt, maz, mx2, my2, px2, py2;
      horizontal_position(lat, lon, as.sun_dec, as.sun_lon, &salt, &saz);
      horizontal_position(lat, lon, as.moon_dec, as.moon_lon, &malt, &maz);
      double vm[3] = {a_cos(malt) * a_sin(maz), a_cos(malt) * a_cos(maz), a_sin(malt)};
      double vs[3] = {a_cos(salt) * a_sin(saz), a_cos(salt) * a_cos(saz), a_sin(salt)};
      double d = vm[0] * vs[0] + vm[1] * vs[1] + vm[2] * vs[2], vt[3], tl = 0;
      for (int j = 0; j < 3; j++) {
        vt[j] = vs[j] - d * vm[j];
        tl += vt[j] * vt[j];
      }
      tl = a_sqrt(tl);
      double vp[3];
      for (int j = 0; j < 3; j++) vp[j] = vm[j] * a_cos(2) + (tl > 1e-6 ? vt[j] / tl : 0) * a_sin(2);
      project(malt, maz, &mx2, &my2);
      project(a_asin(vp[2]), a_fmod360(a_atan2(vp[0], vp[1])), &px2, &py2);
      double ux = px2 - mx2, uy = py2 - my2, ul = a_sqrt(ux * ux + uy * uy);
      if (ul < 0.001) {
        ux = 1;
        uy = 0;
      } else {
        ux /= ul;
        uy /= ul;
      }
      double k =
          1 - 2 * (1 - a_cos(as.moon_elong)) / 2;  // where the edge crosses the middle line: 1 new, 0 half, -1 full
      for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
          if (dx * dx + dy * dy > r * r + r) continue;
          double u = dx * ux + dy * uy, v = -dx * uy + dy * ux, w = r * r - v * v;
          if (u <= k * a_sqrt(w > 0 ? w : 0)) gfx_pixel(x + dx, y + dy, DARK_GREY);
        }
    }
  }
  reserve(0, 212, SCREEN_WIDTH - 1, 227);  // the corner texts at the bottom
  // names: planets first so they always get room, then constellations, then the brightest stars
  for (int i = 0; i < 7; i++)
    if (bup[i]) draw_label(FONT_ROW, bx[i], by[i], B[i].r + 3, B[i].name, B[i].c);
  for (unsigned i = 0; i < sizeof SKY_CONS / sizeof SKY_CONS[0]; i++) {
    const uint8_t *k = SKY_CONS[i].s;
    if (!up[k[0]] || !up[k[1]] || !up[k[2]]) continue;
    draw_label(
        FONT_SMALL, (sx[k[0]] + sx[k[1]] + sx[k[2]]) / 3, (sy[k[0]] + sy[k[1]] + sy[k[2]]) / 3, 8, SKY_CONS[i].name,
        0xDB);
  }
  for (int i = 0; i < NS; i++)
    if (up[i] && SKY_STARS[i].name) draw_label(FONT_SMALL, sx[i], sy[i], 4, SKY_STARS[i].name, LIGHT_GREY);
  // the corners: which way you face, and whether the compass is working
  char b[16];
  if (!head)
    strcpy(b, "No compass");
  else if (s_heading.compass_status == CompassStatusDataInvalid)
    strcpy(b, "Calibrating");
  else
    snprintf(
        b, sizeof b, s_heading.compass_status == CompassStatusCalibrating ? "~%d\xc2\xb0" : "%d\xc2\xb0",
        s_hold == HELD_OVERHEAD ? (s_facing + 180) % 360 : s_facing);  // where the top of the watch points
  if (!ahead) {
    gfx_text(FONT_SMALL, 4, 216, s_hold == HELD_OVERHEAD ? "Above you" : "Held flat", LIGHT_GREY);
    gfx_text(FONT_SMALL, (SCREEN_WIDTH - 2) * 4 - gfx_text_width_q(FONT_SMALL, b), 216, b, LIGHT_GREY);
  } else
    gfx_text(FONT_SMALL, (SCREEN_WIDTH - 2) * 4 - gfx_text_width_q(FONT_SMALL, b), 216, b, LIGHT_GREY);
}

// ---------------------------------------------------------------- custom rows
// A custom row shows up to four items picked in settings, laid out left to right: the first at the left
// edge, the last at the right edge, the rest spread evenly. Items that don't fit are dropped from the end.
// Minutes since you last walked about (a minute with 30 or more steps), up to STILL_MAX_MIN; -1 if the
// watch has no step history. Two hours is as far back as the minute history is read.
#define STILL_MAX_MIN 120
static int still_minutes(time_t now) {
  static HealthMinuteData md[STILL_MAX_MIN];
  time_t a = now - STILL_MAX_MIN * 60, z = now;
  uint32_t got = health_service_get_minute_history(md, STILL_MAX_MIN, &a, &z);
  if (!got) return -1;
  int last = -1;
  for (int i = 0; i < (int)got; i++)
    if (!md[i].is_invalid && md[i].steps >= 30) last = i;
  if (last < 0) return STILL_MAX_MIN;
  return (int)((z - (a + (last + 1) * 60)) / 60);
}

enum {
  ITEM_NONE,
  ITEM_WATCH_BATTERY,
  ITEM_WATCH_TIME_LEFT,
  ITEM_PHONE_BATTERY,
  ITEM_PHONE_TIME_LEFT,
  ITEM_CONNECTION,
  ITEM_HEART_RATE,
  ITEM_STEPS,
  ITEM_SLEEP,
  ITEM_TEMPERATURE,
  ITEM_UV,
  ITEM_WIND,
  ITEM_RAIN_CHANCE,
  ITEM_SUNRISE,
  ITEM_SUNSET,
  ITEM_NEXT_SUN_EVENT,
  ITEM_DAYLIGHT_LEFT,
  ITEM_SECOND_TIME,
  ITEM_NEXT_TIDE,
  ITEM_HIGH_TIDE,
  ITEM_LOW_TIDE,
  ITEM_ELEVATION,
  // sky (worked out on the watch)
  ITEM_SOLAR_NOON,
  ITEM_SOLAR_TIME,
  ITEM_EQUATION_OF_TIME,
  ITEM_NEXT_SEASON,
  ITEM_ZODIAC_SIGN,
  ITEM_MOON_AGE,
  ITEM_MOONRISE,
  ITEM_NEW_MOON,
  ITEM_FULL_MOON,
  ITEM_PERIGEE,
  ITEM_FISHING_TIME,
  // health
  ITEM_ACTIVE_TIME,
  ITEM_DISTANCE,
  ITEM_CALORIES,
  ITEM_DEEP_SLEEP,
  ITEM_TIME_STILL,
  // sea and weather extras (Open-Meteo)
  ITEM_TIDE_HEIGHT,
  ITEM_SEA_TEMPERATURE,
  ITEM_WAVES,
  ITEM_RAIN_IN,
  ITEM_PRESSURE,
  ITEM_HUMIDITY,
  ITEM_DEW_POINT,
  ITEM_AIR_QUALITY,
  // dates
  ITEM_COUNTDOWN,
  ITEM_NEXT_HOLIDAY,
  // the watch's own alarms
  ITEM_ALARM,
  ITEM_COUNT
};
static bool is_item_id(int id) { return id < ITEM_COUNT || (id >= FIRST_PLUGIN_ITEM && id < PLUGIN_ITEMS_END); }
// drawn before the text: an icon, a small label (lab: UV, ALT, NOON...), a battery; or no text; or red text alone; or
// text alone
enum { KIND_ICON, KIND_LABEL, KIND_WATCH_BATTERY, KIND_PHONE_BATTERY, KIND_ICON_ONLY, KIND_RED, KIND_TEXT };
typedef struct {
  int8_t icon;
  uint8_t kind;
  uint8_t icol;
  char txt[12];
  const char *lab;
} ItemContent;
static bool s_for_popup;  // true while map pop-ups are laid out and drawn (they shorten some values)
static void sun_event(
    time_t now, int which, int *icon, char *b, size_t n) {  // which: 0 sunrise, 1 sunset, 2 next of either
  strcpy(b, "--:--");
  *icon = which == 1 ? IC_SUN_DOWN : IC_SUN_UP;
  if (!g_place.known) return;
  time_t best = 0;
  for (int d = 0; d <= (which == 2 ? 1 : 0); d++) {
    struct tm noon = *localtime(&now);
    noon.tm_mday += d;
    noon.tm_hour = 12;
    noon.tm_min = 0;
    noon.tm_sec = 0;
    time_t r, st;
    if (!astro_sun_events(mktime(&noon), g_place.latitude_e4 / 1e4, g_place.longitude_e4 / 1e4, &r, &st)) continue;
    if (which == 0)
      best = r;
    else if (which == 1)
      best = st;
    else {
      if (r > now && (!best || r < best)) {
        best = r;
        *icon = IC_SUN_UP;
      }
      if (st > now && (!best || st < best)) {
        best = st;
        *icon = IC_SUN_DOWN;
      }
    }
  }
  if (best) format_clock(b, n, best, false);
}
static void next_tide(time_t now, int want, int *icon, char *b, size_t n) {  // want: 0 either, 1 high, 2 low
  strcpy(b, "--:--");
  *icon = want == 2 ? IC_TIDE_LO : IC_TIDE_HI;
  for (int i = 0; i < g_place.tide_count; i++)
    if (g_place.tide_times[i] >= now) {
      bool hi = (g_place.tide_is_high >> i) & 1;
      if (want == 1 && !hi) continue;
      if (want == 2 && hi) continue;
      *icon = hi ? IC_TIDE_HI : IC_TIDE_LO;
      format_clock(b, n, g_place.tide_times[i], false);
      return;
    }
}
// Fills an item; false when it has nothing to show right now (Bluetooth off, phone battery unknown).
static bool item_content(int id, ItemContent *it) {
  time_t now = time(NULL);
  int icon = -1;
  char *b = it->txt;
  size_t n = sizeof it->txt;
  it->kind = KIND_ICON;
  it->icol = 0;
  b[0] = 0;
  it->lab = NULL;
  switch (id) {
  case ITEM_WATCH_BATTERY:
    it->kind = KIND_WATCH_BATTERY;
    top_left_text(0, b, n);
    break;
  case ITEM_WATCH_TIME_LEFT:
    it->kind = KIND_WATCH_BATTERY;
    top_left_text(1, b, n);
    break;
  case ITEM_PHONE_BATTERY:
    if (g_phone_percent < 0) return false;
    it->kind = KIND_PHONE_BATTERY;
    top_left_text(2, b, n);
    break;
  case ITEM_PHONE_TIME_LEFT:
    if (g_phone_percent < 0) return false;
    it->kind = KIND_PHONE_BATTERY;
    top_left_text(3, b, n);
    break;
  case ITEM_CONNECTION:
    if (!g_phone_connected) return false;
    it->kind = KIND_ICON_ONLY;
    icon = IC_BT;
    break;
  case ITEM_HEART_RATE: {
    HealthValue hr = health_service_peek_current_value(HealthMetricHeartRateBPM);
    if (hr > 0)
      snprintf(b, n, "%d", (int)hr);
    else
      strcpy(b, "--");
    icon = IC_HEART;
    if (s_for_popup && hr >= 100) it->kind = KIND_RED;  // on the map: 100+ in red, without the heart
    break;
  }
  case ITEM_STEPS:
    icon = IC_WALK;
    health_refresh();
    if (g_health.steps < 10000)
      snprintf(b, n, "%d", (int)g_health.steps);
    else if (s_for_popup)
      snprintf(b, n, "%dk", (int)(g_health.steps / 1000));  // on the map: whole thousands
    else
      snprintf(b, n, "%d.%dk", (int)(g_health.steps / 1000), (int)(g_health.steps % 1000 / 100));
    break;
  case ITEM_SLEEP:
    icon = IC_SLEEP;
    health_refresh();
    format_sleep(b, n, g_health.sleep);
    break;
  case ITEM_TEMPERATURE: {
    icon = weather_icon();
    int16_t t10 = shown_temperature_x10();
    if (t10 == INT16_MIN)
      strcpy(b, "--°");
    else
      snprintf(b, n, "%d°", shown_degrees(t10));
    break;
  }
  case ITEM_UV:
    it->kind = KIND_LABEL;
    it->lab = "UV";
    if (g_place.uv >= 0)
      snprintf(b, n, "%d", g_place.uv);
    else
      strcpy(b, "-");
    break;
  case ITEM_WIND:
    icon = wind_icon();
    if (g_place.wind >= 0)
      snprintf(b, n, "%d", shown_wind_speed(g_place.wind));
    else
      strcpy(b, "--");
    break;
  case ITEM_RAIN_CHANCE:
    icon = IC_UMBRELLA;
    if (rain_is_soon()) it->icol = 0xDB;
    if (g_place.rain >= 0)
      snprintf(b, n, "%d%%", g_place.rain);
    else
      strcpy(b, "--%");
    break;
  case ITEM_SUNRISE: sun_event(now, 0, &icon, b, n); break;
  case ITEM_SUNSET: sun_event(now, 1, &icon, b, n); break;
  case ITEM_NEXT_SUN_EVENT: sun_event(now, 2, &icon, b, n); break;
  case ITEM_DAYLIGHT_LEFT: {
    char l4[4];
    sun_countdown(now, l4, b);
    icon = strcmp(l4, "DAY") ? IC_SUN_UP : IC_SUN_DOWN;
    break;
  }
  case ITEM_SECOND_TIME: {
    icon = IC_GLOBE;
    time_t u = now + second_offset(now) * 60;
    struct tm *g = gmtime(&u);
    format_minute_of_day(b, n, g->tm_hour * 60 + g->tm_min);
    break;
  }
  case ITEM_NEXT_TIDE: next_tide(now, 0, &icon, b, n); break;
  case ITEM_HIGH_TIDE: next_tide(now, 1, &icon, b, n); break;
  case ITEM_LOW_TIDE: next_tide(now, 2, &icon, b, n); break;
  case ITEM_ELEVATION:
    it->kind = KIND_LABEL;
    it->lab = "ALT";
    if (g_place.elevation == INT16_MIN)
      strcpy(b, "--m");
    else if (g_settings.units)
      snprintf(b, n, "%dft", (int)(g_place.elevation * 3281 / 1000));
    else
      snprintf(b, n, "%dm", g_place.elevation);
    break;
  // sky: small label, then the value
  case ITEM_SOLAR_NOON:
    it->kind = KIND_LABEL;
    it->lab = "NOON";
    if (g_place.known)
      format_clock(b, n, sky_events()->noon, false);
    else
      snprintf(b, n, "--:--");
    break;
  case ITEM_SOLAR_TIME:
    it->kind = KIND_LABEL;
    it->lab = "SOLAR";
    if (g_place.known)
      format_minute_of_day(b, n, sky_events()->solar_min);
    else
      strcpy(b, "--:--");
    break;
  case ITEM_EQUATION_OF_TIME:
    it->kind = KIND_LABEL;
    it->lab = "EoT";
    format_equation_of_time(b, n, sky_events()->eot_s);
    break;
  case ITEM_NEXT_SEASON: {
    const Sky *k = sky_events();
    it->kind = KIND_LABEL;
    it->lab = k->season_kind & 1 ? "SOLST" : "EQNX";
    format_days_until(b, n, k->season);
    break;
  }
  case ITEM_ZODIAC_SIGN:
    it->kind = KIND_TEXT;
    snprintf(b, n, "%s", ZODIAC_SIGNS[sky_events()->sign]);
    break;
  case ITEM_MOON_AGE:
    it->kind = KIND_LABEL;
    it->lab = "MOON";
    snprintf(b, n, "%dd", (sky_events()->age_x10 + 5) / 10);
    break;
  case ITEM_MOONRISE: {  // the next moonrise or moonset
    it->kind = KIND_LABEL;
    it->lab = "MR";
    strcpy(b, "--:--");
    if (!g_place.known) break;
    double lat = g_place.latitude_e4 / 1e4, lon = g_place.longitude_e4 / 1e4, prev = moon_alt(now, lat, lon);
    for (int i = 1; i <= 104; i++) {
      double a = moon_alt(now + i * 900, lat, lon);
      if ((prev < 0) != (a < 0)) {
        it->lab = a >= 0 ? "MR" : "MS";
        format_clock(b, n, now + i * 900 - (time_t)(900 * a / (a - prev)), false);
        break;
      }
      prev = a;
    }
    break;
  }
  case ITEM_NEW_MOON:
    it->kind = KIND_LABEL;
    it->lab = "NEW";
    format_days_until(b, n, sky_events()->newmoon);
    break;
  case ITEM_FULL_MOON:
    it->kind = KIND_LABEL;
    it->lab = "FULL";
    format_days_until(b, n, sky_events()->fullmoon);
    break;
  case ITEM_PERIGEE: {
    const Sky *k = sky_events();
    it->kind = KIND_LABEL;
    it->lab = k->super ? "SUPER" : "PERI";
    format_days_until(b, n, k->super ? k->fullmoon : k->perigee);
    break;
  }
  case ITEM_FISHING_TIME: {  // the next solunar period today: major (2 h) or minor (1 h), shown while it's on or until
                             // it starts
    const Sky *k = sky_events();
    it->kind = KIND_LABEL;
    it->lab = "FISH";
    strcpy(b, "--:--");
    time_t best = 0;
    for (int i = 0; i < 2; i++) {
      if (k->major[i] && k->major[i] + 3600 > now && (!best || k->major[i] < best)) {
        best = k->major[i];
        it->lab = "MAJOR";
      }
      if (k->minor[i] && k->minor[i] + 1800 > now && (!best || k->minor[i] < best)) {
        best = k->minor[i];
        it->lab = "MINOR";
      }
    }
    if (best) format_clock(b, n, best, false);
    break;
  }
  // health
  case ITEM_ACTIVE_TIME:
    it->kind = KIND_LABEL;
    it->lab = "ACT";
    snprintf(b, n, "%dm", (int)(health_service_sum_today(HealthMetricActiveSeconds) / 60));
    break;
  case ITEM_DISTANCE: {
    it->kind = KIND_TEXT;
    int m = (int)health_service_sum_today(HealthMetricWalkedDistanceMeters);
    if (g_settings.units)
      snprintf(b, n, "%d.%dmi", m / 1609, m % 1609 * 10 / 1609);
    else
      snprintf(b, n, "%d.%dkm", m / 1000, m % 1000 / 100);
    break;
  }
  case ITEM_CALORIES:
    it->kind = KIND_TEXT;
    snprintf(b, n, "%dkcal", (int)health_service_sum_today(HealthMetricActiveKCalories));
    break;
  case ITEM_DEEP_SLEEP: {
    it->kind = KIND_LABEL;
    it->lab = "DEEP";
    int d = (int)health_service_sum_today(HealthMetricSleepRestfulSeconds);
    format_sleep(b, n, d);
    break;
  }
  case ITEM_TIME_STILL: {
    it->kind = KIND_LABEL;
    it->lab = "STILL";
    int m = still_minutes(now);
    if (m < 0)
      strcpy(b, "--");
    else if (m >= STILL_MAX_MIN)
      strcpy(b, "2h+");
    else
      snprintf(b, n, "%dm", m);
    break;
  }
  // sea and weather extras
  case ITEM_TIDE_HEIGHT:
    icon = tide_rising(now) ? IC_TIDE_HI : IC_TIDE_LO;
    if (g_place.tide_count >= 2 && !g_place.tide_stale && tide_heights_known())
      format_height(b, n, tide_level_at(now));
    else
      strcpy(b, "--");
    break;
  case ITEM_SEA_TEMPERATURE:
    it->kind = KIND_LABEL;
    it->lab = "SEA";
    if (g_extras.sea_temperature_x10 != INT16_MIN && extras_are_fresh())
      snprintf(b, n, "%d°", shown_degrees(g_extras.sea_temperature_x10));
    else
      strcpy(b, "--");
    break;
  case ITEM_WAVES:
    it->kind = KIND_LABEL;
    it->lab = "WAVE";
    format_height(b, n, extras_are_fresh() ? g_extras.wave_height_cm : INT16_MIN);
    break;
  case ITEM_RAIN_IN:
    it->kind = KIND_LABEL;
    it->lab = format_rain_in(b, n);
    break;
  case ITEM_PRESSURE:
    it->kind = KIND_LABEL;
    it->lab = pressure_unit() == 2 ? "INHG" : pressure_unit() == 3 ? "MMHG" : pressure_unit() == 4 ? "KPA" : "HPA";
    format_pressure(b, n, false);
    break;
  case ITEM_HUMIDITY: {
    int h = g_forecast.hum >= 0 ? g_forecast.hum : extras_are_fresh() ? g_extras.hum : -1;
    it->kind = KIND_LABEL;
    it->lab = "HUM";
    if (h >= 0)
      snprintf(b, n, "%d%%", h);
    else
      strcpy(b, "--%");
    break;
  }
  case ITEM_DEW_POINT:
    it->kind = KIND_LABEL;
    it->lab = "DEW";
    if (g_extras.dew_point_x10 != INT16_MIN && extras_are_fresh())
      snprintf(b, n, "%d°", shown_degrees(g_extras.dew_point_x10));
    else
      strcpy(b, "--");
    break;
  case ITEM_AIR_QUALITY:
    it->kind = KIND_LABEL;
    it->lab = "AQI";
    if (g_extras.aqi >= 0 && extras_are_fresh())
      snprintf(b, n, "%d", g_extras.aqi);
    else
      strcpy(b, "--");
    break;
  case ITEM_COUNTDOWN:
    it->kind = KIND_LABEL;
    it->lab = g_settings.countdown_name[0] ? g_settings.countdown_name : "DAYS";
    if (g_settings.countdown_date)
      format_days_until(
          b, n,
          day_noon(
              g_settings.countdown_date / 10000, g_settings.countdown_date / 100 % 100,
              g_settings.countdown_date % 100));
    else
      strcpy(b, "--");
    break;
  case ITEM_NEXT_HOLIDAY: {
    time_t w = 0;
    it->kind = KIND_LABEL;
    it->lab = next_holiday(&w);
    if (!it->lab) it->lab = "HOL";
    format_days_until(b, n, w);
    break;
  }
  default:
    if (id >= FIRST_PLUGIN_ITEM &&
        id < PLUGIN_ITEMS_END) {  // a plugin's reading: its label and text, or dashes until the phone sends one
      it->kind = KIND_LABEL;
      it->lab = "PLUG";
      strcpy(b, "--");
      for (int k = 0; k < MAX_READINGS; k++)
        if (s_readings[k].id == id) {
          if (s_readings[k].lab[0]) it->lab = s_readings[k].lab;
          if (s_readings[k].txt[0]) snprintf(b, n, "%s", s_readings[k].txt);
        }
      break;
    }
    return false;
  case ITEM_ALARM: {  // the next alarm set in the watch's Alarms app: its time, with the day when it's not within a day
    time_t at = 0, now = time(NULL);
    it->kind = KIND_LABEL;
    it->lab = "ALARM";
    if (!alarm_service_peek_next(&at)) {
      strcpy(b, "off");
      break;
    }
    struct tm *lt = localtime(&at);
    int m = lt->tm_hour * 60 + lt->tm_min, wd = lt->tm_wday;
    if (at - now < 86400)
      format_minute_of_day(b, n, m);
    else {
      char t[8];
      format_minute_of_day(t, sizeof t, m);
      snprintf(b, n, "%s %s", DAYS[wd], t[0] == ' ' ? t + 1 : t);
    }
    break;
  }
  }
  it->icon = icon;
  return true;
}
static int item_width(int id, const ItemContent *it) {
  int iw = it->kind == KIND_RED || it->kind == KIND_TEXT                      ? 0
           : it->kind == KIND_WATCH_BATTERY || it->kind == KIND_PHONE_BATTERY ? 10
           : it->kind == KIND_LABEL ? gfx_text_width_q(FONT_SMALL, it->lab) / 4 + 1
                                    : gfx_icon_w(it->icon) + (it->kind == KIND_ICON_ONLY ? 0 : 1);
  return iw + (it->kind == KIND_ICON_ONLY ? 0 : gfx_text_width_q(FONT_ROW, it->txt) / 4);
}
// fg is the text colour: white on the black rows, black on the white date row (icons then turn black too,
// except coloured ones such as the red heart; grey "old data" turns dark grey so it still reads on white).
static void draw_item_in(int id, const ItemContent *it, int x, int cap, uint8_t fg) {
  int iw;
  bool onw = fg == BLACK;
  uint8_t tc = onw && it->kind == KIND_ICON && it->icol == LIGHT_GREY ? DARK_GREY : fg;
  if (it->kind == KIND_RED) {
    iw = 0;
    if (!onw) tc = RED;
  } else if (it->kind == KIND_TEXT)
    iw = 0;
  else if (it->kind == KIND_WATCH_BATTERY) {
    draw_battery_icon(x, cap, g_watch_battery.charge_percent, g_watch_battery.is_charging);
    iw = 10;
  } else if (it->kind == KIND_PHONE_BATTERY) {
    draw_phone_icon(x, cap, g_phone_percent, g_phone_charging);
    iw = 10;
  } else if (it->kind == KIND_LABEL) {
    gfx_text(
        FONT_SMALL, x * 4, cap + (ROW_CAP_HEIGHT - gfx_glyph_h(FONT_SMALL, 'A')) / 2, it->lab,
        fg); /* centred on the value's capitals */
    iw = gfx_text_width_q(FONT_SMALL, it->lab) / 4 + 1;
  } else {
    if (onw)
      gfx_icon_tinted(
          it->icon, x, it->icon == IC_HEART ? cap + 1 : cap, it->icol && it->icol != LIGHT_GREY ? it->icol : tc);
    else if (it->icol)
      gfx_icon_tinted(it->icon, x, it->icon == IC_HEART ? cap + 1 : cap, it->icol);
    else
      gfx_icon(it->icon, x, it->icon == IC_HEART ? cap + 1 : cap);
    iw = gfx_icon_w(it->icon) + 1;
  }
  if (it->kind != KIND_ICON_ONLY) gfx_text(FONT_ROW, (x + iw) * 4, cap, it->txt, tc);
}
static void draw_item(int id, const ItemContent *it, int x, int cap) { draw_item_in(id, it, x, cap, WHITE); }
// The status row (the 4th row by default on the big map): battery, Bluetooth + time left, a third item
// picked in settings (the other battery by default, shown only when known) and heart rate at the right.
// The third item moves left if it's wide.
static void draw_status_row(int cap) {
  static const uint8_t THIRD[] = {ITEM_NONE,           ITEM_STEPS,     ITEM_SECOND_TIME, ITEM_TEMPERATURE,
                                  ITEM_NEXT_SUN_EVENT, ITEM_NONE,      ITEM_UV,          ITEM_WIND,
                                  ITEM_RAIN_CHANCE,    ITEM_NEXT_TIDE, ITEM_SLEEP,       ITEM_DAYLIGHT_LEFT,
                                  ITEM_SUNRISE,        ITEM_SUNSET};  // by the STATUS_X setting
  int id = g_settings.status_third < ARRAY_LENGTH(THIRD) ? THIRD[g_settings.status_third] : ITEM_NONE;
  if (g_settings.status_third == 0 && g_phone_percent >= 0)
    id = g_settings.top_left_1 >= 2 ? ITEM_WATCH_BATTERY
                                    : ITEM_PHONE_BATTERY;  // the battery the first item doesn't show
  ItemContent third, heart;
  bool extra = item_content(id, &third);
  item_content(ITEM_HEART_RATE, &heart);
  int heart_x = EDGE_RIGHT - gfx_text_width_q(FONT_ROW, heart.txt) / 4 - 11;
  int w3 = extra ? item_width(id, &third) : 0;
  int x3 = 104;
  if (x3 + w3 > heart_x - 5) x3 = heart_x - 5 - w3;
  int x2 = extra ? 52 : 72;
  if (extra && x2 > x3 - 46) x2 = x3 - 46;
  if (g_settings.top_left_1 >= 2)
    draw_phone_icon(EDGE_LEFT, cap, g_phone_percent, g_phone_charging);
  else
    draw_battery_icon(EDGE_LEFT, cap, g_watch_battery.charge_percent, g_watch_battery.is_charging);
  char a[12];
  top_left_text(g_settings.top_left_1, a, sizeof a);
  gfx_text(FONT_ROW, (EDGE_LEFT + 10) * 4, cap, a, WHITE);
  if (g_settings.top_left_2 == 0)
    draw_battery_icon(
        x2, cap, g_watch_battery.charge_percent, g_watch_battery.is_charging);  // the icon matches the value
  else if (g_settings.top_left_2 == 2)
    draw_phone_icon(x2, cap, g_phone_percent, g_phone_charging);
  else if (g_phone_connected)
    gfx_icon(IC_BT, x2, cap);
  top_left_text(g_settings.top_left_2, a, sizeof a);
  gfx_text(FONT_ROW, (x2 + 10) * 4, cap, a, WHITE);
  if (extra) draw_item(id, &third, x3, cap);
  gfx_text(FONT_ROW, (heart_x + 11) * 4, cap, heart.txt, WHITE);
  gfx_icon(IC_HEART, heart_x, cap + 1);
}
// ---- the date row under the time: a left and a right slot, each a date piece (DP_*) or any item
// from the custom row list (DATE_SLOT_ITEM + IT_*), drawn black on white. Values come from the settings page.
enum {
  DATE_NONE,
  DATE_WEEKDAY_SHORT,
  DATE_WEEKDAY,
  DATE_ISO,
  DATE_DAY_MONTH,
  DATE_MONTH_DAY,
  DATE_DMY,
  DATE_MDY,
  DATE_DAY_MONTH_YEAR,
  DATE_WEEKDAY_DAY,
  DATE_WEEK_NUMBER,
  DATE_DAY_OF_YEAR,
  DATE_PIECE_COUNT
};
#define DATE_SLOT_ITEM 100
static void date_piece(int p, const struct tm *tm, char *b, size_t n) {
  static const char *daysl[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  int yr = tm->tm_year + 1900, mo = tm->tm_mon + 1, md = tm->tm_mday;
  b[0] = 0;
  switch (p) {
  case DATE_WEEKDAY_SHORT: snprintf(b, n, "%s", DAYS[tm->tm_wday]); break;
  case DATE_WEEKDAY: snprintf(b, n, "%s", daysl[tm->tm_wday]); break;
  case DATE_ISO: snprintf(b, n, "%04d-%02d-%02d", yr, mo, md); break;
  case DATE_DAY_MONTH: snprintf(b, n, "%d %s", md, MONTHS[mo - 1]); break;
  case DATE_MONTH_DAY: snprintf(b, n, "%s %d", MONTHS[mo - 1], md); break;
  case DATE_DMY: snprintf(b, n, "%02d/%02d/%02d", md, mo, yr % 100); break;
  case DATE_MDY: snprintf(b, n, "%02d/%02d/%02d", mo, md, yr % 100); break;
  case DATE_DAY_MONTH_YEAR: snprintf(b, n, "%d %s %04d", md, MONTHS[mo - 1], yr); break;
  case DATE_WEEKDAY_DAY: snprintf(b, n, "%s %d", DAYS[tm->tm_wday], md); break;
  case DATE_WEEK_NUMBER: {
    char w[4];
    strftime(w, sizeof w, "%V", tm);
    snprintf(b, n, "W%s", w);
    break;
  }  // ISO week number
  case DATE_DAY_OF_YEAR: snprintf(b, n, "D%03d", tm->tm_yday + 1); break;
  }
}
// width in quarter pixels of one slot, and drawing it; items use the row font, date pieces the date font
static int date_slot_w_q(int v, const struct tm *tm) {
  if (v >= DATE_SLOT_ITEM) {
    ItemContent it;
    return item_content(v - DATE_SLOT_ITEM, &it) ? item_width(v - DATE_SLOT_ITEM, &it) * 4 : 0;
  }
  char b[24];
  date_piece(v, tm, b, sizeof b);
  return b[0] ? gfx_text_width_q(FONT_DATE, b) : 0;
}
static void date_slot_draw(int v, const struct tm *tm, int x_q, int y) {
  if (v >= DATE_SLOT_ITEM) {
    ItemContent it;
    if (item_content(v - DATE_SLOT_ITEM, &it))
      draw_item_in(v - DATE_SLOT_ITEM, &it, x_q / 4, y + BOX_DATE_Y + 2, BLACK);
    return;
  }
  char b[24];
  date_piece(v, tm, b, sizeof b);
  if (b[0]) gfx_text(FONT_DATE, x_q, y + BOX_DATE_Y, b, BLACK);
}
static void draw_date_row(int y, const struct tm *tm) {
  int l = g_settings.date_left, r = g_settings.date_right;
  int wl = date_slot_w_q(l, tm), wr = date_slot_w_q(r, tm);
  if (wl + wr + 8 * 4 > (195 - 4) * 4 && l == DATE_WEEKDAY) {
    l = DATE_WEEKDAY_SHORT;
    wl = date_slot_w_q(l, tm);
  }  // long weekday falls back to short
  if (wl + wr + 8 * 4 > (195 - 4) * 4) l = DATE_NONE;  // still too wide: the right slot wins
  date_slot_draw(l, tm, 4 * 4, y);
  date_slot_draw(r, tm, 195 * 4 - wr, y);
}
// Lays out up to n items between x0 and x1 (used by custom rows and the small map corner items).
static void draw_items(const uint8_t *ids, int n, int x0, int x1, int cap) {
  ItemContent it[4];
  int id[4], w[4], k = 0, sum = 0;
  for (int i = 0; i < n && k < 4; i++) {
    if (!ids[i] || !item_content(ids[i], &it[k])) continue;
    id[k] = ids[i];
    w[k] = item_width(ids[i], &it[k]);
    if (sum + w[k] + (k ? 6 : 0) > x1 - x0) break;  // no room: drop this one and the rest
    sum += w[k] + (k ? 6 : 0);
    k++;
  }
  if (!k) return;
  if (k == 1) {
    draw_item(id[0], &it[0], x0, cap);
    return;
  }
  int natural = 0;
  for (int i = 0; i < k; i++) natural += w[i];
  int gap = (x1 - x0 - natural) / (k - 1), x = x0;
  for (int i = 0; i < k; i++) {
    int xi = i == k - 1 ? x1 - w[i] : x;
    draw_item(id[i], &it[i], xi, cap);
    x += w[i] + gap;
  }
}
static void draw_custom_row(int cap, int which) {
  draw_items(g_settings.custom_rows[which], 4, EDGE_LEFT, EDGE_RIGHT, cap);
}
// One item at x, or ending at x when right is set.
// A black pop-up behind each map item, with the same 4 px rounded corners as the time box and map.
static void draw_popup_box(int x0, int y0, int x1, int y1) {
  static const uint8_t round_cut[3] = {3, 1, 1}, small_cut[3] = {1, 0, 0};  // Corner size setting
  const uint8_t *cut = g_settings.popup_small_corners ? small_cut : round_cut;
  for (int y = y0; y <= y1; y++) {
    int r = y - y0 < y1 - y ? y - y0 : y1 - y, k = r < 3 ? cut[r] : 0;
    gfx_hline(x0 + k, x1 - k, y, BLACK);
  }
}
// Spaces for pop-ups over each map: one row tall, touching at least one map edge, over ocean or Antarctica,
// stacked with the 2 px gap of the rows. Found offline from the land mask (x, y, width in map pixels).
typedef struct {
  uint8_t x, y, w;
} PopupSpace;
static const PopupSpace SPACES_SMALL_FLAT[] = {{0, 54, 44}, {56, 54, 30}, {91, 54, 40},
                                               {0, 37, 28}, {0, 20, 22},  {143, 20, 23}};  // for the 166 px map
static const PopupSpace SPACES_SMALL_ROBINSON[] = {{0, 54, 55}, {57, 54, 109}, {0, 37, 49}, {140, 37, 26},
                                                   {0, 20, 37}, {126, 20, 40}, {0, 3, 31},  {132, 3, 34}};
static const PopupSpace SPACES_BIG_FLAT[] = {{0, 70, 53}, {62, 70, 62},  {126, 70, 46}, {0, 53, 51},
                                             {0, 36, 37}, {168, 36, 32}, {0, 19, 25},   {176, 19, 24}};
static const PopupSpace SPACES_BIG_ROBINSON[] = {{0, 70, 66}, {77, 70, 123}, {0, 53, 56}, {175, 53, 25},
                                                 {0, 36, 48}, {168, 36, 32}, {0, 19, 39}, {159, 19, 41},
                                                 {0, 2, 34},  {163, 2, 37}};
static const PopupSpace SPACES_TRUE_SHAPE[] = {{0, 70, 85}, {86, 70, 114}, {0, 53, 80}, {0, 36, 71}, {180, 36, 20},
                                               {0, 19, 59}, {172, 19, 28}, {0, 2, 54},  {176, 2, 24}};
static const PopupSpace SPACES_HUGE[] = {{0, 87, 200},  {0, 70, 56}, {0, 53, 49},   {176, 53, 24}, {0, 36, 37},
                                         {164, 36, 36}, {0, 19, 31}, {167, 19, 33}, {0, 2, 25},    {172, 2, 28}};
#define POPUP_HEIGHT 15
// Space between a pop-up's text and its sides: roomy black boxes 5 px, compact boxes and outlined text 3 px.
#define POPUP_PADDING (g_settings.popup_style == 0 && g_settings.popup_box_size != 1 ? 5 : 3)
// Box edges relative to the 17 px line (text stays put): roomy rows 0-15, compact 1-15, joined 0-16.
#define POPUP_TOP (g_settings.popup_box_size == 1 ? 1 : 0)
#define POPUP_BOTTOM (g_settings.popup_box_size == 2 ? 16 : 15)
#define MAX_SPACES 10
// With no box, the item gets a 1 px outline in the opposite colour so it reads over any part of the map.
// White text gets a 2 px black outline (the far corner pixels left out, so it looks rounded); black text a
// 1 px white one. All outlines are drawn before any text, so one line's outline never covers the next.
static void draw_popup_outlined(int id, const ItemContent *it, int l, int cap) {
  if (!g_settings.popup_style) return;
  int rr = g_settings.popup_style == 1 ? 2 : 1;
  g_gfx_force = g_settings.popup_style == 2 ? WHITE : BLACK;
  for (int dy = -rr; dy <= rr; dy++)
    for (int dx = -rr; dx <= rr; dx++)
      if ((dx || dy) && !(abs(dx) == 2 && abs(dy) == 2)) draw_item_in(id, it, l + dx, cap + dy, WHITE);
  g_gfx_force = -1;
}
static void draw_popup_item(int id, const ItemContent *it, int l, int cap) {
  if (g_settings.popup_style == 2)
    draw_item_in(id, it, l, cap, BLACK);
  else
    draw_item(id, it, l, cap);
}
// The widest text an item normally shows, so a pop-up's place doesn't change when a number grows.
static const char *widest_text(int id) {
  switch (id) {
  case ITEM_WATCH_BATTERY:
  case ITEM_PHONE_BATTERY: return "100";
  case ITEM_HEART_RATE: return "188";
  case ITEM_STEPS: return "88.8k";
  case ITEM_SLEEP: return "18h88";
  case ITEM_TEMPERATURE: return "-88°";
  case ITEM_UV: return "18";
  case ITEM_WIND: return "188";
  case ITEM_RAIN_CHANCE: return "100%";
  case ITEM_SUNRISE:
  case ITEM_SUNSET:
  case ITEM_NEXT_SUN_EVENT:
  case ITEM_SECOND_TIME:
  case ITEM_NEXT_TIDE:
  case ITEM_HIGH_TIDE:
  case ITEM_LOW_TIDE: return "88:88";
  default: return NULL;
  }
}
static int item_width_at_widest(int id, const ItemContent *it) {
  int w = item_width(id, it);
  const char *wide = widest_text(id);
  if (wide && it->kind != KIND_ICON_ONLY) {
    ItemContent t = *it;
    strncpy(t.txt, wide, sizeof t.txt - 1);
    t.txt[sizeof t.txt - 1] = 0;
    int w2 = item_width(id, &t);
    if (id == ITEM_HEART_RATE &&
        s_for_popup) {  // on the map 100+ drops the heart, so the widest is the wider of "heart 88" and "188"
      ItemContent u = *it, v = *it;
      if (u.kind == KIND_RED) u.kind = KIND_ICON;
      strcpy(u.txt, "88");
      v.kind = KIND_RED;
      strcpy(v.txt, "188");
      int a = item_width(id, &u), b = item_width(id, &v);
      w2 = a > b ? a : b;
    }
    if (w2 > w) w = w2;
  }
  return w;
}
#define POPUP_OVERHANG 4  // Smart order: a pop-up may poke this far past its space (a few pixels of land)
static void lay_out_popups(int x0, int y0, int w, int h);
static void draw_popups(int x0, int y0, int w, int h) {
  s_for_popup = true;
  lay_out_popups(x0, y0, w, h);
  s_for_popup = false;
}
static void lay_out_popups(int x0, int y0, int w, int h) {
  const PopupSpace *t;
  int n;
  int m = big_map_mode();
  static PopupSpace
      right_tl[9];  // true-shape Robinson with the top-left items on its left: the left spaces start after them
  if (m == 0) {
    t = g_settings.map_projection ? SPACES_SMALL_ROBINSON : SPACES_SMALL_FLAT;
    n = g_settings.map_projection ? 8 : 6;
  } else if (m == 1) {
    t = g_settings.map_projection ? SPACES_BIG_ROBINSON : SPACES_BIG_FLAT;
    n = g_settings.map_projection ? 10 : 8;
  } else if (m == 3) {
    n = 0;
    for (int i = 0; i < 9; i++) {
      PopupSpace q = SPACES_TRUE_SHAPE[i];
      if (q.x == 0) {
        if (q.w <= TOP_LEFT_WIDTH + 20) continue;
        q.x = TOP_LEFT_WIDTH;
        q.w -= TOP_LEFT_WIDTH;
      }
      right_tl[n++] = q;
    }
    t = right_tl;
  } else {
    t = SPACES_HUGE;
    n = 10;
  }
  bool any = false;
  for (int i = 0; i < 8; i++)
    if (g_settings.map_items[i]) any = true;
  if (!any) return;
  int in = g_settings.map_border && !g_settings.map_projection ? 1 : 0;  // inside the border when there is one
  int order =
      g_settings.popup_order;  // 0 left to right, 1 right to left, 2 left stack first, 3 right stack first, 4 smart
  // Lines: a space touching the left edge (or, with the top-left items, starting right after them) is on the
  // left stack, one touching the right edge on the right stack; the rest sit along the bottom.
  int ord[MAX_SPACES], key[MAX_SPACES];
  for (int i = 0; i < n; i++) {
    bool onl = t[i].x == 0 || (m == 3 && t[i].x == TOP_LEFT_WIDTH), onr = t[i].x + t[i].w >= w;
    int band = 100 - t[i].y, xl = t[i].x, xr = 255 - (t[i].x + t[i].w);
    switch (order) {
    case 1: key[i] = band * 512 + xr; break;
    case 2: key[i] = (onl ? 0 : 1) * 65536 + band * 512 + xl; break;
    case 3: key[i] = (onr ? 0 : 1) * 65536 + band * 512 + xr; break;
    case 4:
    case 5:
      key[i] = (onl ? 0 : onr ? 2 : 1) * 65536 + band * 512 + xl;
      break;  // up the left, along the bottom, up the right
    default: key[i] = band * 512 + xl; break;
    }
    ord[i] = i;
  }
  for (int i = 1; i < n; i++) {
    int v = ord[i], j = i - 1;
    while (j >= 0 && key[ord[j]] > key[v]) {
      ord[j + 1] = ord[j];
      j--;
    }
    ord[j + 1] = v;
  }
  int lo[MAX_SPACES], hi[MAX_SPACES], used[MAX_SPACES];  // free span still left in each space (screen x), items in it
  int gap = 2;  // the rows' gap; joining fills it black afterwards
  for (int i = 0; i < n; i++) {
    int a = x0 + t[i].x, b = x0 + t[i].x + t[i].w - 1;
    if (t[i].x == 0) a += in;
    if (t[i].x + t[i].w >= w) b -= in;
    lo[i] = a;
    hi[i] = b;
    used[i] = 0;
  }
  // The items to place, each with its widest usual width. Smart puts the widest lowest.
  int ids[8], bw[8], ni = 0;
  for (int k = 0; k < 8; k++) {
    int id = g_settings.map_items[k];
    ItemContent it;
    if (!id || !item_content(id, &it))
      continue;  // no data (no phone battery, Bluetooth off): its line goes to the rest
    ids[ni] = id;
    bw[ni] = item_width_at_widest(id, &it) + 2 * POPUP_PADDING;
    ni++;
  }
  if (order >= 4)
    for (int i = 1; i < ni; i++) {
      int vi = ids[i], vw = bw[i], j = i - 1;
      while (j >= 0 && bw[j] < vw) {
        ids[j + 1] = ids[j];
        bw[j + 1] = bw[j];
        j--;
      }
      ids[j + 1] = vi;
      bw[j + 1] = vw;
    }
  int over = order >= 4 ? POPUP_OVERHANG : 0;
  bool one_per_line = order >= 2;
  int nleft = (ni + 1) / 2;  // up both sides: the wider half goes up the left, the rest up the right   // stacks and
                             // Smart: one per line first, sharing a line only when the lines run out
  int bx0[8], bx1[8], by[8], bid[8], np = 0;
  for (int k = 0; k < ni; k++) {
    int id = ids[k];
    ItemContent cur;
    item_content(id, &cur);
    int now_w = item_width(id, &cur) + 2 * POPUP_PADDING;
    // passes: a free line at the widest width, a free line at today's width, then sharing a line (same two)
    for (int pass = one_per_line ? 0 : 2; pass < 4; pass++) {
      int need = pass & 1 ? now_w : bw[k];
      if ((pass & 1) && now_w == bw[k]) continue;
      int q, seq[MAX_SPACES], ns = 0;
      if (order == 5) {  // up both sides: this item's own side first, then the other side, then the bottom
        int want = k < nleft ? 0 : 1;
        for (int tier = 0; tier < 3; tier++) {
          int sd = tier == 0 ? want : tier == 1 ? 1 - want : 2;
          for (int j = 0; j < n; j++) {
            int i = ord[j];
            bool onl = t[i].x == 0 || (m == 3 && t[i].x == TOP_LEFT_WIDTH), onr = t[i].x + t[i].w >= w && !onl;
            if ((onl ? 0 : onr ? 1 : 2) == sd) seq[ns++] = i;
          }
        }
      } else
        for (int j = 0; j < n; j++) seq[ns++] = ord[j];
      for (q = 0; q < ns; q++) {
        int i = seq[q];
        if (pass < 2 && used[i]) continue;
        if (hi[i] - lo[i] + 1 + (used[i] ? 0 : over) < need) continue;
        bool fromR = t[i].x + t[i].w >= w && t[i].x != 0 &&
                     !(m == 3 && t[i].x == TOP_LEFT_WIDTH);  // right-hand stacks fill from the right edge
        int l = fromR ? hi[i] - need + 1 : lo[i];
        if (fromR)
          hi[i] = l - 1 - gap;
        else
          lo[i] = l + need + gap;
        used[i]++;
        int y = y0 + t[i].y + (t[i].y + POPUP_HEIGHT >= h ? -in : (t[i].y < 3 ? in : 0));
        ItemContent it;
        item_content(id, &it);
        int aw = item_width(id, &it) +
                 2 * POPUP_PADDING;  // the box fits today's value, on the edge side of its reserved place
        if (fromR) l += need - aw;
        bx0[np] = l;
        bx1[np] = l + aw - 1;
        by[np] = y;
        bid[np] = id;
        np++;
        break;
      }
      if (q < ns) break;
    }
  }
  // Backgrounds first, then the black that joins neighbours (setting), then the text on top.
  if (g_settings.popup_style == 0)
    for (int i = 0; i < np; i++) draw_popup_box(bx0[i], by[i] + POPUP_TOP, bx1[i], by[i] + POPUP_BOTTOM);
  if (g_settings.popup_style == 0 && g_settings.popup_box_size == 2)
    for (int i = 0; i < np; i++)
      for (int j = 0; j < np; j++) {
        if (by[j] > by[i] && by[j] - by[i] <= POPUP_HEIGHT + 2) {  // stacked above each other
          int a = bx0[i] > bx0[j] ? bx0[i] : bx0[j], b = bx1[i] < bx1[j] ? bx1[i] : bx1[j];
          if (b - a >= 0) gfx_fill(a, by[i] + POPUP_HEIGHT - 3, b, by[j] + 2, BLACK);
        }
        if (by[j] == by[i] && bx0[j] > bx1[i] && bx0[j] - bx1[i] <= 3)
          gfx_fill(bx1[i] - 3, by[i], bx0[j] + 3, by[i] + POPUP_BOTTOM, BLACK);  // side by side
      }
  for (int i = 0; i < np; i++) {
    ItemContent it;
    if (item_content(bid[i], &it)) draw_popup_outlined(bid[i], &it, bx0[i] + POPUP_PADDING, by[i] + 2);
  }
  for (int i = 0; i < np; i++) {
    ItemContent it;
    if (item_content(bid[i], &it)) draw_popup_item(bid[i], &it, bx0[i] + POPUP_PADDING, by[i] + 2);
  }
}
static void draw_row_type(int cap, int r) {
  switch (r) {
  case ROW_SUN: draw_sun_row(cap); break;
  case ROW_WEATHER: draw_weather_row(cap); break;
  case ROW_TIDE: draw_tide_row(cap); break;
  case ROW_HEALTH: draw_health_row(cap); break;
  case ROW_STATUS: draw_status_row(cap); break;
  case ROW_CUSTOM1:
  case ROW_CUSTOM2:
  case ROW_CUSTOM3:
  case ROW_CUSTOM4: draw_custom_row(cap, r - ROW_CUSTOM1); break;
  case ROW_WXGRAPH:
  case ROW_WXGRAPH2: draw_weather_graph_row(cap, false); break;
  case ROW_LAST_WEEK:
  case ROW_THIS_WEEK:
  case ROW_NEXT_WEEK: draw_calendar_row(cap, r - ROW_THIS_WEEK); break;
  default: break;
  }
}
static int city_offset_now(const WorldCity *k, time_t now) { return (k->next && now >= k->next) ? k->off2 : k->off; }
// The world time screen steps through time zones, one city each: the UTC offsets in force right now,
// west to east, so a zone can appear or merge as daylight saving starts or ends somewhere. Your own
// world clocks win their zone; otherwise the best-known city in it does. UTC itself isn't a city and
// isn't a stop: Select jumps to it, and stepping from it carries on into the zones either side.
static const char FAMOUS_CITIES[] =
    "LONNYCPARTYOLAXHKGSYDDXBSINMOWBJSCHIDELBKKRIOCAIMEXROMBERMADSELLISATHHNLJRSYVRTPESTOKHITHRDENSCLWLGADLANCYHZKBLKTM"
    "DACRGNJEDGUMNOUYYTYEAFENRAIPPGAKLSAOISTJNBBNEPHXHFXFJITBUCHT";
static int city_fame(const WorldCity *k) {
  for (int i = 0; FAMOUS_CITIES[i]; i += 3)
    if (strncmp(FAMOUS_CITIES + i, k->code, 3) == 0) return i / 3;
  if (k->code[0] == '~')
    return k->name[0] == 'U' && k->name[1] == 'T' && k->name[2] == 'C'
               ? 300
               : 200;  // a zone's own city, then open ocean last
  return 99;
}
static bool s_world_utc;  // showing UTC (Select) rather than a city
static const WorldCity UTC_CITY = {"UTC", "UTC", 5148, 0, 0, 0, 0};
static int zones_in_use(int *rep) {  // one city per current offset, sorted west to east; returns how many
  time_t now = time(NULL);
  int n = world_count(), nz = 0, zo[WORLD_MAX];
  for (int i = 0; i < n; i++) {
    const WorldCity *k = world_city(i);
    if (strncmp(k->code, "UTC", 3) == 0) continue;
    if (k->code[0] == '~' && !k->latitude_e2 && !k->longitude_e2)
      continue;  // open ocean (UTC-12): nobody lives there, so no stop
    int o = city_offset_now(k, now), z = -1;
    for (int j = 0; j < nz; j++)
      if (zo[j] == o) z = j;
    if (z < 0) {
      zo[nz] = o;
      rep[nz++] = i;
      continue;
    }
    bool mine = rep[z] < g_own_cities.n;  // your own clocks come first in the list and keep their zone
    if (!mine && i >= g_own_cities.n && city_fame(k) < city_fame(world_city(rep[z]))) rep[z] = i;
  }
  for (int i = 1; i < nz; i++) {  // insertion sort by offset
    int v = rep[i], o = zo[i], j = i - 1;
    while (j >= 0 && zo[j] > o) {
      zo[j + 1] = zo[j];
      rep[j + 1] = rep[j];
      j--;
    }
    zo[j + 1] = o;
    rep[j + 1] = v;
  }
  return nz;
}
static const WorldCity *world_shown(void) {
  if (s_world_utc) return &UTC_CITY;
  return s_world_sel < world_count() ? world_city(s_world_sel) : NULL;
}
// d = 1 one zone east, -1 one zone west (wrapping round); always to a different offset.
static void world_step(int d) {
  int rep[WORLD_MAX], nz = zones_in_use(rep);
  if (!nz) return;
  time_t now = time(NULL);
  const WorldCity *c = world_shown();
  int cur = c ? city_offset_now(c, now) : 0, pick = -1;
  for (int j = 0; j < nz; j++) {
    int o = city_offset_now(world_city(rep[j]), now);
    if (d > 0 && o > cur) {
      pick = j;
      break;
    }
    if (d < 0 && o < cur) pick = j;
  }
  if (pick < 0) pick = d > 0 ? 0 : nz - 1;  // past the date line: wrap round
  s_world_sel = rep[pick];
  s_world_utc = false;
}
// Start on your own time zone's city.
static void world_to_local(void) {
  time_t now = time(NULL);
  int loc = localtime(&now)->tm_gmtoff / 60, rep[WORLD_MAX], nz = zones_in_use(rep);
  s_world_utc = false;
  for (int j = 0; j < nz; j++)
    if (city_offset_now(world_city(rep[j]), now) == loc) {
      s_world_sel = rep[j];
      return;
    }
}
static void world_to_utc(void) { s_world_utc = true; }
static void draw_world_view(void) {
  // big map, then the city's time and date in the usual box, then the city and the other cities
  time_t now = time(NULL);
  int n = world_count();
  if (s_world_sel >= n) s_world_sel = 0;
  const WorldCity *c = n ? world_shown() : NULL;
  g_map_npts = 0;
  int rep[WORLD_MAX], nz = zones_in_use(rep);
  for (int j = 0; j < nz; j++) {  // one dot per time zone's city, so you can see where the next ones are
    const WorldCity *k = world_city(rep[j]);
    if (!k->latitude_e2 && !k->longitude_e2) continue;  // open ocean: no place to dot
    s_pts[2 * g_map_npts] = k->latitude_e2;
    s_pts[2 * g_map_npts + 1] = k->longitude_e2;
    g_map_npts++;
  }
  g_map_pts = s_pts;
  map_draw_scaled(
      0, 0, SCREEN_WIDTH, BIG_MAP_HEIGHT - 2, &g_astro, c != NULL, c ? c->latitude_e2 / 100.0 : 0,
      c ? c->longitude_e2 / 100.0 : 0);
  g_map_npts = 0;
  if (!c) {
    gfx_text(FONT_ROW, EDGE_LEFT * 4, 100, "Waiting for phone", WHITE);
    return;
  }
  int off = city_offset_now(c, now);
  bool away = s_world_utc || off != (int)(localtime(&now)->tm_gmtoff / 60);  // stepped away from your own zone
  if (away) tz_zone_draw(0, 0, SCREEN_WIDTH, BIG_MAP_HEIGHT - 2, off);
  time_t ct = now + off * 60;
  struct tm g = *gmtime(&ct);
  draw_time_box_background(BIG_MAP_HEIGHT - 1);
  draw_time_box_tm(BIG_MAP_HEIGHT - 1, &g);
  if (away) {  // the date row names the place and its day, as "Tokyo  Mon 21"
    int y = BIG_MAP_HEIGHT - 1;
    gfx_fill(1, y + BOX_LINE_Y + 1, SCREEN_WIDTH - 2, y + BOX_H - 3, WHITE);
    char dr[12], nm[24];
    snprintf(dr, sizeof dr, "%s %d", DAYS[g.tm_wday], g.tm_mday);
    int wr = gfx_text_width_q(FONT_DATE, dr);
    snprintf(nm, sizeof nm, "%s", c->name);
    for (int k = strlen(nm); k > 0 && gfx_text_width_q(FONT_DATE, nm) > (195 - 4 - 8) * 4 - wr; k--) nm[k - 1] = 0;
    gfx_text(FONT_DATE, 4 * 4, y + BOX_DATE_Y, nm, BLACK);
    gfx_text(FONT_DATE, 195 * 4 - wr, y + BOX_DATE_Y, dr, BLACK);
  }
  recolour_time_box(BIG_MAP_HEIGHT - 1);
  int diff = off - (int)(localtime(&now)->tm_gmtoff / 60);
  char b[24], d2[12];
  if (abs(diff) % 60)
    snprintf(d2, sizeof d2, "%s%d:%02d", diff >= 0 ? "+" : "-", abs(diff) / 60, abs(diff) % 60);
  else
    snprintf(d2, sizeof d2, "%s%dh", diff >= 0 ? "+" : "-", abs(diff) / 60);
  snprintf(
      b, sizeof b, "UTC%s%d%s  %s", off >= 0 ? "+" : "-", abs(off) / 60,
      abs(off) % 60 ? (abs(off) % 60 == 30 ? ":30" : ":45") : "", d2);
  // daylight saving for this city: on or off now, and when it next changes
  char dst[24];
  if (!c->next || c->off2 == c->off)
    strcpy(dst, "No DST");
  else {
    time_t nl = c->next + c->off2 * 60;  // the change, in the city's new local time
    struct tm *q = gmtime(&nl);
    snprintf(dst, sizeof dst, "DST %s till %d %s", c->off2 < c->off ? "on" : "off", q->tm_mday, MONTHS[q->tm_mon]);
  }
  // three rows below: the city line, then two picked in settings (other cities, daylight saving, or any face row)
  int others[5], no = 0;
  for (int i = 0; i < g_own_cities.n && no < 5; i++)
    if (i != s_world_sel || s_world_utc) others[no++] = i;  // the chosen cities
  const int caps[3] = {
      BIG_MAP_HEIGHT + BOX_H + 2, BIG_MAP_HEIGHT + BOX_H + 2 + ROW_H, BIG_MAP_HEIGHT + BOX_H + 2 + 2 * ROW_H};
  s_weather_row_shown = g_settings.world_rows[1] == ROW_WEATHER || g_settings.world_rows[2] == ROW_WEATHER;
  for (int row = 0; row < 3; row++) {
    int r = row == 0 ? WROW_CITY : g_settings.world_rows[row], cap = caps[row];
    if (r == WROW_DST) {
      draw_label_and_value(cap, dst, "", WHITE, WHITE);
      continue;
    }
    if (r == WROW_CITY) {  // long names: drop "UTC", then the difference, so nothing overlaps
      const char *rt = b;
      int room = (EDGE_RIGHT - EDGE_LEFT) * 4 - gfx_text_width_q(FONT_ROW, c->name) - 6 * 4;
      if (gfx_text_width_q(FONT_ROW, rt) > room) rt = b + 3;
      if (gfx_text_width_q(FONT_ROW, rt) > room) {
        char *sp = strchr(b + 3, ' ');
        if (sp) *sp = 0;
      }
      if (away) {  // the box already names the city: say its offset, and how far ahead or behind you it is, in words
        char u[12], w[16];
        snprintf(u, sizeof u, "%s", b);
        char *sp = strchr(u, ' ');
        if (sp) *sp = 0;
        int ad = abs(diff);
        if (!diff)
          strcpy(w, "same time");
        else if (ad % 60)
          snprintf(w, sizeof w, "%d:%02d %s", ad / 60, ad % 60, diff > 0 ? "ahead" : "behind");
        else
          snprintf(w, sizeof w, "%dh %s", ad / 60, diff > 0 ? "ahead" : "behind");
        draw_label_and_value(cap, u, w, WHITE, WHITE);
        continue;
      }
      draw_label_and_value(cap, c->name, rt, WHITE, WHITE);
      continue;
    }
    if (r == ROW_WXGRAPH2 && row < 2 && g_settings.world_rows[row + 1] != ROW_STATUS) {
      draw_weather_graph_row(cap, true);
      row++;
      continue;
    }
    if (r != WROW_CITIES1 && r != WROW_CITIES2) {
      draw_row_type(cap, r);
      continue;
    }
    for (int col = 0; col < 2; col++) {
      int j = (r == WROW_CITIES2 ? 2 : 0) + col;
      if (j >= no) break;
      const WorldCity *k = &g_own_cities.c[others[j]];
      int o = city_offset_now(k, now);
      time_t kt = now + o * 60;
      struct tm *q = gmtime(&kt);
      char nm[4] = {k->code[0], k->code[1], k->code[2], 0};
      char tb[8];
      format_minute_of_day(tb, sizeof tb, q->tm_hour * 60 + q->tm_min);
      int x0 = col ? 103 : EDGE_LEFT, x1 = col ? EDGE_RIGHT : 97;
      gfx_text(FONT_ROW, x0 * 4, cap, nm, WHITE);
      const char *ap = am_pm(q->tm_hour, true);
      int wa = gfx_text_width_q(FONT_SMALL, ap);
      gfx_text(FONT_SMALL, x1 * 4 - wa, cap + 3, ap, LIGHT_GREY);
      gfx_text(FONT_ROW, x1 * 4 - wa - gfx_text_width_q(FONT_ROW, tb), cap, tb, WHITE);
    }
  }
}

// Sun and moon: twilight, golden hours, day length, moonrise and moonset, phase and next full moon.
static void draw_big_moon(int cx, int cy, int r, double elong, bool south) {
  double k = a_cos(elong);
  bool waxing = elong < 180;
  for (int y = -r; y <= r; y++)
    for (int x = -r; x <= r; x++) {
      int n_in = 0, n_lit = 0;
      for (int s = 0; s < 4; s++) {
        double X = x + ((s & 1) ? 0.25 : -0.25), Y = y + ((s & 2) ? 0.25 : -0.25);
        if (X * X + Y * Y > (double)r * r) continue;
        n_in++;
        double u = X / r, v = Y / r, q = 1 - v * v;
        if (!waxing) u = -u;
        if (south) u = -u;  // seen from the southern hemisphere the moon is upside down
        if (u >= k * a_sqrt(q > 0 ? q : 0)) n_lit++;
      }
      if (!n_in) continue;
      uint8_t c = n_lit * 2 >= n_in ? (n_lit == n_in ? WHITE : LIGHT_GREY) : DARK_GREY;
      if (n_in < 4) c = n_lit ? DARK_GREY : 0;
      if (c) gfx_pixel(cx + x, cy + y, c);
    }
}
static void format_time_range(
    char *b, size_t n, const char *t1,
    const char *t2) {  // without the gap a 12-hour time starts with; "--:--" if either is unknown
  if (*t1 == '-' || *t2 == '-')
    snprintf(b, n, "--:--");
  else {
    size_t l1 = strlen(t1), l2 = strlen(t2);
    bool same = !g_settings.clock24 && l1 > 2 && l2 > 2 &&
                !strcmp(t1 + l1 - 2, t2 + l2 - 2);  // "4:29-5:24am", one mark for both
    snprintf(b, n, "%.*s-%s", (int)(same ? l1 - 2 : l1), t1, *t2 == ' ' ? t2 + 1 : t2);
  }
}
static void draw_sun_view(void) {
  time_t now = time(NULL);
  char d[16], b[24], c2[24];
  view_title("SUN & MOON");
  double lat = g_place.latitude_e4 / 1e4, lon = g_place.longitude_e4 / 1e4;
  struct tm noon = *localtime(&now);
  noon.tm_hour = 12;
  noon.tm_min = 0;
  noon.tm_sec = 0;
  time_t ln = mktime(&noon);
  time_t r0, s0, r6, s6, rc, sc;
  bool have = g_place.known;
  bool k0 = have && astro_sun_events(ln, lat, lon, &r0, &s0);
  bool k6 = have && astro_sun_alt_events(ln, lat, lon, 6, &r6, &s6);
  bool kc = have && astro_sun_alt_events(ln, lat, lon, -6, &rc, &sc);
  if (k0 && !k6) {
    r6 = s6 = r0 + (s0 - r0) / 2;
    k6 = true;
  }  // a winter sun that stays below 6 degrees: golden until noon and from noon
  int cap = 26;
  char t1[10], t2[10];
  format_time_or_dashes(t1, sizeof t1, kc, rc);
  draw_label_and_value(cap, "Dawn", t1, LIGHT_GREY, WHITE);
  cap += 18;
  format_time_or_dashes(t1, sizeof t1, k0, r0);
  draw_label_and_value(cap, "Sunrise", t1, WHITE, WHITE);
  cap += 18;
  format_time_or_dashes(t1, sizeof t1, k0, r0);
  format_time_or_dashes(t2, sizeof t2, k6, r6);
  format_time_range(b, sizeof b, t1, t2);
  draw_label_and_value(cap, "Golden AM", b, YELLOW, YELLOW);
  cap += 18;
  format_time_or_dashes(t1, sizeof t1, k6, s6);
  format_time_or_dashes(t2, sizeof t2, k0, s0);
  format_time_range(b, sizeof b, t1, t2);
  draw_label_and_value(cap, "Golden PM", b, ORANGE, ORANGE);
  cap += 18;
  format_time_or_dashes(t1, sizeof t1, k0, s0);
  draw_label_and_value(cap, "Sunset", t1, WHITE, WHITE);
  cap += 18;
  format_time_or_dashes(t1, sizeof t1, kc, sc);
  draw_label_and_value(cap, "Dusk", t1, LIGHT_GREY, WHITE);
  cap += 18;
  if (k0) {
    int m = (int)((s0 - r0) / 60);
    snprintf(b, sizeof b, "%dh%02d", m / 60, m % 60);
  } else if (have)
    strcpy(b, abs((int)(lat - g_astro.sun_dec)) < 90 ? "24h" : "0h");  // no sunrise: is the noon sun up?
  else
    strcpy(b, "--");
  draw_label_and_value(cap, "Daylight", b, LIGHT_GREY, WHITE);
  cap += 21;
  gfx_hline(0, SCREEN_WIDTH - 1, cap - 4, DARK_GREY);
  // moonrise and moonset today: step through the local day
  time_t day0 = ln - 12 * 3600, mr = 0, ms = 0;
  if (have) {
    double prev = moon_alt(day0, lat, lon);
    for (int i = 1; i <= 96; i++) {
      time_t t = day0 + i * 900;
      double a = moon_alt(t, lat, lon);
      if (prev < 0 && a >= 0 && !mr) mr = t - (time_t)(900 * a / (a - prev));
      if (prev >= 0 && a < 0 && !ms) ms = t - (time_t)(900 * a / (a - prev));
      prev = a;
    }
  }
  format_time_or_dashes(t1, sizeof t1, mr != 0, mr);
  format_time_or_dashes(t2, sizeof t2, ms != 0, ms);
  format_time_range(b, sizeof b, t1, t2);
  if (mr && !ms)
    draw_label_and_value(cap, "Moonrise", t1, LIGHT_GREY, WHITE);  // about once a month a day has only one of the two
  else if (ms && !mr)
    draw_label_and_value(cap, "Moonset", t2, LIGHT_GREY, WHITE);
  else
    draw_label_and_value(cap, "Moon", b, LIGHT_GREY, WHITE);
  cap += 18;
  double el = g_astro.moon_elong;
  int ill = (int)((1 - a_cos(el)) * 50 + 0.5);
  static const char *ph[8] = {"New",  "Waxing crescent", "First quarter", "Waxing gibbous",
                              "Full", "Waning gibbous",  "Last quarter",  "Waning crescent"};
  int pi = ((int)((el + 22.5) / 45)) % 8;
  snprintf(b, sizeof b, "%s", ph[pi]);
  gfx_text(FONT_ROW, EDGE_LEFT * 4, cap, b, WHITE);
  time_t full = next_phase(now, 180);
  if (full)
    format_short_date(d, sizeof d, full);
  else
    strcpy(d, "--");
  snprintf(c2, sizeof c2, "%d%%  full %s", ill, d);
  gfx_text(FONT_ROW, EDGE_LEFT * 4, cap + 18, c2, LIGHT_GREY);
  draw_big_moon(180, cap + 14, 14, el, lat < 0);
}

// Weather: now, today's high and low, and the next 24 hours of temperature and chance of rain.
static void draw_weather_view(void) {
  time_t now = time(NULL);
  char b[32];
  bool stale = !g_place.weather_at || now - g_place.weather_at > 3 * 3600;
  view_title("WEATHER");
  uint8_t col = stale ? LIGHT_GREY : WHITE;
  gfx_icon_tinted(weather_icon(), EDGE_LEFT, 30, stale ? LIGHT_GREY : WHITE);
  if (g_place.temperature_x10 != INT16_MIN)
    snprintf(b, sizeof b, "%d°", shown_degrees(g_place.temperature_x10));
  else
    strcpy(b, "--°");
  gfx_text(FONT_DATE, (EDGE_LEFT + 16) * 4, 27, b, col);
  if (g_forecast.high_x10 != INT16_MIN && g_forecast.low_x10 != INT16_MIN)
    snprintf(b, sizeof b, "H %d°  L %d°", shown_degrees(g_forecast.high_x10), shown_degrees(g_forecast.low_x10));
  else
    strcpy(b, "H --  L --");
  gfx_text(FONT_ROW, EDGE_RIGHT * 4 - gfx_text_width_q(FONT_ROW, b), 30, b, col);
  char f[12];
  if (g_place.feels_like_x10 != INT16_MIN)
    snprintf(f, sizeof f, "%d°", shown_degrees(g_place.feels_like_x10));
  else
    strcpy(f, "--");
  draw_label_and_value(50, "Feels like", f, LIGHT_GREY, col);
  if (g_place.wind >= 0)
    snprintf(b, sizeof b, "%d %s", shown_wind_speed(g_place.wind), wind_unit_name());
  else
    strcpy(b, "--");
  draw_label_and_value(67, "Wind", b, LIGHT_GREY, col);
  if (g_place.wind >= 1 && g_place.wind_from >= 0)
    wind_arrow(EDGE_RIGHT - gfx_text_width_q(FONT_ROW, b) / 4 - 13, 67, g_place.wind_from, col);
  if (g_place.uv >= 0)
    snprintf(b, sizeof b, "%d", g_place.uv);
  else
    strcpy(b, "--");
  char r2[8];
  if (g_place.rain >= 0)
    snprintf(r2, sizeof r2, "%d%%", g_place.rain);
  else
    strcpy(r2, "--");
  char line[32];
  snprintf(line, sizeof line, "UV %s", b);
  gfx_text(FONT_ROW, EDGE_LEFT * 4, 84, line, col);
  snprintf(line, sizeof line, "Rain %s", r2);
  gfx_text(FONT_ROW, EDGE_RIGHT * 4 - gfx_text_width_q(FONT_ROW, line), 84, line, col);
  {  // when rain starts or stops, from Open-Meteo's 15-minute forecast
    char rb[12];
    const char *lab = format_rain_in(rb, sizeof rb);
    if (!strcmp(rb, "none"))
      strcpy(line, "dry 6h+");
    else if (!strcmp(rb, "now") || !strcmp(rb, "--"))
      strcpy(line, rb);
    else
      snprintf(line, sizeof line, "%s%s", strcmp(lab, "DRY") ? "in " : "dry in ", rb);
    draw_label_and_value(101, "Next rain", line, LIGHT_GREY, extras_are_fresh() ? col : LIGHT_GREY);
  }
  bool ef = extras_are_fresh();
  format_pressure(b, sizeof b, true);
  draw_label_and_value(118, "Pressure", b, LIGHT_GREY, ef ? col : LIGHT_GREY);
  if (ef && pressure_trend())
    wind_arrow(
        EDGE_RIGHT - gfx_text_width_q(FONT_ROW, b) / 4 - 13, 118, pressure_trend() > 0 ? 180 : 0,
        col);  // up = rising (the arrow points away from its "from")
  {
    int h = g_forecast.hum >= 0 ? g_forecast.hum : ef ? g_extras.hum : -1;
    char hb[8], db[8];
    if (h >= 0)
      snprintf(hb, sizeof hb, "%d%%", h);
    else
      strcpy(hb, "--");
    if (g_extras.dew_point_x10 != INT16_MIN && ef)
      snprintf(db, sizeof db, "%d°", shown_degrees(g_extras.dew_point_x10));
    else
      strcpy(db, "--");
    snprintf(b, sizeof b, "%s  dew %s", hb, db);
    draw_label_and_value(135, "Humidity", b, LIGHT_GREY, col);
  }
  if (g_extras.aqi >= 0 && ef)
    snprintf(b, sizeof b, "%d %s", g_extras.aqi, air_quality_word(g_extras.aqi));
  else
    strcpy(b, "--");
  draw_label_and_value(152, "AQI", b, LIGHT_GREY, ef ? col : LIGHT_GREY);
  // graph: next 24 hours from this hour
  int gx0 = EDGE_LEFT + 1, gx1 = EDGE_RIGHT - 1, gt = 174, gb = 204;
  gfx_hline(gx0, gx1, gb + 1, DARK_GREY);
  int i0 = (int)((now - g_forecast.start) / 3600);
  if (!g_forecast.start || i0 < 0 || i0 >= 48) {
    gfx_text(FONT_ROW, EDGE_LEFT * 4, 180, "No hourly data yet", LIGHT_GREY);
    return;
  }
  int n = 24, tmin = 127, tmax = -128;
  for (int i = 0; i < n && i0 + i < 48; i++) {
    int8_t v = g_forecast.temperature_x2[i0 + i];
    if (v == -128) continue;
    if (v < tmin) tmin = v;
    if (v > tmax) tmax = v;
  }
  if (tmax < tmin) {
    gfx_text(FONT_ROW, EDGE_LEFT * 4, 180, "No hourly data yet", LIGHT_GREY);
    return;
  }
  int glo = tmin, ghi = tmax;
  if (ghi - glo < 8) {
    ghi += 4;
    glo -= 4;
  }  // a flat day keeps a flat line; the labels still show the real high and low
  int w = gx1 - gx0, prevx = -1, prevy = 0;
  for (int i = 0; i < n && i0 + i < 48; i++) {
    int x = gx0 + i * w / (n - 1);
    uint8_t rp = g_forecast.rain[i0 + i];
    if (rp != 255 && rp > 0) {
      int h = rp * (gb - gt) / 100;
      gfx_fill(x - 2 < gx0 ? gx0 : x - 2, gb - h, x + 2 > gx1 ? gx1 : x + 2, gb, 0xC7 /* (0,85,255) */);
    }
  }
  for (int i = 0; i < n && i0 + i < 48; i++) {
    int8_t v = g_forecast.temperature_x2[i0 + i];
    if (v == -128) {
      prevx = -1;
      continue;
    }
    int x = gx0 + i * w / (n - 1), y = gb - 6 - (v - glo) * (gb - gt - 12) / (ghi - glo);
    if (prevx >= 0) {
      gfx_line(prevx, prevy, x, y, ORANGE);
      gfx_line(prevx, prevy + 1, x, y + 1, ORANGE);
    }
    prevx = x;
    prevy = y;
  }
  snprintf(b, sizeof b, "%d°", shown_degrees_from_half(tmax));
  gfx_text(FONT_SMALL, gx0 * 4, gt - 2, b, ORANGE);
  snprintf(b, sizeof b, "%d°", shown_degrees_from_half(tmin));
  gfx_text(FONT_SMALL, gx0 * 4, gb - 12, b, ORANGE);
  for (int i = 0; i < n; i += 6) {
    int x = gx0 + i * w / (n - 1);
    time_t t = g_forecast.start + (time_t)(i0 + i) * 3600;
    struct tm *tm = localtime(&t);
    char hb[6];
    format_hour(hb, sizeof hb, tm->tm_hour);
    gfx_vline(x, gb + 1, gb + 3, LIGHT_GREY);
    gfx_text(FONT_SMALL, x * 4 - (i ? gfx_text_width_q(FONT_SMALL, hb) / 2 : 0), gb + 6, hb, LIGHT_GREY);
  }
}

// Health: steps with an hour-by-hour chart, heart rate, sleep, distance and active calories.
static bool same_day(time_t a, time_t b) {
  struct tm x = *localtime(&a), *y = localtime(&b);
  return x.tm_yday == y->tm_yday && x.tm_year == y->tm_year;
}

// Steps and heart rate for each hour of today, from the minute history (a sum over part of a day is spread
// evenly by the system, so it can't give real hours). Past hours are read once; the current one each time.
static int16_t s_hourly_steps[24];
static uint8_t s_hourly_heart_rate[24];
static time_t s_hourly_day;
static int8_t s_hours_read = -1;  // hours read for good
static HealthMinuteData s_minutes[60];
static void update_hourly_health(time_t now) {
  time_t day0 = time_start_of_today();
  if (day0 != s_hourly_day) {
    s_hourly_day = day0;
    s_hours_read = -1;
  }
  int cur = (int)((now - day0) / 3600);
  for (int h = s_hours_read + 1; h <= cur && h < 24; h++) {
    time_t a = day0 + h * 3600, z = a + 3600;
    if (z > now) z = now;
    uint32_t n = a < z ? health_service_get_minute_history(s_minutes, 60, &a, &z) : 0;
    int st = 0, hs = 0, hn = 0;
    for (uint32_t i = 0; i < n; i++) {
      if (s_minutes[i].is_invalid) continue;
      st += s_minutes[i].steps;
      if (s_minutes[i].heart_rate_bpm) {
        hs += s_minutes[i].heart_rate_bpm;
        hn++;
      }
    }
    s_hourly_steps[h] = st > 32000 ? 32000 : st;
    s_hourly_heart_rate[h] = hn ? hs / hn : 0;
    if (h < cur) s_hours_read = h;
  }
}
static void draw_health_view(void) {
  time_t now = time(NULL);
  char b[32];
  view_title("HEALTH");
  health_refresh();
  int goal = g_settings.step_goal;
  snprintf(b, sizeof b, "%d / %d", (int)g_health.steps, goal);
  draw_label_and_value(26, "Steps", b, LIGHT_GREY, WHITE);
  bar(EDGE_LEFT, 44, EDGE_RIGHT - EDGE_LEFT, 6, g_health.steps * 1000 / goal,
      g_health.steps_avg > 0 ? g_health.steps_avg * 1000 / goal : -1, g_health.steps >= goal ? GREEN : WHITE);
  update_hourly_health(now);
  int cur = (int)((now - time_start_of_today()) / 3600);
  bool heart = g_settings.health_chart == 1;
  int gt = 70, gb = 108, lo = 255, hi = 1;
  for (int h = 0; h <= cur && h < 24; h++) {
    int v = heart ? s_hourly_heart_rate[h] : s_hourly_steps[h];
    if (v > hi) hi = v;
    if (heart && v && v < lo) lo = v;
  }
  if (heart) {
    lo = lo > hi ? hi : lo;
    lo = lo > 10 ? lo - 10 : 0;
  }  // a little room under the lowest hour
  else
    lo = 0;
  gfx_text(FONT_SMALL, EDGE_LEFT * 4, 56, heart ? "Heart rate each hour" : "Steps each hour", LIGHT_GREY);
  if (hi > lo) {
    snprintf(b, sizeof b, heart ? "%d-%d bpm" : "top %d", heart ? lo + 10 : hi, hi);
    if (heart || hi > 1) gfx_text(FONT_SMALL, EDGE_RIGHT * 4 - gfx_text_width_q(FONT_SMALL, b), 56, b, LIGHT_GREY);
  }
  for (int h = 0; h < 24; h++) {
    int x = EDGE_LEFT + 2 + h * 8;
    if (h > cur) continue;
    int v = heart ? s_hourly_heart_rate[h] : s_hourly_steps[h];
    if (v > lo && hi > lo)
      gfx_fill(x, gb - (v - lo) * (gb - gt) / (hi - lo), x + 5, gb, heart ? RED : h == cur ? LIGHT_GREY : WHITE);
    else
      gfx_hline(x, x + 5, gb, DARK_GREY);
  }
  for (int h = 0; h <= 18; h += 6) {
    format_hour(b, sizeof b, h);
    gfx_text(FONT_SMALL, (EDGE_LEFT + 2 + h * 8) * 4, gb + 4, b, LIGHT_GREY);
  }
  HealthValue hr = health_service_peek_current_value(HealthMetricHeartRateBPM);
  if (hr > 0)
    snprintf(b, sizeof b, "%d bpm", (int)hr);
  else
    strcpy(b, "--");
  draw_label_and_value(130, "Heart", b, LIGHT_GREY, WHITE);
  gfx_icon(IC_HEART, EDGE_RIGHT - gfx_text_width_q(FONT_ROW, b) / 4 - 14, 131);
  int sgoal = g_settings.sleep_goal * 60;
  int32_t sl = g_health.sleep, deep = (int32_t)health_service_sum_today(HealthMetricSleepRestfulSeconds);
  if (sl > 0)
    snprintf(
        b, sizeof b, "%dh%02d  deep %dh%02d", (int)(sl / 3600), (int)(sl % 3600 / 60), (int)(deep / 3600),
        (int)(deep % 3600 / 60));
  else
    strcpy(b, "--");
  draw_label_and_value(148, "Sleep", b, LIGHT_GREY, WHITE);
  bar(EDGE_LEFT, 166, EDGE_RIGHT - EDGE_LEFT, 6, sl * 1000 / sgoal,
      g_health.sleep_avg > 0 ? g_health.sleep_avg * 1000 / sgoal : -1, sl >= sgoal ? GREEN : WHITE);
  int32_t dist = (int32_t)health_service_sum_today(HealthMetricWalkedDistanceMeters);
  if (g_settings.units) {
    int32_t m = dist * 100 / 1609;
    snprintf(b, sizeof b, "%d.%d mi", (int)(m / 100), (int)(m % 100 / 10));
  } else
    snprintf(b, sizeof b, "%d.%d km", (int)(dist / 1000), (int)(dist % 1000 / 100));
  draw_label_and_value(178, "Distance", b, LIGHT_GREY, WHITE);
  int32_t kc = (int32_t)health_service_sum_today(HealthMetricActiveKCalories),
          am = (int32_t)health_service_sum_today(HealthMetricActiveSeconds) / 60;
  snprintf(
      b, sizeof b, "%dh%02d  %d kcal", (int)(am / 60), (int)(am % 60),
      (int)kc);  // hours, as the sleep row, so the label keeps its room
  draw_label_and_value(195, "Active", b, LIGHT_GREY, WHITE);
  // elevation from the phone's GPS: where you are now, and how much you've climbed today
  bool eold = !g_place.elevation_at || now - g_place.elevation_at > 2 * 3600 || !same_day(g_place.elevation_at, now);
  if (g_place.elevation == INT16_MIN)
    strcpy(b, "--");
  else {
    int e = g_place.elevation,
        g = g_place.elevation_gain == INT16_MIN || !same_day(g_place.elevation_at, now) ? 0 : g_place.elevation_gain;
    if (g_settings.units) {
      e = e * 3281 / 1000;
      g = g * 3281 / 1000;
    }
    snprintf(b, sizeof b, g_settings.units ? "%d ft  +%d" : "%d m  +%d", e, g);
  }
  draw_label_and_value(212, "Elevation", b, LIGHT_GREY, eold ? LIGHT_GREY : WHITE);
}

// Tides: the next day of the tide curve with real heights where the phone sent them, and the next times.
static int16_t g_tide_distance_km_x10 = -1;  // distance to the water the tides come from, tenths of a km (-1 unknown)
static void draw_tides_view(void) {
  time_t now = time(NULL);
  char d[16], b[24];
  view_title("TIDES");
  int gx0 = EDGE_LEFT, gx1 = EDGE_RIGHT, gt = 52,
      gb = 124;  // the top strip is left for the water's direction and distance
  if (g_place.tide_count < 2) {
    gfx_text(
        FONT_ROW, EDGE_LEFT * 4, 80,
        !g_place.known       ? "Needs your location"
        : g_place.tide_stale ? "Tides are out of date"
                             : "No sea nearby",
        LIGHT_GREY);
    return;
  }
  time_t t0 = now - 2 * 3600, t1 = now + 24 * 3600;
  int lo = 32767, hi = -32768;
  for (int i = 0; i < g_place.tide_count; i++) {
    if (g_tide_heights_cm[i] == INT16_MIN) continue;
    if (g_tide_heights_cm[i] < lo) lo = g_tide_heights_cm[i];
    if (g_tide_heights_cm[i] > hi) hi = g_tide_heights_cm[i];
  }
  bool heights = hi > lo;
  int w = gx1 - gx0, prevy = -1;
  for (int x = 0; x <= w; x++) {
    time_t t = t0 + (time_t)((int64_t)x * (t1 - t0) / w);
    int y = -1;
    for (int i = 0; i + 1 < g_place.tide_count; i++) {
      if (t < g_place.tide_times[i] || t > g_place.tide_times[i + 1]) continue;
      int32_t span = g_place.tide_times[i + 1] - g_place.tide_times[i];
      if (span <= 0) break;
      int32_t a = (int32_t)((int64_t)(t - g_place.tide_times[i]) * (TRIG_MAX_ANGLE / 2) / span);
      int f = (TRIG_MAX_RATIO - cos_lookup(a)) * 1000 / (2 * TRIG_MAX_RATIO);  // 0 .. 1000 from extreme i to i+1
      int l0, l1;
      if (heights && g_tide_heights_cm[i] != INT16_MIN && g_tide_heights_cm[i + 1] != INT16_MIN) {
        l0 = (g_tide_heights_cm[i] - lo) * 1000 / (hi - lo);
        l1 = (g_tide_heights_cm[i + 1] - lo) * 1000 / (hi - lo);
      } else {
        bool h0 = (g_place.tide_is_high >> i) & 1;
        l0 = h0 ? 1000 : 0;
        l1 = h0 ? 0 : 1000;
      }
      int lv = l0 + (l1 - l0) * f / 1000;
      y = gb - lv * (gb - gt) / 1000;
      break;
    }
    if (y < 0) {
      prevy = -1;
      continue;
    }
    gfx_vline(gx0 + x, y, gb, 0xC1 /* (0,0,85) */);
    if (prevy >= 0)
      gfx_line(gx0 + x - 1, prevy, gx0 + x, y, 0xDB);
    else
      gfx_pixel(gx0 + x, y, 0xDB);
    prevy = y;
  }
  int nx = gx0 + (int)((int64_t)(now - t0) * w / (t1 - t0));
  gfx_vline(nx, gt - 6, gb + 2, WHITE);
  gt = 28;
  if (g_place.tide_bearing >= 0 ||
      g_tide_distance_km_x10 >= 0) {  // top right, above the curve: which way the water is, and how far
    if (g_tide_distance_km_x10 < 0)
      b[0] = 0;
    else if (g_tide_distance_km_x10 < 100)
      snprintf(b, sizeof b, "%d.%d km", g_tide_distance_km_x10 / 10, g_tide_distance_km_x10 % 10);
    else
      snprintf(b, sizeof b, "%d km", g_tide_distance_km_x10 / 10);
    if (g_settings.units && g_tide_distance_km_x10 >= 0) {
      int mi10 = g_tide_distance_km_x10 * 1000 / 1609;
      if (mi10 < 100)
        snprintf(b, sizeof b, "%d.%d mi", mi10 / 10, mi10 % 10);
      else
        snprintf(b, sizeof b, "%d mi", mi10 / 10);
    }
    int tw = gfx_text_width_q(FONT_SMALL, b) / 4, bw = tw + (g_place.tide_bearing >= 0 ? 16 : 0) + 6;
    gfx_fill(EDGE_RIGHT - bw, gt - 2, EDGE_RIGHT, gt + 13, BLACK);
    if (b[0]) gfx_text(FONT_SMALL, (EDGE_RIGHT - 2 - tw) * 4, gt + 1, b, WHITE);
    if (g_place.tide_bearing >= 0)
      wind_arrow(
          EDGE_RIGHT - bw + 3, gt, (g_place.tide_bearing + 180) % 360, WHITE);  // points toward the water, north up
  }
  // a tick every 3 hours by the local clock (0, 3, 6 ...), so the 6-hourly labels always land on one
  struct tm *l0 = localtime(&t0);
  time_t tick0 = t0 - (l0->tm_hour % 3) * 3600 - l0->tm_min * 60 - l0->tm_sec;
  for (int hgt = 0; hgt <= 30; hgt += 3) {
    time_t t = tick0 + hgt * 3600;
    int x = gx0 + (int)((int64_t)(t - t0) * w / (t1 - t0));
    if (x < gx0 || x > gx1) continue;
    struct tm *tm = localtime(&t);
    gfx_vline(x, gb + 1, gb + 3, LIGHT_GREY);
    if (tm->tm_hour % 6 == 0) {  // hour labels, kept on screen at the edges
      char hb[6];
      format_hour(hb, sizeof hb, tm->tm_hour);
      int hw = gfx_text_width_q(FONT_SMALL, hb), lx = x * 4 - hw / 2;
      if (lx < EDGE_LEFT * 4) lx = EDGE_LEFT * 4;
      if (lx + hw > EDGE_RIGHT * 4) lx = EDGE_RIGHT * 4 - hw;
      gfx_text(FONT_SMALL, lx, gb + 6, hb, LIGHT_GREY);
    }
  }
  // the next four highs and lows; when one has two digits before the point, the days drop their date to make room
  int shown = 0, wide = 0;
  for (int i = 0; i < g_place.tide_count && i < 28; i++)
    if (g_tide_heights_cm[i] != INT16_MIN && abs(g_tide_heights_cm[i]) >= (g_settings.units ? 304 : 995)) wide = 1;
  if (!g_settings.clock24) wide = 1;  // "a." or "p." after the times takes the room of the date
  for (int i = 0; i < g_place.tide_count && shown < 4; i++) {
    if (g_place.tide_times[i] < now) continue;
    bool h = (g_place.tide_is_high >> i) & 1;
    char t[10];
    format_time_am_pm(t, sizeof t, g_place.tide_times[i], true);
    format_short_date(d, sizeof d, g_place.tide_times[i]);
    if (wide) d[3] = 0;  // "Tue"
    char ht[10] = "";
    if (g_tide_heights_cm[i] != INT16_MIN) format_height(ht, sizeof ht, g_tide_heights_cm[i]);
    snprintf(b, sizeof b, "%s %s %s", h ? "HI" : "LO", t, ht);
    int cap = 143 + shown * 17;
    gfx_text(FONT_ROW, EDGE_LEFT * 4, cap, b, h ? WHITE : LIGHT_GREY);
    gfx_text(FONT_ROW, EDGE_RIGHT * 4 - gfx_text_width_q(FONT_ROW, d), cap, d, LIGHT_GREY);
    shown++;
  }
  // bottom line: the water now, and the sea's temperature and waves (the same as those row items)
  static const uint8_t sea[3] = {ITEM_TIDE_HEIGHT, ITEM_SEA_TEMPERATURE, ITEM_WAVES};
  draw_items(sea, 3, EDGE_LEFT, EDGE_RIGHT, 211);
}

// Calendar: this month, Monday first, today highlighted.
static void draw_cal_view(void) {
  time_t now = time(NULL);
  struct tm tm = *localtime(&now);
  static const char *mon[] = {"January", "February", "March",     "April",   "May",      "June",
                              "July",    "August",   "September", "October", "November", "December"};
  char b[24];
  snprintf(b, sizeof b, "%s %d", mon[tm.tm_mon], tm.tm_year + 1900);
  view_title(b);
  static const char *wd[] = {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"};
  for (int c = 0; c < 7; c++) {
    int cx4 = EDGE_LEFT * 4 + ((EDGE_RIGHT - EDGE_LEFT) * 4 * (2 * c + 1)) / 14;
    gfx_text(FONT_SMALL, cx4 - gfx_text_width_q(FONT_SMALL, wd[c]) / 2, 27, wd[c], c >= 5 ? DARK_GREY : LIGHT_GREY);
  }
  int today = tm.tm_mday;
  struct tm first = tm;
  first.tm_mday = 1;
  first.tm_hour = 12;
  first.tm_min = 0;
  first.tm_sec = 0;
  time_t f = mktime(&first);
  int off = (localtime(&f)->tm_wday + 6) % 7;
  for (int k = 0; k < 42; k++) {
    time_t t = f + (k - off) * SECONDS_PER_DAY;
    struct tm *q = localtime(&t);
    bool in = q->tm_mon == tm.tm_mon;
    int c = k % 7, r = k / 7, cap = 46 + r * 27;
    int cx4 = EDGE_LEFT * 4 + ((EDGE_RIGHT - EDGE_LEFT) * 4 * (2 * c + 1)) / 14;
    char db[4];
    snprintf(db, sizeof db, "%d", q->tm_mday);
    uint8_t col = !in ? DARK_GREY : c >= 5 ? LIGHT_GREY : WHITE;
    if (in && q->tm_mday == today) {
      int x0 = (cx4 >> 2) - 12, x1 = (cx4 >> 2) + 12;
      gfx_fill(x0, cap - 4, x1, cap + ROW_CAP_HEIGHT + 3, WHITE);
      col = BLACK;
    }
    gfx_text(FONT_ROW, cx4 - gfx_text_width_q(FONT_ROW, db) / 2, cap, db, col);
    if (in) {  // a dot under holidays (red) and your countdown day (orange)
      int y = q->tm_year + 1900, mo = q->tm_mon + 1, dd = q->tm_mday, dx = cx4 >> 2;
      uint8_t dc = countdown_on(y, mo, dd) ? ORANGE : holiday_name_on(y, mo, dd) ? RED : 0;
      if (dc) gfx_fill(dx - 1, cap + ROW_CAP_HEIGHT + 5, dx + 1, cap + ROW_CAP_HEIGHT + 6, dc);
    }
  }
}

// ---------------------------------------------------------------- stopwatch and timer (app only)
// Both keep running when the screen closes or the app quits: their state is saved, and the timer also
// sets a wakeup, so the watch opens the app and buzzes when it ends.
typedef struct {
  int64_t stopwatch_started_ms;  // ms when the stopwatch last started, 0 = stopped
  int32_t stopwatch_ms;  // ms counted before that
  int32_t laps[6];  // lap times in ms (total at each lap), newest first
  uint8_t lap_count;
  int32_t timer_length;  // timer length in seconds
  int32_t timer_ends_at;  // when it ends (unix seconds), 0 = not running
  int32_t timer_seconds_left;  // seconds left while paused
  int32_t wakeup_id;  // wakeup id, -1 none
} Clocks;
static Clocks s_clocks = {.wakeup_id = -1, .timer_length = 300, .timer_seconds_left = 300};
static void open_view(int a);
static void keep_view_open(void);
static uint32_t view_duration_ms(void);
static time_t s_used_at;  // when a view was last opened or used
static void restart_close_timer(void);
static AppTimer *s_redraw_timer, *s_end_timer;
static int64_t now_ms(void) {
  time_t t;
  uint16_t ms;
  time_ms(&t, &ms);
  return (int64_t)t * 1000 + ms;
}
static void clocks_save(void) { persist_write_data(SAVED_CLOCKS, &s_clocks, sizeof s_clocks); }
static int32_t stopwatch_elapsed_ms(void) {
  return s_clocks.stopwatch_ms +
         (s_clocks.stopwatch_started_ms ? (int32_t)(now_ms() - s_clocks.stopwatch_started_ms) : 0);
}
static int32_t timer_remaining(void) {
  return s_clocks.timer_ends_at ? (int32_t)(s_clocks.timer_ends_at - time(NULL)) : s_clocks.timer_seconds_left;
}
static void format_stopwatch(char *b, size_t n, int32_t ms, bool tenths) {
  int s = (int)(ms / 1000), h = s / 3600, m = s / 60 % 60, t = (int)(ms % 1000 / 100);
  if (h)
    snprintf(b, n, "%d:%02d:%02d", h, m, s % 60);
  else if (tenths)
    snprintf(b, n, "%d:%02d.%d", m, s % 60, t);
  else
    snprintf(b, n, "%d:%02d", m, s % 60);
}
static void timer_done(void) {
  static const uint32_t seg[] = {600, 200, 600, 200, 600, 200, 1000};
  VibePattern p = {.durations = seg, .num_segments = 7};
  vibes_enqueue_custom_pattern(p);
  s_clocks.timer_ends_at = 0;
  s_clocks.timer_seconds_left = 0;
  if (s_clocks.wakeup_id >= 0) {
    wakeup_cancel(s_clocks.wakeup_id);
    s_clocks.wakeup_id = -1;
  }
  clocks_save();
}
static void on_timer_end(void *ctx) {
  s_end_timer = NULL;
  if (s_clocks.timer_ends_at) timer_done();
  if (s_canvas) layer_mark_dirty(s_canvas);
}
static void clocks_tick(void *ctx);
static void clocks_keep_ticking(void) {  // while either screen shows something moving
  bool moving =
      (s_view == VIEW_STOPWATCH && s_clocks.stopwatch_started_ms) || (s_view == VIEW_TIMER && s_clocks.timer_ends_at);
  // The stopwatch shows tenths, so ten times a second while you're using it, then once a second to save the battery.
  bool tenths = s_view == VIEW_STOPWATCH && time(NULL) - s_used_at < (time_t)(view_duration_ms() / 1000);
  if (moving && !s_redraw_timer) s_redraw_timer = app_timer_register(tenths ? 100 : 1000, clocks_tick, NULL);
}
static void clocks_tick(void *ctx) {
  s_redraw_timer = NULL;
  if (s_view != VIEW_STOPWATCH && s_view != VIEW_TIMER) return;
  restart_close_timer();  // the app stays open while you watch it
  keep_view_open();  // keeps the screen from timing out, and redraws
  clocks_keep_ticking();
}
static void timer_start(void) {
  if (s_clocks.timer_seconds_left <= 0) s_clocks.timer_seconds_left = s_clocks.timer_length;
  if (s_clocks.timer_seconds_left <= 0) return;  // nothing set
  s_clocks.timer_ends_at = time(NULL) + s_clocks.timer_seconds_left;
  if (s_clocks.wakeup_id >= 0) wakeup_cancel(s_clocks.wakeup_id);
  s_clocks.wakeup_id = wakeup_schedule(
      s_clocks.timer_ends_at, 1,
      false);  // the app may be closed by then (a very short timer may get no wakeup: it buzzes on opening)
  if (s_clocks.wakeup_id < 0) s_clocks.wakeup_id = -1;
  if (s_end_timer) app_timer_cancel(s_end_timer);
  s_end_timer = app_timer_register(s_clocks.timer_seconds_left * 1000, on_timer_end, NULL);
}
static uint8_t s_field_picked;  // 0: minutes, 1: seconds are being set
static uint8_t s_step_picked;  // how much a press adds or takes: 1, 5, 10 or 60 minutes, or 1, 5 or 10 seconds (tap the
                               // picked part again)
static const uint8_t TIMER_STEPS[4] = {1, 5, 10, 60};
static int timer_step_count(void) { return s_field_picked ? 3 : 4; }  // an hour only for the minutes
static int s_last_colon_x = 100;  // where the last colon is drawn, for telling the two apart on a tap
#define TIMER_MINUTES (24 * 60)  // the length is 0:00 to 23:59:59
static void timer_adjust(int dir) {  // change the minutes or the seconds by the chosen step
  if (s_clocks.timer_ends_at) return;
  int step = TIMER_STEPS[s_step_picked];
  int t = s_clocks.timer_seconds_left, m = t / 60, sec = t % 60;
  if (s_field_picked == 0)
    m = (m + dir * step + TIMER_MINUTES) % TIMER_MINUTES;
  else {
    sec += dir * step;
    if (sec < 0) sec += 60;
    if (sec > 59) sec -= 60;
  }
  s_clocks.timer_seconds_left = s_clocks.timer_length = m * 60 + sec;
}
static void timer_pause(void) {
  s_clocks.timer_seconds_left = timer_remaining();
  s_clocks.timer_ends_at = 0;
  if (s_clocks.wakeup_id >= 0) {
    wakeup_cancel(s_clocks.wakeup_id);
    s_clocks.wakeup_id = -1;
  }
  if (s_end_timer) {
    app_timer_cancel(s_end_timer);
    s_end_timer = NULL;
  }
}
// Taps: the stopwatch's left half starts and stops, the right half takes a lap (running) or resets (stopped).
// On the timer, tap the minutes or the seconds, then the four buttons: less, more, start or pause, reset.
static bool clocks_tap(int x, int y) {
  if (s_view == VIEW_STOPWATCH) {
    if (y < 30) return false;
    if (x < 100) {
      if (s_clocks.stopwatch_started_ms) {
        s_clocks.stopwatch_ms = stopwatch_elapsed_ms();
        s_clocks.stopwatch_started_ms = 0;
      } else
        s_clocks.stopwatch_started_ms = now_ms();
    } else if (s_clocks.stopwatch_started_ms) {
      memmove(&s_clocks.laps[1], &s_clocks.laps[0], 5 * sizeof s_clocks.laps[0]);
      s_clocks.laps[0] = stopwatch_elapsed_ms();
      if (s_clocks.lap_count < 255) s_clocks.lap_count++;
    } else {
      s_clocks.stopwatch_ms = 0;
      s_clocks.lap_count = 0;
    }
  } else if (s_view == VIEW_TIMER) {
    if (y < 30) return false;
    bool left = x < 100;
    if (y < 116) {  // tap the minutes or the seconds to pick them; tap the picked one again for steps of 1, 5 or 10
      if (!s_clocks.timer_ends_at) {
        uint8_t f = x < s_last_colon_x ? 0 : 1;
        if (f == s_field_picked)
          s_step_picked = (s_step_picked + 1) % timer_step_count();
        else {
          s_field_picked = f;
          if (s_step_picked >= timer_step_count()) s_step_picked = 0;
        }
      }
    } else if (y < 172) {
      if (!s_clocks.timer_ends_at) timer_adjust(left ? -1 : 1);
    } else if (left) {
      if (s_clocks.timer_ends_at)
        timer_pause();
      else
        timer_start();
    } else {
      timer_pause();
      s_clocks.timer_seconds_left = s_clocks.timer_length;
    }  // back to the length you set
  } else
    return false;
  clocks_save();
  open_view(s_view);
  clocks_keep_ticking();
  return true;
}
static void draw_button(int x0, int y0, int x1, int y1, const char *t, uint8_t fill, uint8_t ink) {
  if (fill == GREEN || fill == ORANGE || fill == RED) ink = BLACK;  // dark text reads better on the bright buttons
  gfx_fill(x0, y0, x1, y1, fill);
  gfx_text(
      FONT_ROW, ((x0 + x1) / 2) * 4 - gfx_text_width_q(FONT_ROW, t) / 2, (y0 + y1) / 2 - ROW_CAP_HEIGHT / 2, t, ink);
}
static void draw_stopwatch_view(void) {
  view_title("STOPWATCH");
  char b[16], c[16];
  int32_t ms = stopwatch_elapsed_ms();
  format_stopwatch(b, sizeof b, ms, false);  // the clock font has no point, so tenths go after it in the row font
  uint8_t ink = s_clocks.stopwatch_started_ms ? WHITE : LIGHT_GREY;
  if (ms < 3600000L) {
    snprintf(c, sizeof c, ".%d", (int)(ms % 1000 / 100));
    int w = gfx_text_width_q(FONT_TIME, b), w2 = gfx_text_width_q(FONT_ROW, c), x = 100 * 4 - (w + w2 + 8) / 2;
    gfx_text(FONT_TIME, x, 36, b, ink);
    gfx_text(FONT_ROW, x + w + 8, 79, c, ink);
  } else
    gfx_text(
        FONT_DATE, 100 * 4 - gfx_text_width_q(FONT_DATE, b) / 2, 56, b,
        ink);  // an hour or more: h:mm:ss, smaller to fit
  draw_button(
      EDGE_LEFT, 96, 98, 118, s_clocks.stopwatch_started_ms ? "Stop" : "Start",
      s_clocks.stopwatch_started_ms ? RED : GREEN, WHITE);
  draw_button(102, 96, EDGE_RIGHT, 118, s_clocks.stopwatch_started_ms ? "Lap" : "Reset", DARK_GREY, WHITE);
  for (int i = 0; i < s_clocks.lap_count && i < 5; i++) {  // newest lap on top: its own time, then the total
    int32_t prev = i + 1 < s_clocks.lap_count && i + 1 < 6 ? s_clocks.laps[i + 1] : 0;
    char l[8];
    snprintf(l, sizeof l, "%d", s_clocks.lap_count - i);
    format_stopwatch(b, sizeof b, s_clocks.laps[i] - prev, true);
    format_stopwatch(c, sizeof c, s_clocks.laps[i], true);
    int cap = 126 + i * 20;
    gfx_text(FONT_ROW, EDGE_LEFT * 4, cap, l, LIGHT_GREY);
    gfx_text(FONT_ROW, 118 * 4 - gfx_text_width_q(FONT_ROW, b), cap, b, WHITE);
    gfx_text(FONT_ROW, EDGE_RIGHT * 4 - gfx_text_width_q(FONT_ROW, c), cap, c, LIGHT_GREY);
  }
}
// Seven-segment digits drawn at any size, for times too long for the clock font (the timer's h:mm:ss).
// Returns the width drawn, or with draw false only measures. Digits are w wide, h tall, segments t thick.
static int draw_lcd_digits(int x, int y, const char *str, int w, int h, int t, uint8_t c, bool draw) {
  static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};  // a b c d e f g
  int x0 = x, hm = h / 2;
  for (; *str; str++) {
    if (*str == ':') {
      if (draw) {
        gfx_fill(x + 1, y + hm / 2 - t / 2, x + t, y + hm / 2 + t / 2, c);
        gfx_fill(x + 1, y + hm + hm / 2 - t / 2, x + t, y + hm + hm / 2 + t / 2, c);
      }
      x += t + 1 + t;
      continue;
    }
    if (*str < '0' || *str > '9') {
      x += w / 2;
      continue;
    }
    uint8_t m = SEG[*str - '0'];
    if (draw)
      for (int i = 0; i < t; i++) {  // ends cut at 45 degrees, like the clock font
        int in = i < t / 2 ? t / 2 - i
                           : i - t / 2 + (t & 1 ? 0 : 1);  // how far this line of the segment is pulled in at each end
        if (m & 0x01) gfx_hline(x + 1 + i, x + w - 2 - i, y + i, c);  // a, top: narrows downwards
        if (m & 0x08) gfx_hline(x + 1 + i, x + w - 2 - i, y + h - 1 - i, c);  // d, bottom
        if (m & 0x40) gfx_hline(x + 1 + in, x + w - 2 - in, y + hm - t / 2 + i, c);  // g, middle
        if (m & 0x20) gfx_vline(x + i, y + 1 + i, y + hm - 1 - (i > t / 2 ? i - t / 2 : 0), c);  // f, top left
        if (m & 0x02) gfx_vline(x + w - 1 - i, y + 1 + i, y + hm - 1 - (i > t / 2 ? i - t / 2 : 0), c);  // b, top right
        if (m & 0x10) gfx_vline(x + i, y + hm + 1 + (i > t / 2 ? i - t / 2 : 0), y + h - 2 - i, c);  // e, bottom left
        if (m & 0x04)
          gfx_vline(x + w - 1 - i, y + hm + 1 + (i > t / 2 ? i - t / 2 : 0), y + h - 2 - i, c);  // c, bottom right
      }
    x += w + t;
  }
  return x - x0 - t;
}
static void draw_timer_view(void) {
  view_title("TIMER");
  char b[16];
  int32_t left = timer_remaining();
  if (left < 0) left = 0;
  bool done = !s_clocks.timer_ends_at && left == 0 && s_clocks.timer_length > 0;
  bool run = s_clocks.timer_ends_at != 0;
  // m:ss in the big digits; from an hour, h:mm:ss in smaller ones so it fits
  if (left >= 3600)
    snprintf(b, sizeof b, "%d:%02d:%02d", (int)(left / 3600), (int)(left / 60 % 60), (int)(left % 60));
  else
    snprintf(b, sizeof b, "%d:%02d", (int)(left / 60), (int)(left % 60));
  uint8_t ink = done ? RED : run ? WHITE : LIGHT_GREY;
  char mm[12];
  snprintf(mm, sizeof mm, "%s", b);
  char *col = strrchr(mm, ':');
  if (col) *col = 0;  // all before the seconds
  int x, w, wm, wc, uy = 98;
  if (left < 3600) {
    w = gfx_text_width_q(FONT_TIME, b);
    x = 100 * 4 - w / 2;
    gfx_text(FONT_TIME, x, 36, b, ink);
    wm = gfx_text_width_q(FONT_TIME, mm);
    wc = gfx_text_width_q(FONT_TIME, ":");
  } else {  // an hour or more: smaller digits of the same kind, so h:mm:ss fits
    int dw = 26;
    const int dh = 46, dt = 6;
    while (dw > 16 && draw_lcd_digits(0, 0, b, dw, dh, dt, ink, false) > EDGE_RIGHT - EDGE_LEFT - 4)
      dw--;  // 10 hours or more: narrower digits
    w = draw_lcd_digits(0, 0, b, dw, dh, dt, ink, false);
    x = 100 - w / 2;
    draw_lcd_digits(x, 42, b, dw, dh, dt, ink, true);
    wm = draw_lcd_digits(0, 0, mm, dw, dh, dt, ink, false) + dt;
    wc = 2 * dt + 1;
    w *= 4;
    x *= 4;
    wm *= 4;
    wc *= 4;
  }
  s_last_colon_x = (x + wm + wc / 2) / 4;
  if (!run) {  // underline the part the buttons change
    int x0 = s_field_picked ? (x + wm + wc) / 4 : x / 4, x1 = s_field_picked ? (x + w) / 4 : (x + wm) / 4;
    gfx_fill(x0, uy, x1, uy + 2, ORANGE);
  }
  if (run) {
    format_time(b, sizeof b, s_clocks.timer_ends_at);
    char e[24];
    snprintf(e, sizeof e, "ends %s", b);
    gfx_text(FONT_ROW, 100 * 4 - gfx_text_width_q(FONT_ROW, e) / 2, 103, e, LIGHT_GREY);
  } else if (done)
    gfx_text(FONT_ROW, 100 * 4 - gfx_text_width_q(FONT_ROW, "Done") / 2, 103, "Done", RED);
  uint8_t pl = run ? BLACK : DARK_GREY, pk = run ? DARK_GREY : WHITE;  // the length can't change while it runs
  char lb[12], mb[12];
  int st = TIMER_STEPS[s_step_picked];
  const char *un = s_field_picked ? "s" : st == 60 ? "h" : "min";
  if (st == 60) st = 1;
  snprintf(lb, sizeof lb, "-%d %s", st, un);
  snprintf(mb, sizeof mb, "+%d %s", st, un);
  draw_button(EDGE_LEFT, 122, 98, 168, lb, pl, pk);
  draw_button(102, 122, EDGE_RIGHT, 168, mb, pl, pk);
  draw_button(EDGE_LEFT, 174, 98, 220, run ? "Pause" : "Start", run ? ORANGE : GREEN, WHITE);
  draw_button(102, 174, EDGE_RIGHT, 220, "Reset", DARK_GREY, WHITE);
}
static void wakeup_handler(WakeupId id, int32_t cookie) {
  s_clocks.wakeup_id = -1;
  if (s_clocks.timer_ends_at && s_clocks.timer_ends_at <= time(NULL) + 1) timer_done();
  open_view(VIEW_TIMER);
}
static void clocks_init(void) {
  if (persist_get_size(SAVED_CLOCKS) == (int)sizeof s_clocks)
    persist_read_data(SAVED_CLOCKS, &s_clocks, sizeof s_clocks);
  if (!LL_APP) return;
  wakeup_service_subscribe(wakeup_handler);
  if (launch_reason() == APP_LAUNCH_WAKEUP) {  // the timer ended while the app was closed
    s_clocks.wakeup_id = -1;
    timer_done();
    open_view(VIEW_TIMER);
  } else if (s_clocks.timer_ends_at) {
    if (s_clocks.timer_ends_at <= time(NULL))
      timer_done();  // ended while closed, and the wakeup didn't come
    else
      s_end_timer = app_timer_register((s_clocks.timer_ends_at - time(NULL)) * 1000, on_timer_end, NULL);
  }
}

// App grid (companion app): nine apps picked on the settings page, as tiles. Tapping one asks the phone
// to open it (the Pebble app's Watch State plugin does the launching). Names come from the phone.
// The grid packs the picked apps together, so an empty pick leaves no hole. Tile k is launch slot launch_slot(k).
static int launch_view(int i) {  // a tile that opens one of Last Light's own screens: "#<action><name>"
  if (s_grid_names[i][0] != '#') return 0;
  int a = 0;
  for (const char *p = s_grid_names[i] + 1; *p >= '0' && *p <= '9'; p++) a = a * 10 + (*p - '0');
  return a > VIEW_NONE && a < VIEW_COUNT ? a : 0;
}
static const char *launch_name(int i) {
  const char *p = s_grid_names[i];
  if (*p == '#') {
    p++;
    while (*p >= '0' && *p <= '9') p++;
  }
  return p;
}
static int launch_slot(int k) {
  for (int i = 0; i < LAUNCH_N; i++)
    if (s_grid_names[i][0] && k-- == 0) return i;
  return -1;
}
static void draw_apps_view(void) {
  bool any = false;
  for (int k = 0; k < LAUNCH_N; k++) {
    int i = launch_slot(k);
    if (i < 0) break;
    int col = k % 3, row = k / 3, x0 = 2 + col * 66, y0 = 2 + row * 75;
    any = true;
    gfx_fill(x0, y0, x0 + 63, y0 + 72, BLACK);
    gfx_hline(x0, x0 + 63, y0, DARK_GREY);
    gfx_hline(x0, x0 + 63, y0 + 72, DARK_GREY);  // black tiles with a thin grey outline
    gfx_vline(x0, y0, y0 + 72, DARK_GREY);
    gfx_vline(x0 + 63, y0, y0 + 72, DARK_GREY);
    const char *nm = launch_name(i);
    char first[2] = {nm[0], 0};
    gfx_text(FONT_ROW, (x0 + 32) * 4 - gfx_text_width_q(FONT_ROW, first) / 2, y0 + 16, first, WHITE);
    // the name on up to two lines that fit the tile: break at a space when there is one
    char l1[16] = {0}, l2[16] = {0};
    int n = strlen(nm), fit = 0, cut;
    for (int k = 1; k <= n && k < 15; k++) {
      char t[16] = {0};
      memcpy(t, nm, k);
      if (gfx_text_width_q(FONT_SMALL, t) <= 60 * 4) fit = k;
    }
    cut = fit;
    if (fit < n)
      for (int k = fit; k > 0; k--)
        if (nm[k] == ' ') {
          cut = k;
          break;
        }
    if (cut == fit && fit < n && nm[fit] != ' ' && n - fit < 3 && fit > 4)
      cut = n - 3;  // a long word: keep at least 3 letters for line two ("Stopwa" "tch")
    memcpy(l1, nm, cut);
    const char *rest = nm + cut;
    while (*rest == ' ') rest++;
    for (int k = strlen(rest) < 15 ? strlen(rest) : 15; k > 0; k--) {
      memset(l2, 0, sizeof l2);
      memcpy(l2, rest, k);
      if (gfx_text_width_q(FONT_SMALL, l2) <= 60 * 4) break;
    }
    gfx_text(FONT_SMALL, (x0 + 32) * 4 - gfx_text_width_q(FONT_SMALL, l1) / 2, y0 + 40, l1, WHITE);
    gfx_text(FONT_SMALL, (x0 + 32) * 4 - gfx_text_width_q(FONT_SMALL, l2) / 2, y0 + 54, l2, LIGHT_GREY);
  }
  if (!any) {
    gfx_text(FONT_ROW, 6 * 4, 90, "Pick apps on the", WHITE);
    gfx_text(FONT_ROW, 6 * 4, 108, "settings page", WHITE);
  }
}
static void launch_app(int i) {
  if (i < 0 || i >= LAUNCH_N || !s_grid_names[i][0]) return;
  int v = launch_view(i);
  if (v) {
    open_view(v);
    return;
  }  // one of Last Light's own screens (the feel-the-time buzz too)
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) == APP_MSG_OK) {
    dict_write_uint8(out, MESSAGE_KEY_LAUNCH_GO, i);
    app_message_outbox_send();
  }
}
// ---- full-screen compass. The dial turns so the top of the watch always reads the heading (true north).
// Pebble calibrates the compass by itself whenever an app uses it; the guide only gets you to move the
// watch through every tilt, which is what the calibration needs. It shows by itself while the compass
// reports it needs calibrating, and a tap on the middle shows or hides it.
static bool s_guide, s_guide_auto;  // guide showing; shown by itself (hides once calibrated)
static uint16_t s_tilts_done;  // 16 tilt directions, one bit each, set once the watch has tilted that way
static int16_t s_tilt_x, s_tilt_y;  // last accelerometer reading (mg), for the moving dot
static AppTimer *s_guide_timer;
static void guide_tick(void *ctx);
static void guide_set(bool on, bool automatic) {
  if (on == s_guide) return;
  s_guide = on;
  s_guide_auto = automatic;
  if (on) {
    s_tilts_done = 0;
    accel_data_service_subscribe(0, NULL);
    s_guide_timer = app_timer_register(100, guide_tick, NULL);
  } else {
    if (s_guide_timer) app_timer_cancel(s_guide_timer);
    s_guide_timer = NULL;
    accel_data_service_unsubscribe();
  }
}
static void guide_tick(void *ctx) {
  s_guide_timer = NULL;
  if (!s_guide) return;
  AccelData a;
  if (accel_service_peek(&a) == 0) {
    s_tilt_x = a.x;
    s_tilt_y = a.y;
    int m2 = a.x * a.x + a.y * a.y;
    if (m2 > 350 * 350) {  // tilted more than about 20 degrees: mark that direction
      int32_t ang = atan2_lookup(a.x, a.y);  // 0 = toward 12 o'clock, clockwise
      s_tilts_done |= 1 << ((ang * 16 / TRIG_MAX_ANGLE + 16) % 16);
    }
  }
  if (s_guide_auto && s_have_heading && s_heading.compass_status == CompassStatusCalibrated && s_tilts_done == 0xFFFF) {
    guide_set(false, false);
    layer_mark_dirty(s_canvas);
    return;
  }
  s_guide_timer = app_timer_register(100, guide_tick, NULL);
  layer_mark_dirty(s_canvas);
}
static void ring_pixel(int cx, int cy, int r, int deg, uint8_t c) {
  int32_t a = (int32_t)deg * TRIG_MAX_ANGLE / 360;
  gfx_pixel(cx + r * sin_lookup(a) / TRIG_MAX_RATIO, cy - r * cos_lookup(a) / TRIG_MAX_RATIO, c);
}
static void fill_rounded(int x0, int y0, int x1, int y1, int r, uint8_t c);
// The LCD window under the dial: the direction on the left and the heading in LCD digits on the right,
// or what the compass is doing across the whole window. Kept in one place so the layout is easy to change.
static void draw_compass_lcd(bool ok, int heading) {
  const int x0 = 34, y0 = 201, x1 = 165, y1 = 224;
  fill_rounded(x0 - 2, y0 - 1, x1 + 2, y1 + 1, 4, DARK_GREY);  // sunk: dark top-left edge, white bottom-right
  gfx_hline(x0, x1, y1 + 1, WHITE);
  gfx_vline(x1 + 2, y0 + 2, y1 - 2, WHITE);
  fill_rounded(x0, y0 + 1, x1, y1, 3, BLACK);
  fill_rounded(x0 + 1, y0 + 2, x1 - 1, y1 - 1, 2, WHITE);
  const char *st = NULL;
  if (!s_have_heading || s_heading.compass_status == CompassStatusUnavailable)
    st = "NO COMPASS";
  else if (s_heading.compass_status == CompassStatusDataInvalid)
    st = "CALIBRATING";
  else if (s_guide)
    st = s_heading.compass_status == CompassStatusCalibrated ? "CALIBRATED" : "STILL LEARNING";
  if (st || !ok) {
    if (!st) st = "--";
    gfx_text(FONT_ROW, ((x0 + x1 + 1) / 2) * 4 - gfx_text_width_q(FONT_ROW, st) / 2, y0 + 6, st, BLACK);
    return;
  }
  static const char *pts[16] = {"N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
                                "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};
  gfx_text(FONT_ROW, (x0 + 7) * 4, y0 + 6, pts[((heading * 2 + 22) / 45) % 16], BLACK);
  char b[6];
  snprintf(b, sizeof b, "%d", heading);
  gfx_text(FONT_LCD, (x1 - 16) * 4 - gfx_text_width_q(FONT_LCD, b), y0 + 5, b, BLACK);
  for (int d = 0; d < 360; d += 20) ring_pixel(x1 - 10, y0 + 7, 2, d, BLACK);  // degree sign
}
// ---- full-screen compass: a grey plate like the pop-up's, screwed down at the corners, with a sunk
// dial behind a raised lip and an LCD window at the bottom. Light comes from the top left.
static int integer_sqrt(int v) {
  int r = 0;
  while ((r + 1) * (r + 1) <= v) r++;
  return r;
}
// Filled rounded rectangle (corner radius r, 0..4).
static void fill_rounded(int x0, int y0, int x1, int y1, int r, uint8_t c) {
  static const uint8_t in[5][4] = {{0}, {1}, {1, 0}, {2, 1, 0}, {2, 1, 0, 0}};
  for (int y = y0; y <= y1; y++) {
    int k = y - y0 < y1 - y ? y - y0 : y1 - y, d = k < r ? in[r][k] : 0;
    gfx_hline(x0 + d, x1 - d, y, c);
  }
}
// Filled triangle (small, so a plain bounding-box test is fine).
static void fill_triangle(int ax, int ay, int bx, int by, int qx, int qy, uint8_t c) {
  int x0 = ax < bx ? ax : bx, x1 = ax > bx ? ax : bx, y0 = ay < by ? ay : by, y1 = ay > by ? ay : by;
  if (qx < x0) x0 = qx;
  if (qx > x1) x1 = qx;
  if (qy < y0) y0 = qy;
  if (qy > y1) y1 = qy;
  int area = (bx - ax) * (qy - ay) - (by - ay) * (qx - ax);
  if (!area) return;
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      int w0 = (bx - ax) * (y - ay) - (by - ay) * (x - ax), w1 = (qx - bx) * (y - by) - (qy - by) * (x - bx),
          w2 = (ax - qx) * (y - qy) - (ay - qy) * (x - qx);
      if (area > 0 ? (w0 >= 0 && w1 >= 0 && w2 >= 0) : (w0 <= 0 && w1 <= 0 && w2 <= 0)) gfx_pixel(x, y, c);
    }
}
// A flat-head screw sunk in the plate, its slot at angle slot (degrees), lit from the top left.
static void screw(int cx, int cy, int slot) {
  const int r = 7;
  int32_t t = DEG_TO_TRIGANGLE(slot);
  int sx = sin_lookup(t) >> 8, sy = -cos_lookup(t) >> 8;  // slot direction, 256 = 1
  for (int y = -r - 1; y <= r + 1; y++)
    for (int x = -r - 1; x <= r + 1; x++) {
      int e2 = x * x + y * y;  // compare squared radii, doubled to keep the half pixels
      if (4 * e2 > (2 * r + 2) * (2 * r + 2) - 4) continue;  // e > r + 0.9
      int e = integer_sqrt(e2 * 100);  // e x 10
      int v = (-x - y) * 1000 / ((e > 10 ? e : 10) * 14 / 10);  // light along the top-left diagonal, x 100
      uint8_t c;
      if (e > r * 10 - 1)
        c = v > -20 ? BLACK : DARK_GREY;  // the hole it sits in
      else if (e > r * 10 - 12)
        c = v > 25 ? WHITE : v < -45 ? DARK_GREY : LIGHT_GREY;
      else
        c = LIGHT_GREY;
      int p = (x * sy - y * sx) * 100 / 256;  // distance across the slot, x 100
      if (e < r * 10 - 6 && abs(p) <= 105)
        c = BLACK;
      else if (e < r * 10 - 10 && (sy - sx > 0 ? -p : p) > 105 && (sy - sx > 0 ? -p : p) <= 205)
        c = WHITE;  // lit lower lip of the slot
      gfx_pixel(cx + x, cy + y, c);
    }
}
static void dial_point(int cx2, int cy2, int r, int deg, int *x, int *y) {  // cx2, cy2: centre doubled
  int32_t a = (int32_t)(((deg % 360) + 360) % 360) * TRIG_MAX_ANGLE / 360;
  *x = (cx2 + 2 * r * sin_lookup(a) / TRIG_MAX_RATIO) / 2;
  *y = (cy2 - 2 * r * cos_lookup(a) / TRIG_MAX_RATIO) / 2;
}
static void draw_bigcompass_view(void) {
  const int C2 = 199;  // the dial's centre is (99.5, 99.5): doubled to stay in whole numbers
  const int cx = 100, cy = 100;
  bool ok = compass_has_heading();
  int heading = compass_heading(), a = -heading;
  if (s_have_heading && s_heading.compass_status == CompassStatusDataInvalid && !s_guide) guide_set(true, true);
  // plate with a bevelled edge
  gfx_fill(0, 0, SCREEN_WIDTH - 1, 227, LIGHT_GREY);
  gfx_hline(0, SCREEN_WIDTH - 1, 0, WHITE);
  gfx_vline(0, 0, 227, WHITE);
  gfx_vline(SCREEN_WIDTH - 1, 1, 227, DARK_GREY);
  gfx_hline(1, SCREEN_WIDTH - 1, 227, DARK_GREY);
  // dial (black, radius 92.5) with a dark-then-white edge, and a raised lip at 96.4-97.5
  for (int y = 0; y < 200; y++) {
    int dy2 = 2 * y - C2;
    for (int x = 0; x < SCREEN_WIDTH; x++) {
      int dx2 = 2 * x - C2, d = dx2 * dx2 + dy2 * dy2;  // (2e)^2
      if (d > 195 * 195) {
        if (dx2 > 0) break;
        continue;
      }
      bool tl = -dx2 - dy2 > 0;
      if (d <= 185 * 185) {
        int xe = (C2 + integer_sqrt(185 * 185 - dy2 * dy2)) / 2;
        gfx_hline(x, xe, y, BLACK);
        x = xe;
        continue;
      }
      if (d <= 187 * 187)
        gfx_pixel(x, y, tl ? DARK_GREY : WHITE);
      else if (d > 193 * 193)
        gfx_pixel(x, y, tl ? WHITE : DARK_GREY);
    }
  }
  static const int16_t sp[4][3] = {{11, 11, 20}, {188, 11, 75}, {11, 216, 130}, {188, 216, 50}};
  for (int k = 0; k < 4; k++) screw(sp[k][0], sp[k][1], sp[k][2]);
  int x0, y0, x1, y1;
  for (int i = 0; i < 360; i += 5) {  // ticks every 5 degrees, longer every 10, white every 30
    int len = i % 30 == 0 ? 9 : i % 10 == 0 ? 6 : 3;
    dial_point(C2, C2, 91, i + a, &x0, &y0);
    dial_point(C2, C2, 91 - len, i + a, &x1, &y1);
    gfx_line(x0, y0, x1, y1, i % 30 == 0 ? WHITE : LIGHT_GREY);
  }
  if (!s_guide) {
    for (int i = 0; i < 360; i += 30) {  // degree numbers, with a red N for north
      char b[4];
      snprintf(b, sizeof b, "%d", i);
      if (i == 0) strcpy(b, "N");
      dial_point(C2, C2, 70, i + a, &x0, &y0);
      gfx_text(FONT_SMALL, x0 * 4 - gfx_text_width_q(FONT_SMALL, b) / 2, y0 - 4, b, i == 0 ? RED : LIGHT_GREY);
    }
    // north arrow, two-tone
    int32_t t = DEG_TO_TRIGANGLE((a % 360 + 360) % 360);
    int sn = sin_lookup(t), cs = cos_lookup(t);
#define BCX(f, l) ((C2 + 2 * ((f) * sn + (l) * cs) / TRIG_MAX_RATIO) / 2)
#define BCY(f, l) ((C2 + 2 * (-(f) * cs + (l) * sn) / TRIG_MAX_RATIO) / 2)
    fill_triangle(BCX(52, 0), BCY(52, 0), BCX(29, -11), BCY(29, -11), BCX(29, 0), BCY(29, 0), RED);
    fill_triangle(BCX(52, 0), BCY(52, 0), BCX(29, 0), BCY(29, 0), BCX(29, 11), BCY(29, 11), 0xE0);  // dark red
#undef BCX
#undef BCY
    static const char *card[3] = {"E", "S", "W"};
    for (int k = 0; k < 3; k++) {
      dial_point(C2, C2, 40, 90 * (k + 1) + a, &x0, &y0);
      gfx_text(FONT_DATE, x0 * 4 - gfx_text_width_q(FONT_DATE, card[k]) / 2, y0 - 7, card[k], WHITE);
    }
    const char *l1 = g_place.known ? "TRUE" : "MAG";  // magnetic until the phone gives a location
    gfx_text(FONT_SMALL, cx * 4 - gfx_text_width_q(FONT_SMALL, l1) / 2, cy - 10, l1, LIGHT_GREY);
    gfx_text(FONT_SMALL, cx * 4 - gfx_text_width_q(FONT_SMALL, "NORTH") / 2, cy + 2, "NORTH", LIGHT_GREY);
  }
  for (int k = 0; k < 16; k++)
    gfx_hline(cx - 6 * (15 - k) / 15, cx + 6 * (15 - k) / 15, 7 + k, RED);  // fixed mark: the way the watch points
  if (s_guide) {
    gfx_text(FONT_ROW, cx * 4 - gfx_text_width_q(FONT_ROW, "TILT ALL") / 2, cy - 44, "TILT ALL", WHITE);
    gfx_text(FONT_ROW, cx * 4 - gfx_text_width_q(FONT_ROW, "THE WAY ROUND") / 2, cy - 29, "THE WAY ROUND", WHITE);
    const int gr = 26, gy = cy + 18;
    for (int k = 0; k < 16; k++) {  // the ring fills as the watch tilts each way
      uint8_t c = s_tilts_done & (1 << k) ? GREEN : DARK_GREY;
      for (int d = k * 360 / 16 + 3; d < (k + 1) * 360 / 16 - 2; d++) {
        ring_pixel(cx, gy, gr, d, c);
        ring_pixel(cx, gy, gr - 1, d, c);
        ring_pixel(cx, gy, gr - 2, d, c);
      }
    }
    int dx = s_tilt_x * (gr - 6) / 1000, dy = -s_tilt_y * (gr - 6) / 1000;
    int m = dx * dx + dy * dy, lim = (gr - 6) * (gr - 6);
    if (m > lim) {
      int q = 1;
      while ((q + 1) * (q + 1) * lim <= m) q++;
      dx /= q;
      dy /= q;
    }
    gfx_fill(cx + dx - 2, gy + dy - 2, cx + dx + 2, gy + dy + 2, WHITE);
  }
  draw_compass_lcd(ok, heading);
}
static void draw_view(void) {
  switch (s_view) {
  case VIEW_COMPASS: draw_bigcompass_view(); break;
  case VIEW_APP_GRID: draw_apps_view(); break;
  case VIEW_WORLD: draw_world_view(); break;
  case VIEW_SUN: draw_sun_view(); break;
  case VIEW_SKY: draw_sky_view(); break;
  case VIEW_SKY_MAP: draw_skymap_view(); break;
  case VIEW_STOPWATCH: draw_stopwatch_view(); break;
  case VIEW_TIMER: draw_timer_view(); break;
  case VIEW_WEATHER: draw_weather_view(); break;
  case VIEW_HEALTH: draw_health_view(); break;
  case VIEW_TIDES: draw_tides_view(); break;
  case VIEW_CALENDAR: draw_cal_view(); break;
  default: break;
  }
}

// ---------------------------------------------------------------- drawing
static void canvas_update(Layer *layer, GContext *ctx) {
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, 0, SCREEN_WIDTH, 228), 0, GCornerNone);
  graphics_context_set_fill_color(ctx, GColorWhite);
  compute_layout();
  graphics_fill_rect(ctx, GRect(0, s_box_y + 1, SCREEN_WIDTH, BOX_H - 2), 4, GCornersAll);
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_draw_line(ctx, GPoint(0, s_box_y + BOX_LINE_Y), GPoint(SCREEN_WIDTH - 1, s_box_y + BOX_LINE_Y));

  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return;
  gfx_begin(fb);
  if (s_view) {  // a full-screen view replaces the face until it times out or is tapped away
    gfx_fill(0, 0, SCREEN_WIDTH - 1, 227, BLACK);
    draw_view();
    gfx_end();
    graphics_release_frame_buffer(ctx, fb);
    return;
  }
  if (g_settings.big_map) {
    map_draw_big(s_block_y);
    draw_popups(0, s_block_y, SCREEN_WIDTH, map_block_height() - 2);
    if (big_map_mode() == 3) draw_top_left_in(BIG_MAP_HEIGHT - 1, true);
  } else {
    map_draw(&g_astro, g_place.known, g_place.latitude_e4 / 1e4, g_place.longitude_e4 / 1e4);
    draw_popups(MAP_X, g_map_y, MAP_W, MAP_H);
    draw_top_left();
  }
  draw_time_box();
  recolour_time_box(s_box_y);
  const int *caps = s_row_cap;
  s_weather_row_shown = false;
  for (int i = 0; i < 4; i++)
    if (caps[i] >= 0 && row_kind_shown(i) == ROW_WEATHER && !s_weeks_shown) s_weather_row_shown = true;
  for (int i = 0; i < 4; i++) {
    if (caps[i] < 0) continue;
    uint8_t r = row_kind_shown(i);
    if (s_weeks_shown && i > 0) r = ROW_LAST_WEEK + i - 1;  // swipe up: last, this and next week
    if (r == ROW_WXGRAPH2) {
      int nx = -1;
      for (int j = 0; j < 4; j++)
        if (caps[j] >= 0 && caps[j] > caps[i] && caps[j] - caps[i] <= 18) nx = j;
      if (nx >= 0 && nx > i && row_kind_shown(nx) != ROW_STATUS) {
        draw_weather_graph_row(caps[i], true);
        i = nx;
        continue;
      }  // never over the status row
    }
    draw_row_type(caps[i], r);
  }
  {  // the rows and the top left in their own colours, leaving the map alone
    int m[4];
    if (g_settings.big_map) {
      m[0] = 0;
      m[1] = s_block_y;
      m[2] = SCREEN_WIDTH - 1;
      m[3] = s_block_y + map_block_height() - 2;
    } else {
      m[0] = MAP_X;
      m[1] = g_map_y;
      m[2] = SCREEN_WIDTH - 1;
      m[3] = g_map_y + MAP_H - 1;
    }
    recolour_face(m);
  }
  if (s_compass_on) draw_compass();
  gfx_end();
  graphics_release_frame_buffer(ctx, fb);
}

// ---------------------------------------------------------------- persistence
static void save_data(void) { persist_write_data(SAVED_PLACE, &g_place, sizeof g_place); }

static void sanitise_settings(void);
static void sanitise_weather(void);

static void load_state(void) {
  if (persist_read_int(SAVED_VERSION) != DATA_VERSION) {
    persist_delete(SAVED_SETTINGS);
    persist_delete(SAVED_SETTINGS_LENGTH);
    persist_delete(SAVED_PLACE);
    persist_delete(SAVED_BATTERY_LOG);
    persist_write_int(SAVED_VERSION, DATA_VERSION);
  }
  if (persist_exists(SAVED_GRID_NAMES)) persist_read_data(SAVED_GRID_NAMES, s_grid_names, sizeof s_grid_names);
  // New settings are only ever added at the end, so a copy saved by an older version is the start of this
  // struct: read that much and keep the defaults for the rest. Copies from before SAVED_SETTINGS_LENGTH end at `cross`.
  g_settings = DEFAULT_SETTINGS;
  int slen =
      persist_exists(SAVED_SETTINGS_LENGTH) ? persist_read_int(SAVED_SETTINGS_LENGTH) : (int)offsetof(Settings, cross);
  if (slen > SETTINGS_LEN) slen = 0;  // from a newer version: keep the defaults
  if (slen > 0 && persist_get_size(SAVED_SETTINGS) >= slen) persist_read_data(SAVED_SETTINGS, &g_settings, slen);
  if (slen > 0 && slen <= (int)offsetof(Settings, top_left_1)) {  // older copy: carry the old two top-left choices over
    g_settings.top_left_1 = g_settings.old_top_left_1 == 1 ? 2 : 0;
    g_settings.top_left_2 = g_settings.old_top_left_2 == 1 ? 0 : g_settings.old_top_left_2 == 2 ? 2 : 1;
  }
  if (persist_get_size(SAVED_PLACE) == (int)sizeof g_place) persist_read_data(SAVED_PLACE, &g_place, sizeof g_place);
  if (persist_get_size(SAVED_BATTERY_LOG) == (int)sizeof s_battery_log)
    persist_read_data(SAVED_BATTERY_LOG, &s_battery_log, sizeof s_battery_log);
  for (int i = 0; i < 28; i++) g_tide_heights_cm[i] = INT16_MIN;
  if (persist_get_size(SAVED_TIDE_HEIGHTS) == (int)sizeof g_tide_heights_cm)
    persist_read_data(SAVED_TIDE_HEIGHTS, g_tide_heights_cm, sizeof g_tide_heights_cm);
  if (persist_get_size(SAVED_EXTRAS) == (int)sizeof g_extras)
    persist_read_data(SAVED_EXTRAS, &g_extras, sizeof g_extras);
  if (persist_get_size(SAVED_OWN_CITIES) == (int)sizeof g_own_cities)
    persist_read_data(SAVED_OWN_CITIES, &g_own_cities, sizeof g_own_cities);
  if (g_own_cities.n > 6) g_own_cities.n = 0;
  s_more_cities.n = persist_exists(SAVED_MORE_CITIES_COUNT) ? persist_read_int(SAVED_MORE_CITIES_COUNT) : 0;
  if (s_more_cities.n > MAX_MORE_CITIES) s_more_cities.n = 0;
  for (int k = 0; k * CITIES_PER_KEY < s_more_cities.n; k++) {
    int cnt = s_more_cities.n - k * CITIES_PER_KEY;
    if (cnt > CITIES_PER_KEY) cnt = CITIES_PER_KEY;
    if (persist_get_size(SAVED_MORE_CITIES + k) != cnt * (int)sizeof(WorldCity)) {
      s_more_cities.n = 0;
      break;
    }
    persist_read_data(SAVED_MORE_CITIES + k, &s_more_cities.c[k * CITIES_PER_KEY], cnt * sizeof(WorldCity));
  }
  index_more_cities();
  if (persist_exists(SAVED_OLD_FORECAST)) persist_delete(SAVED_OLD_FORECAST);
  if (persist_get_size(SAVED_FORECAST) == (int)sizeof g_forecast)
    persist_read_data(SAVED_FORECAST, &g_forecast, sizeof g_forecast);
  if (persist_get_size(SAVED_HOLIDAYS) == (int)sizeof s_holidays)
    persist_read_data(SAVED_HOLIDAYS, &s_holidays, sizeof s_holidays);
  if (persist_get_size(SAVED_READINGS) == (int)sizeof s_readings)
    persist_read_data(SAVED_READINGS, s_readings, sizeof s_readings);
  sanitise_settings();
  sanitise_weather();
  if (g_place.tide_count > 28) g_place.tide_count = 0;
#if __has_include("test_override.h")
#include "test_override.h"  // emulator test builds only; never shipped
#endif
}

// ---------------------------------------------------------------- battery life estimate
static void battery_handler(BatteryChargeState st) {
  time_t now = time(NULL);
  bool was_charging = g_watch_battery.is_charging || g_watch_battery.is_plugged;
  g_watch_battery = st;
  if (st.is_charging || st.is_plugged) {
    s_battery_log.anchor_t = 0;
  } else if (!s_battery_log.anchor_t || was_charging || st.charge_percent > s_battery_log.anchor_pct) {
    s_battery_log.anchor_t = now;
    s_battery_log.anchor_pct = st.charge_percent;
  } else {
    int32_t dt = now - s_battery_log.anchor_t;
    int drop = s_battery_log.anchor_pct - st.charge_percent;
    if (dt >= 6 * 3600 && drop >= 5) s_battery_log.rate_pct_per_day_x10 = (int32_t)((int64_t)drop * 864000 / dt);
  }
  persist_write_data(SAVED_BATTERY_LOG, &s_battery_log, sizeof s_battery_log);
  layer_mark_dirty(s_canvas);
}

// ---------------------------------------------------------------- compass
#define FOLLOWS_COMPASS(a) ((a) == VIEW_COMPASS || (a) == VIEW_SKY_MAP)  // screens that follow the compass
// Every compass shows a steadied heading: a change under 3 degrees is ignored, so it holds still while you
// do; a change up to 20 degrees moves it half way each time; a real turn jumps.
// Kept in tenths of a degree, clockwise from magnetic north, and safe across 359 to 0.
// The system sends nothing while the watch is still, so a timer finishes a move that stopped half way.
static AppTimer *s_steady_timer;
static void steady_heading_step(void *ctx) {
  s_steady_timer = NULL;
  if (!s_have_heading || !(s_compass_on || FOLLOWS_COMPASS(s_view))) return;
  int raw = (int)((int64_t)(TRIG_MAX_ANGLE - s_heading.magnetic_heading) * 3600 / TRIG_MAX_ANGLE) % 3600;
  int d = (raw - s_shown_heading_x10 + 5400) % 3600 - 1800;
  if (s_shown_heading_x10 < 0)
    s_shown_heading_x10 = raw;
  else if (d > -30 && d < 30)
    return;
  else {
    int step = d > 200 || d < -200 ? d : d / 2;
    s_shown_heading_x10 = (s_shown_heading_x10 + step + 3600) % 3600;
    if (abs(d - step) >= 30) s_steady_timer = app_timer_register(150, steady_heading_step, NULL);
  }
  layer_mark_dirty(s_canvas);
}
static void on_compass(CompassHeadingData h) {
  if (!s_have_heading)
    s_shown_heading_x10 = -1;  // the first reading counts as it is
  else if (h.compass_status != s_heading.compass_status)
    layer_mark_dirty(s_canvas);
  s_heading = h;
  s_have_heading = true;
  if (s_steady_timer) {
    app_timer_cancel(s_steady_timer);
    s_steady_timer = NULL;
  }
  steady_heading_step(NULL);
}

static void on_compass_timeout(void *ctx) {
  s_compass_timer = NULL;
  s_compass_on = false;
  compass_service_unsubscribe();
  layer_mark_dirty(s_canvas);
}

static void show_compass(void) {
  if (!s_compass_on) {
    s_compass_on = true;
    s_have_heading = false;
    // No compass_service_peek() here: in PebbleOS a peek starts an 11 s timer that unsubscribes the
    // compass, which stopped the dial a few seconds after it opened. The first reading arrives on its own.
    compass_service_subscribe(on_compass);
    compass_service_set_heading_filter(DEG_TO_TRIGANGLE(2));  // after subscribing, which resets the filter
  }
  uint32_t ms = (g_settings.compass_secs ? g_settings.compass_secs : 10) * 1000;
  if (s_compass_timer)
    app_timer_reschedule(s_compass_timer, ms);
  else
    s_compass_timer = app_timer_register(ms, on_compass_timeout, NULL);
  layer_mark_dirty(s_canvas);
}

static void hide_weeks(void *ctx) {
  s_weeks_timer = NULL;
  s_weeks_shown = false;
  layer_mark_dirty(s_canvas);
}
static void show_weeks(void) {
  s_weeks_shown = true;
  if (s_weeks_timer)
    app_timer_reschedule(s_weeks_timer, g_settings.compass_secs * 1000);
  else
    s_weeks_timer = app_timer_register(g_settings.compass_secs * 1000, hide_weeks, NULL);
  layer_mark_dirty(s_canvas);
}
// The backlight stays on for as long as a view normally does after your last touch, button or flick. A screen
// that stays open longer (the app's first screen, a running stopwatch or timer) doesn't keep it on.
static AppTimer *s_light_timer;
static void light_done(void *ctx) {
  s_light_timer = NULL;
  light_enable(false);
}  // hand it back to the system
static uint32_t view_duration_ms(void) { return (g_settings.view_secs ? g_settings.view_secs : 60) * 1000; }
static void keep_light_on(void) {
  s_used_at = time(NULL);
  if (!g_settings.view_light) return;
  light_enable(true);
  if (s_light_timer)
    app_timer_reschedule(s_light_timer, view_duration_ms());
  else
    s_light_timer = app_timer_register(view_duration_ms(), light_done, NULL);
}
static void on_view_timeout(void *ctx) {
  s_view_timer = NULL;
  if (FOLLOWS_COMPASS(s_view)) {
    guide_set(false, false);
    if (!s_compass_on) compass_service_unsubscribe();
  }
  sky_map_set_tilt_sensor(false);
  s_view = VIEW_NONE;
  if (s_light_timer) {
    app_timer_cancel(s_light_timer);
    light_done(NULL);
  }
  layer_mark_dirty(s_canvas);
}
// Close what is open now, instead of waiting for its timer.
static void close_view(void) {
  if (!s_view) return;
  if (s_view_timer) app_timer_cancel(s_view_timer);
  on_view_timeout(NULL);
}
static void close_compass(void) {
  if (!s_compass_on) return;
  if (s_compass_timer) app_timer_cancel(s_compass_timer);
  on_compass_timeout(NULL);
}
static void close_weeks(void) {
  if (!s_weeks_shown) return;
  if (s_weeks_timer) app_timer_cancel(s_weeks_timer);
  hide_weeks(NULL);
}
static void close_all(void) {
  close_view();
  close_compass();
  close_weeks();
}
static int rotation_index(void) {
  for (int i = 0; i < ROT_N; i++)
    if (s_view == ROTATION[i]) return i;
  return -1;
}
static int rotate_next(void) {
  int k = rotation_index() + 1;
  return k < ROT_N ? ROTATION[k] : VIEW_NONE;
}
// ---------------------------------------------------------------- buzzes
// Feel the time, like a minute repeater: long buzzes for the hour (1-12), then double buzzes for the
// quarters past, then short buzzes for the minutes after that. 4:38 = 4 long, 2 double, 8 short.
// Buzz strength and speed settings: the watch can't change how hard it buzzes, only for how long.
static uint32_t buzz_ms(uint32_t ms) {
  return g_settings.buzz_length == 1 ? ms * 8 / 5 : g_settings.buzz_length == 2 ? ms * 3 / 5 : ms;
}
static uint32_t pause_ms(uint32_t ms) {
  return g_settings.buzz_speed == 1 ? ms * 3 / 2 : g_settings.buzz_speed == 2 ? ms * 7 / 10 : ms;
}
static void buzz_the_time(void) {
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  int h = t->tm_hour % 12 ? t->tm_hour % 12 : 12, q = t->tm_min / 15, m = t->tm_min % 15;
  static uint32_t seg[2 * (12 + 6 + 14) + 2];
  int n = 0;
  for (int i = 0; i < h; i++) {
    seg[n++] = buzz_ms(350);
    seg[n++] = pause_ms(250);
  }
  seg[n - 1] = pause_ms(700);
  for (int i = 0; i < q; i++) {
    seg[n++] = buzz_ms(90);
    seg[n++] = pause_ms(90);
    seg[n++] = buzz_ms(90);
    seg[n++] = pause_ms(400);
  }
  if (q) seg[n - 1] = pause_ms(700);
  for (int i = 0; i < m; i++) {
    seg[n++] = buzz_ms(80);
    seg[n++] = pause_ms(250);
  }
  if (n && !(n & 1)) n--;  // end on a buzz, not a pause
  VibePattern p = {.durations = seg, .num_segments = n};
  vibes_enqueue_custom_pattern(p);
}
// Chime tunes on the speaker (watches with one; silent when the watch is muted or in Quiet Time).
// Westminster Quarters (1793, public domain), in E: G#4 F#4 E4 B3, the four changes rung in turn.
static SpeakerNote s_tune[48];
static int tune_add(int n, uint8_t note, uint16_t ms) {
  if (n < (int)(sizeof s_tune / sizeof s_tune[0]))
    s_tune[n] = (SpeakerNote){.midi_note = note, .waveform = SpeakerWaveformSine, .duration_ms = ms};
  return n + 1;
}
static void chime_tune(struct tm *t) {
  static const uint8_t SETS[5][4] = {
      {68, 66, 64, 59}, {64, 68, 66, 59}, {64, 66, 68, 64}, {68, 64, 66, 59}, {59, 66, 68, 64}};
  static const uint8_t QUART[4][4] = {
      {1, 2, 3, 4}, {0}, {1, 2}, {3, 4, 0}};  // which of the SETS ring at :00, :15, :30 and :45
  static const uint8_t NQ[4] = {4, 1, 2, 3};
  int q = t->tm_min / 15, n = 0, h = t->tm_hour % 12 ? t->tm_hour % 12 : 12;
  if (t->tm_min % 15) return;
  switch (g_settings.chime_tune) {
  case 1:
  case 2:
    if (q && g_settings.chime_tune == 1) return;
    for (int k = 0; k < NQ[q]; k++) {
      const uint8_t *c = SETS[QUART[q][k]];
      for (int i = 0; i < 4; i++) n = tune_add(n, c[i], i == 3 ? 900 : 450);
      n = tune_add(n, 0, 250);
    }
    if (!q) {
      n = tune_add(n, 0, 600);
      for (int i = 0; i < h; i++) {
        n = tune_add(n, 52, 900);
        n = tune_add(n, 0, 500);
      }
    }  // the hour bell
    break;
  case 3:
    if (q) return;
    for (int i = 0; i < h; i++) {
      n = tune_add(n, 79, 220);
      n = tune_add(n, 76, 380);
      n = tune_add(n, 0, 450);
    }
    break;
  case 4:
    if (q) return;
    n = tune_add(n, 81, 140);
    n = tune_add(n, 0, 120);
    n = tune_add(n, 81, 140);
    break;
  }
  if (n > (int)(sizeof s_tune / sizeof s_tune[0])) n = sizeof s_tune / sizeof s_tune[0];
  if (n && !speaker_is_muted()) speaker_play_notes(s_tune, n, g_settings.chime_volume);
}
// The chime settings, once a minute; tick() keeps them silent in Quiet Time.
static void chime(struct tm *t) {
  if (g_settings.chime_tune) chime_tune(t);
  static uint32_t dbl[3];
  dbl[0] = buzz_ms(90);
  dbl[1] = pause_ms(120);
  dbl[2] = buzz_ms(90);
  static uint32_t sgl[1];
  sgl[0] = buzz_ms(250);
  VibePattern one = {.durations = sgl, .num_segments = 1}, two = {.durations = dbl, .num_segments = 3};
  switch (g_settings.hourly_buzz) {
  case 1:
    if (t->tm_min == 0) vibes_enqueue_custom_pattern(one);
    break;
  case 2:
    if (t->tm_min == 0) vibes_enqueue_custom_pattern(two);
    break;
  case 3:
    if (t->tm_min == 0) {
      static uint32_t seg[24];  // twelve buzzes and their pauses
      int h = t->tm_hour % 12 ? t->tm_hour % 12 : 12, n = 0;
      for (int i = 0; i < h; i++) {
        seg[n++] = buzz_ms(120);
        seg[n++] = pause_ms(300);
      }
      VibePattern p = {.durations = seg, .num_segments = n - 1};
      vibes_enqueue_custom_pattern(p);
    }
    break;
  case 4:
    if (t->tm_min == 0)
      vibes_enqueue_custom_pattern(two);
    else if (t->tm_min % 15 == 0)
      vibes_enqueue_custom_pattern(one);
    break;
  }
}

static void keep_view_open(void) {  // starts the open view's time again, and redraws it
  if (s_view_timer)
    app_timer_reschedule(s_view_timer, view_duration_ms());
  else
    s_view_timer = app_timer_register(view_duration_ms(), on_view_timeout, NULL);
  layer_mark_dirty(s_canvas);
}
static void open_view(int a) {
  if (a == VIEW_NEXT) {
    a = rotate_next();
    if (a == VIEW_NONE) {
      close_all();
      return;
    }
  }
  if (a == VIEW_WEEKS || a == VIEW_SMALL_COMPASS) {  // these two draw on the face, so leave any full-screen view first
    close_view();
    if (a == VIEW_WEEKS)
      show_weeks();
    else
      show_compass();
    return;
  }
  if (a <= VIEW_NONE || a >= VIEW_COUNT) return;
  if (a == VIEW_BUZZ_TIME) {
    buzz_the_time();
    return;
  }
  if ((a == VIEW_APP_GRID || a == VIEW_STOPWATCH || a == VIEW_TIMER) && !LL_APP) return;  // the face can't take taps
  if (a == VIEW_WORLD && s_view != VIEW_WORLD) world_to_local();  // opens on your own time zone
  if (FOLLOWS_COMPASS(a) && !FOLLOWS_COMPASS(s_view)) {
    if (s_compass_on) {
      if (s_compass_timer) app_timer_cancel(s_compass_timer);
      s_compass_timer = NULL;
      s_compass_on = false;
    }  // keep the subscription
    else {
      s_have_heading = false;
      compass_service_subscribe(on_compass);  // no peek: see show_compass()
      compass_service_set_heading_filter(DEG_TO_TRIGANGLE(1));
    }
  }
  if (FOLLOWS_COMPASS(s_view) && !FOLLOWS_COMPASS(a))
    close_view();  // stops the compass
  else if (s_view == VIEW_COMPASS && a == VIEW_SKY_MAP)
    guide_set(false, false);
  sky_map_set_tilt_sensor(a == VIEW_SKY_MAP);
  s_view = a;
  keep_light_on();
  keep_view_open();
  clocks_keep_ticking();
}
// Companion app: close back to the face after a while with no touch, flick or button (setting).
static AppTimer *s_close_timer;
static bool s_settings_page_open;  // the settings page is open on the phone: closing the app would close it too
static void close_app(void *ctx) {
  s_close_timer = NULL;
  window_stack_pop_all(false);
}
static void restart_close_timer(void) {
  if (!LL_APP) return;
  if (s_settings_page_open) {  // wait while the page is open, but not for ever if the phone never says it closed
    if (s_close_timer)
      app_timer_reschedule(s_close_timer, 20 * 60 * 1000);
    else
      s_close_timer = app_timer_register(20 * 60 * 1000, close_app, NULL);
    return;
  }
  if (!g_settings.app_close_secs) {
    if (s_close_timer) {
      app_timer_cancel(s_close_timer);
      s_close_timer = NULL;
    }
    return;
  }
  uint32_t ms = g_settings.app_close_secs * 1000;
  if (s_close_timer)
    app_timer_reschedule(s_close_timer, ms);
  else
    s_close_timer = app_timer_register(ms, close_app, NULL);
}
// A wrist flick opens the view picked in settings and another flick closes it. On the watchface this is the
// only way in, because Pebble keeps touch to watch apps.
static void on_flick(AccelAxisType axis, int32_t dir) {
  restart_close_timer();
  if (g_settings.flick_views[0] == VIEW_NEXT) {
    open_view(VIEW_NEXT);
    return;
  }  // each flick moves on to the next view
  if (s_view || s_compass_on || s_weeks_shown) {
    close_all();
    return;
  }
  open_view(g_settings.flick_views[0]);
}
static int row_at(int y) {  // which row (0-3) a point is on, or -1
  for (int i = 0; i < 4; i++)
    if (y >= s_row_cap[i] - 3 && y < s_row_cap[i] + 14) return i;
  return -1;
}
static const uint8_t ROW_VIEW[ROW_N] = {VIEW_NONE,     VIEW_SUN,      VIEW_WEATHER,  VIEW_TIDES,  VIEW_HEALTH,
                                        VIEW_CALENDAR, VIEW_CALENDAR, VIEW_CALENDAR, VIEW_HEALTH, VIEW_WEATHER,
                                        VIEW_WEATHER,  VIEW_NONE,     VIEW_NONE,     VIEW_NONE,   VIEW_NONE};
// Taps and swipes open views (see the settings). In a view a tap closes it, unless the view uses taps itself.
static void on_touch(const TouchEvent *e, void *ctx) {
  static int16_t x0, y0;
  static bool down;
  restart_close_timer();
  if (e->type == TouchEvent_Touchdown) {
    x0 = e->x;
    y0 = e->y;
    down = true;
    return;
  }
  if (e->type != TouchEvent_Liftoff || !down) return;
  down = false;
  int dx = e->x - x0, dy = e->y - y0;
  bool tap = abs(dx) < 12 && abs(dy) < 12;
  int g = -1;
  if (tap) {
    if (clocks_tap(x0, y0)) return;
    if (s_view == VIEW_APP_GRID) {
      int c = (x0 - 2) / 66, r = (y0 - 2) / 75;
      int i = launch_slot((c > 2 ? 2 : c) + 3 * (r > 2 ? 2 : r));
      if (i >= 0) launch_app(i);
      return;
    }
    if (s_view == VIEW_COMPASS && abs(x0 - 100) < 45 &&
        abs(y0 - 116) < 45) {  // the middle: show or hide the calibration guide
      guide_set(!s_guide, false);
      open_view(VIEW_COMPASS);
      return;
    }
    if (s_view == VIEW_SKY) {
      open_view(VIEW_SKY_MAP);
      return;
    }  // the sky screen's button
    if (s_view == VIEW_SKY_MAP) {
      open_view(VIEW_SKY);
      return;
    }
    if (s_view) {
      close_view();
      return;
    }
    if (s_compass_on) {  // the small compass: a tap on it opens the full-screen compass
      int size = PLATE_SIZE;
      if (x0 < size && y0 >= s_block_y && y0 < s_block_y + size) {
        open_view(VIEW_COMPASS);
        return;
      }
      // a tap anywhere else does what it does on the face; the compass closes on its own after its time
    }
    if (y0 >= g_map_y && y0 < g_map_y + MAP_H && x0 >= MAP_X)
      g = 0;
    else if (y0 > s_box_y && y0 < s_box_y + BOX_H)
      g = 1;
    else if (g_settings.tap_rows) {
      int r = row_at(y0);
      if (r >= 0) {
        open_view(ROW_VIEW[row_kind_shown(r) % ROW_N]);
        return;
      }
    }
  } else if (abs(dy) >= 30 && abs(dx) < abs(dy)) {
    g = dy < 0 ? 2 : 3;  // swipes work anywhere on the screen
  } else if (abs(dx) >= 30 && abs(dy) < abs(dx)) {
    g = dx < 0 ? 4 : 5;  // on world time too: Up and Down step between time zones, swipes move between screens
  }
  if (g == 5 && s_view) {  // in a view, a swipe right goes back one view (from the first, to the face)
    int k = rotation_index();
    if (k >= 0) {
      if (k == 0)
        close_all();
      else
        open_view(ROTATION[k - 1]);
      return;
    }
  }
  if (g >= 0) open_view(g_settings.gestures[g]);
}

// Turns the accelerometer tap (wrist flick) and touch services on or off to match the settings, so
// sensors only run when something uses them. Touch is requested whenever the firmware offers it: today
// that is only in the companion app (LL_APP), but a future firmware that allows touch on watchfaces
// would switch the face's tap and swipe settings on here automatically.
static void apply_inputs(void) {
  static bool tap_on, touch_on;
  bool any = g_settings.tap_rows;
  for (int i = 0; i < 6; i++)
    if (g_settings.gestures[i]) any = true;
  bool want_tap = g_settings.flick_views[0] != 0, want_touch = (any || LL_APP) && touch_service_is_enabled();
  if (want_tap != tap_on) {
    if (want_tap)
      accel_tap_service_subscribe(on_flick);
    else
      accel_tap_service_unsubscribe();
    tap_on = want_tap;
  }
  if (want_touch != touch_on) {
    if (want_touch)
      touch_service_subscribe(on_touch, NULL);
    else
      touch_service_unsubscribe();
    touch_on = want_touch;
  }
  if (!want_tap && !want_touch) {
    close_view();
    close_compass();
  }
}

// ---------------------------------------------------------------- phone messages
static int32_t tuple_int(Tuple *t) {
  if (!t) return 0;
  if (t->type == TUPLE_CSTRING) return atoi(t->value->cstring);
  if (t->length == 1) return t->type == TUPLE_INT ? t->value->int8 : t->value->uint8;
  if (t->length == 2) return t->type == TUPLE_INT ? t->value->int16 : t->value->uint16;
  return t->value->int32;
}

// Everything from the phone is range-checked before use, so a bad or corrupted message can't index
// past a table or draw garbage. Out-of-range values fall back to the default or to "unknown".
static int32_t clamp_or(int32_t v, int32_t lo, int32_t hi, int32_t dflt) { return v < lo || v > hi ? dflt : v; }
// A city as the phone packs it: code[4], name[12], latitude_e2, longitude_e2, off, off2 (int16), next (int32).
#define CITY_BYTES 28
_Static_assert(sizeof(WorldCity) == CITY_BYTES, "WorldCity must match the message layout");
static void read_city(WorldCity *c, const uint8_t *from) {
  memcpy(c, from, CITY_BYTES);
  c->code[3] = 0;
  c->name[11] = 0;
  c->off = clamp_or(c->off, -720, 840, 0);
  c->off2 = clamp_or(c->off2, -720, 840, c->off);
  c->latitude_e2 = clamp_or(c->latitude_e2, -9000, 9000, 0);
  c->longitude_e2 = clamp_or(c->longitude_e2, -18000, 18000, 0);
  if (c->next < 0) c->next = 0;
}

static void sanitise_settings(void) {
#define CLAMP(field, lo, hi) g_settings.field = clamp_or(g_settings.field, lo, hi, DEFAULT_SETTINGS.field);
  CLAMP(compass, 0, 1)
  CLAMP(app_close_secs, 0, 240)
  for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++)
      if (!is_item_id(g_settings.custom_rows[i][j])) g_settings.custom_rows[i][j] = ITEM_NONE;
  restart_close_timer();
  CLAMP(compass_secs, 5, 30)
  CLAMP(map_style, 0, 3)  // 2 atlas, 3 height colours
  CLAMP(map_projection, 0, 1)
  CLAMP(units, 0, 1)
  CLAMP(cross, 0, 2)
  CLAMP(top_left_1, 0, 3)
  CLAMP(top_left_2, 0, 3)
  CLAMP(app_start, 0, VIEW_COUNT - 1)
  CLAMP(map_border, 0, 2)
  CLAMP(map_rounded, 0, 1)
  CLAMP(relief, 0, 2)
  CLAMP(snow, 0, 1)
  CLAMP(twilight_line, 0, 2)  // 2 = auto: on for the no-colour map
  for (int i = 0; i < 4; i++) CLAMP(rows[i], 0, ROW_N - 1)
  for (int i = 0; i < 6; i++) CLAMP(gestures[i], 0, VIEW_COUNT - 1)
  CLAMP(tap_rows, 0, 1)
  CLAMP(view_secs, 5, 120)
  g_settings.view_light = g_settings.view_light ? 1 : 0;
  for (int i = 0; i < 4; i++) CLAMP(flick_views[i], 0, VIEW_COUNT - 1)
  CLAMP(night, 0, 5)
  CLAMP(cloud_style, 0, 3)
  CLAMP(big_status, 0, 1)
  if (!(g_settings.date_left < DATE_PIECE_COUNT ||
        (g_settings.date_left > DATE_SLOT_ITEM && g_settings.date_left < DATE_SLOT_ITEM + ITEM_COUNT)))
    g_settings.date_left = DEFAULT_SETTINGS.date_left;
  if (!(g_settings.date_right < DATE_PIECE_COUNT ||
        (g_settings.date_right > DATE_SLOT_ITEM && g_settings.date_right < DATE_SLOT_ITEM + ITEM_COUNT)))
    g_settings.date_right = DEFAULT_SETTINGS.date_right;
  CLAMP(big_map, 0, 3)
  for (int i = 0; i < 8; i++)
    if (!is_item_id(g_settings.map_items[i])) g_settings.map_items[i] = ITEM_NONE;
  CLAMP(popup_order, 0, 5)
  CLAMP(popup_style, 0, 2) CLAMP(old_popup_join, 0, 1) CLAMP(popup_box_size, 0, 2) if (g_settings.old_popup_join) {
    g_settings.popup_box_size = 2;
    g_settings.old_popup_join = 0;
  }  // the old Join switch (saved on the watch) is now Box size: Joined
  CLAMP(popup_small_corners, 0, 1)
  CLAMP(icon_style, 0, 1) CLAMP(grey_labels, 0, 1) CLAMP(time_box_colour, 0, 7) CLAMP(time_box_follows_sun, 0, 1)
      CLAMP(time_box_ink, 0, 7) CLAMP(world_zone_style, 0, 3) CLAMP(show_tide_heights, 0, 1) CLAMP(unused_planets, 0, 1)
          CLAMP(health_chart, 0, 1) CLAMP(wind_unit, 0, 4) CLAMP(temp_unit, 0, 2) CLAMP(move_reminder_choice, 0, 5)
              CLAMP(pressure_unit, 0, 4) CLAMP(date_format, 0, 4) CLAMP(buzz_length, 0, 2) CLAMP(buzz_speed, 0, 2)
                  CLAMP(chime_tune, 0, 4) CLAMP(chime_volume, 10, 100) CLAMP(face_colour, 0, 9) CLAMP(face_ink, 0, 7)
                      CLAMP(seasons, 0, 1) for (int i = 0; i < 4; i++) if (g_settings.unused_corners[i] >= ITEM_COUNT)
                          g_settings.unused_corners[i] = ITEM_NONE;
  for (int i = 0; i < 3; i++)
    if (g_settings.unused_ocean[i] >= ITEM_COUNT) g_settings.unused_ocean[i] = ITEM_NONE;
  for (int i = 0; i < 3; i++)
    if (!(g_settings.world_rows[i] < ROW_N ||
          (g_settings.world_rows[i] >= WROW_CITY && g_settings.world_rows[i] <= WROW_DST)))
      g_settings.world_rows[i] = DEFAULT_SETTINGS.world_rows[i];
  CLAMP(clouds, 0, 1)
  CLAMP(map_position, 0, 5)
  CLAMP(time_position, 0, 5)
  CLAMP(old_top_left_1, 0, 1)
  CLAMP(old_top_left_2, 0, 2)
  CLAMP(tide_graph, 0, 1)
  CLAMP(sun_row_middle, 0, 1)
  CLAMP(hourly_buzz, 0, 4)
  CLAMP(status_third, 0, 13)
  CLAMP(show_feels_like, 0, 1)
  CLAMP(clock24, 0, 1)
  CLAMP(disconnect_buzz, 0, 1)
  CLAMP(second_offset_now, -720, 840)
  g_settings.second_offset_later = clamp_or(g_settings.second_offset_later, -720, 840, g_settings.second_offset_now);
  if (g_settings.second_change_at < 0) g_settings.second_change_at = 0;
  CLAMP(step_goal, 1000, 50000)
  CLAMP(sleep_goal, 120, 900)
#undef CLAMP
}

static void sanitise_weather(void) {
  if (g_place.temperature_x10 != INT16_MIN)
    g_place.temperature_x10 = clamp_or(g_place.temperature_x10, -900, 600, INT16_MIN);
  if (g_place.feels_like_x10 != INT16_MIN)
    g_place.feels_like_x10 = clamp_or(g_place.feels_like_x10, -900, 700, INT16_MIN);
  g_place.uv = clamp_or(g_place.uv, -1, 20, -1);
  g_place.wind = clamp_or(g_place.wind, -1, 400, -1);
  g_place.wind_from = clamp_or(g_place.wind_from, -1, 359, -1);
  g_place.rain = clamp_or(g_place.rain, -1, 100, -1);
  g_place.conditions = clamp_or(g_place.conditions, -1, 8, -1);
}

#if __has_include("test_rig.h")
#include "test_rig.h"  // emulator test builds only: steps through settings for screenshots
#endif
static void inbox(DictionaryIterator *it, void *ctx) {
  Tuple *t;
  s_hello_ok = true;
  bool settings = false, map_changed = false;
#define SET(key, field)                         \
  if ((t = dict_find(it, MESSAGE_KEY_##key))) { \
    g_settings.field = tuple_int(t);            \
    settings = true;                            \
  }
  SET(COMPASS, compass)
  SET(COMPASS_SECS, compass_secs) SET(ROW1, rows[0]) SET(ROW2, rows[1]) SET(ROW3, rows[2]) SET(ROW4, rows[3]) SET(
      POS_MAP, map_position) SET(POS_TIME, time_position) SET(TL1, old_top_left_1) SET(TL2, old_top_left_2)
      SET(TIDE_GRAPH, tide_graph) SET(G_TAPMAP, gestures[0]) SET(G_TAPTIME, gestures[1]) SET(G_UP, gestures[2]) SET(
          G_DOWN, gestures[3]) SET(G_LEFT, gestures[4]) SET(G_RIGHT, gestures[5]) SET(TAP_ROWS, tap_rows)
          SET(VIEW_SECS, view_secs) SET(VIEW_LIGHT, view_light) SET(WROW1, world_rows[0]) SET(WROW2, world_rows[1]) SET(
              WROW3, world_rows[2]) SET(FLICK1, flick_views[0]) SET(FLICK2, flick_views[1]) SET(FLICK3, flick_views[2])
              SET(FLICK4, flick_views[3]) SET(FEELS, show_feels_like) SET(CLOCK24, clock24) SET(
                  VIBE_BT, disconnect_buzz) SET(SECOND_OFF, second_offset_now) SET(SECOND_OFF2, second_offset_later)
                  SET(SECOND_NEXT, second_change_at) SET(DATE_L, date_left) SET(DATE_R, date_right) SET(
                      BIG_STATUS,
                      big_status) SET(POP_ORDER, popup_order) SET(POP_STYLE, popup_style) SET(POP_JOIN, old_popup_join)
                      SET(POP_BOX, popup_box_size) SET(POP_CORNER, popup_small_corners) SET(ICON_STYLE, icon_style) SET(
                          BOX_COL, time_box_colour) SET(BOX_SUN, time_box_follows_sun) SET(BOX_INK, time_box_ink)
                          SET(WZONE, world_zone_style) SET(TIDE_HTS, show_tide_heights) SET(
                              CD_DATE, countdown_date) SET(GREY_LBL, grey_labels)
                              SET(STEP_GOAL, step_goal) SET(SLEEP_GOAL, sleep_goal) SET(HEALTH_CHART, health_chart) SET(
                                  WIND_UNIT, wind_unit) SET(PRESS_UNIT, pressure_unit) SET(TEMP_UNIT, temp_unit)
                                  SET(MOVE_BUZZ, move_reminder_choice) SET(DAY_FMT, date_format) SET(
                                      BUZZ_LEN, buzz_length) SET(BUZZ_SPEED, buzz_speed) SET(CHIME_TUNE, chime_tune)
                                      SET(CHIME_VOL, chime_volume) SET(
                                          FACE_COL, face_colour) SET(FACE_INK, face_ink) SET(SEASONS, seasons)
#undef SET
#define SETM(key, field)                        \
  if ((t = dict_find(it, MESSAGE_KEY_##key))) { \
    g_settings.field = tuple_int(t);            \
    settings = map_changed = true;              \
  }
                                          SETM(UNITS, units) SETM(SUN_MID, sun_row_middle) SETM(HOUR_BUZZ, hourly_buzz)
                                              SETM(STATUS_X, status_third) SETM(CROSS, cross)
                                                  SETM(TLA, top_left_1) SETM(TLB, top_left_2)
                                                      SETM(APP_START, app_start) SETM(APP_QUIT, app_close_secs) SETM(
                                                          MAP_STYLE, map_style) SETM(MAP_PROJ, map_projection)
                                                          SETM(MAP_BORDER, map_border) SETM(MAP_ROUND, map_rounded)
                                                              SETM(RELIEF, relief) SETM(SNOW, snow) SETM(
                                                                  TWILIGHT_LINE, twilight_line) SETM(NIGHT, night)
                                                                  SETM(CLOUDS, clouds) SETM(CLOUD_STYLE, cloud_style)
                                                                      SETM(BIG_MAP, big_map)
#undef SETM
                                                                          if ((t = dict_find(it, MESSAGE_KEY_CUSTOM)) &&
                                                                              t->length == 16) {
    memcpy(g_settings.custom_rows, t->value->data, 16);
    settings = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_CORNERS)) && t->length == 4) {
    memcpy(g_settings.unused_corners, t->value->data, 4);
    settings = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_OCEAN)) && t->length == 3) {
    memcpy(g_settings.unused_ocean, t->value->data, 3);
    settings = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_MAP_ITEMS)) && t->length == 8) {
    memcpy(g_settings.map_items, t->value->data, 8);
    settings = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_HOLS)) && t->type == TUPLE_BYTE_ARRAY) {
    holidays_receive(t->value->data, t->length);
    layer_mark_dirty(s_canvas);
  }
  if ((t = dict_find(it, MESSAGE_KEY_PLUGS)) && t->type == TUPLE_BYTE_ARRAY) {
    readings_receive(t->value->data, t->length);
    layer_mark_dirty(s_canvas);
  }
  if ((t = dict_find(it, MESSAGE_KEY_CD_NAME)) && t->type == TUPLE_CSTRING) {
    strncpy(g_settings.countdown_name, t->value->cstring, sizeof g_settings.countdown_name - 1);
    g_settings.countdown_name[sizeof g_settings.countdown_name - 1] = 0;
    settings = true;
  }
  if (dict_find(it, MESSAGE_KEY_RESET)) {  // 'reset everything to defaults' on the settings page
    g_settings = DEFAULT_SETTINGS;  // the phone sends the second time zone again right after
    settings = map_changed = true;
  }
#if __has_include("test_after.h")
#include "test_after.h"  // emulator test builds only: re-apply test choices after the phone's settings
#endif
  if (settings) {
    sanitise_settings();
    persist_write_data(SAVED_SETTINGS, &g_settings, sizeof g_settings);
    persist_write_int(SAVED_SETTINGS_LENGTH, SETTINGS_LEN);
    apply_inputs();
  }

  bool data = false;
  Tuple *la = dict_find(it, MESSAGE_KEY_LAT), *lo = dict_find(it, MESSAGE_KEY_LON);
  if (la && lo) {
    int32_t a = tuple_int(la), b = tuple_int(lo);
    if (a >= -900000 && a <= 900000 && b >= -1800000 && b <= 1800000) {  // ignore anything off the globe
      bool moved = !g_place.known || abs(a - g_place.latitude_e4) > 100 || abs(b - g_place.longitude_e4) > 100;
      g_place.latitude_e4 = a;
      g_place.longitude_e4 = b;
      g_place.known = 1;
      data = true;
      if (moved && s_sky.at)
        s_sky.at -= 600;  // solar noon and the fishing times are for the old place: work them out again
    }
  }
  if ((t = dict_find(it, MESSAGE_KEY_WX_TIME))) {
    g_place.weather_at = tuple_int(t);
#define WX(key, field) g_place.field = (t = dict_find(it, MESSAGE_KEY_##key)) ? tuple_int(t) : g_place.field;
    WX(WX_TEMP, temperature_x10)
    WX(WX_FEELS, feels_like_x10) WX(WX_UV, uv) WX(WX_WIND, wind) WX(WX_WDIR, wind_from) WX(WX_RAIN, rain)
        WX(WX_COND, conditions)
#undef WX
            sanitise_weather();
    data = true;
  }
  if (!s_test_hold_tides && (t = dict_find(it, MESSAGE_KEY_TIDE_TIMES)) && t->type == TUPLE_BYTE_ARRAY) {
    int n = t->length / 4;
    if (n > 28) n = 28;
    for (int i = 0; i < n; i++) memcpy(&g_place.tide_times[i], t->value->data + 4 * i, 4);
    g_place.tide_count = n;
    Tuple *k = dict_find(it, MESSAGE_KEY_TIDE_KINDS);
    g_place.tide_is_high = k ? (uint32_t)tuple_int(k) : 0;
    g_place.tide_stale = 0;
    data = true;
  }
  if (!s_test_hold_tides &&
      (t = dict_find(it, MESSAGE_KEY_PRESS10))) {  // the extras always come together (tests can hold them too)
    Tuple *u;
#define EX(K, f, lo, hi, none) \
  if ((u = dict_find(it, MESSAGE_KEY_##K))) g_extras.f = clamp_or(tuple_int(u), lo, hi, none);
    EX(SEA_T10, sea_temperature_x10, -100, 400, INT16_MIN)
    EX(WAVE_CM, wave_height_cm, 0, 3000, INT16_MIN) EX(PRESS10, pressure_x10, 8000, 11000, INT16_MIN)
        EX(PTREND10, pressure_change_x10, -300, 300, INT16_MIN) EX(DEW10, dew_point_x10, -600, 400, INT16_MIN)
            EX(AQI, aqi, 0, 999, -1) EX(HUM, hum, 0, 100, -1)
#undef EX
                if ((u = dict_find(it, MESSAGE_KEY_RAIN_AT))) g_extras.rain_at = tuple_int(u);
    if ((u = dict_find(it, MESSAGE_KEY_RAIN_END))) g_extras.rain_end = tuple_int(u);
    g_extras.t = time(NULL);
    persist_write_data(SAVED_EXTRAS, &g_extras, sizeof g_extras);
    data = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_DECL))) {
    g_place.declination_x10 = clamp_or(tuple_int(t), -1800, 1800, 0);
    data = true;
  }
  if (!s_test_hold_tides && (t = dict_find(it, MESSAGE_KEY_TIDE_CM)) && t->type == TUPLE_BYTE_ARRAY) {
    int n = t->length / 2;
    for (int i = 0; i < 28; i++) g_tide_heights_cm[i] = INT16_MIN;
    for (int i = 0; i < n && i < 28; i++) memcpy(&g_tide_heights_cm[i], t->value->data + 2 * i, 2);
    persist_write_data(SAVED_TIDE_HEIGHTS, g_tide_heights_cm, sizeof g_tide_heights_cm);
  }
  if ((t = dict_find(it, MESSAGE_KEY_WORLD)) && t->type == TUPLE_BYTE_ARRAY) {
    int n = t->length / CITY_BYTES;
    if (n > 6) n = 6;
    for (int i = 0; i < n; i++) {
      read_city(&g_own_cities.c[i], t->value->data + CITY_BYTES * i);
    }
    g_own_cities.n = n;
    persist_write_data(SAVED_OWN_CITIES, &g_own_cities, sizeof g_own_cities);
    index_more_cities();
  }
  if ((t = dict_find(it, MESSAGE_KEY_CFG_OPEN))) {
    s_settings_page_open = t->value->uint8 != 0;
    restart_close_timer();
  }
  if ((t = dict_find(it, MESSAGE_KEY_LAUNCH_NAMES)) && t->type == TUPLE_CSTRING) {  // nine names, separated by '|'
    memset(s_grid_names, 0, sizeof s_grid_names);
    const char *p = t->value->cstring;
    for (int i = 0; i < LAUNCH_N && *p; i++) {
      int k = 0;
      while (*p && *p != '|') {
        if (k < 15) s_grid_names[i][k++] = *p;
        p++;
      }
      if (*p == '|') p++;
    }
    persist_write_data(SAVED_GRID_NAMES, s_grid_names, sizeof s_grid_names);
    if (s_view == VIEW_APP_GRID) layer_mark_dirty(s_canvas);
  }
  if ((t = dict_find(it, MESSAGE_KEY_CASIO)) && t->type == TUPLE_BYTE_ARRAY && t->length >= 2) {
    // first byte: index of the first city here, second: total; then the cities
    int start = t->value->data[0], total = t->value->data[1], n = (t->length - 2) / CITY_BYTES;
    if (total > MAX_MORE_CITIES) total = MAX_MORE_CITIES;
    for (int i = 0; i < n && start + i < total; i++) {
      read_city(&s_more_cities.c[start + i], t->value->data + 2 + CITY_BYTES * i);
    }
    if (start + n >= total) {  // the last part: keep the whole list
      s_more_cities.n = total;
      persist_write_int(SAVED_MORE_CITIES_COUNT, total);
      for (int k = 0; k * CITIES_PER_KEY < total; k++) {
        int cnt = total - k * CITIES_PER_KEY;
        if (cnt > CITIES_PER_KEY) cnt = CITIES_PER_KEY;
        persist_write_data(SAVED_MORE_CITIES + k, &s_more_cities.c[k * CITIES_PER_KEY], cnt * sizeof(WorldCity));
      }
      index_more_cities();
    }
  }
  if ((t = dict_find(it, MESSAGE_KEY_WX_HI))) g_forecast.high_x10 = clamp_or(tuple_int(t), -900, 700, INT16_MIN);
  if ((t = dict_find(it, MESSAGE_KEY_WX_LO))) g_forecast.low_x10 = clamp_or(tuple_int(t), -900, 700, INT16_MIN);
  if ((t = dict_find(it, MESSAGE_KEY_WX_HUM))) g_forecast.hum = clamp_or(tuple_int(t), -1, 100, -1);
  if ((t = dict_find(it, MESSAGE_KEY_WX_HOURLY)) && t->type == TUPLE_BYTE_ARRAY && t->length >= 4) {
    // start (int32, UTC), then up to 48 x (temperature int8 half degrees C, -128 unknown) and 48 x (rain % uint8, 255
    // unknown)
    memcpy(&g_forecast.start, t->value->data, 4);
    int n = (t->length - 4) / 2;
    if (n > 48) n = 48;
    memset(g_forecast.temperature_x2, -128, sizeof g_forecast.temperature_x2);
    memset(g_forecast.rain, 255, sizeof g_forecast.rain);
    memcpy(g_forecast.temperature_x2, t->value->data + 4, n);
    memcpy(g_forecast.rain, t->value->data + 4 + n, n);
    for (int i = 0; i < 48; i++)
      if (g_forecast.rain[i] > 100 && g_forecast.rain[i] != 255) g_forecast.rain[i] = 255;
    persist_write_data(SAVED_FORECAST, &g_forecast, sizeof g_forecast);
  }
  if ((t = dict_find(it, MESSAGE_KEY_CLOUD_GRID)) && t->type == TUPLE_BYTE_ARRAY) {
    map_set_clouds(t->value->data, t->length);
    map_changed = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_PHONE_BAT))) {  // level 0..100, +128 while charging, -1 unknown
    int v = tuple_int(t);
    g_phone_percent = (v < 0) ? -1 : (int8_t)clamp_or(v & 127, 0, 100, -1);
    g_phone_charging = v >= 0 && (v & 128);
    data = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_PHONE_LEFT))) {
    int v = tuple_int(t);
    g_phone_minutes_left = (v < 0 || v > 30000) ? -1 : v;
    data = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_ELEV))) {
    g_place.elevation = clamp_or(tuple_int(t), -500, 9000, INT16_MIN);
    g_place.elevation_at = time(NULL);
    data = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_ELEV_GAIN))) {
    g_place.elevation_gain = clamp_or(tuple_int(t), 0, 20000, INT16_MIN);
    data = true;
  }
  if (!s_test_hold_tides && (t = dict_find(it, MESSAGE_KEY_TIDE_KM10))) {
    int v = tuple_int(t);
    g_tide_distance_km_x10 = v >= 0 && v < 30000 ? v : -1;
  }
  if (!s_test_hold_tides && (t = dict_find(it, MESSAGE_KEY_TIDE_BRG))) {
    int v = tuple_int(t);
    g_place.tide_bearing = (v >= 0 && v < 360) ? v : -1;
    data = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_TIDE_STALE))) {
    int v = tuple_int(t);
    if (v == 2) {
      g_place.tide_count = 0;
      g_place.tide_stale = 0;
    }  // no sea nearby: show dashes
    else
      g_place.tide_stale = v;
    data = true;
  }
  if (data) save_data();
  if (map_changed) {
    apply_map_options();
    refresh_map(true);
  }
  layer_mark_dirty(s_canvas);
}

// HELLO asks the phone for settings, weather and location. Retried with back-off until the phone
// answers, because the phone's JavaScript may not be running yet.
static int s_hello_tries;
static void say_hello(void *ctx) {
  if (s_hello_ok) return;
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) == APP_MSG_OK) {
    dict_write_uint8(out, MESSAGE_KEY_HELLO, 1);
    app_message_outbox_send();
  }
  if (++s_hello_tries < 6) app_timer_register(2000u << s_hello_tries, say_hello, NULL);  // 4 s .. 64 s
}
static void restart_hello(void) {
  s_hello_ok = false;
  s_hello_tries = 0;
  app_timer_register(1500, say_hello, NULL);
}

// ---------------------------------------------------------------- events
static time_t s_bt_lost;  // when the phone went out of reach
// Time to move: a double buzz after the chosen time without walking about, then again after each further
// stretch of that length. Quiet while you sleep and in Quiet Time. The face only, like the chimes.
static void move_reminder(void) {
  static const uint8_t MINUTES[] = {0, 30, 45, 60, 90, 120};
  static time_t buzzed;
  if (LL_APP || !g_settings.move_reminder_choice || g_settings.move_reminder_choice >= ARRAY_LENGTH(MINUTES)) return;
  time_t now = time(NULL);
  int limit = MINUTES[g_settings.move_reminder_choice], m = still_minutes(now);
  if (m < limit) {
    buzzed = 0;
    return;
  }  // you moved (or there's no history): start again
  if (buzzed && now - buzzed < limit * 60) return;
  if (quiet_time_is_active() ||
      (health_service_peek_current_activities() & (HealthActivitySleep | HealthActivityRestfulSleep)))
    return;
  static uint32_t dbl[3];
  dbl[0] = buzz_ms(150);
  dbl[1] = pause_ms(150);
  dbl[2] = buzz_ms(150);
  VibePattern p = {.durations = dbl, .num_segments = 3};
  vibes_enqueue_custom_pattern(p);
  buzzed = now;
}

static void tick(struct tm *t, TimeUnits u) {
  if (!LL_APP && (g_settings.hourly_buzz || g_settings.chime_tune) && !quiet_time_is_active())
    chime(t);  // the face only, so the app never buzzes twice
  move_reminder();
  if (!g_phone_connected && g_phone_percent >= 0 && time(NULL) - s_bt_lost >= 3600) {
    g_phone_percent = g_phone_minutes_left = -1;
    g_phone_charging = false;
  }  // too old to show; the phone sends it again when it's back
  refresh_map(false);
  layer_mark_dirty(s_canvas);
}

// The icon follows the connection at once; the vibration waits 10 s so a brief drop doesn't buzz
// twice, and stays quiet during Quiet Time.
static bool s_bt_announced;
static AppTimer *s_bt_timer;
static void bt_settled(void *ctx) {
  s_bt_timer = NULL;
  if (g_phone_connected != s_bt_announced) {
    if (g_settings.disconnect_buzz && !quiet_time_is_active()) vibes_short_pulse();
    s_bt_announced = g_phone_connected;
  }
}
static void bt_handler(bool connected) {
  if (g_phone_connected && !connected) s_bt_lost = time(NULL);
  g_phone_connected = connected;
  if (s_bt_timer)
    app_timer_reschedule(s_bt_timer, 10000);
  else
    s_bt_timer = app_timer_register(10000, bt_settled, NULL);
  if (connected) restart_hello();
  layer_mark_dirty(s_canvas);
}

static void health_handler(HealthEventType e, void *ctx) {
  // heart-rate events can arrive every few seconds: only redraw when the shown number changes
  static HealthValue last_hr = -1;
  if (e == HealthEventHeartRateUpdate) {
    HealthValue hr = health_service_peek_current_value(HealthMetricHeartRateBPM);
    if (hr == last_hr) return;
    last_hr = hr;
  } else {
    g_health.dirty = true;
  }
  layer_mark_dirty(s_canvas);
}

// ---- companion app: it behaves like the face (flick, taps and swipes open and close the screens, which
// close on their own after their time). Back closes an open screen, then exits. Up, Down and Select only
// work on the world time and timer screens (see below).
static int current_screen(void) {
  if (s_view) return s_view;
  if (s_compass_on) return VIEW_SMALL_COMPASS;
  if (s_weeks_shown) return VIEW_WEEKS;
  return VIEW_NONE;
}
static void show_screen(int a) {
  close_all();
  if (a != VIEW_NONE) open_view(a);
  layer_mark_dirty(s_canvas);
}
// On the world time screen, Up and Down step west and east through the cities, and Select jumps to UTC. On the timer
// they change the length, and Select swaps between minutes and seconds.
static void up_click(ClickRecognizerRef r, void *c) {
  restart_close_timer();
  if (s_view == VIEW_WORLD) {
    world_step(-1);
    open_view(VIEW_WORLD);
  } else if (s_view == VIEW_TIMER && !s_clocks.timer_ends_at) {
    timer_adjust(1);
    clocks_save();
    open_view(VIEW_TIMER);
  }
}
static void down_click(ClickRecognizerRef r, void *c) {
  restart_close_timer();
  if (s_view == VIEW_WORLD) {
    world_step(1);
    open_view(VIEW_WORLD);
  } else if (s_view == VIEW_TIMER && !s_clocks.timer_ends_at) {
    timer_adjust(-1);
    clocks_save();
    open_view(VIEW_TIMER);
  }
}
static void select_click(ClickRecognizerRef r, void *c) {
  restart_close_timer();
  if (s_view == VIEW_WORLD) {
    world_to_utc();
    open_view(VIEW_WORLD);
  } else if (s_view == VIEW_TIMER && !s_clocks.timer_ends_at) {
    s_field_picked ^= 1;
    if (s_step_picked >= timer_step_count()) s_step_picked = 0;
    open_view(VIEW_TIMER);
  }  // minutes, seconds
}
static void back_click(ClickRecognizerRef r, void *c) {
  if (current_screen() != VIEW_NONE)
    show_screen(VIEW_NONE);
  else
    window_stack_pop(true);
}
static void click_config(void *ctx) {
  window_single_repeating_click_subscribe(BUTTON_ID_UP, 150, up_click);  // held down, they repeat (timer)
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, 150, down_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click);
}

static void win_load(Window *w) {
  Layer *root = window_get_root_layer(w);
  s_canvas = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_canvas, canvas_update);
  layer_add_child(root, s_canvas);
}

static void win_unload(Window *w) { layer_destroy(s_canvas); }

static void init(void) {
  load_state();
  gfx_init();
  g_icon_hook = swap_for_3d_icon;
  map_init();
  apply_map_options();
  refresh_map(true);
  g_phone_connected = s_bt_announced = connection_service_peek_pebble_app_connection();
  g_watch_battery = battery_state_service_peek();
  s_win = window_create();
  window_set_background_color(s_win, GColorBlack);
  window_set_window_handlers(s_win, (WindowHandlers){.load = win_load, .unload = win_unload});
  if (LL_APP) window_set_click_config_provider(s_win, click_config);
  window_stack_push(s_win, false);
  tick_timer_service_subscribe(MINUTE_UNIT, tick);
  battery_state_service_subscribe(battery_handler);
  battery_handler(g_watch_battery);
  connection_service_subscribe((ConnectionHandlers){.pebble_app_connection_handler = bt_handler});
  apply_inputs();
  health_service_events_subscribe(health_handler, NULL);
  app_message_register_inbox_received(inbox);
  app_message_open(1024, 128);
  restart_hello();
  restart_close_timer();
  if (LL_APP && g_settings.app_start) {  // the screen the app opens on stays until you close it (or the app quits)
    show_screen(g_settings.app_start);
    if (s_view_timer) {
      app_timer_cancel(s_view_timer);
      s_view_timer = NULL;
    }
    if (s_compass_timer) {
      app_timer_cancel(s_compass_timer);
      s_compass_timer = NULL;
    }
    if (s_weeks_timer) {
      app_timer_cancel(s_weeks_timer);
      s_weeks_timer = NULL;
    }
  }
  clocks_init();  // after the start screen: a timer that ended while closed opens its own screen
}

static void deinit(void) {
  light_enable(false);
  tick_timer_service_unsubscribe();
  battery_state_service_unsubscribe();
  connection_service_unsubscribe();
  accel_tap_service_unsubscribe();
  touch_service_unsubscribe();
  health_service_events_unsubscribe();
  compass_service_unsubscribe();
  window_destroy(s_win);
  gfx_deinit();
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
