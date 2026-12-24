// The world map. map_update() works out, for every map pixel, the sun's altitude and sorts it into day,
// three twilight bands and night, then caches a colour index per pixel (s_cache). It runs every few
// minutes, not every frame. map_draw() turns the cache into colours with the look-up table from
// colours.bin (map look, night darkness, relief, snow) and adds clouds, city lights, the sun, the moon
// and your location. Land, height tint, hillshade gradients and monthly snow come pre-baked in
// map_eq.bin / map_rb.bin (flat / Robinson) from tools/gen_assets.py.

#include "map.h"
#include "gfx.h"
#include "gen_layout.h"

int g_map_y = MAP_Y;  // top of the map on screen; the layout setting moves it

// map_*.bin: u16 w, u16 h, u16 nsnow; flags[w*h]; ge[w*h]; gn[w*h]; nsnow x (u16 idx, u8 frac[12])
#define NPIX (MAP_W * MAP_H)
#define HDR 6
#define F_LAND 1
#define F_TINT 6
#define F_HS 8
#define F_INSIDE 16

static uint8_t s_cache[NPIX];
static int s_sx0 = 0, s_sw = MAP_W;  // columns shown by the scaled map (see map_draw_scaled_crop)
static uint8_t s_snow[(NPIX + 7) / 8];
static uint8_t
    s_season[(NPIX + 7) / 8];  // off season today: sea ice at sea, brown if open land, autumn colours if forest
static uint8_t s_inside[(NPIX + 7) / 8];
static int s_snow_doy = -1;
#ifdef SETTINGS_PREVIEW
int g_preview_doy = -1;  // set by the settings page, so its sample moment (22 Dec) shows today's snow and seasons
#endif
static uint8_t s_colours[COLOUR_TABLE];
static uint8_t s_city_on[(260 + 7) / 8];  // city lights switched on (see city_switch)
static uint8_t s_cloud[CLOUD_W * CLOUD_H];
static bool s_have_cloud;
int g_cloud_style;  // look of the cloud veil, from the Cloud look setting
static uint8_t s_cities[3 * 260];
static int s_ncities = -1;
static uint8_t s_loaded_dark = 255;
static MapOptions s_opt;

