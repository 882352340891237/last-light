// The world map. map_update() works out, for every map pixel, the sun's altitude and sorts it into day,
// three twilight bands and night, then caches a colour index per pixel (s_cache). It runs every few
// minutes, not every frame. map_draw() turns the cache into colours with the look-up table from
// colours.bin (map look, night darkness, relief, snow) and adds clouds, city lights, the sun, the moon
// and your location. Land, height tint, hillshade gradients and monthly snow come pre-baked in
// map_eq.bin / map_rb.bin (flat / Robinson) from tools/gen_assets.py.

#include "map.h"
#include "gfx.h"
#include "gen_layout.h"

int g_map_y = MAP_Y;   // top of the map on screen; the layout setting moves it

// map_*.bin: u16 w, u16 h, u16 nsnow; flags[w*h]; ge[w*h]; gn[w*h]; nsnow x (u16 idx, u8 frac[12])
#define NPIX (MAP_W * MAP_H)
#define HDR 6
#define F_LAND 1
#define F_TINT 6
#define F_HS 8
#define F_INSIDE 16

static uint8_t s_cache[NPIX];
static int s_sx0 = 0, s_sw = MAP_W;   // columns shown by the scaled map (see map_draw_scaled_crop)
static uint8_t s_snow[(NPIX + 7) / 8];
static uint8_t s_inside[(NPIX + 7) / 8];
static int s_snow_doy = -1;
static uint8_t s_colours[COLOUR_TABLE];
static uint8_t s_night[(NPIX + 7) / 8];      // pixels in full night, for city lights
static uint8_t s_cloud[CLOUD_W * CLOUD_H];
static bool s_have_cloud;
int g_cloud_style;   // look of the cloud veil, from the Cloud look setting
static uint8_t s_cities[3 * 260];
static int s_ncities = -1;
static uint8_t s_loaded_dark = 255;
static MapOptions s_opt;
static bool s_dirty = true;

static void load_colours(void) {
  if (s_opt.dark == s_loaded_dark) return;
  resource_load_byte_range(resource_get_handle(RESOURCE_ID_COLOURS), s_opt.dark * COLOUR_TABLE, s_colours, COLOUR_TABLE);
  s_loaded_dark = s_opt.dark;
}
static void load_cities(void) {
  ResHandle h = resource_get_handle(s_opt.proj ? RESOURCE_ID_CITIES_RB : RESOURCE_ID_CITIES_EQ);
  uint8_t n2[2];
  resource_load_byte_range(h, 0, n2, 2);
  int n = n2[0] | (n2[1] << 8);
  if (n > 260) n = 260;
  resource_load_byte_range(h, 2, s_cities, n * 3);
  s_ncities = n;
}
void map_set_clouds(const uint8_t *grid, int n) {
  if (n != CLOUD_W * CLOUD_H) return;
  memcpy(s_cloud, grid, n);
  s_have_cloud = true;
}
void map_clear_clouds(void) { s_have_cloud = false; }

int g_sun_sx = -1000, g_sun_sy;
// The sun marker; in the 3D style a ball: white highlight up and to the right, pale yellow, orange rim.
static void sun_mark(int x, int y) {
  gfx_icon(IC_SUNMARK, x, y);
  if (!s_opt.sun3d) return;
  int r = gfx_icon_w(IC_SUNMARK) / 2;
  for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) {
    if (4 * (i * i + j * j) > (2 * r + 1) * (2 * r + 1) - 2) continue;
    int qx = 10 * i - 10, qy = 10 * j + 12, q2 = qx * qx + qy * qy;   // distance from the highlight, x10
    gfx_pixel(x + r + i, y + r + j, q2 < 256 ? 0xFF : q2 < 1156 ? 0xFE : 0xF8);
  }
}
void map_init(void) { load_colours(); }

void map_deinit(void) {}

