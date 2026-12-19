// Terminator (working name): a world day/night map watchface for the Pebble Time 2.
// Layout after mgerb's "Last Time" (GPL-3.0); see README.md for credits.
#include <pebble.h>
#include "gfx.h"
#include "astro.h"
#include "map.h"
#include "gen_layout.h"

#define W 200
#define P 2     // edge padding
#define R 197
#define G 8        // icon-to-text gap, quarter pixels (2 px)
#define CAP 13     // cap height of the row font

// ---------------------------------------------------------------- settings and data
typedef struct {
  uint8_t compass;        // 0 off, 1 on wrist flick or tap
  uint8_t compass_secs;
  uint8_t map_style, map_proj, map_border, map_round, relief, snow;
  uint8_t twilight_line;  // solid line through the middle of twilight
  uint8_t rows[4];        // what each row shows: see ROW_* (row 0 = the row above the time box)
  uint8_t swipe;          // swipe up on the screen shows three calendar weeks
  uint8_t pos_map, pos_time;
  uint8_t tl1, tl2;
  uint8_t tide_graph;     // tide row: 0 wave icons, 1 small tide curve between the times       // top-left rows: tl1 0 watch battery, 1 phone battery; tl2 0 days left, 1 watch, 2 phone   // where the map block and the time box sit in the top-to-bottom order (0..5)
  uint8_t feels;
  uint8_t clock24;
  uint8_t vibe_bt;
  int16_t second_off;     // second time zone: offset in minutes now,
  int16_t second_off2;    // the offset after its next daylight-saving change,
  int32_t second_next;    // and when that change happens (0 = none); the phone refreshes all three daily
  uint16_t step_goal;
  uint16_t sleep_goal;    // minutes
} Settings;

typedef struct {
  int32_t lat_e4, lon_e4;
  uint8_t have_loc;
  int16_t temp10, feels10;
  int16_t uv, wind, wdir, rain;   // -1 = unknown
  int16_t cond;
  int32_t wx_time;
  uint8_t ntide;
  uint8_t tide_stale;
  int32_t tide_t[28];
  uint32_t tide_hi;        // bit i set = tide_t[i] is a high tide
} Data;

typedef struct {
  int32_t anchor_t;  uint8_t anchor_pct;   // first reading after the last charge
  int32_t rate_pct_per_day_x10;            // last good estimate
} BatLog;

enum { K_SETTINGS = 1, K_DATA = 2, K_BATLOG = 3, K_VERSION = 4 };
#define DATA_VERSION 1

static Settings s_set = {
  .compass = 0, .compass_secs = 10, .map_style = 0, .map_proj = 0, .map_border = 0, .map_round = 0,
  .relief = 2, .snow = 1, .rows = {3, 2, 1, 4}, .swipe = 0, .pos_map = 0, .pos_time = 2, .tl1 = 0, .tl2 = 0, .tide_graph = 0, .feels = 0, .clock24 = 1, .vibe_bt = 1,
  .second_off = 0, .second_off2 = 0, .second_next = 0, .step_goal = 10000, .sleep_goal = 480,
};
static Data s_data = {.uv = -1, .wind = -1, .wdir = -1, .rain = -1, .cond = -1, .temp10 = INT16_MIN, .feels10 = INT16_MIN};
static BatLog s_bat;

static Window *s_win;
static Layer *s_canvas;
static AstroState s_astro;
static time_t s_map_time;
static bool s_bt;
static BatteryChargeState s_batt;
static bool s_compass_on;
static bool s_hello_ok;   // the phone has answered since launch or reconnect
static AppTimer *s_compass_timer;
static CompassHeadingData s_heading;
static bool s_have_heading;

// ---------------------------------------------------------------- helpers
static void apply_map_options(void) {
  MapOptions o = {.proj = s_set.map_proj, .style = s_set.map_style, .border = s_set.map_border,
                  .rounded = s_set.map_round, .relief = s_set.relief, .snow = s_set.snow, .line = s_set.twilight_line};
  map_set_options(&o);
}

static void refresh_map(bool force) {
  time_t now = time(NULL);
  astro_compute(now, &s_astro);
  if (force || now - s_map_time >= 300 || now < s_map_time) {
    map_update(now, &s_astro);
    s_map_time = now;
  }
}

static void fmt_clock(char *buf, size_t n, time_t t, bool lead_blank) {
  struct tm *tm = localtime(&t);
  if (s_set.clock24) {
    snprintf(buf, n, "%02d:%02d", tm->tm_hour, tm->tm_min);
  } else {
    int h = tm->tm_hour % 12;
    if (h == 0) h = 12;
    if (h < 10) snprintf(buf, n, lead_blank ? "!%d:%02d" : " %d:%02d", h, tm->tm_min);
    else snprintf(buf, n, "%d:%02d", h, tm->tm_min);
  }
}

// ---------------------------------------------------------------- row layout (as the mock-ups)
// A part is an icon or a string; an item is up to 5 parts; a row spreads its items evenly.
typedef struct { int16_t icon; int8_t font; const char *text; uint8_t colour; int8_t space; } Part;
typedef struct { Part p[5]; int n; } Item;

static int part_w_q(const Part *p) {
  if (p->space) return p->space;
  if (p->icon >= 0) return gfx_icon_w(p->icon) * 4;
  return gfx_text_width_q(p->font, p->text);
}

static int item_w_q(const Item *it) {
  int w = 0;
  for (int i = 0; i < it->n; i++) w += part_w_q(&it->p[i]) + G;
  return it->n ? w - G : 0;
}

static int draw_item(int x_q, int cap, const Item *it) {
  for (int i = 0; i < it->n; i++) {
    const Part *p = &it->p[i];
    int x = x_q >> 2;
    if (p->space) {
    } else if (p->icon >= 0) {
      int h = gfx_icon_h(p->icon);
      if (p->colour) gfx_icon_tinted(p->icon, x, cap + (CAP - h) / 2, p->colour);
      else gfx_icon(p->icon, x, cap + (CAP - h) / 2);
    } else {
      int cy = p->font == FONT_SMALL ? cap + (CAP - gfx_glyph_h(FONT_SMALL, 'U')) / 2 : cap;   // small text centred on the row
      gfx_text(p->font, x * 4, cy, p->text, p->colour ? p->colour : C_WHITE);
    }
    x_q += part_w_q(p) + G;
  }
  return x_q - G;
}

