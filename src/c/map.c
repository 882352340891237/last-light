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
static uint8_t s_snow[(NPIX + 7) / 8];
static uint8_t s_inside[(NPIX + 7) / 8];
static int s_snow_doy = -1;
static uint8_t s_colours[270];
static MapOptions s_opt;
static bool s_dirty = true;

void map_init(void) {
  resource_load(resource_get_handle(RESOURCE_ID_COLOURS), s_colours, sizeof(s_colours));
}

void map_deinit(void) {}

void map_set_options(const MapOptions *o) {
  if (o->proj != s_opt.proj) s_snow_doy = -1;
  s_opt = *o;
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
  const uint8_t *lut = s_colours + (s_opt.style ? 135 : 0);
  uint8_t fl[MAP_W];
  int8_t ge[MAP_W], gn[MAP_W];
  static uint8_t above[MAP_W];   // side of the twilight line in the previous row: 0 day, 1 night, 2 none
  uint8_t line_c = s_opt.style ? C_WHITE : C_LGREY;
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
      s_cache[i] = lut[(((surf * 3 + tint) * 3 + shade) * 5) + band];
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
  if (lat > MAP_LATN || lat < MAP_LATS) {   // above or below the map: no row, so only the meridian shows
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

static void moon_draw(int cx, int cy, const AstroState *a) {
  // lit side towards the sun: bearing from the moon's sub-point to the sun's sub-point
  double p1 = a->moon_dec, p2 = a->sun_dec, dl = a->sun_lon - a->moon_lon;
  double th = a_atan2(a_sin(dl) * a_cos(p2), a_cos(p1) * a_sin(p2) - a_sin(p1) * a_cos(p2) * a_cos(dl));
  double k = a_cos(a->moon_elong);
  double ux = a_sin(th), uy = -a_cos(th);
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
      int X0 = cx + x, Y0 = cy + y;
      if (inside(X0, Y0)) gfx_pixel(MAP_X + X0, g_map_y + Y0, greys[g]);
    }
  }
}

void map_draw(const AstroState *a, bool have_loc, double lat, double lon) {
  gfx_clip(MAP_X, g_map_y, MAP_X + MAP_W - 1, g_map_y + MAP_H - 1);
  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++) gfx_pixel(MAP_X + x, g_map_y + y, s_cache[y * MAP_W + x]);

  // crosshair
  if (have_loc) {
    int cx, cy;
    map_fwd(lon, lat, &cx, &cy);
    for (int x = 0; x < MAP_W; x++)
      if (keep(abs(x - cx)) && inside(x, cy)) gfx_pixel(MAP_X + x, g_map_y + cy, C_WHITE);
    for (int y = 0; y < MAP_H; y++) {
      int x = s_opt.proj ? rob_x(y, lon) : cx;
      int r = abs(y - cy);
      int dx = abs(x - cx);
      if (dx > r) r = dx;
      if (keep(r) && inside(x, y)) gfx_pixel(MAP_X + x, g_map_y + y, C_WHITE);
    }
  }

  // sun, wrapping across the map edge
  int sx, sy;
  map_fwd(a->sun_lon, a->sun_dec, &sx, &sy);
  int sw = gfx_icon_w(IC_SUNMARK) / 2;
  if (!s_opt.proj) {
    for (int o = -MAP_W; o <= MAP_W; o += MAP_W) gfx_icon(IC_SUNMARK, MAP_X + sx + o - sw, g_map_y + sy - sw);
  } else {
    gfx_icon(IC_SUNMARK, MAP_X + sx - sw, g_map_y + sy - sw);
  }
  int mx, my;
  map_fwd(a->moon_lon, a->moon_dec, &mx, &my);
  if (!s_opt.proj) {
    for (int o = -MAP_W; o <= MAP_W; o += MAP_W) moon_draw(mx + o, my, a);
  } else {
    moon_draw(mx, my, a);
  }

  // border and corners
  if (s_opt.rounded) {
    static const uint8_t cut[3] = {3, 1, 1};   // pixels cut from each corner row
    for (int j = 0; j < 3; j++)
      for (int i = 0; i < cut[j]; i++) {
        gfx_pixel(MAP_X + i, g_map_y + j, C_BLACK);
        gfx_pixel(MAP_X + MAP_W - 1 - i, g_map_y + j, C_BLACK);
        gfx_pixel(MAP_X + i, g_map_y + MAP_H - 1 - j, C_BLACK);
        gfx_pixel(MAP_X + MAP_W - 1 - i, g_map_y + MAP_H - 1 - j, C_BLACK);
      }
  }
  if (s_opt.border && !s_opt.proj) {
    uint8_t c = s_opt.border == 1 ? C_WHITE : C_LGREY;
    int x0 = MAP_X, y0 = g_map_y, x1 = MAP_X + MAP_W - 1, y1 = g_map_y + MAP_H - 1;
    int k = s_opt.rounded ? 2 : 0;
    gfx_hline(x0 + k, x1 - k, y0, c); gfx_hline(x0 + k, x1 - k, y1, c);
    gfx_vline(x0, y0 + k, y1 - k, c); gfx_vline(x1, y0 + k, y1 - k, c);
    if (k) {
      gfx_pixel(x0 + 1, y0 + 1, c); gfx_pixel(x1 - 1, y0 + 1, c);
      gfx_pixel(x0 + 1, y1 - 1, c); gfx_pixel(x1 - 1, y1 - 1, c);
    }
  }
  gfx_noclip();
}