void map_set_options(const MapOptions *o) {
  if (o->proj != s_opt.proj) { s_snow_doy = -1; s_ncities = -1; }
  s_opt = *o;
  if (s_opt.dark > 5) s_opt.dark = 1;
  load_colours();
  s_dirty = true;
}

static ResHandle map_res(void) {
  return resource_get_handle(s_opt.proj ? RESOURCE_ID_MAP_RB : RESOURCE_ID_MAP_EQ);
}

// Snow for a day of the year: blend the two nearest mid-month climatologies.
static void build_snow(int doy) {
  memset(s_snow, 0, sizeof(s_snow));
  ResHandle h = map_res();
  uint8_t hdr[HDR];
  resource_load_byte_range(h, 0, hdr, HDR);
  int n = hdr[4] | (hdr[5] << 8);
  // x = (doy - 15) / 30.44 months after mid-January, in 1/256ths
  int x256 = ((doy - 15) * 256 * 100) / 3044;
  int mi = x256 >> 8;
  int f = x256 & 255;
  if (x256 < 0) { mi = 11; f = (x256 + 256) & 255; }
  int m0 = ((mi % 12) + 12) % 12, m1 = (m0 + 1) % 12;
  uint8_t buf[14 * 32];
  size_t base = HDR + 3 * NPIX;
  for (int i = 0; i < n; i += 32) {
    int k = n - i < 32 ? n - i : 32;
    resource_load_byte_range(h, base + i * 14, buf, k * 14);
    for (int j = 0; j < k; j++) {
      uint8_t *e = &buf[j * 14];
      int idx = e[0] | (e[1] << 8);
      int v = e[2 + m0] * (256 - f) + e[2 + m1] * f;   // sub-samples x 256, out of 16 x 256
      if (v * 100 >= 35 * 16 * 256) s_snow[idx >> 3] |= 1 << (idx & 7);
    }
  }
  s_snow_doy = doy;
}

static inline int32_t q16_sin(int32_t a) { return sin_lookup(a); }
static inline int32_t q16_cos(int32_t a) { return cos_lookup(a); }
static int32_t ang_e4(int32_t deg_e4) {   // degrees x 1e4 -> Pebble angle
  int64_t a = (int64_t)deg_e4 * TRIG_MAX_ANGLE / 3600000;
  a %= TRIG_MAX_ANGLE;
  if (a < 0) a += TRIG_MAX_ANGLE;
  return (int32_t)a;
}

// sin of -0.833, -6, -12, -18 degrees in Q16
#define T_DAY (-953)
#define T_CIV (-6850)
#define T_NAU (-13626)
#define T_AST (-20252)
#define T_MID (-10252)   // sin(-9 deg): middle of twilight

static int32_t row_lat_e4(int y) {
  if (s_opt.proj) return ROB_LAT_E4[y];
  return MAP_LATN * 10000 - (int32_t)((2 * y + 1) * (MAP_LATN - MAP_LATS) * 10000 / (2 * MAP_H));
}

// Longitude (deg x 1e4) of pixel x in row y; for Robinson also whether it's inside the outline.
static int32_t pix_lon_e4(int x, int y) {
  int32_t cut = MAP_CUT_E6 / 100;
  int32_t rel;
  if (!s_opt.proj) {
    rel = (int32_t)((int64_t)(2 * x + 1) * 3600000 / (2 * MAP_W));
  } else {
    // u in -1..1 across the box; lon offset from the left edge = (u / xf + 1) * 180
    int64_t u_q16 = ((int64_t)(2 * x + 1) * 65536) / MAP_W - 65536;
    int64_t frac_q16 = u_q16 * 65536 / ROB_XF_Q16[y];
    rel = (int32_t)((frac_q16 + 65536) * 1800000 / 65536);
  }
  int32_t lon = cut + rel;
  while (lon >= 1800000) lon -= 3600000;
  while (lon < -1800000) lon += 3600000;
  return lon;
}

