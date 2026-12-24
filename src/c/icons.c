// Icons with more to them than one drawing.
#include "icons.h"
#include "gen_icons3d.h"
#include "gen_layout.h"
#include "gfx.h"
#include "map.h"
#include "numbers.h"
#include "phone_data.h"
#include "settings.h"
#include "sun.h"

#define FROM_TOP_LEFT 14  // the light when the sun isn't on the screen
_Static_assert(LIGHT_DIRECTIONS == IC3D_DIRS, "icons3d.bin has a drawing for each direction");

// While an outline is drawn everything is one colour, so shading would only leave holes in it.
bool icons_are_3d(void) { return !g_settings.icon_style && g_gfx_force < 0; }

static bool sun_is_on_screen(void) { return g_sun_x != SUN_NOT_SHOWN; }

int light_direction(int x, int y) {
  if (!sun_is_on_screen()) return FROM_TOP_LEFT;
  int dx = g_sun_x - x, dy = g_sun_y - y;
  if (!dx && !dy) return 0;
  int half_step = TRIG_MAX_ANGLE / LIGHT_DIRECTIONS / 2;
  return (atan2_lookup(dx, -dy) + half_step) * LIGHT_DIRECTIONS / TRIG_MAX_ANGLE % LIGHT_DIRECTIONS;
}

int swap_for_3d_icon(int icon, int x, int y, uint8_t tint) {
  // for each icon, one more than where its set of directions starts; 0 for one without
  static const uint16_t SETS[NUM_ICONS] = {
      [IC_HEART] = IC3D_HEART + 1,
      [IC_UMBRELLA] = IC3D_UMBRELLA + 1,
      [IC_SUN_UP] = IC3D_SUN_UP + 1,
      [IC_SUN_DOWN] = IC3D_SUN_DOWN + 1,
      [IC_GLOBE] = IC3D_GLOBE + 1,
      [IC_BT] = IC3D_BT + 1,
      [IC_WALK] = IC3D_WALK + 1,
      [IC_SLEEP] = IC3D_SLEEP + 1,
      [IC_TIDE_HI] = IC3D_TIDE_HI + 1,
      [IC_TIDE_LO] = IC3D_TIDE_LO + 1,
      [IC_WX_SUN] = IC3D_WX_SUN + 1,
      [IC_WX_NIGHT] = IC3D_WX_NIGHT + 1,
      [IC_WX_PARTLY] = IC3D_WX_PARTLY + 1,
      [IC_WX_PARTLY_NIGHT] = IC3D_WX_PARTLY_NIGHT + 1,
      [IC_WX_CLOUDY] = IC3D_WX_CLOUDY + 1,
      [IC_WX_RAIN] = IC3D_WX_RAIN + 1,
      [IC_WX_HEAVY_RAIN] = IC3D_WX_HEAVY_RAIN + 1,
      [IC_WX_SLEET] = IC3D_WX_SLEET + 1,
      [IC_WX_SNOW] = IC3D_WX_SNOW + 1,
      [IC_WX_HEAVY_SNOW] = IC3D_WX_HEAVY_SNOW + 1,
      [IC_WX_UNKNOWN] = IC3D_WX_UNKNOWN + 1,
  };
  if (g_settings.icon_style || !SETS[icon]) return -1;
  int set = SETS[icon] - 1;
  if (icon == IC_UMBRELLA && tint == LIGHT_BLUE)
    set = IC3D_UMBRELLA_BLUE;
  else if (tint)
    return -1;  // grey for old data, or black on a light background: flat reads better
  return set + light_direction(x + gfx_icon_w(icon) / 2, y + gfx_icon_h(icon) / 2);
}

static void draw_charging_bolt(int x, int y) {
  gfx_line(x + 4, y + 3, x + 2, y + 6, YELLOW);
  gfx_line(x + 2, y + 6, x + 4, y + 6, YELLOW);
  gfx_line(x + 4, y + 6, x + 2, y + 9, YELLOW);
}

static int charge_height(int percent) { return MAX((8 * percent + 50) / 100, 1); }

