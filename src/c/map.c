// Draws the world map: what map_shading.c worked out, with the sun, the moon and places on top.
#include "map.h"
#include "city_lights.h"
#include "gen_layout.h"
#include "gfx.h"
#include "map_projection.h"
#include "map_shading.h"
#include "message_values.h"
#include "numbers.h"
#include "settings.h"

static MapOptions s_options;

static bool is_robinson(void) { return s_options.projection == MAP_ROBINSON; }

// Where a place is on the part of the map that's in use.
static GPoint find_place(double latitude, double longitude) {
  GPoint place = place_on_map(is_robinson(), latitude, longitude);
  if (place.y >= map_rows()) place.y = NOT_ON_MAP;
  return place;
}

void map_set_options(const MapOptions *options) {
  s_options = *options;
  map_shading_set_options(options);
}

bool map_receive_clouds(DictionaryIterator *message) {
  const Tuple *tuple = message_bytes(message, MESSAGE_KEY_CLOUD_GRID);
  return tuple && map_shading_receive_clouds(tuple->value->data, tuple->length);
}

void map_update(time_t now, const AstroState *astro) {
  map_shading_update(now, astro);
  city_lights_update(is_robinson(), astro->sun_latitude * 10000, astro->sun_longitude * 10000);
}

int map_equator_width(int *first_column) {
  int left = 0, right = MAP_W - 1;
  while (left < right && !is_on_map(left, MAP_H / 2)) left++;
  while (right > left && !is_on_map(right, MAP_H / 2)) right--;
  *first_column = left;
  return right - left + 1;
}

// ---- From the small map to the screen

static GRect s_frame;
static int s_first_column, s_columns;
static int s_usual_height;  // of MAP_H rows on the screen

static int to_map_x(int x) { return s_first_column + (x - s_frame.origin.x) * s_columns / s_frame.size.w; }
static int to_map_y(int y) { return (y - s_frame.origin.y) * MAP_H / s_usual_height; }

// The middle of a small map's pixel.
static int to_screen_x(int x) {
  return s_frame.origin.x + (2 * (x - s_first_column) + 1) * s_frame.size.w / (2 * s_columns);
}
static int to_screen_y(int y) { return s_frame.origin.y + (2 * y + 1) * s_usual_height / (2 * MAP_H); }

static void draw_ground(void) {
  int prepared_row = -1;
  int right = s_frame.origin.x + s_frame.size.w, bottom = s_frame.origin.y + s_frame.size.h;
  for (int y = s_frame.origin.y; y < bottom; y++) {
    int map_y = to_map_y(y);
    if (map_y != prepared_row) map_prepare_row(prepared_row = map_y);
    for (int x = s_frame.origin.x; x < right; x++) {
      gfx_pixel(x, y, map_pixel_colour(to_map_x(x), x - s_frame.origin.x, y - s_frame.origin.y));
    }
  }
}

// ---- The sun and the moon

int g_sun_x = SUN_NOT_SHOWN, g_sun_y;

static void draw_sun(const AstroState *astro) {
  GPoint place = find_place(astro->sun_latitude, astro->sun_longitude);
  g_sun_x = to_screen_x(place.x);
  g_sun_y = to_screen_y(place.y);
  int left = g_sun_x - gfx_icon_w(IC_SUNMARK) / 2, top = g_sun_y - gfx_icon_w(IC_SUNMARK) / 2;
  gfx_icon(IC_SUNMARK, left, top);
  if (is_robinson()) return;
  gfx_icon(IC_SUNMARK, left - s_frame.size.w, top);  // over one edge of the flat map it goes on at the other
  gfx_icon(IC_SUNMARK, left + s_frame.size.w, top);
}

// Its lit side faces the sun as you see the two on the map. Each pixel takes one of three greys from 16 points in it.
static void draw_moon(const AstroState *astro) {
  enum { REACH = 4, POINTS = 4, FEWEST_POINTS = 6 };
  const double RADIUS = 3;
  static const uint8_t GREYS[] = {DARK_GREY, LIGHT_GREY, WHITE};
  GPoint sun = find_place(astro->sun_latitude, astro->sun_longitude);
  GPoint moon = find_place(astro->moon_latitude, astro->moon_longitude);
  double to_sun_x = sun.x - moon.x, to_sun_y = sun.y - moon.y;
  double distance = square_root(to_sun_x * to_sun_x + to_sun_y * to_sun_y);
  to_sun_x = distance ? to_sun_x / distance : 1;
  to_sun_y = distance ? to_sun_y / distance : 0;
  double edge = cos_degrees(astro->moon_elongation);  // where light and dark meet, from the middle towards the sun; full is -1
  for (int dy = -REACH; dy <= REACH; dy++) {
    for (int dx = -REACH; dx <= REACH; dx++) {
      int inside = 0, lit = 0;
      for (int point = 0; point < POINTS * POINTS; point++) {
        double x = (dx + (point % POINTS + 0.5) / POINTS - 0.5) / RADIUS;
        double y = (dy + (point / POINTS + 0.5) / POINTS - 0.5) / RADIUS;
        if (x * x + y * y > 1) continue;
        double towards_sun = x * to_sun_x + y * to_sun_y, across = y * to_sun_x - x * to_sun_y;
        inside++;
        if (towards_sun >= edge * square_root(1 - across * across)) lit++;
      }
      if (inside < FEWEST_POINTS) continue;
      int x = to_screen_x(moon.x) + dx, y = to_screen_y(moon.y) + dy;
      if (!is_robinson()) x = s_frame.origin.x + (x - s_frame.origin.x + s_frame.size.w) % s_frame.size.w;
      if (is_on_map(to_map_x(x), to_map_y(y))) gfx_pixel(x, y, GREYS[(lit * 4 + inside) / (2 * inside)]);
    }
  }
}