void map_update(time_t now, const AstroState *a) {
  struct tm *lt = localtime(&now);
  if (s_opt.snow && lt->tm_yday != s_snow_doy) build_snow(lt->tm_yday);
  ResHandle h = map_res();
  int32_t ad = ang_e4((int32_t)(a->sun_dec * 10000));
  int32_t sd = q16_sin(ad), cd = q16_cos(ad);
  int32_t slon_e4 = (int32_t)(a->sun_lon * 10000);
  const uint8_t *lut = s_colours + (s_opt.style == 3 ? 585 : s_opt.style == 2 ? 270 : s_opt.style ? 135 : 0);
  bool atlas = s_opt.style == 2, clouds = s_opt.clouds && s_have_cloud;
  static const uint8_t bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  uint8_t fl[MAP_W];
  int8_t ge[MAP_W], gn[MAP_W];
  static uint8_t above[MAP_W];   // side of the twilight line in the previous row: 0 day, 1 night, 2 none
  uint8_t line_c = s_opt.style == 1 ? C_WHITE : C_LYELLOW;   // the day/night line: pale yellow on the colour maps
  for (int y = 0; y < MAP_H; y++) {
    resource_load_byte_range(h, HDR + y * MAP_W, fl, MAP_W);
    resource_load_byte_range(h, HDR + NPIX + y * MAP_W, (uint8_t *)ge, MAP_W);
    resource_load_byte_range(h, HDR + 2 * NPIX + y * MAP_W, (uint8_t *)gn, MAP_W);
    uint8_t left = 2;
    int32_t al = ang_e4(row_lat_e4(y));
    int32_t sl = q16_sin(al), cl = q16_cos(al);
    int32_t ss = (int32_t)(((int64_t)sl * sd) >> 16);    // sin(lat) sin(dec)
    int32_t cc = (int32_t)(((int64_t)cl * cd) >> 16);    // cos(lat) cos(dec)
    int32_t cs = (int32_t)(((int64_t)cl * sd) >> 16);    // cos(lat) sin(dec)
    int32_t sc = (int32_t)(((int64_t)sl * cd) >> 16);    // sin(lat) cos(dec)
    for (int x = 0; x < MAP_W; x++) {
      int i = y * MAP_W + x;
      uint8_t f = fl[x];
      if (!(f & F_INSIDE)) { s_cache[i] = C_BLACK; s_inside[i >> 3] &= ~(1 << (i & 7)); above[x] = 2; left = 2; continue; }
      s_inside[i >> 3] |= 1 << (i & 7);
      int32_t hang = ang_e4(pix_lon_e4(x, y) - slon_e4);
      int32_t ch = q16_cos(hang), sh = q16_sin(hang);
      int32_t up = ss + (int32_t)(((int64_t)cc * ch) >> 16);
      int band = up >= T_DAY ? 0 : up >= T_CIV ? 1 : up >= T_NAU ? 2 : up >= T_AST ? 3 : 4;
      int surf = 0, tint = 0, shade = 0;
      if (f & F_LAND) {
        surf = (s_opt.snow && (s_snow[i >> 3] & (1 << (i & 7)))) ? 2 : 1;
        if (s_opt.relief) tint = (f & F_TINT) >> 1;
        if (s_opt.relief == 2 && (f & F_HS) && up > 0) {
          // sun direction: east = -cos(dec) sin(H), north = cos(lat) sin(dec) - sin(lat) cos(dec) cos(H)
          int32_t E = -(int32_t)(((int64_t)cd * sh) >> 16);
          int32_t N = cs - (int32_t)(((int64_t)sc * ch) >> 16);
          int64_t S = -((int64_t)ge[x] * E + (int64_t)gn[x] * N);          // Q16 x GRAD_SCALE
          int64_t T = (int64_t)35 * (up > 16384 ? up : 16384) * GRAD_SCALE / 100;
          if (S < -T) shade = 1; else if (S > T) shade = 2;
        }
      }
      if (atlas) {   // surfaces: 0 deep sea, 1 shelf (and lakes), 2 grass, 3 forest, 4 arid, 5 tundra, 6 snow
        int cls = f >> 5;
        surf = surf == 2 ? 6 : surf == 1 ? (cls == 4 ? 1 : 2 + cls) : (cls & 1);
        if (surf == 1 || surf == 0) { tint = 0; shade = 0; }
      }
      if (s_opt.style == 1 && surf) { surf = 1; tint = 0; shade = 0; }   // no colour: plain land, no snow or mountains
      s_cache[i] = lut[(((surf * 3 + tint) * 3 + shade) * 5) + band];
      if (band == 4) s_night[i >> 3] |= 1 << (i & 7); else s_night[i >> 3] &= ~(1 << (i & 7));
      if (clouds) {
        // bilinear cloud fraction at this pixel, then a dithered veil: white by day, grey in twilight and night
        int32_t lon = pix_lon_e4(x, y), lat = row_lat_e4(y);
        int32_t fx = (lon + 1750000) * 16 / 100000, fy = (750000 - lat) * 16 / 100000;   // cell units x16
        int cx0 = fx >> 4, cy0 = fy >> 4, ax = fx & 15, ay = fy & 15;
        if (fy < 0) { cy0 = 0; ay = 0; }
        if (cy0 >= CLOUD_H - 1) { cy0 = CLOUD_H - 2; ay = 16; }
        int c00 = s_cloud[cy0 * CLOUD_W + ((cx0 % CLOUD_W) + CLOUD_W) % CLOUD_W];
        int c10 = s_cloud[cy0 * CLOUD_W + (((cx0 + 1) % CLOUD_W) + CLOUD_W) % CLOUD_W];
        int c01 = s_cloud[(cy0 + 1) * CLOUD_W + ((cx0 % CLOUD_W) + CLOUD_W) % CLOUD_W];
        int c11 = s_cloud[(cy0 + 1) * CLOUD_W + (((cx0 + 1) % CLOUD_W) + CLOUD_W) % CLOUD_W];
        int cv = ((c00 * (16 - ax) + c10 * ax) * (16 - ay) + (c01 * (16 - ax) + c11 * ax) * ay) >> 8;
        int a;
        if (g_cloud_style == 1) a = cv > 140 ? 1 : 0;                                       // light veil, no dither
        else if (g_cloud_style == 2) a = (cv > 110 && ((x + y) & 1)) ? (cv > 220 ? 2 : 1) : 0;   // checkered
        else if (g_cloud_style == 3) a = cv > 230 ? 2 : (cv - 100) * 2 + bayer[(y & 3) * 4 + (x & 3)] * 8 > 200 ? 1 : 0;
        else { a = (cv - 110) * 3 + bayer[(y & 3) * 4 + (x & 3)] * 8; a = a < 128 ? 0 : a < 300 ? 1 : 2; }
        if (a) s_cache[i] = gfx_blend(s_cache[i], band <= 1 ? C_WHITE : band <= 3 ? C_LGREY : C_DGREY, a);
      }
      if (s_opt.line) {
        // a pixel joins the line where its side differs from the pixel to its left or above
        uint8_t side = up < T_MID;
        bool edge = (left != 2 && side != left) || (y > 0 && above[x] != 2 && side != above[x]);
        above[x] = side; left = side;
        if (edge) s_cache[i] = line_c;
      }
    }
  }
  s_dirty = false;
}