static void draw_row(int cap, Item *items, int n) {
  int sum = 0;
  for (int i = 0; i < n; i++) sum += item_w_q(&items[i]);
  int gap = n > 1 ? ((R - P) * 4 - sum) / (n - 1) : 0;
  int x = P * 4;
  for (int i = 0; i < n; i++) {
    draw_item(x, cap, &items[i]);
    x += item_w_q(&items[i]) + gap;
  }
}

#define ICON(id) ((Part){.icon = (id), .font = 0, .text = NULL, .colour = 0, .space = 0})
#define ICONC(id, c) ((Part){.icon = (id), .font = 0, .text = NULL, .colour = (c), .space = 0})
#define TEXT(f, s) ((Part){.icon = -1, .font = (f), .text = (s), .colour = 0, .space = 0})
#define TEXTC(f, s, c) ((Part){.icon = -1, .font = (f), .text = (s), .colour = (c), .space = 0})
#define SPACE(n) ((Part){.icon = -1, .font = 0, .text = NULL, .colour = 0, .space = (n) * 4})
#define SPACEQ(q) ((Part){.icon = -1, .font = 0, .text = NULL, .colour = 0, .space = (q) ? (q) : 1})   // quarter px, may be negative

// ---------------------------------------------------------------- pieces
static void draw_battery_icon(int x, int y, int pct, bool charging) {
  gfx_hline(x + 2, x + 4, y, C_WHITE);
  gfx_hline(x, x + 6, y + 1, C_WHITE); gfx_hline(x, x + 6, y + 11, C_WHITE);
  gfx_vline(x, y + 1, y + 11, C_WHITE); gfx_vline(x + 6, y + 1, y + 11, C_WHITE);
  int h = (8 * pct + 50) / 100;
  if (h < 1) h = 1;
  uint8_t c = pct > 30 ? C_GREEN : pct > 15 ? C_YELLOW : C_RED;
  gfx_fill(x + 2, y + 10 - h, x + 4, y + 9, c);
  if (charging) gfx_line(x + 4, y + 3, x + 2, y + 6, C_YELLOW), gfx_line(x + 2, y + 6, x + 4, y + 6, C_YELLOW),
                gfx_line(x + 4, y + 6, x + 2, y + 9, C_YELLOW);
}

static int8_t s_phone_pct = -1;   // from the phone (Android only), -1 = unknown
static bool s_phone_chg;

static void draw_phone_icon(int x, int y, int pct, bool charging) {
  gfx_hline(x + 1, x + 5, y, C_WHITE); gfx_hline(x + 1, x + 5, y + 11, C_WHITE);
  gfx_vline(x, y + 1, y + 10, C_WHITE); gfx_vline(x + 6, y + 1, y + 10, C_WHITE);
  gfx_hline(x + 2, x + 4, y + 2, C_WHITE);   // earpiece
  if (pct >= 0) {
    int h = (6 * pct + 50) / 100;
    if (h < 1) h = 1;
    uint8_t c = pct > 30 ? C_GREEN : pct > 15 ? C_YELLOW : C_RED;
    gfx_fill(x + 2, y + 10 - h, x + 4, y + 9, c);
  }
  if (charging) gfx_line(x + 4, y + 4, x + 2, y + 7, C_YELLOW), gfx_line(x + 2, y + 7, x + 4, y + 7, C_YELLOW),
                gfx_line(x + 4, y + 7, x + 2, y + 10, C_YELLOW);
}
static void phone_text(char *b, size_t n) {
  if (s_phone_pct < 0) snprintf(b, n, "--"); else snprintf(b, n, "%d", s_phone_pct);
}

static void days_left(char *buf, size_t n) {
  if (s_batt.is_charging || s_batt.is_plugged) { snprintf(buf, n, "chg"); return; }
  int32_t rate = s_bat.rate_pct_per_day_x10;
  if (rate <= 0) { snprintf(buf, n, "--"); return; }
  int32_t hours = (int32_t)s_batt.charge_percent * 240 / rate;
  if (hours < 24) snprintf(buf, n, "%dh", (int)hours);
  else snprintf(buf, n, "%dd", (int)(hours / 24 > 99 ? 99 : hours / 24));
}

// ---------------------------------------------------------------- layout
// The screen is a stack of six pieces: the map block (64 px), the time box (96 px) and four rows (17 px each),
// 228 px in all. Settings choose where the map and the time box go; the rows fill the other places in order.
static int s_block_y = 0, s_box_y = 81, s_row_cap[4] = {66, 179, 196, 212};
static void compute_layout(void) {
  int kind[6], k = 0, used = 0;
  for (int i = 0; i < 6; i++) kind[i] = -1;
  kind[s_set.pos_map] = 4;
  int pt = s_set.pos_time;
  while (kind[pt] != -1) pt = (pt + 1) % 6;
  kind[pt] = 5;
  for (int i = 0; i < 6; i++) if (kind[i] == -1) kind[i] = k++;
  int y = 0;
  for (int i = 0; i < 6; i++) {
    if (kind[i] == 4) { s_block_y = y; y += 64; }
    else if (kind[i] == 5) { s_box_y = y; y += 96; }
    else { s_row_cap[kind[i]] = y + 2; y += 17; }
  }
  (void)used;
  // a row at the very top or bottom sits 1 px nearer the edge, matching the map's 2 px edge padding
  for (int r = 0; r < 4; r++) {
    if (s_row_cap[r] == 2) s_row_cap[r] = 1;
    if (s_row_cap[r] == 228 - 17 + 2) s_row_cap[r] += 1;
  }
  g_map_y = s_block_y + MAP_Y;
}