// ---- Places

static void draw_dots(const MapDot *dots, int count) {
  for (int i = 0; i < count; i++) {
    GPoint place = find_place(dots[i].latitude_e2 / 100.0, dots[i].longitude_e2 / 100.0);
    if (place.y < 0 || place.x < 0 || place.x >= MAP_W) continue;
    int x = to_screen_x(place.x), y = to_screen_y(place.y);
    gfx_hline(x - 1, x + 1, y, GColorRedARGB8);
    gfx_vline(x, y - 1, y + 1, GColorRedARGB8);
  }
}

static bool is_scaled(void) { return s_frame.size.w != MAP_W || s_frame.size.h != MAP_H; }

// The cross has a dot, a dash and then a line on each side of the middle.
static bool is_in_cross(int distance) { return distance == 5 || distance == 7 || distance == 8 || distance >= 10; }

// Something that shows on the map there without shouting.
static uint8_t cross_colour(uint8_t ground) {
  int red = ground >> 4 & 3, green = ground >> 2 & 3, blue = ground & 3;
  if (!red && blue > green) return blue >= 2 ? LIGHT_BLUE : GColorCobaltBlueARGB8;  // sea
  return red + green + blue <= 2 ? DARK_GREY : WHITE;
}

static void draw_cross_pixel(int x, int y, int map_x, int map_y) {
  if (is_on_map(map_x, map_y)) gfx_pixel(x, y, cross_colour(gfx_get(x, y)));
}

static void draw_cross(double latitude, double longitude) {
  GPoint place = find_place(latitude, longitude);
  int centre_x = to_screen_x(place.x), centre_y = to_screen_y(place.y);
  int right = s_frame.origin.x + s_frame.size.w, bottom = s_frame.origin.y + s_frame.size.h;
  bool bends = is_robinson() && s_options.cross == CROSS_ON;
  for (int x = s_frame.origin.x; x < right; x++) {
    if (is_in_cross(abs(x - centre_x))) draw_cross_pixel(x, centre_y, to_map_x(x), place.y);
  }
  for (int y = s_frame.origin.y; y < bottom; y++) {
    int map_y = to_map_y(y), map_x = bends ? meridian_x(true, map_y, longitude) : place.x, x = to_screen_x(map_x);
    if (is_in_cross(MAX(abs(y - centre_y), abs(x - centre_x)))) draw_cross_pixel(x, y, map_x, map_y);
  }
  if (is_scaled() || place.y != NOT_ON_MAP) return;
  bool is_north = latitude > 0;  // an arrow at the edge, for a place past it (only the flat map ends before the poles)
  for (int row = 0; row < 4; row++) {
    gfx_hline(centre_x - row, centre_x + row, is_north ? s_frame.origin.y + row : bottom - 1 - row, WHITE);
  }
}

// ---- The edge

static void draw_edge(void) {
  int x0 = s_frame.origin.x, y0 = s_frame.origin.y, x1 = x0 + s_frame.size.w - 1, y1 = y0 + s_frame.size.h - 1;
  if (s_options.rounded) {
    static const uint8_t ROUND[] = {3, 1, 1}, SMALL[] = {1, 0, 0};  // pixels cut from the end of each row
    const uint8_t *cut = s_options.small_corners ? SMALL : ROUND;
    for (int row = 0; row < 3; row++) {
      gfx_hline(x0, x0 + cut[row] - 1, y0 + row, BLACK);
      gfx_hline(x1 - cut[row] + 1, x1, y0 + row, BLACK);
      gfx_hline(x0, x0 + cut[row] - 1, y1 - row, BLACK);
      gfx_hline(x1 - cut[row] + 1, x1, y1 - row, BLACK);
    }
  }
  if (!s_options.border || is_robinson()) return;  // the Robinson map ends in an edge of its own
  uint8_t colour = s_options.border == 1 ? WHITE : LIGHT_GREY;
  int corner = !s_options.rounded ? 0 : s_options.small_corners ? 1 : 2;
  gfx_hline(x0 + corner, x1 - corner, y0, colour);
  gfx_hline(x0 + corner, x1 - corner, y1, colour);
  gfx_vline(x0, y0 + corner, y1 - corner, colour);
  gfx_vline(x1, y0 + corner, y1 - corner, colour);
  if (corner < 2) return;
  gfx_pixel(x0 + 1, y0 + 1, colour);
  gfx_pixel(x1 - 1, y0 + 1, colour);
  gfx_pixel(x0 + 1, y1 - 1, colour);
  gfx_pixel(x1 - 1, y1 - 1, colour);
}

void map_draw(const MapPicture *picture) {
  s_frame = picture->frame;
  s_first_column = picture->first_column;
  s_columns = picture->columns ? picture->columns : MAP_W;
  s_usual_height = picture->usual_height ? picture->usual_height : s_frame.size.h;
  gfx_clip(s_frame.origin.x, s_frame.origin.y, s_frame.origin.x + s_frame.size.w - 1, s_frame.origin.y + s_frame.size.h - 1);
  draw_ground();
  // On the small map the lights, sun and moon may cover the cross; the scaled ones have room for it on top.
  if (picture->has_cross && !is_scaled()) draw_cross(picture->latitude, picture->longitude);
  if (s_options.style == MAP_STYLE_ATLAS) {
    GRect usual_part = s_frame;
    usual_part.size.h = s_usual_height;
    city_lights_draw(usual_part, s_first_column, s_columns);
  }
  draw_sun(picture->astro);
  draw_moon(picture->astro);
  draw_dots(picture->dots, picture->dot_count);
  if (picture->has_cross && is_scaled()) draw_cross(picture->latitude, picture->longitude);
  draw_edge();
  gfx_noclip();
}
