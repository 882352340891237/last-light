// Works out the colour of each pixel of the small map.
#include "map_shading.h"
#include "gen_layout.h"
#include "gfx.h"
#include "map_file.h"
#include "map_projection.h"
#include "map_seasons.h"
#include "numbers.h"
#include "settings.h"

static MapOptions s_options;
static uint8_t s_colours[MOST_PIXELS];  // without clouds; the top two bits are a CLOUD_ colour
static uint8_t s_is_inside[BITMAP_BYTES];

int map_rows(void) { return s_options.has_antarctica ? MOST_ROWS : MAP_H; }

bool is_on_map(int x, int y) {
  return x >= 0 && y >= 0 && x < MAP_W && y < map_rows() && get_bit(s_is_inside, y * MAP_W + x);
}

static bool is_robinson(void) { return s_options.projection == MAP_ROBINSON; }

// ---- Options

static int s_seasons_day = -1;  // the day of the year that map_seasons.c last worked out

// colours.bin, made by tools/gen_assets.py: a table for each night darkness, with a part for each map style, and in
// that a colour for each surface, height, slope and light.
static uint8_t s_colour_table[COLOUR_TABLE];
static int s_loaded_night = -1;

void map_shading_set_options(const MapOptions *options) {
  if (options->projection != s_options.projection || options->has_antarctica != s_options.has_antarctica) s_seasons_day = -1;
  s_options = *options;
  if (s_loaded_night == options->night) return;
  s_loaded_night = options->night;
  ResHandle file = resource_get_handle(RESOURCE_ID_COLOURS);
  resource_load_byte_range(file, s_loaded_night * COLOUR_TABLE, s_colour_table, COLOUR_TABLE);
}

// ---- The light

enum { LIGHT_DAY, LIGHT_CIVIL_TWILIGHT, LIGHT_NAUTICAL_TWILIGHT, LIGHT_ASTRONOMICAL_TWILIGHT, LIGHT_NIGHT, LIGHTS };

// Sines of the sun's altitude, x TRIG_MAX_RATIO.
#define SIN_SUNSET (-953)          // -0.833 degrees
#define SIN_CIVIL_DUSK (-6850)     // -6
#define SIN_MID_TWILIGHT (-10252)  // -9
#define SIN_NAUTICAL_DUSK (-13626)      // -12
#define SIN_ASTRONOMICAL_DUSK (-20252)  // -18

static int light_at(int32_t sin_altitude) {
  if (sin_altitude >= SIN_SUNSET) return LIGHT_DAY;
  if (sin_altitude >= SIN_CIVIL_DUSK) return LIGHT_CIVIL_TWILIGHT;
  if (sin_altitude >= SIN_NAUTICAL_DUSK) return LIGHT_NAUTICAL_TWILIGHT;
  return sin_altitude >= SIN_ASTRONOMICAL_DUSK ? LIGHT_ASTRONOMICAL_TWILIGHT : LIGHT_NIGHT;
}

// The sun from one row of the map: the parts of the usual formulas that are the same all along a row.
typedef struct {
  int32_t sun_longitude_e4, cos_dec;
  int32_t sin_lat_sin_dec, cos_lat_cos_dec, cos_lat_sin_dec, sin_lat_cos_dec;
} RowSun;

static RowSun sun_from_row(const AstroState *astro, int y) {
  int32_t declination = trig_angle(astro->sun_latitude * 10000), latitude = trig_angle(row_latitude_e4(is_robinson(), y));
  int32_t sin_dec = sin_lookup(declination), cos_dec = cos_lookup(declination);
  int32_t sin_lat = sin_lookup(latitude), cos_lat = cos_lookup(latitude);
  return (RowSun){
      .sun_longitude_e4 = astro->sun_longitude * 10000,
      .cos_dec = cos_dec,
      .sin_lat_sin_dec = multiply_q16(sin_lat, sin_dec),
      .cos_lat_cos_dec = multiply_q16(cos_lat, cos_dec),
      .cos_lat_sin_dec = multiply_q16(cos_lat, sin_dec),
      .sin_lat_cos_dec = multiply_q16(sin_lat, cos_dec),
  };
}

// ---- The land

enum { SLOPE_FLAT, SLOPE_SHADED, SLOPE_LIT, SLOPES };
enum { HEIGHTS = 3 };
enum { SURFACE_SEA, SURFACE_LAND, SURFACE_SNOW };
// The atlas style has a colour for each kind of land too.
enum { ATLAS_DEEP_SEA, ATLAS_SHALLOW_SEA, ATLAS_FIRST_LAND, ATLAS_SNOW = 6 };