static void draw_top_left(void) {
  const int caps[3] = {s_block_y + 9, s_block_y + 27, s_block_y + 45};
  char b[12];
  // battery
  if (s_set.tl1 == 1) { draw_phone_icon(3, caps[0], s_phone_pct, s_phone_chg); phone_text(b, sizeof b); }
  else { draw_battery_icon(3, caps[0], s_batt.charge_percent, s_batt.is_charging); snprintf(b, sizeof b, "%d", s_batt.charge_percent); }
  gfx_text(FONT_ROW, 13 * 4, caps[0], b, C_WHITE);
  // bluetooth (hidden while disconnected) and estimated battery life, or a battery level
  if (s_bt) gfx_icon(IC_BT, 3, caps[1]);
  if (s_set.tl2 == 1) snprintf(b, sizeof b, "%d", s_batt.charge_percent);
  else if (s_set.tl2 == 2) phone_text(b, sizeof b);
  else days_left(b, sizeof b);
  gfx_text(FONT_ROW, 13 * 4, caps[1], b, C_WHITE);
  // heart rate
  gfx_icon(IC_HEART, 2, caps[2] + 1);
  HealthValue hr = health_service_peek_current_value(HealthMetricHeartRateBPM);
  if (hr > 0) snprintf(b, sizeof b, "%d", (int)hr); else snprintf(b, sizeof b, "--");
  gfx_text(FONT_ROW, 13 * 4, caps[2], b, C_WHITE);
}

enum { ROW_EMPTY, ROW_SUN, ROW_WEATHER, ROW_TIDE, ROW_HEALTH, ROW_LAST_WEEK, ROW_THIS_WEEK, ROW_NEXT_WEEK, ROW_N };
static bool s_cal_on;          // swipe-up calendar showing
static AppTimer *s_cal_timer;

static int second_offset(time_t now) {
  return (s_set.second_next && now >= s_set.second_next) ? s_set.second_off2 : s_set.second_off;
}

static void draw_sun_row(int cap) {
  static char sr[8], ss[8], ut[8];
  time_t now = time(NULL);
  bool ok = false;
  if (s_data.have_loc) {
    struct tm *lt = localtime(&now);
    struct tm noon = *lt;
    noon.tm_hour = 12; noon.tm_min = 0; noon.tm_sec = 0;
    time_t ln = mktime(&noon);
    time_t rise, set;
    if (astro_sun_events(ln, s_data.lat_e4 / 1e4, s_data.lon_e4 / 1e4, &rise, &set)) {
      fmt_clock(sr, sizeof sr, rise, false);
      fmt_clock(ss, sizeof ss, set, false);
      ok = true;
    }
  }
  if (!ok) { strcpy(sr, "--:--"); strcpy(ss, "--:--"); }
  time_t u = now + second_offset(now) * 60;
  struct tm *g = gmtime(&u);
  if (s_set.clock24) snprintf(ut, sizeof ut, "%02d:%02d", g->tm_hour, g->tm_min);
  else snprintf(ut, sizeof ut, "%2d:%02d", g->tm_hour % 12 ? g->tm_hour % 12 : 12, g->tm_min);
  Item it[3] = {
    {.p = {ICON(IC_SUN_UP), TEXT(FONT_ROW, sr)}, .n = 2},
    {.p = {ICON(IC_GLOBE), TEXT(FONT_ROW, ut)}, .n = 2},
    {.p = {ICON(IC_SUN_DOWN), TEXT(FONT_ROW, ss)}, .n = 2},
  };
  draw_row(cap, it, 3);
}

static void draw_time_box(void) {
  time_t now = time(NULL);
  char t[8];
  fmt_clock(t, sizeof t, now, true);
  if (!s_set.clock24 && t[0] == ' ') t[0] = '!';
  int right = gfx_text_ink_right(FONT_TIME, "88:88");
  gfx_text(FONT_TIME, (195 - right) * 4, s_box_y + 6, t, C_BLACK);
  struct tm *tm = localtime(&now);
  static const char *days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  gfx_text(FONT_DATE, 4 * 4, s_box_y + 76, days[tm->tm_wday], C_BLACK);
  char d[12];
  snprintf(d, sizeof d, "%04d-%02d-%02d", tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday);
  gfx_text(FONT_DATE, 195 * 4 - gfx_text_width_q(FONT_DATE, d), s_box_y + 76, d, C_BLACK);
}

static bool is_night(time_t now) {
  if (!s_data.have_loc) return false;
  double up = a_sin(s_data.lat_e4 / 1e4) * a_sin(s_astro.sun_dec) +
              a_cos(s_data.lat_e4 / 1e4) * a_cos(s_astro.sun_dec) * a_cos(s_data.lon_e4 / 1e4 - s_astro.sun_lon);
  return up < -0.0145;
}