// ---------------------------------------------------------------- overlay helpers
static int rob_x(int y, double lon);
static void map_fwd(double lon, double lat, int *px, int *py) {
  double cut = MAP_CUT_E6 / 1e6;
  double fy = (MAP_LATN - lat) / (MAP_LATN - MAP_LATS) * MAP_H;
  if (s_opt.proj ? (lat > ROB_LATN || lat < ROB_LATS) : (lat > MAP_LATN || lat < MAP_LATS)) {   // above or below the map: no row, so only the meridian shows
    *px = s_opt.proj ? rob_x(MAP_H / 2, lon) : (int)(a_fmod360(lon - cut) / 360.0 * MAP_W);
    *py = -1000;
    return;
  }
  if (!s_opt.proj) {
    *px = (int)(a_fmod360(lon - cut) / 360.0 * MAP_W);
    *py = (int)fy;
    return;
  }
  // Robinson: find the row, then scale by that row's half-width factor
  int y = 0;
  int32_t lat_e4 = (int32_t)(lat * 10000);
  for (y = 0; y < MAP_H - 1; y++) if (ROB_LAT_E4[y + 1] < lat_e4 && ROB_LAT_E4[y] >= lat_e4) break;
  if (lat_e4 > ROB_LAT_E4[0]) y = 0;
  double frac = a_fmod360(lon - cut) / 180.0 - 1;   // -1..1
  double xf = ROB_XF_Q16[y] / 65536.0;
  *px = (int)((frac * xf + 1) / 2 * MAP_W);
  *py = y;
}