// Which way a hillside faces, compared with where the sun is.
static int slope_light(const RowSun *sun, int32_t hour_angle, int32_t sin_altitude, int slope_east, int slope_north) {
  enum { LEAST_PERCENT = 35 };  // less than this much towards or away from the sun counts as flat
  int32_t sun_east = -multiply_q16(sun->cos_dec, sin_lookup(hour_angle));
  int32_t sun_north = sun->cos_lat_sin_dec - multiply_q16(sun->sin_lat_cos_dec, cos_lookup(hour_angle));
  int64_t towards_sun = -((int64_t)slope_east * sun_east + (int64_t)slope_north * sun_north);
  // from a quarter of the way up: with a low sun nearly every slope would count
  int64_t limit = (int64_t)LEAST_PERCENT * MAX(sin_altitude, TRIG_MAX_RATIO / 4) * GRAD_SCALE / 100;
  return towards_sun < -limit ? SLOPE_SHADED : towards_sun > limit ? SLOPE_LIT : SLOPE_FLAT;
}

// Changes of a colour rather than colours, so that they work in every map style and light.

static uint8_t rgb(int red, int green, int blue) { return 0xC0 | red << 4 | green << 2 | blue; }

static uint8_t dry_colour(uint8_t colour) {  // green to khaki
  int red = colour >> 4 & 3, green = colour >> 2 & 3, blue = colour & 3;
  return rgb(MAX(red, green), green, MAX(blue - 1, 0));
}

static uint8_t autumn_colour(uint8_t colour) {  // olive brown, as from space, and not red
  int green = colour >> 2 & 3;
  return rgb(MAX(green, 1), green, 0);
}

static uint8_t ice_colour(uint8_t colour) {  // bluer than snow, to tell the two apart
  int red = colour >> 4 & 3, green = colour >> 2 & 3, blue = colour & 3;
  if (blue < 3 && blue >= red) blue++;
  if (red > 0 && red >= green) red--;
  return rgb(red, green, blue);
}

static const uint8_t *style_colours(void) {
  enum { PLAIN_SIZE = 3 * HEIGHTS * SLOPES * LIGHTS, ATLAS_SIZE = (ATLAS_SNOW + 1) * HEIGHTS * SLOPES * LIGHTS };
  switch (s_options.style) {
  case MAP_STYLE_NO_COLOUR: return s_colour_table + PLAIN_SIZE;
  case MAP_STYLE_ATLAS: return s_colour_table + 2 * PLAIN_SIZE;
  case MAP_STYLE_HEIGHTS: return s_colour_table + 2 * PLAIN_SIZE + ATLAS_SIZE;
  default: return s_colour_table;
  }
}

static bool shows_snow(int pixel, uint8_t flags) {
  enum { TREES_SHOWING = 72 };  // of 256: in snowy forest some trees show through, as seen from space
  if (!s_options.snow) return false;
  if (pixel_cover(flags) == COVER_ICE) return true;
  if (!pixel_has_snow(pixel)) return false;
  return pixel_cover(flags) != COVER_FOREST || pixel_hash(pixel, SALT_TREES) >= TREES_SHOWING;
}

static uint8_t ground_colour(int pixel, uint8_t flags, int light, int slope) {
  bool is_land = flags & MAP_PIXEL_LAND, has_colours = s_options.style != MAP_STYLE_NO_COLOUR;
  bool is_off_season = s_options.seasons && has_colours && pixel_is_off_season(pixel);
  bool is_snow = is_land ? shows_snow(pixel, flags) : is_off_season;  // sea ice starts from the colour of snow
  int height = is_land && s_options.relief ? pixel_height(flags) : 0, cover = pixel_cover(flags), surface;
  if (cover == COVER_ICE) cover = COVER_TUNDRA;  // without snow, as on the Robinson map
  if (s_options.style == MAP_STYLE_ATLAS) {
    bool is_water = !is_land || cover == COVER_LAKE;
    if (is_snow)
      surface = ATLAS_SNOW;
    else if (is_water) {
      surface = is_land || cover ? ATLAS_SHALLOW_SEA : ATLAS_DEEP_SEA;
      height = slope = 0;
    } else {
      surface = ATLAS_FIRST_LAND + cover;
    }
  } else if (has_colours) {
    surface = is_snow ? SURFACE_SNOW : is_land ? SURFACE_LAND : SURFACE_SEA;
  } else {
    surface = is_land ? SURFACE_LAND : SURFACE_SEA;
    height = slope = 0;
  }
  uint8_t colour = style_colours()[((surface * HEIGHTS + height) * SLOPES + slope) * LIGHTS + light];
  if (!is_off_season) return colour;
  if (!is_land) return ice_colour(colour);
  if (is_snow || light > LIGHT_NAUTICAL_TWILIGHT) return colour;
  return cover == COVER_FOREST ? autumn_colour(colour) : dry_colour(colour);
}