static int weather_icon(void) {
  bool night = is_night(time(NULL));
  switch (s_data.cond) {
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

static void wind_arrow(int x, int cap, int from_deg, uint8_t c) {
  // points the way the wind blows (from + 180), snapped to 8 directions and drawn from mirror-symmetric
  // 9x9 sprites (a rotated line arrow rasterises lopsided)
  static const uint16_t up[9] = {0x010, 0x038, 0x054, 0x092, 0x010, 0x010, 0x010, 0x010, 0x010};
  static const uint16_t ne[9] = {0x00F, 0x003, 0x005, 0x009, 0x010, 0x020, 0x040, 0x080, 0x100};
  int s = ((((from_deg + 180) % 360) + 22) / 45) % 8;
  const uint16_t *m = (s & 1) ? ne : up;
  int turns = s / 2, x0 = x, y0 = cap + (CAP - 9) / 2;
  for (int yy = 0; yy < 9; yy++)
    for (int xx = 0; xx < 9; xx++) {
      if (!((m[yy] >> (8 - xx)) & 1)) continue;
      int px = xx, py = yy;
      for (int t = 0; t < turns; t++) { int tmp = px; px = 8 - py; py = tmp; }   // quarter turn clockwise
      gfx_pixel(x0 + px, y0 + py, c);
    }
}

static void draw_weather_row(int cap) {
  static char tb[10], uvb[8], wb[8], rb[8];
  time_t now = time(NULL);
  bool stale = !s_data.wx_time || now - s_data.wx_time > 3 * 3600;
  uint8_t col = stale ? C_LGREY : C_WHITE;
  uint8_t icol = stale ? C_LGREY : 0;
  int16_t t10 = s_set.feels && s_data.feels10 != INT16_MIN ? s_data.feels10 : s_data.temp10;
  if (t10 == INT16_MIN) strcpy(tb, "--°");
  else snprintf(tb, sizeof tb, "%d°", (t10 >= 0 ? t10 + 5 : t10 - 5) / 10);
  if (s_data.uv >= 0) snprintf(uvb, sizeof uvb, "%d", s_data.uv); else strcpy(uvb, "-");
  if (s_data.wind >= 0) snprintf(wb, sizeof wb, "%d", s_data.wind); else strcpy(wb, "--");
  if (s_data.rain >= 0) snprintf(rb, sizeof rb, "%d%%", s_data.rain); else strcpy(rb, "--%");
  int wl = s_data.wind < 0 ? 1 : s_data.wind < 6 ? 0 : s_data.wind < 20 ? 1 : s_data.wind < 39 ? 2 : 3;
  bool arrow = s_data.wdir >= 0 && s_data.wind >= 1;
  Item it[4];
  // feels-like has no label (the user picked the setting); if the row is too wide the arrow goes
  for (int pass = 0; pass < 2; pass++) {
    int k = 0;
    it[0] = (Item){.p = {ICONC(weather_icon(), icol), TEXTC(FONT_ROW, tb, col)}, .n = 2};
    it[1] = (Item){.p = {TEXTC(FONT_SMALL, "UV", col), TEXTC(FONT_ROW, uvb, col)}, .n = 2};
    it[2] = (Item){.p = {ICONC(IC_WIND0 + wl, icol), TEXTC(FONT_ROW, wb, col)}, .n = 2};
    if (arrow) it[2].p[it[2].n++] = SPACE(10);
    it[3] = (Item){.p = {ICONC(IC_UMBRELLA, icol), TEXTC(FONT_ROW, rb, col)}, .n = 2};
    int sum = 0;
    for (k = 0; k < 4; k++) sum += item_w_q(&it[k]);
    if (sum + 3 * 4 * 4 <= (R - P) * 4) break;   // keep at least 4 px between items
    arrow = false;
  }
  // draw, remembering where the wind item lands so the arrow can follow its number
  int sum = 0;
  for (int i = 0; i < 4; i++) sum += item_w_q(&it[i]);
  int gap = ((R - P) * 4 - sum) / 3, x = P * 4;
  for (int i = 0; i < 4; i++) {
    int end = draw_item(x, cap, &it[i]);
    if (i == 2 && arrow) wind_arrow((end >> 2) - 9, cap, s_data.wdir, col);
    x += item_w_q(&it[i]) + gap;
  }
}

// Tide height between two known extremes, 0 (low) .. 1000 (high), by cosine interpolation.
static int tide_level(time_t t, bool *ok) {
  for (int i = 0; i + 1 < s_data.ntide; i++) {
    if (t < s_data.tide_t[i] || t > s_data.tide_t[i + 1]) continue;
    int32_t span = s_data.tide_t[i + 1] - s_data.tide_t[i];
    if (span <= 0) break;
    int32_t a = (int32_t)((int64_t)(t - s_data.tide_t[i]) * (TRIG_MAX_ANGLE / 2) / span);
    int c = cos_lookup(a) * 500 / TRIG_MAX_RATIO;              // 500 .. -500 across the half wave
    bool from_hi = (s_data.tide_hi >> i) & 1;
    *ok = true;
    return from_hi ? 500 + c : 500 - c;
  }
  *ok = false;
  return 0;
}
// Small tide curve from 6 hours ago to 18 hours ahead, with a tick at now.
static void draw_tide_graph(int x0, int x1, int cap, uint8_t col) {
  if (x1 - x0 < 12) return;
  time_t now = time(NULL);
  int w = x1 - x0, top = cap, bot = cap + CAP - 1;
  int prev = -1;
  for (int x = 0; x <= w; x++) {
    time_t t = now - 6 * 3600 + (time_t)x * 24 * 3600 / w;
    bool ok;
    int lv = tide_level(t, &ok);
    if (!ok) { prev = -1; continue; }
    int y = bot - lv * (bot - top) / 1000;
    if (prev >= 0) gfx_line(x0 + x - 1, prev, x0 + x, y, col); else gfx_pixel(x0 + x, y, col);
    prev = y;
  }
  int nx = x0 + w / 4;                                         // now
  gfx_vline(nx, top, bot, C_WHITE);
}

static void draw_tide_row(int cap) {
  static char hb[8], lb[8];
  time_t now = time(NULL);
  int hi = -1, lo = -1;
  for (int i = 0; i < s_data.ntide; i++) {
    if (s_data.tide_t[i] < now) continue;
    bool h = (s_data.tide_hi >> i) & 1;
    if (h && hi < 0) hi = i;
    if (!h && lo < 0) lo = i;
  }
  bool stale = s_data.tide_stale || hi < 0 || lo < 0;
  uint8_t col = stale ? C_LGREY : C_WHITE;
  if (hi >= 0) fmt_clock(hb, sizeof hb, s_data.tide_t[hi], false); else strcpy(hb, "--:--");
  if (lo >= 0) fmt_clock(lb, sizeof lb, s_data.tide_t[lo], false); else strcpy(lb, "--:--");
  // the same inked gap between the word and the time for both, whatever the letters' side bearings
  int gh = 5 * 4 - (gfx_text_width_q(FONT_ROW, "HI") - gfx_text_ink_right(FONT_ROW, "HI") * 4) - gfx_text_ink_left(FONT_ROW, hb) * 4 - 2 * G;
  int gl = 5 * 4 - (gfx_text_width_q(FONT_ROW, "LO") - gfx_text_ink_right(FONT_ROW, "LO") * 4) - gfx_text_ink_left(FONT_ROW, lb) * 4 - 2 * G;
  if (s_set.tide_graph) {
    Item g[2] = {
      {.p = {TEXTC(FONT_ROW, "HI", col), SPACEQ(gh), TEXTC(FONT_ROW, hb, col)}, .n = 3},
      {.p = {TEXTC(FONT_ROW, "LO", col), SPACEQ(gl), TEXTC(FONT_ROW, lb, col)}, .n = 3},
    };
    int l = P + (item_w_q(&g[0]) + 3) / 4, r = R - (item_w_q(&g[1]) + 3) / 4;
    draw_item(P * 4, cap, &g[0]);
    draw_item(R * 4 - item_w_q(&g[1]), cap, &g[1]);
    draw_tide_graph(l + 4, r - 4, cap, stale ? C_LGREY : 0xDB /* (85,170,255) */);
    return;
  }
  Item it[2] = {
    {.p = {ICONC(IC_TIDE_HI, stale ? C_LGREY : 0), TEXTC(FONT_ROW, "HI", col), SPACEQ(gh), TEXTC(FONT_ROW, hb, col)}, .n = 4},
    {.p = {ICONC(IC_TIDE_LO, stale ? C_LGREY : 0), TEXTC(FONT_ROW, "LO", col), SPACEQ(gl), TEXTC(FONT_ROW, lb, col)}, .n = 4},
  };
  draw_row(cap, it, 2);
}

static void bar(int x, int y, int w, int h, int frac_1000, int typ_1000, uint8_t fg) {
  if (frac_1000 > 1000) frac_1000 = 1000;
  if (typ_1000 > 1000) typ_1000 = 1000;
  gfx_hline(x, x + w, y, fg); gfx_hline(x, x + w, y + h, fg);
  gfx_vline(x, y, y + h, fg); gfx_vline(x + w, y, y + h, fg);
  gfx_fill(x, y, x + w * frac_1000 / 1000, y + h, fg);
  if (typ_1000 < 0) return;
  int tx = x + w * typ_1000 / 1000;
  if (typ_1000 > frac_1000) {
    gfx_vline(tx, y - 2, y + h + 2, fg);
  } else {
    gfx_vline(tx, y, y + h, C_BLACK);
    gfx_vline(tx, y - 2, y - 1, fg); gfx_vline(tx, y + h + 1, y + h + 2, fg);
  }
}

// Health numbers are cached: queried again only after a health event or every 5 minutes, not on
// every redraw (heart-rate changes redraw often).
static struct { int32_t steps, steps_avg, sleep, sleep_avg; time_t at; bool dirty; } s_hc = {.dirty = true};

static void health_refresh(void) {
  time_t start = time_start_of_today(), now = time(NULL);
  if (!s_hc.dirty && now - s_hc.at < 300 && now >= s_hc.at) return;
  s_hc.steps = (int32_t)health_service_sum_today(HealthMetricStepCount);
  s_hc.steps_avg = (int32_t)health_service_sum_averaged(HealthMetricStepCount, start, start + SECONDS_PER_DAY,
                                                        HealthServiceTimeScopeDailyWeekdayOrWeekend);
  // last night = 18:00 yesterday to noon today, so sleep started this evening isn't added to it
  time_t end = start + 12 * 3600;
  s_hc.sleep = (int32_t)health_service_sum(HealthMetricSleepSeconds, start - 6 * 3600, now < end ? now : end);
  s_hc.sleep_avg = (int32_t)health_service_sum_averaged(HealthMetricSleepSeconds, start - 6 * 3600, end,
                                                        HealthServiceTimeScopeDaily);
  s_hc.at = now; s_hc.dirty = false;
}

static void draw_health_row(int cap) {
  static char sb[8], lb[8];
  health_refresh();
  int32_t steps = s_hc.steps, avg = s_hc.steps_avg;
  if (steps >= 10000) snprintf(sb, sizeof sb, "%d.%dk", (int)(steps / 1000), (int)((steps % 1000) / 100));
  else snprintf(sb, sizeof sb, "%d", (int)steps);
  int32_t sl = s_hc.sleep, sl_avg = s_hc.sleep_avg;
  if (sl > 0) snprintf(lb, sizeof lb, "%dh%02d", (int)(sl / 3600), (int)((sl % 3600) / 60));
  else strcpy(lb, "-h--");
  int bh = 6, by = cap + (CAP - 1 - bh) / 2;
  // steps: icon + number at the left edge, bar to x = 92
  Item st = {.p = {ICON(IC_WALK), TEXT(FONT_ROW, sb)}, .n = 2};
  int end = draw_item(P * 4, cap, &st) >> 2;
  int bx = end + 3 > 52 ? end + 3 : 52;
  int goal = s_set.step_goal ? s_set.step_goal : 10000;
  bar(bx, by, 92 - bx, bh, steps * 1000 / goal, avg > 0 ? avg * 1000 / goal : -1,
      steps >= goal ? C_GREEN : C_WHITE);
  // sleep: icon at x = 103, bar to the right edge
  Item sp = {.p = {ICON(IC_SLEEP), TEXT(FONT_ROW, lb)}, .n = 2};
  end = draw_item(103 * 4, cap, &sp) >> 2;
  bx = end + 3 > 156 ? end + 3 : 156;
  int sgoal = (s_set.sleep_goal ? s_set.sleep_goal : 480) * 60;
  bar(bx, by, R - bx, bh, sl * 1000 / sgoal, sl_avg > 0 ? sl_avg * 1000 / sgoal : -1, sl >= sgoal ? C_GREEN : C_WHITE);
}

static void draw_calendar_row(int cap, int week) {   // week: -1 last, 0 this, 1 next
  time_t now = time(NULL);
  struct tm tm = *localtime(&now);
  int wd = (tm.tm_wday + 6) % 7;   // Monday = 0
  int first = -wd + week * 7;
  // step whole days from local noon, so a 23- or 25-hour day (daylight saving) can't skip or repeat a date
  tm.tm_hour = 12; tm.tm_min = 0; tm.tm_sec = 0;
  time_t noon = mktime(&tm);
  for (int c = 0; c < 7; c++) {
    time_t d = noon + (first + c) * SECONDS_PER_DAY;
    struct tm dt = *localtime(&d);
    char b[4];
    snprintf(b, sizeof b, "%d", dt.tm_mday);
    int cx4 = P * 4 + ((R - P) * 4 * (2 * c + 1)) / 14;
    bool today = (first + c) == 0;
    uint8_t col = c >= 5 ? C_LGREY : C_WHITE;
    if (today) {
      int x0 = (cx4 >> 2) - 12, x1 = (cx4 >> 2) + 12;
      gfx_fill(x0 + 1, cap - 2, x1 - 1, cap + CAP + 1, C_WHITE);
      gfx_vline(x0, cap - 1, cap + CAP, C_WHITE); gfx_vline(x1, cap - 1, cap + CAP, C_WHITE);
      col = C_BLACK;
    }
    gfx_text(FONT_ROW, cx4 - gfx_text_width_q(FONT_ROW, b) / 2, cap, b, col);
  }
}

static void draw_compass(void) {
  int py = s_block_y + PLATE_SIZE > 228 ? 228 - PLATE_SIZE : s_block_y;   // keep the whole plate on screen
  gfx_icon(IC_PLATE, 0, py);
  int cx = PLATE_CX, cy = py + PLATE_CX, r = PLATE_R;
  int heading = 0;
  // Unavailable (-1) means no reading at all; DataInvalid means it needs calibrating
  bool ok = s_have_heading && s_heading.compass_status >= CompassStatusCalibrating;
  if (ok) heading = (int)(TRIGANGLE_TO_DEG(TRIG_MAX_ANGLE - s_heading.magnetic_heading) % 360);
  for (int i = 0; i < 360; i += 30) {
    int32_t a = (int32_t)((i - heading + 360) % 360) * TRIG_MAX_ANGLE / 360;
    int s = sin_lookup(a), c = cos_lookup(a);
    gfx_line(cx + (r - 1) * s / TRIG_MAX_RATIO, cy - (r - 1) * c / TRIG_MAX_RATIO,
             cx + (r - 4) * s / TRIG_MAX_RATIO, cy - (r - 4) * c / TRIG_MAX_RATIO, C_WHITE);
  }
  static const char *lab[4] = {"N", "E", "S", "W"};
  for (int k = 0; k < 4; k++) {
    int32_t a = (int32_t)((k * 90 - heading + 360) % 360) * TRIG_MAX_ANGLE / 360;
    int x = cx + (r - 12) * sin_lookup(a) / TRIG_MAX_RATIO, y = cy - (r - 12) * cos_lookup(a) / TRIG_MAX_RATIO;
    gfx_text(FONT_ROW, x * 4 - gfx_text_width_q(FONT_ROW, lab[k]) / 2, y - 6, lab[k], k == 0 ? C_RED : C_WHITE);
  }
  char b[6];
  if (!s_have_heading || s_heading.compass_status == CompassStatusUnavailable) strcpy(b, "--");
  else if (s_heading.compass_status == CompassStatusDataInvalid) strcpy(b, "CAL");
  else snprintf(b, sizeof b, "%d", heading);
  gfx_text(FONT_ROW, cx * 4 - gfx_text_width_q(FONT_ROW, b) / 2, cy - 6, b, C_WHITE);
}

// ---------------------------------------------------------------- drawing
static void canvas_update(Layer *layer, GContext *ctx) {
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, 0, W, 228), 0, GCornerNone);
  graphics_context_set_fill_color(ctx, GColorWhite);
  compute_layout();
  graphics_fill_rect(ctx, GRect(0, s_box_y + 1, W, 94), 4, GCornersAll);
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_draw_line(ctx, GPoint(0, s_box_y + 68), GPoint(W - 1, s_box_y + 68));

  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return;
  gfx_begin(fb);
  map_draw(&s_astro, s_data.have_loc, s_data.lat_e4 / 1e4, s_data.lon_e4 / 1e4);
  draw_top_left();
  draw_time_box();
  const int *caps = s_row_cap;
  for (int i = 0; i < 4; i++) {
    uint8_t r = s_set.rows[i];
    if (s_cal_on && i > 0) r = ROW_LAST_WEEK + i - 1;   // swipe up: last, this and next week
    switch (r) {
      case ROW_SUN: draw_sun_row(caps[i]); break;
      case ROW_WEATHER: draw_weather_row(caps[i]); break;
      case ROW_TIDE: draw_tide_row(caps[i]); break;
      case ROW_HEALTH: draw_health_row(caps[i]); break;
      case ROW_LAST_WEEK: case ROW_THIS_WEEK: case ROW_NEXT_WEEK: draw_calendar_row(caps[i], r - ROW_THIS_WEEK); break;
      default: break;
    }
  }
  if (s_compass_on) draw_compass();
  gfx_end();
  graphics_release_frame_buffer(ctx, fb);
}