static int rob_x(int y, double lon) {
  double frac = a_fmod360(lon - MAP_CUT_E6 / 1e6) / 180.0 - 1;
  return (int)((frac * (ROB_XF_Q16[y] / 65536.0) + 1) / 2 * MAP_W);
}

static bool inside(int x, int y) {
  if (x < 0 || y < 0 || x >= MAP_W || y >= MAP_H) return false;
  int i = y * MAP_W + x;
  return (s_inside[i >> 3] >> (i & 7)) & 1;
}

static bool keep(int r) { return r == 5 || r == 7 || r == 8 || r >= 10; }   // dot, dash, line

// The moon's lit side faces the sun as you see them on the map: the direction from the moon marker to
// the sun marker, straight across the map as drawn. (ux, uy) is that direction in screen terms.
static void moon_dir(const AstroState *a, double *ux, double *uy) {
  int sx, sy, mx, my;
  map_fwd(a->sun_lon, a->sun_dec, &sx, &sy);
  map_fwd(a->moon_lon, a->moon_dec, &mx, &my);
  double dx = sx - mx, dy = sy - my;
  double len = a_sqrt(dx * dx + dy * dy);
  if (len < 0.5) { *ux = 1; *uy = 0; return; }
  *ux = dx / len; *uy = dy / len;
}

// Draw the moon (radius 3, 4 greys of anti-aliasing) centred on screen pixel (px, py).
// (mx0, my0, sw, sh) map a screen pixel back to the small map's pixel for the Robinson outline test.
static void moon_draw_at(int px, int py, const AstroState *a, int x0, int y0, int w, int h) {
  double ux, uy;
  moon_dir(a, &ux, &uy);
  double k = a_cos(a->moon_elong);
  const double r = 3.0;
  static const uint8_t greys[3] = {C_DGREY, C_LGREY, C_WHITE};
  for (int y = -4; y <= 4; y++) {
    for (int x = -4; x <= 4; x++) {
      int n_in = 0, n_lit = 0;
      for (int sy = 0; sy < 4; sy++) {
        for (int sx = 0; sx < 4; sx++) {
          double X = x + (sx + 0.5) / 4 - 0.5, Y = y + (sy + 0.5) / 4 - 0.5;
          if (X * X + Y * Y > r * r) continue;
          n_in++;
          double u = (X * ux + Y * uy) / r, v = (-X * uy + Y * ux) / r;
          double q = 1 - v * v;
          if (u >= k * a_sqrt(q > 0 ? q : 0)) n_lit++;
        }
      }
      if (n_in < 6) continue;
      int g = (n_lit * 4 + n_in) / (2 * n_in);   // round(n_lit / n_in * 2)
      if (g > 2) g = 2;
      int X0 = px + x, Y0 = py + y;
      if (!s_opt.proj) X0 = x0 + ((X0 - x0) % w + w) % w;   // the flat map wraps: a moon at one edge carries on at the other
      if (inside(s_sx0 + (X0 - x0) * s_sw / w, (Y0 - y0) * MAP_H / h)) gfx_pixel(X0, Y0, greys[g]);
    }
  }
}
static void moon_draw(int cx, int cy, const AstroState *a) {
  moon_draw_at(MAP_X + cx, g_map_y + cy, a, MAP_X, g_map_y, MAP_W, MAP_H);
}

