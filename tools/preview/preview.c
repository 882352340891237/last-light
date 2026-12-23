// The settings page's watch preview: the face's own C code (src/c), built as WebAssembly by build.py.
// main.c is included whole, so the preview draws exactly what the watch draws. This file only stands in for
// the Pebble system: a frame buffer, resources, a fixed sample moment (22 Dec 2026, 09:58 in the Falkland Islands, the same test place and moment as the screenshots) and
// sample data (weather, tides, health, batteries). page.js fills line() with a settings message, written
// "KEY=1 KEY=b1,2,3 ...", calls one of the draw_ functions and reads fb().
#include "main_h.c"   // src/c/main.c with small changes, see build.py
#include <math.h>
#include "res.h"

#define OUT(name) __attribute__((export_name(name)))
static const time_t T0 = 1797944280;   // 22 Dec 2026 12:58 UTC: the sun over the middle of the South Atlantic
#define TZ_SECS (-3 * 3600)   // Falkland Islands time, UTC-3 all year
time_t h_time(time_t *p) { if (p) *p = T0; return T0; }
struct tm *h_localtime(const time_t *t) { time_t l = *t + TZ_SECS; return gmtime(&l); }
time_t h_mktime(struct tm *t) { t->tm_isdst = 0; return timegm(t) - TZ_SECS; }
time_t time_start_of_today(void) { return (T0 + TZ_SECS) / 86400 * 86400 - TZ_SECS; }

static uint8_t FB[228][200];
static char LINE[4096];
OUT("fb") uint8_t *fb_ptr(void) { return FB[0]; }
OUT("line") char *line_ptr(void) { return LINE; }

int32_t sin_lookup(int32_t a) {   // remembered: the map asks for the same angles over and over
  static int32_t seen[65536];
  a &= 65535;
  if (!seen[a]) seen[a] = (int32_t)lround(sin(a * 2 * M_PI / 65536) * 65535) + 100000;
  return seen[a] - 100000;
}
int32_t cos_lookup(int32_t a) { return sin_lookup(a + 16384); }
int32_t atan2_lookup(int16_t y, int16_t x) { double r = atan2(y, x); if (r < 0) r += 2 * M_PI; return (int32_t)(r * 65536 / (2 * M_PI)); }

GBitmapDataRowInfo gbitmap_get_data_row_info(const GBitmap *b, uint16_t y) { return (GBitmapDataRowInfo){.data = FB[y], .min_x = 0, .max_x = 199}; }
GBitmap *graphics_capture_frame_buffer(GContext *c) { return (GBitmap *)FB; }
bool graphics_release_frame_buffer(GContext *c, GBitmap *b) { return true; }
static uint8_t s_fill, s_stroke;
void graphics_context_set_fill_color(GContext *c, GColor k) { s_fill = k.argb; }
void graphics_context_set_stroke_color(GContext *c, GColor k) { s_stroke = k.argb; }
void graphics_fill_rect(GContext *c, GRect r, uint16_t rad, GCornerMask m) {   // the face only fills the screen and the time box
  static const uint8_t cut[4] = {3, 1, 1, 0};
  for (int j = 0; j < r.size.h; j++) {
    int e = !rad ? 0 : j < 4 ? cut[j] : r.size.h - 1 - j < 4 ? cut[r.size.h - 1 - j] : 0, y = r.origin.y + j;
    if (y >= 0 && y < 228) for (int i = e; i < r.size.w - e; i++) FB[y][r.origin.x + i] = s_fill;
  }
}
void graphics_draw_line(GContext *c, GPoint a, GPoint b) { for (int x = a.x; x <= b.x; x++) FB[a.y][x] = s_stroke; }

// Resources, trimmed by build.py. In the map files the month-by-month snow table is cut down to the pixels
// that are snowy on the sample day; reads of it are filled in as "always snow".
ResHandle resource_get_handle(uint32_t id) { return (ResHandle)(uintptr_t)id; }
size_t resource_size(ResHandle h) { return RES[(uintptr_t)h].n; }
size_t resource_load_byte_range(ResHandle h, uint32_t o, uint8_t *b, size_t n) {
  int id = (int)(uintptr_t)h;
  const uint8_t *p = RES[id].p;
  size_t base = 6 + 3 * MAP_W * MAP_H;
  if ((id == RESOURCE_ID_MAP_EQ || id == RESOURCE_ID_MAP_RB) && o >= base) {
    for (size_t i = 0; i < n; i++) { size_t k = (o - base + i) / 14, j = (o - base + i) % 14; b[i] = j < 2 ? p[base + 2 * k + j] : 16; }
    return n;
  }
  if (o >= RES[id].n) return 0;
  if (o + n > RES[id].n) n = RES[id].n - o;
  memcpy(b, p + o, n);
  return n;
}
size_t resource_load(ResHandle h, uint8_t *b, size_t n) { return resource_load_byte_range(h, 0, b, n); }

HealthValue health_service_peek_current_value(HealthMetric m) { return 64; }
HealthValue health_service_sum_today(HealthMetric m) { return m == HealthMetricStepCount ? 8432 : 27120; }
HealthValue health_service_sum(HealthMetric m, time_t a, time_t b) { return m == HealthMetricStepCount ? 8432 : 27000; }
HealthValue health_service_sum_averaged(HealthMetric m, time_t a, time_t b, HealthServiceTimeScope s) { return m == HealthMetricStepCount ? 7000 : 27000; }