// ---------------------------------------------------------------- persistence
static void save_data(void) { persist_write_data(K_DATA, &s_data, sizeof s_data); }

static void sanitise_settings(void);
static void sanitise_weather(void);

static void load_state(void) {
  if (persist_read_int(K_VERSION) != DATA_VERSION) {
    persist_delete(K_SETTINGS); persist_delete(K_DATA); persist_delete(K_BATLOG);
    persist_write_int(K_VERSION, DATA_VERSION);
  }
  // a saved struct of a different size is from another version: keep the defaults instead
  if (persist_get_size(K_SETTINGS) == (int)sizeof s_set) persist_read_data(K_SETTINGS, &s_set, sizeof s_set);
  if (persist_get_size(K_DATA) == (int)sizeof s_data) persist_read_data(K_DATA, &s_data, sizeof s_data);
  if (persist_get_size(K_BATLOG) == (int)sizeof s_bat) persist_read_data(K_BATLOG, &s_bat, sizeof s_bat);
  sanitise_settings();
  sanitise_weather();
  if (s_data.ntide > 28) s_data.ntide = 0;
#if __has_include("test_override.h")
#include "test_override.h"   // emulator test builds only; never shipped
#endif
}

// ---------------------------------------------------------------- battery life estimate
static void battery_handler(BatteryChargeState st) {
  time_t now = time(NULL);
  bool was_charging = s_batt.is_charging || s_batt.is_plugged;
  s_batt = st;
  if (st.is_charging || st.is_plugged) {
    s_bat.anchor_t = 0;
  } else if (!s_bat.anchor_t || was_charging || st.charge_percent > s_bat.anchor_pct) {
    s_bat.anchor_t = now; s_bat.anchor_pct = st.charge_percent;
  } else {
    int32_t dt = now - s_bat.anchor_t;
    int drop = s_bat.anchor_pct - st.charge_percent;
    if (dt >= 6 * 3600 && drop >= 5) s_bat.rate_pct_per_day_x10 = (int32_t)((int64_t)drop * 864000 / dt);
  }
  persist_write_data(K_BATLOG, &s_bat, sizeof s_bat);
  layer_mark_dirty(s_canvas);
}