// Rounded corners (4 px, as the time box) and the optional border, for any map rectangle.
// The border follows the flat map's edge; on Robinson the outline is the map's own edge, so no border.
static void map_frame(int x0, int y0, int w, int h) {
  int x1 = x0 + w - 1, y1 = y0 + h - 1;
  if (s_opt.rounded) {
    static const uint8_t round_cut[3] = {3, 1, 1}, small_cut[3] = {1, 0, 0};   // pixels cut from each corner row
    const uint8_t *cut = s_opt.small_corners ? small_cut : round_cut;
    for (int j = 0; j < 3; j++)
      for (int i = 0; i < cut[j]; i++) {
        gfx_pixel(x0 + i, y0 + j, C_BLACK); gfx_pixel(x1 - i, y0 + j, C_BLACK);
        gfx_pixel(x0 + i, y1 - j, C_BLACK); gfx_pixel(x1 - i, y1 - j, C_BLACK);
      }
  }
  if (s_opt.border && !s_opt.proj) {
    uint8_t c = s_opt.border == 1 ? C_WHITE : C_LGREY;
    int k = s_opt.rounded ? (s_opt.small_corners ? 1 : 2) : 0;
    gfx_hline(x0 + k, x1 - k, y0, c); gfx_hline(x0 + k, x1 - k, y1, c);
    gfx_vline(x0, y0 + k, y1 - k, c); gfx_vline(x1, y0 + k, y1 - k, c);
    if (k == 2) {
      gfx_pixel(x0 + 1, y0 + 1, c); gfx_pixel(x1 - 1, y0 + 1, c);
      gfx_pixel(x0 + 1, y1 - 1, c); gfx_pixel(x1 - 1, y1 - 1, c);
    }
  }
}

// The crosshair's colour under each pixel: faded light blue over day sea, a dim blue over the sea at night,
// dark grey over dark land at night and white over land by day, so it marks your place without shouting.
static uint8_t cross_col(int i) {
  uint8_t c = s_cache[i];
  int r = (c >> 4) & 3, g = (c >> 2) & 3, b = c & 3;
  if (r == 0 && b > g) return b >= 2 ? 0xDB : 0xC6;
  return r + g + b <= 2 ? C_DGREY : C_WHITE;
}