#define K(n) uint32_t MESSAGE_KEY_##n = __COUNTER__ + 1;
#include "keys.h"
#undef K
static const struct { const char *n; uint32_t *k; } KEYS[] = {
#define K(n) {#n, &MESSAGE_KEY_##n},
#include "keys.h"
};
static union { Tuple t; uint8_t b[64]; } s_tuple[sizeof KEYS / sizeof *KEYS + 2];
static bool s_got[sizeof KEYS / sizeof *KEYS + 2];
Tuple *dict_find(const DictionaryIterator *it, const uint32_t key) { return s_got[key] ? &s_tuple[key].t : NULL; }

static void sample(void) {
  time_t t = T0;
  s_bt = s_hello_ok = true;
  s_batt.charge_percent = 80; s_batt.is_charging = s_batt.is_plugged = false;
  s_bat.rate_pct_per_day_x10 = 85; s_phone_pct = 87; s_phone_left = 1500; s_phone_chg = false;
  s_hc.dirty = true;
  s_data.have_loc = 1; s_data.lat_e4 = -516930; s_data.lon_e4 = -578500;   // Stanley, Falkland Islands
  s_data.temp10 = 180; s_data.feels10 = 160; s_data.uv = 7; s_data.wind = 12; s_data.wdir = 225; s_data.rain = 40; s_data.cond = 1; s_data.wx_time = t;
  s_data.ntide = 8; s_data.tide_stale = 0; s_data.tide_brg = -1; s_data.tide_hi = 0x55;
  s_data.elev = 42; s_data.elev_gain = 0; s_data.elev_time = t;
  for (int i = 0; i < 8; i++) { s_data.tide_t[i] = t - 8 * 3600 + i * 22350; s_tide_cm[i] = i & 1 ? 40 : 320; }
  s_wx.h_start = t - t % 3600; s_wx.hi10 = 210; s_wx.lo10 = 140; s_wx.hum = 60;
  for (int i = 0; i < 48; i++) { s_wx.h_temp[i] = 2 * (20 - abs(i % 24 - 4) / 3); s_wx.h_rain[i] = i > 8 && i < 15 ? 60 : 5; }
  uint8_t g[CLOUD_W * CLOUD_H];   // made-up weather systems
  for (int y = 0; y < CLOUD_H; y++) for (int x = 0; x < CLOUD_W; x++) {
    double v = sin(x * .55 + y * .9) + sin(x * .23 - y * .6 + 1) + sin(y * 1.1 + x * .11 + 2);
    g[y * CLOUD_W + x] = v > 2.2 ? 255 : v < -.6 ? 0 : (uint8_t)((v + .6) * 91);
  }
  map_set_clouds(g, sizeof g);
}

uint8_t h_pops[8][4];   // the map pop-ups as drawn: item, x, y, width (filled by the hook in pop_text)
int h_npops;
OUT("pops") uint8_t *pops_ptr(void) { return h_pops[0]; }
OUT("npops") int npops(void) { return h_npops; }

static void settings_in(void) {
  static bool ready;
  if (!ready) { ready = true; gfx_init(); g_icon_hook = icon3d_hook; map_init(); }
  memset(s_got, 0, sizeof s_got);
  for (char *p = strtok(LINE, " "); p; p = strtok(NULL, " ")) {
    char *e = strchr(p, '=');
    if (!e) continue;
    *e++ = 0;
    uint32_t k = 0;
    for (size_t i = 0; i < sizeof KEYS / sizeof *KEYS; i++) if (!strcmp(KEYS[i].n, p)) k = *KEYS[i].k;
    if (!k) continue;
    Tuple *t = &s_tuple[k].t;
    t->key = k; s_got[k] = true;
    if (*e == 'b' || *e == 'c') {   // b: bytes, c: the letters of a text
      int n = 0;
      char *q = e;
      while ((*q == 'b' || *q == 'c' || *q == ',') && n < 40) t->value->data[n++] = strtol(q + 1, &q, 10);
      t->value->data[n] = 0;
      t->type = *e == 'c' ? TUPLE_CSTRING : TUPLE_BYTE_ARRAY; t->length = n;
    } else { t->type = TUPLE_INT; t->length = 4; t->value->int32 = atoi(e); }
  }
  s_set = DEFAULT_SETTINGS;
  inbox((DictionaryIterator *)1, NULL);
  sample();
  compute_layout();
}
static void clear(void) { memset(FB, C_BLACK, sizeof FB); gfx_begin((GBitmap *)FB); }

// The whole face.
OUT("draw_face") void draw_face(void) {
  settings_in();
  h_npops = 0;
  apply_map_options();
  refresh_map(true);
  canvas_update(NULL, (GContext *)1);
}
// One row (ROW_*) at the top of the screen, lit as it would be in the lowest row.
OUT("draw_one_row") void draw_one_row(int r) {
  settings_in(); clear();
  if (r == ROW_WXGRAPH2) draw_wx_graph_row(2, true); else draw_row_type(2, r);
}
// One item (IT_*) at the top left.
OUT("draw_one_item") void draw_one_item(int id) {
  settings_in(); clear();
  uint8_t a[4] = {id, 0, 0, 0};
  draw_items(a, 4, P, R, 2);
}