// ---------------------------------------------------------------- compass
static void compass_handler(CompassHeadingData h) {
  s_heading = h; s_have_heading = true;
  layer_mark_dirty(s_canvas);
}

static void compass_off(void *ctx) {
  s_compass_timer = NULL;
  s_compass_on = false;
  compass_service_unsubscribe();
  layer_mark_dirty(s_canvas);
}

static void show_compass(void) {
  if (!s_compass_on) {
    s_compass_on = true; s_have_heading = false;
    compass_service_set_heading_filter(DEG_TO_TRIGANGLE(2));
    compass_service_subscribe(compass_handler);
    CompassHeadingData h;
    if (compass_service_peek(&h) == 0) { s_heading = h; s_have_heading = true; }
  }
  uint32_t ms = (s_set.compass_secs ? s_set.compass_secs : 10) * 1000;
  if (s_compass_timer) app_timer_reschedule(s_compass_timer, ms);
  else s_compass_timer = app_timer_register(ms, compass_off, NULL);
  layer_mark_dirty(s_canvas);
}

static void tap_handler(AccelAxisType axis, int32_t dir) { show_compass(); }

static void cal_off(void *ctx) { s_cal_timer = NULL; s_cal_on = false; layer_mark_dirty(s_canvas); }
static void show_calendar(void) {
  s_cal_on = true;
  if (s_cal_timer) app_timer_reschedule(s_cal_timer, s_set.compass_secs * 1000);
  else s_cal_timer = app_timer_register(s_set.compass_secs * 1000, cal_off, NULL);
  layer_mark_dirty(s_canvas);
}
// Swipe up shows the calendar weeks; swipe left to right shows the compass.
static void touch_handler(const TouchEvent *e, void *ctx) {
  static int16_t x0, y0;
  static bool down;
  if (e->type == TouchEvent_Touchdown) { x0 = e->x; y0 = e->y; down = true; return; }
  if (e->type != TouchEvent_Liftoff || !down) return;
  down = false;
  int dx = e->x - x0, dy = e->y - y0;
  if (s_set.swipe && dy <= -30 && abs(dx) < -dy) show_calendar();
  else if ((s_set.compass & 2) && dx >= 30 && abs(dy) < dx) show_compass();
}