// ---- Clouds
// The phone sends how cloudy it is, 0 to 255, in cells of 10 degrees. The first is centred on 75 north, 175 west.

#define CLOUD_COLUMNS 36
#define CLOUD_ROWS 14
static uint8_t s_clouds[CLOUD_ROWS][CLOUD_COLUMNS];
static bool s_has_clouds;

bool map_shading_receive_clouds(const uint8_t *cells, int count) {
  if (count != sizeof s_clouds) return false;
  memcpy(s_clouds, cells, sizeof s_clouds);
  s_has_clouds = true;
  return true;
}

// The clouds along a parallel: blended from the rows of cells above and below it, x16.
static void blend_cloud_rows(int32_t latitude_e4, int *parallel) {
  int32_t down_x16 = MIN(MAX((750000 - latitude_e4) * 16 / 100000, 0), (CLOUD_ROWS - 1) * 16);
  int row = MIN(down_x16 >> 4, CLOUD_ROWS - 2), lower = down_x16 - row * 16;
  for (int i = 0; i < CLOUD_COLUMNS; i++) parallel[i] = s_clouds[row][i] * (16 - lower) + s_clouds[row + 1][i] * lower;
}

static int cloudiness(const int *parallel, int32_t longitude_e4) {  // blended from the cells either side
  int32_t across_x16 = (longitude_e4 + 1750000) * 16 / 100000;
  int column = across_x16 >> 4, right = across_x16 & 15;
  return (parallel[(column + CLOUD_COLUMNS) % CLOUD_COLUMNS] * (16 - right) + parallel[(column + 1) % CLOUD_COLUMNS] * right) >> 8;
}

// How much of the cloud's colour goes over the map: 0 none, 1 a third, 2 two thirds. x and y are pixels of the screen.
static int cloud_strength(int cloudiness, int x, int y) {
  enum { CLOUDS_DITHERED, CLOUDS_LIGHT_VEIL, CLOUDS_CHECKERED, CLOUDS_SOFT };
  static const uint8_t DITHER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  int dither = DITHER[y & 3][x & 3] * 8, strength;
  switch (s_options.cloud_style) {
  case CLOUDS_LIGHT_VEIL: return cloudiness > 140 ? 1 : 0;
  case CLOUDS_CHECKERED: return cloudiness > 110 && (x + y) & 1 ? (cloudiness > 220 ? 2 : 1) : 0;
  case CLOUDS_SOFT: return cloudiness > 230 ? 2 : (cloudiness - 100) * 2 + dither > 200 ? 1 : 0;
  default:
    strength = (cloudiness - 110) * 3 + dither;
    return strength < 128 ? 0 : strength < 300 ? 1 : 2;
  }
}

// The colour of clouds in each light. It's in the two bits of a colour that say how opaque it is, which is always fully,
// so CLOUD_NONE leaves the colour as it is.
enum { CLOUD_BY_DAY, CLOUD_IN_TWILIGHT, CLOUD_AT_NIGHT, CLOUD_NONE, CLOUD_SHIFT = 6 };

static uint8_t with_cloud_colour(uint8_t colour, int light) {
  int cloud = light <= LIGHT_CIVIL_TWILIGHT ? CLOUD_BY_DAY : light < LIGHT_NIGHT ? CLOUD_IN_TWILIGHT : CLOUD_AT_NIGHT;
  return (colour & ~(CLOUD_NONE << CLOUD_SHIFT)) | cloud << CLOUD_SHIFT;
}

static const uint8_t *s_row_colours = s_colours;
static uint8_t s_row_cloudiness[MAP_W];

void map_prepare_row(int y) {
  s_row_colours = s_colours + y * MAP_W;
  if (!s_options.clouds) return;
  int parallel[CLOUD_COLUMNS];
  blend_cloud_rows(row_latitude_e4(is_robinson(), y), parallel);
  for (int x = 0; x < MAP_W; x++) {
    if (s_row_colours[x] >> CLOUD_SHIFT == CLOUD_NONE) continue;
    s_row_cloudiness[x] = cloudiness(parallel, pixel_longitude_e4(is_robinson(), x, y));
  }
}