void map_draw(const AstroState *a, bool have_loc, double lat, double lon) {
  gfx_clip(MAP_X, g_map_y, MAP_X + MAP_W - 1, g_map_y + MAP_H - 1);
  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++) gfx_pixel(MAP_X + x, g_map_y + y, s_cache[y * MAP_W + x]);

  // crosshair
  if (have_loc && s_opt.cross) {
    int cx, cy;
    map_fwd(lon, lat, &cx, &cy);
    for (int x = 0; x < MAP_W; x++)
      if (keep(abs(x - cx)) && inside(x, cy)) gfx_pixel(MAP_X + x, g_map_y + cy, cross_col(cy * MAP_W + x));
    for (int y = 0; y < MAP_H; y++) {
      int x = s_opt.proj && s_opt.cross == 1 ? rob_x(y, lon) : cx;
      int r = abs(y - cy);
      int dx = abs(x - cx);
      if (dx > r) r = dx;
      if (keep(r) && inside(x, y)) gfx_pixel(MAP_X + x, g_map_y + y, cross_col(y * MAP_W + x));
    }
    if (cy < 0 || cy >= MAP_H) {   // north or south of the map's edge: an arrow on that edge points your way
      int ex = s_opt.proj && s_opt.cross == 1 ? rob_x(cy < 0 ? 0 : MAP_H - 1, lon) : cx;
      for (int k = 0; k < 4; k++)   // tip on the edge, pointing off the map
        for (int x = ex - k; x <= ex + k; x++) {
          int y = cy < 0 ? k : MAP_H - 1 - k;
          if (x >= 0 && x < MAP_W) gfx_pixel(MAP_X + x, g_map_y + y, C_WHITE);
        }
    }
  }

  // city lights on the night side (atlas look)
  if (s_opt.style == 2) {
    if (s_ncities < 0) load_cities();
    for (int k = 0; k < s_ncities; k++) {
      int x = s_cities[3 * k], y = s_cities[3 * k + 1], i = y * MAP_W + x;
      if (x < MAP_W && y < MAP_H && ((s_night[i >> 3] >> (i & 7)) & 1))
        gfx_pixel(MAP_X + x, g_map_y + y, s_cities[3 * k + 2] ? C_LYELLOW : C_ORANGE);
    }
  }

  // sun, wrapping across the map edge
  int sx, sy;
  map_fwd(a->sun_lon, a->sun_dec, &sx, &sy);
  int sw = gfx_icon_w(IC_SUNMARK) / 2;
  if (!s_opt.proj) {
    for (int o = -MAP_W; o <= MAP_W; o += MAP_W) sun_mark(MAP_X + sx + o - sw, g_map_y + sy - sw);
  } else {
    sun_mark(MAP_X + sx - sw, g_map_y + sy - sw);
  }
  g_sun_sx = MAP_X + sx; g_sun_sy = g_map_y + sy;
  int mx, my;
  map_fwd(a->moon_lon, a->moon_dec, &mx, &my);
  moon_draw(mx, my, a);

  map_frame(MAP_X, g_map_y, MAP_W, MAP_H);
  gfx_noclip();
}