// compass setting: 0 off, 1 wrist flick, 2 touch the screen, 3 either. Sensors run only when used.
static void apply_inputs(void) {
  static bool tap_on, touch_on;
  bool want_tap = s_set.compass & 1, want_touch = ((s_set.compass & 2) || s_set.swipe) && touch_service_is_enabled();
  if (want_tap != tap_on) { if (want_tap) accel_tap_service_subscribe(tap_handler); else accel_tap_service_unsubscribe(); tap_on = want_tap; }
  if (want_touch != touch_on) { if (want_touch) touch_service_subscribe(touch_handler, NULL); else touch_service_unsubscribe(); touch_on = want_touch; }
  if (!s_set.swipe && s_cal_on) { if (s_cal_timer) app_timer_cancel(s_cal_timer); cal_off(NULL); }
  if (!s_set.compass && s_compass_on) { if (s_compass_timer) app_timer_cancel(s_compass_timer); compass_off(NULL); }
}

// ---------------------------------------------------------------- phone messages
static int32_t tint(Tuple *t) {
  if (!t) return 0;
  if (t->type == TUPLE_CSTRING) return atoi(t->value->cstring);
  if (t->length == 1) return t->type == TUPLE_INT ? t->value->int8 : t->value->uint8;
  if (t->length == 2) return t->type == TUPLE_INT ? t->value->int16 : t->value->uint16;
  return t->value->int32;
}

// Everything from the phone is range-checked before use, so a bad or corrupted message can't index
// past a table or draw garbage. Out-of-range values fall back to the default or to "unknown".
static int32_t clampi(int32_t v, int32_t lo, int32_t hi, int32_t dflt) { return v < lo || v > hi ? dflt : v; }

static void sanitise_settings(void) {
  s_set.compass = clampi(s_set.compass, 0, 3, 0);
  s_set.compass_secs = clampi(s_set.compass_secs, 5, 30, 10);
  s_set.map_style = clampi(s_set.map_style, 0, 1, 0);
  s_set.map_proj = clampi(s_set.map_proj, 0, 1, 0);
  s_set.map_border = clampi(s_set.map_border, 0, 2, 0);
  s_set.map_round = clampi(s_set.map_round, 0, 1, 0);
  s_set.relief = clampi(s_set.relief, 0, 2, 2);
  s_set.snow = clampi(s_set.snow, 0, 1, 1);
  s_set.twilight_line = clampi(s_set.twilight_line, 0, 1, 0);
  static const uint8_t def_rows[4] = {ROW_TIDE, ROW_WEATHER, ROW_SUN, ROW_HEALTH};
  for (int i = 0; i < 4; i++) s_set.rows[i] = clampi(s_set.rows[i], 0, ROW_N - 1, def_rows[i]);
  s_set.swipe = clampi(s_set.swipe, 0, 1, 0);
  s_set.pos_map = clampi(s_set.pos_map, 0, 5, 0);
  s_set.pos_time = clampi(s_set.pos_time, 0, 5, 2);
  s_set.tl1 = clampi(s_set.tl1, 0, 1, 0);
  s_set.tl2 = clampi(s_set.tl2, 0, 2, 0);
  s_set.tide_graph = clampi(s_set.tide_graph, 0, 1, 0);
  s_set.feels = clampi(s_set.feels, 0, 1, 0);
  s_set.clock24 = clampi(s_set.clock24, 0, 1, 1);
  s_set.vibe_bt = clampi(s_set.vibe_bt, 0, 1, 1);
  s_set.second_off = clampi(s_set.second_off, -720, 840, 0);
  s_set.second_off2 = clampi(s_set.second_off2, -720, 840, s_set.second_off);
  if (s_set.second_next < 0) s_set.second_next = 0;
  s_set.step_goal = clampi(s_set.step_goal, 1000, 50000, 10000);
  s_set.sleep_goal = clampi(s_set.sleep_goal, 120, 900, 480);
}

static void sanitise_weather(void) {
  if (s_data.temp10 != INT16_MIN) s_data.temp10 = clampi(s_data.temp10, -900, 600, INT16_MIN);
  if (s_data.feels10 != INT16_MIN) s_data.feels10 = clampi(s_data.feels10, -900, 700, INT16_MIN);
  s_data.uv = clampi(s_data.uv, -1, 20, -1);
  s_data.wind = clampi(s_data.wind, -1, 400, -1);
  s_data.wdir = clampi(s_data.wdir, -1, 359, -1);
  s_data.rain = clampi(s_data.rain, -1, 100, -1);
  s_data.cond = clampi(s_data.cond, -1, 8, -1);
}