uint8_t map_pixel_colour(int x, int screen_x, int screen_y) {
  static const uint8_t CLOUD_COLOURS[] = {WHITE, LIGHT_GREY, DARK_GREY};
  uint8_t colour = s_row_colours[x], cloud = colour >> CLOUD_SHIFT;
  if (cloud == CLOUD_NONE) return colour;
  colour |= CLOUD_NONE << CLOUD_SHIFT;
  int strength = cloud_strength(s_row_cloudiness[x], screen_x, screen_y);
  return strength ? gfx_blend(colour, CLOUD_COLOURS[cloud], strength) : colour;
}

// ---- The twilight line
// Halfway through twilight. A pixel is on it when the one to its left or above is on the other side of it.

enum { SIDE_DAY, SIDE_NIGHT, SIDE_NONE };

static bool is_other_side(uint8_t side, uint8_t neighbour) { return neighbour != SIDE_NONE && neighbour != side; }

// ---- All of it

#ifdef SETTINGS_PREVIEW
int g_preview_day_of_year = -1;  // the preview on the settings page has a sample time of its own, but today's snow
#endif

static void update_seasons(ResHandle map_file, time_t now) {
  int day_of_year = localtime(&now)->tm_yday;
#ifdef SETTINGS_PREVIEW
  if (g_preview_day_of_year >= 0) day_of_year = g_preview_day_of_year;
#endif
  if ((!s_options.snow && !s_options.seasons) || day_of_year == s_seasons_day) return;
  map_seasons_update(map_file, map_rows(), day_of_year);
  s_seasons_day = day_of_year;
}

// The slopes are in the order of the pixels, so this takes the row's from slopes_at, and moves it on to the next row's.
static void read_row(ResHandle file, int y, size_t *slopes_at, uint8_t *flags, MapSlope *slopes) {
  resource_load_byte_range(file, sizeof(MapFileHeader) + y * MAP_W, flags, MAP_W);
  int count = 0;
  for (int x = 0; x < MAP_W; x++) count += (flags[x] & MAP_PIXEL_HAS_SLOPE) != 0;
  if (count) resource_load_byte_range(file, *slopes_at, (uint8_t *)slopes, count * sizeof *slopes);
  *slopes_at += count * sizeof *slopes;
}

void map_shading_update(time_t now, const AstroState *astro) {
  ResHandle file = resource_get_handle(is_robinson() ? RESOURCE_ID_MAP_RB : RESOURCE_ID_MAP_EQ);
  update_seasons(file, now);
  uint8_t line_colour = s_options.style == MAP_STYLE_NO_COLOUR ? WHITE : PALE_YELLOW;
  uint8_t row_flags[MAP_W], sides_above[MAP_W];
  MapSlope row_slopes[MAP_W];
  MapFileHeader header;
  resource_load_byte_range(file, 0, (uint8_t *)&header, sizeof header);
  size_t slopes_at = map_slopes_at(&header);
  memset(sides_above, SIDE_NONE, sizeof sides_above);
  for (int y = 0; y < map_rows(); y++) {
    read_row(file, y, &slopes_at, row_flags, row_slopes);
    const MapSlope *next_slope = row_slopes;
    RowSun sun = sun_from_row(astro, y);
    uint8_t side_left = SIDE_NONE;
    for (int x = 0; x < MAP_W; x++) {
      int pixel = y * MAP_W + x;
      uint8_t flags = row_flags[x];
      const MapSlope *ground = flags & MAP_PIXEL_HAS_SLOPE ? next_slope++ : NULL;
      bool is_inside = flags & MAP_PIXEL_INSIDE;
      set_bit(s_is_inside, pixel, is_inside);
      if (!is_inside) {
        s_colours[pixel] = BLACK;
        sides_above[x] = side_left = SIDE_NONE;
        continue;
      }
      int32_t hour_angle = trig_angle(pixel_longitude_e4(is_robinson(), x, y) - sun.sun_longitude_e4);
      int32_t sin_altitude = sun.sin_lat_sin_dec + multiply_q16(sun.cos_lat_cos_dec, cos_lookup(hour_angle));
      int light = light_at(sin_altitude), slope = SLOPE_FLAT;
      if (ground && s_options.relief == 2 && sin_altitude > 0) {
        slope = slope_light(&sun, hour_angle, sin_altitude, ground->east, ground->north);
      }
      uint8_t colour = ground_colour(pixel, flags, light, slope);
      if (s_options.clouds && s_has_clouds) colour = with_cloud_colour(colour, light);
      uint8_t side = sin_altitude < SIN_MID_TWILIGHT ? SIDE_NIGHT : SIDE_DAY;
      bool is_on_line = is_other_side(side, side_left) || is_other_side(side, sides_above[x]);
      s_colours[pixel] = s_options.twilight_line && is_on_line ? line_colour : colour;
      sides_above[x] = side_left = side;
    }
  }
}