static void load_colours(void) {
  if (s_opt.dark == s_loaded_dark) return;
  resource_load_byte_range(
      resource_get_handle(RESOURCE_ID_COLOURS), s_opt.dark * COLOUR_TABLE, s_colours, COLOUR_TABLE);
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

int g_sun_sx = -1000, g_sun_sy;

void map_init(void) { load_colours(); }

void map_set_options(const MapOptions *o) {
  if (o->proj != s_opt.proj || o->snow != s_opt.snow || o->seasons != s_opt.seasons) {
    s_snow_doy = -1;
    s_ncities = -1;
  }
  s_opt = *o;
  if (s_opt.dark > 5) s_opt.dark = 1;
  load_colours();
}

static ResHandle map_res(void) { return resource_get_handle(s_opt.proj ? RESOURCE_ID_MAP_RB : RESOURCE_ID_MAP_EQ); }

#ifndef ICE_STYLE
#define ICE_STYLE 1  // sea ice: 0 white like the snow, 1 pale blue (picked 24 Dec)
#endif
// Off-season land, as a change of the colour the map look gave it, so it works in every look.
// Dry grass and fields turn from green towards khaki; turning forest towards orange-brown.
static uint8_t dry_tint(uint8_t c) {
  int r = (c >> 4) & 3, g = (c >> 2) & 3, b = c & 3;
  if (g > r) r = g;  // green -> khaki
  if (b > 0) b--;
  return 0xC0 | (r << 4) | (g << 2) | b;
}
static uint8_t autumn_tint(uint8_t c) {  // olive-brown, as turning forest looks from space (not red)
  int g = (c >> 2) & 3;
  return 0xC0 | ((g ? g : 1) << 4) | (g << 2);
}
#if ICE_STYLE == 1
static uint8_t ice_tint(uint8_t c) {  // the snow's colour for this light, moved towards blue
  int r = (c >> 4) & 3, g = (c >> 2) & 3, b = c & 3;
  if (b < 3 && b >= r) b++;
  if (r > 0 && r >= g) r--;
  return 0xC0 | (r << 4) | (g << 2) | b;
}
#endif
// A fixed pseudo-random byte per pixel. Each use gets its own salt, so the snow edge, the
// turning date and the scattered trees don't line up with each other.
static uint8_t pixel_hash(int idx, int salt) {
  uint32_t x = (uint32_t)(idx * 2 + salt) * 2654435761u;
  x ^= x >> 15;
  x *= 2246822519u;
  return x >> 24;
}

// Season pixels with few turned neighbours are dropped by chance, so a turned area fades into
// its surroundings instead of ending in a hard line. Works row by row on copies of the
// unchanged rows above and here, so no full-size copy of the bitmap is needed.
static bool season_bit(int idx) { return s_season[idx >> 3] & (1 << (idx & 7)); }
static void thin_season_edges(void) {
  static uint8_t prev[MAP_W], cur[MAP_W];
  for (int x = 0; x < MAP_W; x++) cur[x] = season_bit(x);
  for (int y = 0; y < MAP_H; y++) {
    if (y > 0) memcpy(prev, cur, MAP_W);
    for (int x = 0; x < MAP_W; x++) cur[x] = season_bit(y * MAP_W + x);
    for (int x = 0; x < MAP_W; x++) {
      if (!cur[x]) continue;
      int count = 0;
      for (int dx = -1; dx <= 1; dx++) {
        int xx = x + dx;
        if (xx < 0 || xx >= MAP_W) continue;
        if (y > 0 && prev[xx]) count++;
        if (dx && cur[xx]) count++;
        if (y + 1 < MAP_H && season_bit((y + 1) * MAP_W + xx)) count++;
      }
      int idx = y * MAP_W + x;
      if ((pixel_hash(idx, 3) & 7) > count)
        s_season[idx >> 3] &= ~(1 << (idx & 7));  // all 8 neighbours turned: always kept
    }
  }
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
  if (x256 < 0) {
    mi = 11;
    f = (x256 + 256) & 255;
  }
  int m0 = ((mi % 12) + 12) % 12, m1 = (m0 + 1) % 12;
  uint8_t buf[14 * 32];
  size_t base = HDR + 3 * NPIX;
  for (int i = 0; i < n; i += 32) {
    int k = n - i < 32 ? n - i : 32;
    resource_load_byte_range(h, base + i * 14, buf, k * 14);
    for (int j = 0; j < k; j++) {
      uint8_t *e = &buf[j * 14];
      int idx = e[0] | (e[1] << 8);
      int v = e[2 + m0] * (256 - f) + e[2 + m1] * f;  // sub-samples x 256, out of 16 x 256
      // About half the pixel must be snowy (35% showed far more white than satellite pictures).
      // Each pixel has its own threshold between 35% and 65%, so the snow line is ragged like the
      // real one and moves a little each day instead of jumping when one month gives way to the next.
      int threshold = 35 + pixel_hash(idx, 1) * 31 / 256;
      if (v * 100 >= threshold * 16 * 256) s_snow[idx >> 3] |= 1 << (idx & 7);
    }
  }
  // the seasons list after the snow: u16 n, then n x (u16 pixel, u16 months), month bits from January
  memset(s_season, 0, sizeof(s_season));
  size_t sb = base + (size_t)n * 14;
  uint8_t nb[2];
  if (resource_size(h) >= sb + 2) {
    resource_load_byte_range(h, sb, nb, 2);
    int ns = nb[0] | (nb[1] << 8);
    for (int i = 0; i < ns; i += 32) {
      int k = ns - i < 32 ? ns - i : 32;
      resource_load_byte_range(h, sb + 2 + i * 4, buf, k * 4);
      for (int j = 0; j < k; j++) {
        uint8_t *e = &buf[j * 4];
        int idx = e[0] | (e[1] << 8), bits = e[2] | (e[3] << 8);
        // Each pixel turns on its own day: the share of the two nearest months that are off season,
        // compared with the pixel's fixed random level. Leaves, dry grass and sea ice change over weeks.
        int weight = ((bits >> m0) & 1) * (256 - f) + ((bits >> m1) & 1) * f;
        if (weight > pixel_hash(idx, 2)) s_season[idx >> 3] |= 1 << (idx & 7);
      }
    }
  }
  thin_season_edges();
  s_snow_doy = doy;
}

static int32_t ang_e4(int32_t deg_e4) {  // degrees x 1e4 -> Pebble angle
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
#define T_MID (-10252)  // sin(-9 deg): middle of twilight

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

// City lights come on one by one through dusk and go off the same way at dawn: each city has its own fixed
// switch point, the sun between 3 and 9 degrees below the horizon (from its index, so nothing flickers),
// and the big ones come on about a degree earlier. Far north in midsummer that means lights at midnight.
static void load_cities(void);
static void city_switch(int32_t sd, int32_t cd, int32_t slon_e4) {
  if (s_ncities < 0) load_cities();
  for (int k = 0; k < s_ncities; k++) {
    int x = s_cities[3 * k], y = s_cities[3 * k + 1];
    bool on = false;
    if (x < MAP_W && y < MAP_H) {
      int32_t al = ang_e4(row_lat_e4(y));
      int32_t up = (int32_t)(((int64_t)sin_lookup(al) * sd) >> 16) +
                   (int32_t)(((int64_t)(((int64_t)cos_lookup(al) * cd) >> 16) *
                              cos_lookup(ang_e4(pix_lon_e4(x, y) - slon_e4))) >>
                             16);
      int d10 = -30 - (k * 37) % 61 + (s_cities[3 * k + 2] ? 10 : 0);  // switch point, tenths of a degree
      on = up < d10 * 1144 / 10;  // sin(d) x 65536, about d x 1144 for small d
    }
    if (on)
      s_city_on[k >> 3] |= 1 << (k & 7);
    else
      s_city_on[k >> 3] &= ~(1 << (k & 7));
  }
}

void map_update(time_t now, const AstroState *a) {
  struct tm *lt = localtime(&now);
  int doy = lt->tm_yday;
#ifdef SETTINGS_PREVIEW
  if (g_preview_doy >= 0 && g_preview_doy < 366) doy = g_preview_doy;
#endif
  if ((s_opt.snow || s_opt.seasons) && doy != s_snow_doy) build_snow(doy);
  ResHandle h = map_res();
  int32_t ad = ang_e4((int32_t)(a->sun_dec * 10000));
  int32_t sd = sin_lookup(ad), cd = cos_lookup(ad);
  int32_t slon_e4 = (int32_t)(a->sun_lon * 10000);
  const uint8_t *lut = s_colours + (s_opt.style == 3 ? 585 : s_opt.style == 2 ? 270 : s_opt.style ? 135 : 0);
  bool atlas = s_opt.style == 2, clouds = s_opt.clouds && s_have_cloud;
  static const uint8_t bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  uint8_t fl[MAP_W];
  int8_t ge[MAP_W], gn[MAP_W];
  static uint8_t above[MAP_W];  // side of the twilight line in the previous row: 0 day, 1 night, 2 none
  uint8_t line_c = s_opt.style == 1 ? WHITE : PALE_YELLOW;  // the day/night line: pale yellow on the colour maps
  for (int y = 0; y < MAP_H; y++) {
    resource_load_byte_range(h, HDR + y * MAP_W, fl, MAP_W);
    resource_load_byte_range(h, HDR + NPIX + y * MAP_W, (uint8_t *)ge, MAP_W);
    resource_load_byte_range(h, HDR + 2 * NPIX + y * MAP_W, (uint8_t *)gn, MAP_W);
    uint8_t left = 2;
    int32_t al = ang_e4(row_lat_e4(y));
    int32_t sl = sin_lookup(al), cl = cos_lookup(al);
    int32_t ss = (int32_t)(((int64_t)sl * sd) >> 16);  // sin(lat) sin(dec)
    int32_t cc = (int32_t)(((int64_t)cl * cd) >> 16);  // cos(lat) cos(dec)
    int32_t cs = (int32_t)(((int64_t)cl * sd) >> 16);  // cos(lat) sin(dec)
    int32_t sc = (int32_t)(((int64_t)sl * cd) >> 16);  // sin(lat) cos(dec)
    for (int x = 0; x < MAP_W; x++) {
      int i = y * MAP_W + x;
      uint8_t f = fl[x];
      if (!(f & F_INSIDE)) {
        s_cache[i] = BLACK;
        s_inside[i >> 3] &= ~(1 << (i & 7));
        above[x] = 2;
        left = 2;
        continue;
      }
      s_inside[i >> 3] |= 1 << (i & 7);
      int32_t hang = ang_e4(pix_lon_e4(x, y) - slon_e4);
      int32_t ch = cos_lookup(hang), sh = sin_lookup(hang);
      int32_t up = ss + (int32_t)(((int64_t)cc * ch) >> 16);
      int band = up >= T_DAY ? 0 : up >= T_CIV ? 1 : up >= T_NAU ? 2 : up >= T_AST ? 3 : 4;
      int surf = 0, tuple_int = 0, shade = 0;
      if (f & F_LAND) {
        surf = (s_opt.snow && (s_snow[i >> 3] & (1 << (i & 7)))) ? 2 : 1;
        if (surf == 2 && (f >> 5) == 1 && pixel_hash(i, 4) < 72)
          surf = 1;  // snowy forest: about 1 in 4 trees show through, as seen from space
        if (s_opt.relief) tuple_int = (f & F_TINT) >> 1;
        if (s_opt.relief == 2 && (f & F_HS) && up > 0) {
          // sun direction: east = -cos(dec) sin(H), north = cos(lat) sin(dec) - sin(lat) cos(dec) cos(H)
          int32_t E = -(int32_t)(((int64_t)cd * sh) >> 16);
          int32_t N = cs - (int32_t)(((int64_t)sc * ch) >> 16);
          int64_t S = -((int64_t)ge[x] * E + (int64_t)gn[x] * N);  // Q16 x GRAD_SCALE
          int64_t T = (int64_t)35 * (up > 16384 ? up : 16384) * GRAD_SCALE / 100;
          if (S < -T)
            shade = 1;
          else if (S > T)
            shade = 2;
        }
      }
      bool off = (f & F_LAND) && surf == 1 && s_opt.seasons && s_opt.style != 1 && (s_season[i >> 3] & (1 << (i & 7)));
      bool ice = !(f & F_LAND) && s_opt.seasons && s_opt.style != 1 &&
                 (s_season[i >> 3] & (1 << (i & 7)));  // a sea pixel in its off season is frozen
      if (ice) surf = 2;
      if (atlas) {  // surfaces: 0 deep sea, 1 shelf (and lakes), 2 grass, 3 forest, 4 arid, 5 tundra, 6 snow
        int cls = f >> 5;
        surf = surf == 2 ? 6 : surf == 1 ? (cls == 4 ? 1 : 2 + cls) : (cls & 1);
        if (surf == 1 || surf == 0) {
          tuple_int = 0;
          shade = 0;
        }
      }
      if (s_opt.style == 1 && surf) {
        surf = 1;
        tuple_int = 0;
        shade = 0;
      }  // no colour: plain land, no snow or mountains
      s_cache[i] = lut[(((surf * 3 + tuple_int) * 3 + shade) * 5) + band];
      if (off && band <= 2)
        s_cache[i] = (f >> 5) == 1 ? autumn_tint(s_cache[i])
                                   : dry_tint(s_cache[i]);  // by day and in twilight only, away from the city lights
#if ICE_STYLE == 1
      if (ice) s_cache[i] = ice_tint(s_cache[i]);  // a pale blue, told apart from the snow on land
#endif
      if (clouds) {
        // bilinear cloud fraction at this pixel, then a dithered veil: white by day, grey in twilight and night
        int32_t lon = pix_lon_e4(x, y), lat = row_lat_e4(y);
        int32_t fx = (lon + 1750000) * 16 / 100000, fy = (750000 - lat) * 16 / 100000;  // cell units x16
        int cx0 = fx >> 4, cy0 = fy >> 4, ax = fx & 15, ay = fy & 15;
        if (fy < 0) {
          cy0 = 0;
          ay = 0;
        }
        if (cy0 >= CLOUD_H - 1) {
          cy0 = CLOUD_H - 2;
          ay = 16;
        }
        int c00 = s_cloud[cy0 * CLOUD_W + ((cx0 % CLOUD_W) + CLOUD_W) % CLOUD_W];
        int c10 = s_cloud[cy0 * CLOUD_W + (((cx0 + 1) % CLOUD_W) + CLOUD_W) % CLOUD_W];
        int c01 = s_cloud[(cy0 + 1) * CLOUD_W + ((cx0 % CLOUD_W) + CLOUD_W) % CLOUD_W];
        int c11 = s_cloud[(cy0 + 1) * CLOUD_W + (((cx0 + 1) % CLOUD_W) + CLOUD_W) % CLOUD_W];
        int cv = ((c00 * (16 - ax) + c10 * ax) * (16 - ay) + (c01 * (16 - ax) + c11 * ax) * ay) >> 8;
        int a;
        if (g_cloud_style == 1)
          a = cv > 140 ? 1 : 0;  // light veil, no dither
        else if (g_cloud_style == 2)
          a = (cv > 110 && ((x + y) & 1)) ? (cv > 220 ? 2 : 1) : 0;  // checkered
        else if (g_cloud_style == 3)
          a = cv > 230 ? 2 : (cv - 100) * 2 + bayer[(y & 3) * 4 + (x & 3)] * 8 > 200 ? 1 : 0;
        else {
          a = (cv - 110) * 3 + bayer[(y & 3) * 4 + (x & 3)] * 8;
          a = a < 128 ? 0 : a < 300 ? 1 : 2;
        }
        if (a) s_cache[i] = gfx_blend(s_cache[i], band <= 1 ? WHITE : band <= 3 ? LIGHT_GREY : DARK_GREY, a);
      }
      if (s_opt.line) {
        // a pixel joins the line where its side differs from the pixel to its left or above
        uint8_t side = up < T_MID;
        bool edge = (left != 2 && side != left) || (y > 0 && above[x] != 2 && side != above[x]);
        above[x] = side;
        left = side;
        if (edge) s_cache[i] = line_c;
      }
    }
  }
  city_switch(sd, cd, slon_e4);
}

// ---------------------------------------------------------------- overlay helpers
static int rob_x(int y, double lon);
static void map_fwd(double lon, double lat, int *px, int *py) {
  double cut = MAP_CUT_E6 / 1e6;
  double fy = (MAP_LATN - lat) / (MAP_LATN - MAP_LATS) * MAP_H;
  if (s_opt.proj ? (lat > ROB_LATN || lat < ROB_LATS)
                 : (lat > MAP_LATN || lat < MAP_LATS)) {  // above or below the map: no row, so only the meridian shows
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
  int32_t latitude_e4 = (int32_t)(lat * 10000);
  for (y = 0; y < MAP_H - 1; y++)
    if (ROB_LAT_E4[y + 1] < latitude_e4 && ROB_LAT_E4[y] >= latitude_e4) break;
  if (latitude_e4 > ROB_LAT_E4[0]) y = 0;
  double frac = a_fmod360(lon - cut) / 180.0 - 1;  // -1..1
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

static bool keep(int r) { return r == 5 || r == 7 || r == 8 || r >= 10; }  // dot, dash, line

// The moon's lit side faces the sun as you see them on the map: the direction from the moon marker to
// the sun marker, straight across the map as drawn. (ux, uy) is that direction in screen terms.
static void moon_dir(const AstroState *a, double *ux, double *uy) {
  int sx, sy, mx, my;
  map_fwd(a->sun_lon, a->sun_dec, &sx, &sy);
  map_fwd(a->moon_lon, a->moon_dec, &mx, &my);
  double dx = sx - mx, dy = sy - my;
  double len = a_sqrt(dx * dx + dy * dy);
  if (len < 0.5) {
    *ux = 1;
    *uy = 0;
    return;
  }
  *ux = dx / len;
  *uy = dy / len;
}

// Draw the moon (radius 3, 4 greys of anti-aliasing) centred on screen pixel (px, py).
// (mx0, my0, sw, sh) map a screen pixel back to the small map's pixel for the Robinson outline test.
static void moon_draw_at(int px, int py, const AstroState *a, int x0, int y0, int w, int h) {
  double ux, uy;
  moon_dir(a, &ux, &uy);
  double k = a_cos(a->moon_elong);
  const double r = 3.0;
  static const uint8_t greys[3] = {DARK_GREY, LIGHT_GREY, WHITE};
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
      int g = (n_lit * 4 + n_in) / (2 * n_in);  // round(n_lit / n_in * 2)
      if (g > 2) g = 2;
      int X0 = px + x, Y0 = py + y;
      if (!s_opt.proj)
        X0 = x0 + ((X0 - x0) % w + w) % w;  // the flat map wraps: a moon at one edge carries on at the other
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
    static const uint8_t round_cut[3] = {3, 1, 1}, small_cut[3] = {1, 0, 0};  // pixels cut from each corner row
    const uint8_t *cut = s_opt.small_corners ? small_cut : round_cut;
    for (int j = 0; j < 3; j++)
      for (int i = 0; i < cut[j]; i++) {
        gfx_pixel(x0 + i, y0 + j, BLACK);
        gfx_pixel(x1 - i, y0 + j, BLACK);
        gfx_pixel(x0 + i, y1 - j, BLACK);
        gfx_pixel(x1 - i, y1 - j, BLACK);
      }
  }
  if (s_opt.border && !s_opt.proj) {
    uint8_t c = s_opt.border == 1 ? WHITE : LIGHT_GREY;
    int k = s_opt.rounded ? (s_opt.small_corners ? 1 : 2) : 0;
    gfx_hline(x0 + k, x1 - k, y0, c);
    gfx_hline(x0 + k, x1 - k, y1, c);
    gfx_vline(x0, y0 + k, y1 - k, c);
    gfx_vline(x1, y0 + k, y1 - k, c);
    if (k == 2) {
      gfx_pixel(x0 + 1, y0 + 1, c);
      gfx_pixel(x1 - 1, y0 + 1, c);
      gfx_pixel(x0 + 1, y1 - 1, c);
      gfx_pixel(x1 - 1, y1 - 1, c);
    }
  }
}

// The crosshair's colour under each pixel: faded light blue over day sea, a dim blue over the sea at night,
// dark grey over dark land at night and white over land by day, so it marks your place without shouting.
static uint8_t cross_col(int i) {
  uint8_t c = s_cache[i];
  int r = (c >> 4) & 3, g = (c >> 2) & 3, b = c & 3;
  if (r == 0 && b > g) return b >= 2 ? 0xDB : 0xC6;
  return r + g + b <= 2 ? DARK_GREY : WHITE;
}

// City lights on the night side (atlas look), on the map drawn at x0, y0, w x h from columns sx0..sx0+sw.
static void city_lights(int x0, int y0, int w, int h, int sx0, int sw) {
  if (s_opt.style != 2) return;
  if (s_ncities < 0) load_cities();
  for (int k = 0; k < s_ncities; k++) {
    int x = s_cities[3 * k], y = s_cities[3 * k + 1];
    if (x < MAP_W && y < MAP_H && ((s_city_on[k >> 3] >> (k & 7)) & 1))
      gfx_pixel(
          x0 + (2 * (x - sx0) + 1) * w / (2 * sw), y0 + (2 * y + 1) * h / (2 * MAP_H),
          s_cities[3 * k + 2] ? PALE_YELLOW : ORANGE);
  }
}

void map_draw(const AstroState *a, bool known, double lat, double lon) {
  gfx_clip(MAP_X, g_map_y, MAP_X + MAP_W - 1, g_map_y + MAP_H - 1);
  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++) gfx_pixel(MAP_X + x, g_map_y + y, s_cache[y * MAP_W + x]);

  // crosshair
  if (known && s_opt.cross) {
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
    if (cy < 0 || cy >= MAP_H) {  // north or south of the map's edge: an arrow on that edge points your way
      int ex = s_opt.proj && s_opt.cross == 1 ? rob_x(cy < 0 ? 0 : MAP_H - 1, lon) : cx;
      for (int k = 0; k < 4; k++)  // tip on the edge, pointing off the map
        for (int x = ex - k; x <= ex + k; x++) {
          int y = cy < 0 ? k : MAP_H - 1 - k;
          if (x >= 0 && x < MAP_W) gfx_pixel(MAP_X + x, g_map_y + y, WHITE);
        }
    }
  }

  city_lights(MAP_X, g_map_y, MAP_W, MAP_H, 0, MAP_W);

  // sun, wrapping across the map edge
  int sx, sy;
  map_fwd(a->sun_lon, a->sun_dec, &sx, &sy);
  int sw = gfx_icon_w(IC_SUNMARK) / 2;
  if (!s_opt.proj) {
    for (int o = -MAP_W; o <= MAP_W; o += MAP_W) gfx_icon(IC_SUNMARK, MAP_X + sx + o - sw, g_map_y + sy - sw);
  } else {
    gfx_icon(IC_SUNMARK, MAP_X + sx - sw, g_map_y + sy - sw);
  }
  g_sun_sx = MAP_X + sx;
  g_sun_sy = g_map_y + sy;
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
void map_draw_scaled_crop(
    int x0, int y0, int w, int h, int sx0, int sw, const AstroState *a, bool mark, double lat, double lon) {
  s_sx0 = sx0;
  s_sw = sw;
  for (int y = 0; y < h; y++) {
    int sy = y * MAP_H / h;
    for (int x = 0; x < w; x++) gfx_pixel(x0 + x, y0 + y, s_cache[sy * MAP_W + sx0 + x * sw / w]);
  }
  city_lights(x0, y0, w, h, sx0, sw);
  gfx_clip(x0, y0, x0 + w - 1, y0 + h - 1);
  int sx, sy;
  map_fwd(a->sun_lon, a->sun_dec, &sx, &sy);
  int sun_r = gfx_icon_w(IC_SUNMARK) / 2;
  int px0 = x0 + (sx - sx0) * w / s_sw - sun_r, py0 = y0 + sy * h / MAP_H - sun_r;
  gfx_icon(IC_SUNMARK, px0, py0);
  if (!s_opt.proj) {
    gfx_icon(IC_SUNMARK, px0 - w, py0);
    gfx_icon(IC_SUNMARK, px0 + w, py0);
  }  // wraps across the edge, as on the small map
  g_sun_sx = x0 + (sx - sx0) * w / s_sw;
  g_sun_sy = y0 + sy * h / MAP_H;
  int mx, my;  // the moon too, as on the small map
  map_fwd(a->moon_lon, a->moon_dec, &mx, &my);
  if (my >= 0 && my < MAP_H) {
    int px = x0 + (2 * (mx - sx0) + 1) * w / (2 * s_sw), py = y0 + (2 * my + 1) * h / (2 * MAP_H);
    moon_draw_at(px, py, a, x0, y0, w, h);
  }
  for (int k = 0; k < g_map_npts; k++) {  // world time cities: small red pluses
    int px, py;
    map_fwd(g_map_pts[2 * k + 1] / 100.0, g_map_pts[2 * k] / 100.0, &px, &py);
    if (py < 0 || py >= MAP_H || px < 0 || px >= MAP_W) continue;
    int qx = x0 + (2 * (px - sx0) + 1) * w / (2 * s_sw), qy = y0 + (2 * py + 1) * h / (2 * MAP_H);
    gfx_pixel(qx, qy, 0xF0);
    gfx_pixel(qx - 1, qy, 0xF0);
    gfx_pixel(qx + 1, qy, 0xF0);
    gfx_pixel(qx, qy - 1, 0xF0);
    gfx_pixel(qx, qy + 1, 0xF0);  // small red plus
  }
  if (mark) {
    int cx, cy;
    map_fwd(lon, lat, &cx, &cy);
    // same dashed ends as the small map, kept inside the Robinson outline
    int mcx = cx, mcy = cy;
    cx = x0 + (2 * (cx - sx0) + 1) * w / (2 * s_sw);
    cy = y0 + (2 * cy + 1) * h / (2 * MAP_H);
    if (mcy >= 0 && mcy < MAP_H)
      for (int x = x0; x < x0 + w; x++)
        if (keep(abs(x - cx)) && inside(sx0 + (x - x0) * s_sw / w, mcy))
          gfx_pixel(x, cy, cross_col(mcy * MAP_W + sx0 + (x - x0) * s_sw / w));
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
  s_sx0 = 0;
  s_sw = MAP_W;
}
void map_draw_scaled(int x0, int y0, int w, int h, const AstroState *a, bool mark, double lat, double lon) {
  map_draw_scaled_crop(x0, y0, w, h, 0, MAP_W, a, mark, lat, lon);
}

int map_row_span(int y, int *x0) {
  int a = -1, b = -1;
  for (int x = 0; x < MAP_W; x++)
    if (inside(x, y)) {
      if (a < 0) a = x;
      b = x;
    }
  *x0 = a < 0 ? 0 : a;
  return a < 0 ? MAP_W : b - a + 1;
}