static void inbox(DictionaryIterator *it, void *ctx) {
  Tuple *t;
  s_hello_ok = true;
  bool settings = false, map_changed = false;
#define SET(key, field) if ((t = dict_find(it, MESSAGE_KEY_##key))) { s_set.field = tint(t); settings = true; }
  SET(COMPASS, compass) SET(COMPASS_SECS, compass_secs) SET(ROW1, rows[0]) SET(ROW2, rows[1]) SET(ROW3, rows[2]) SET(ROW4, rows[3]) SET(SWIPE, swipe) SET(POS_MAP, pos_map) SET(POS_TIME, pos_time) SET(TL1, tl1) SET(TL2, tl2) SET(TIDE_GRAPH, tide_graph)
  SET(FEELS, feels) SET(CLOCK24, clock24) SET(VIBE_BT, vibe_bt) SET(SECOND_OFF, second_off) SET(SECOND_OFF2, second_off2) SET(SECOND_NEXT, second_next)
  SET(STEP_GOAL, step_goal) SET(SLEEP_GOAL, sleep_goal)
#undef SET
#define SETM(key, field) if ((t = dict_find(it, MESSAGE_KEY_##key))) { s_set.field = tint(t); settings = map_changed = true; }
  SETM(MAP_STYLE, map_style) SETM(MAP_PROJ, map_proj) SETM(MAP_BORDER, map_border) SETM(MAP_ROUND, map_round)
  SETM(RELIEF, relief) SETM(SNOW, snow) SETM(TWILIGHT_LINE, twilight_line)
#undef SETM
  if (settings) { sanitise_settings(); persist_write_data(K_SETTINGS, &s_set, sizeof s_set); apply_inputs(); }

  bool data = false;
  Tuple *la = dict_find(it, MESSAGE_KEY_LAT), *lo = dict_find(it, MESSAGE_KEY_LON);
  if (la && lo) {
    int32_t a = tint(la), b = tint(lo);
    if (a >= -900000 && a <= 900000 && b >= -1800000 && b <= 1800000) {   // ignore anything off the globe
      s_data.lat_e4 = a; s_data.lon_e4 = b; s_data.have_loc = 1; data = true;
    }
  }
  if ((t = dict_find(it, MESSAGE_KEY_WX_TIME))) {
    s_data.wx_time = tint(t);
#define WX(key, field) s_data.field = (t = dict_find(it, MESSAGE_KEY_##key)) ? tint(t) : s_data.field;
    WX(WX_TEMP, temp10) WX(WX_FEELS, feels10) WX(WX_UV, uv) WX(WX_WIND, wind) WX(WX_WDIR, wdir) WX(WX_RAIN, rain)
    WX(WX_COND, cond)
#undef WX
    sanitise_weather();
    data = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_TIDE_TIMES)) && t->type == TUPLE_BYTE_ARRAY) {
    int n = t->length / 4;
    if (n > 28) n = 28;
    for (int i = 0; i < n; i++) memcpy(&s_data.tide_t[i], t->value->data + 4 * i, 4);
    s_data.ntide = n;
    Tuple *k = dict_find(it, MESSAGE_KEY_TIDE_KINDS);
    s_data.tide_hi = k ? (uint32_t)tint(k) : 0;
    s_data.tide_stale = 0;
    data = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_PHONE_BAT))) {   // level 0..100, +128 while charging, -1 unknown
    int v = tint(t);
    s_phone_pct = (v < 0) ? -1 : (int8_t)clampi(v & 127, 0, 100, -1);
    s_phone_chg = v >= 0 && (v & 128);
    data = true;
  }
  if ((t = dict_find(it, MESSAGE_KEY_TIDE_STALE))) {
    int v = tint(t);
    if (v == 2) { s_data.ntide = 0; s_data.tide_stale = 0; }   // no sea nearby: show dashes
    else s_data.tide_stale = v;
    data = true;
  }
  if (data) save_data();
  if (map_changed) { apply_map_options(); refresh_map(true); }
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
  if (++s_hello_tries < 6) app_timer_register(2000u << s_hello_tries, say_hello, NULL);   // 4 s .. 64 s
}
static void restart_hello(void) { s_hello_ok = false; s_hello_tries = 0; app_timer_register(1500, say_hello, NULL); }

// ---------------------------------------------------------------- events
static void tick(struct tm *t, TimeUnits u) {
  refresh_map(false);
  layer_mark_dirty(s_canvas);
}

// The icon follows the connection at once; the vibration waits 10 s so a brief drop doesn't buzz
// twice, and stays quiet during Quiet Time.
static bool s_bt_announced;
static AppTimer *s_bt_timer;
static void bt_settled(void *ctx) {
  s_bt_timer = NULL;
  if (s_bt != s_bt_announced) {
    if (s_set.vibe_bt && !quiet_time_is_active()) vibes_short_pulse();
    s_bt_announced = s_bt;
  }
}
static void bt_handler(bool connected) {
  s_bt = connected;
  if (s_bt_timer) app_timer_reschedule(s_bt_timer, 10000);
  else s_bt_timer = app_timer_register(10000, bt_settled, NULL);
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
    s_hc.dirty = true;
  }
  layer_mark_dirty(s_canvas);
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
  map_init();
  apply_map_options();
  refresh_map(true);
  s_bt = s_bt_announced = connection_service_peek_pebble_app_connection();
  s_batt = battery_state_service_peek();
  s_win = window_create();
  window_set_background_color(s_win, GColorBlack);
  window_set_window_handlers(s_win, (WindowHandlers){.load = win_load, .unload = win_unload});
  window_stack_push(s_win, false);
  tick_timer_service_subscribe(MINUTE_UNIT, tick);
  battery_state_service_subscribe(battery_handler);
  battery_handler(s_batt);
  connection_service_subscribe((ConnectionHandlers){.pebble_app_connection_handler = bt_handler});
  apply_inputs();
  health_service_events_subscribe(health_handler, NULL);
  app_message_register_inbox_received(inbox);
  app_message_open(512, 64);
  restart_hello();
}

static void deinit(void) {
  tick_timer_service_unsubscribe();
  battery_state_service_unsubscribe();
  connection_service_unsubscribe();
  accel_tap_service_unsubscribe();
  touch_service_unsubscribe();
  health_service_events_unsubscribe();
  compass_service_unsubscribe();
  window_destroy(s_win);
  map_deinit();
  gfx_deinit();
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