static void draw_flat_battery(int x, int y, int percent) {
  gfx_hline(x + 2, x + 4, y, WHITE);
  gfx_hline(x, x + 6, y + 1, WHITE);
  gfx_hline(x, x + 6, y + 11, WHITE);
  gfx_vline(x, y + 1, y + 11, WHITE);
  gfx_vline(x + 6, y + 1, y + 11, WHITE);
  gfx_fill(x + 2, y + 10 - charge_height(percent), x + 4, y + 9, percent > 30 ? GREEN : percent > 15 ? YELLOW : RED);
}

// The sides towards the sun white and the others grey, and the charge shaded across.
static void draw_3d_battery(int x, int y, int percent) {
  static const uint8_t SHADES[3][3] = {
      // dark, middle, light
      {DARK_GREEN, GREEN, GColorMintGreenARGB8},
      {GColorLimerickARGB8, YELLOW, PALE_YELLOW},
      {GColorDarkCandyAppleRedARGB8, RED, GColorMelonARGB8},
  };
  const uint8_t *shades = SHADES[percent > 30 ? 0 : percent > 15 ? 1 : 2];
  int32_t light = light_direction(x + 3, y + 6) * TRIG_MAX_ANGLE / LIGHT_DIRECTIONS;
  int from_right = sin_lookup(light) * 100 / TRIG_MAX_RATIO, from_top = cos_lookup(light) * 100 / TRIG_MAX_RATIO;
  const int SIDEWAYS = 38;  // less than this is the light straight on
  uint8_t top = from_top < -SIDEWAYS ? LIGHT_GREY : WHITE, bottom = from_top > SIDEWAYS ? LIGHT_GREY : WHITE;
  uint8_t left = from_right > SIDEWAYS ? LIGHT_GREY : WHITE, right = from_right < -SIDEWAYS ? LIGHT_GREY : WHITE;
  gfx_hline(x + 2, x + 4, y, top);
  gfx_hline(x + 1, x + 5, y + 1, top);
  gfx_hline(x + 1, x + 5, y + 11, bottom);
  gfx_vline(x, y + 1, y + 11, left);
  gfx_vline(x + 6, y + 1, y + 11, right);
  int lighter = from_right > SIDEWAYS ? 1 : from_right < -SIDEWAYS ? -1 : 0;  // from left to right
  for (int column = -1; column <= 1; column++) {
    gfx_vline(x + 3 + column, y + 10 - charge_height(percent), y + 9, shades[1 + column * lighter]);
  }
}

void draw_battery_icon(int x, int y, int percent, bool is_charging) {
  (icons_are_3d() ? draw_3d_battery : draw_flat_battery)(x, y, percent);
  if (is_charging) draw_charging_bolt(x, y);
}

// A phone, so it can't be taken for the watch's battery. The number beside it says how full it is.
void draw_phone_icon(int x, int y, bool is_charging) {
  const uint8_t SHADE = GColorCobaltBlueARGB8;
  gfx_fill(x + 1, y + 1, x + 6, y + 10, BLACK);
  gfx_hline(x + 1, x + 6, y, LIGHT_GREY);
  gfx_hline(x + 1, x + 6, y + 11, LIGHT_GREY);
  gfx_vline(x, y + 1, y + 10, LIGHT_GREY);
  gfx_vline(x + 7, y + 1, y + 10, LIGHT_GREY);
  gfx_fill(x + 2, y + 2, x + 5, y + 9, LIGHT_BLUE);
  gfx_hline(x + 2, x + 5, y + 9, SHADE);
  gfx_vline(x + 5, y + 3, y + 9, SHADE);
  if (is_charging) {  // a little shorter than the battery's, to stay on the phone's screen
    gfx_line(x + 4, y + 3, x + 2, y + 6, YELLOW);
    gfx_line(x + 2, y + 6, x + 4, y + 6, YELLOW);
    gfx_line(x + 4, y + 6, x + 3, y + 8, YELLOW);
  }
}