const int16_t *g_map_pts;
int g_map_npts;
// The scaled map can show just a band of the small map's columns (sx0, sw): the huge Robinson layout
// crops the empty sides so the outline fills the screen width at its true shape.
void map_draw_scaled_crop(int x0, int y0, int w, int h, int sx0, int sw, const AstroState *a, bool mark, double lat, double lon) {
  s_sx0 = sx0; s_sw = sw;
  for (int y = 0; y < h; y++) {
    int sy = y * MAP_H / h;
    for (int x = 0; x < w; x++) gfx_pixel(x0 + x, y0 + y, s_cache[sy * MAP_W + sx0 + x * sw / w]);
  }
  if (s_opt.style == 2) {
    if (s_ncities < 0) load_cities();
    for (int k = 0; k < s_ncities; k++) {
      int x = s_cities[3 * k], y = s_cities[3 * k + 1], i = y * MAP_W + x;
      if (x < MAP_W && y < MAP_H && ((s_night[i >> 3] >> (i & 7)) & 1))
        gfx_pixel(x0 + (2 * (x - sx0) + 1) * w / (2 * sw), y0 + (2 * y + 1) * h / (2 * MAP_H), s_cities[3 * k + 2] ? C_LYELLOW : C_ORANGE);
    }
  }
  gfx_clip(x0, y0, x0 + w - 1, y0 + h - 1);
  int sx, sy;
  map_fwd(a->sun_lon, a->sun_dec, &sx, &sy);
  int sun_r = gfx_icon_w(IC_SUNMARK) / 2;
  sun_mark(x0 + (sx - sx0) * w / s_sw - sun_r, y0 + sy * h / MAP_H - sun_r);
  g_sun_sx = x0 + (sx - sx0) * w / s_sw; g_sun_sy = y0 + sy * h / MAP_H;
  int mx, my;   // the moon too, as on the small map
  map_fwd(a->moon_lon, a->moon_dec, &mx, &my);
  if (my >= 0 && my < MAP_H) {
    int px = x0 + (2 * (mx - sx0) + 1) * w / (2 * s_sw), py = y0 + (2 * my + 1) * h / (2 * MAP_H);
    moon_draw_at(px, py, a, x0, y0, w, h);
  }
  for (int k = 0; k < g_map_npts; k++) {   // world time cities: small magenta pluses, a colour nothing else on the map uses
    int px, py;
    map_fwd(g_map_pts[2 * k + 1] / 100.0, g_map_pts[2 * k] / 100.0, &px, &py);
    if (py < 0 || py >= MAP_H || px < 0 || px >= MAP_W) continue;
    int qx = x0 + (2 * (px - sx0) + 1) * w / (2 * s_sw), qy = y0 + (2 * py + 1) * h / (2 * MAP_H);
    gfx_pixel(qx, qy, 0xF3); gfx_pixel(qx - 1, qy, 0xF3); gfx_pixel(qx + 1, qy, 0xF3); gfx_pixel(qx, qy - 1, 0xF3); gfx_pixel(qx, qy + 1, 0xF3);   // small magenta plus
  }
  if (mark) {
    int cx, cy;
    map_fwd(lon, lat, &cx, &cy);
    // same dashed ends as the small map, kept inside the Robinson outline
    int mcx = cx, mcy = cy;
    cx = x0 + (2 * (cx - sx0) + 1) * w / (2 * s_sw); cy = y0 + (2 * cy + 1) * h / (2 * MAP_H);
    if (mcy >= 0 && mcy < MAP_H)
      for (int x = x0; x < x0 + w; x++)
        if (keep(abs(x - cx)) && inside(sx0 + (x - x0) * s_sw / w, mcy)) gfx_pixel(x, cy, cross_col(mcy * MAP_W + sx0 + (x - x0) * s_sw / w));
    for (int y = y0; y < y0 + h; y++) {
      int sy = (y - y0) * MAP_H / h;
      int sx = s_opt.proj && s_opt.cross == 1 ? rob_x(sy, lon) : mcx;
      int x = x0 + (2 * (sx - sx0) + 1) * w / (2 * s_sw);
      int r = abs(y - cy), dx = abs(x - cx);
      if (dx > r) r = dx;
      if (keep(r) && inside(sx, sy)) gfx_pixel(x, y, cross_col(sy * MAP_W + sx));
    }
  }
  map_frame(x0, y0, w, h);
  gfx_noclip();
  s_sx0 = 0; s_sw = MAP_W;
}
void map_draw_scaled(int x0, int y0, int w, int h, const AstroState *a, bool mark, double lat, double lon) {
  map_draw_scaled_crop(x0, y0, w, h, 0, MAP_W, a, mark, lat, lon);
}

// Two dashed lines down the scaled full map at the edges of a time zone (lon_w and lon_e, degrees), so
// stepping through world time shows which slice of the world you're looking at. They follow Robinson's curve.
void map_zone_lines(int x0, int y0, int w, int h, double lon_w, double lon_e, uint8_t col) {
  gfx_clip(x0, y0, x0 + w - 1, y0 + h - 1);
  for (int y = 0; y < h; y++) {
    if ((y / 2) & 1) continue;   // dashed: 2 on, 2 off
    int sy = y * MAP_H / h;
    double lat = s_opt.proj ? ROB_LAT_E4[sy] / 1e4 : MAP_LATN - (sy + 0.5) * (MAP_LATN - MAP_LATS) / MAP_H;
    for (int k = 0; k < 2; k++) {
      int px, py;
      map_fwd(k ? lon_e : lon_w, lat, &px, &py);
      if (py == -1000) continue;
      gfx_pixel(x0 + (2 * px + 1) * w / (2 * MAP_W), y0 + y, col);
    }
  }
  gfx_noclip();
}

int map_row_span(int y, int *x0) {
  int a = -1, b = -1;
  for (int x = 0; x < MAP_W; x++) if (inside(x, y)) { if (a < 0) a = x; b = x; }
  *x0 = a < 0 ? 0 : a;
  return a < 0 ? MAP_W : b - a + 1;
}