int weather_icon(void) {
  // by g_place.conditions, which the phone script works out from the forecast's weather code
  static const uint8_t BY_DAY[] = {IC_WX_SUN,        IC_WX_PARTLY, IC_WX_CLOUDY,     IC_WX_RAIN,
                                   IC_WX_HEAVY_RAIN, IC_WX_SNOW,   IC_WX_HEAVY_SNOW, IC_WX_SLEET};
  if (g_place.conditions < 0 || g_place.conditions >= (int)ARRAY_LENGTH(BY_DAY)) return IC_WX_UNKNOWN;
  int icon = BY_DAY[g_place.conditions];
  if (icon == IC_WX_SUN && is_night_here()) return IC_WX_NIGHT;
  if (icon == IC_WX_PARTLY && is_night_here()) return IC_WX_PARTLY_NIGHT;
  return icon;
}

int wind_icon(void) {  // the limits are Beaufort's 2 (light breeze), 4 (moderate) and 6 (strong)
  if (g_place.wind < 0) return IC_WIND1;
  return g_place.wind < 6 ? IC_WIND0 : g_place.wind < 20 ? IC_WIND1 : g_place.wind < 39 ? IC_WIND2 : IC_WIND3;
}

static void light_rivet(int x, int y, int light_x, int light_y) {
  static const uint16_t LENGTHS[] = {0, 256, 362, 0, 512, 572};  // of (dx, dy), 256 = 1 pixel, by dx * dx + dy * dy
  for (int dy = -2; dy <= 2; dy++) {
    for (int dx = -2; dx <= 2; dx++) {
      int squared = dx * dx + dy * dy;
      if (squared > 5) continue;
      // the length times the cosine of the angle to the light, in per cent; the middle pixel stays grey
      int facing = (dx * light_x + dy * light_y) * 100, length = LENGTHS[squared];
      uint8_t colour = facing > 45 * length ? WHITE : facing < 10 * length ? DARK_GREY : LIGHT_GREY;
      gfx_pixel(x + dx, y + dy, colour);
    }
  }
}

// The plate's own drawing (IC_PLATE) isn't lit. The outer ring's arcs are made bright on the sun's side and dark on
// the other, the edge of the sunk dial the other way round.
void light_compass_plate(int x0, int y0, int size, GPoint centre, int radius) {
  static int s_direction = FROM_TOP_LEFT;
  if (!sun_is_on_screen()) {
    s_direction = FROM_TOP_LEFT;
  } else {  // stays as it was while the sun is right behind the middle, or it would flicker
    int dx = g_sun_x - centre.x, dy = g_sun_y - centre.y;
    if (dx * dx + dy * dy > 4 * 4) s_direction = light_direction(centre.x, centre.y);
  }
  int32_t angle = s_direction * TRIG_MAX_ANGLE / LIGHT_DIRECTIONS;
  int light_x = sin_lookup(angle) >> 8, light_y = -cos_lookup(angle) >> 8;  // 256 = 1
  // distances from the centre are doubled and squared, to compare half pixels in whole numbers
  int ring = (2 * radius + 3) * (2 * radius + 3);
  int edge_inside = (2 * radius - 1) * (2 * radius - 1), edge_outside = (2 * radius + 1) * (2 * radius + 1);
  for (int row = 2; row < size - 2; row++) {
    for (int column = 2; column < size - 2; column++) {
      if (MIN(column, size - 1 - column) < 9 && MIN(row, size - 1 - row) < 9) continue;  // the rivets' corners
      int x = x0 + column, y = y0 + row, dx = x - centre.x, dy = y - centre.y;
      int distance = 4 * (dx * dx + dy * dy);
      GColor8 drawn = {.argb = gfx_get(x, y)};
      bool is_dark = drawn.r <= 1 && drawn.g <= 1 && drawn.b <= 1;
      bool is_light_grey = drawn.r >= 2 && drawn.r == drawn.g && drawn.g == drawn.b;
      bool faces_sun = dx * light_x + dy * light_y > 0;
      if (distance > ring && is_dark)
        gfx_pixel(x, y, faces_sun ? WHITE : DARK_GREY);
      else if (distance >= edge_inside && distance <= edge_outside && is_light_grey)
        gfx_pixel(x, y, faces_sun ? DARK_GREY : WHITE);
    }
  }
  for (int corner = 0; corner < 4; corner++) {
    light_rivet(x0 + (corner & 1 ? size - 7 : 5), y0 + (corner & 2 ? size - 7 : 5), light_x, light_y);
  }
}
