// The sky map: the sun, the moon, planets and bright stars where they are around you.
#include "view_sky_map.h"
#include "astro.h"
#include "compass.h"
#include "gen_sky.h"
#include "gfx.h"
#include "numbers.h"
#include "phone_data.h"
#include "row_parts.h"
#include "screen.h"
#include "sky.h"
#include "views.h"

// ---- How the watch is held
// Flat, it's a round chart that turns like a compass: straight up is the middle and the horizon is the edge. On its
// side, it shows the sky ahead of you, down to the horizon. Face down over your head, it's the round chart again,
// lined up with the sky behind the watch.

typedef enum { HOLD_FLAT, HOLD_UPRIGHT, HOLD_OVERHEAD, HOLD_UNCLEAR } Hold;
static Hold s_hold = HOLD_FLAT;

static Hold hold_from(const AccelData *reading) {  // UNCLEAR in between, so that it doesn't flick to and fro
  if (reading->z < -600) return HOLD_FLAT;
  if (reading->z > 600) return HOLD_OVERHEAD;
  return abs(reading->z) < 300 ? HOLD_UPRIGHT : HOLD_UNCLEAR;
}

static void on_tilt(AccelData *reading, uint32_t count) {
  enum { STEADY_READINGS = 5 };  // half a second
  static Hold s_next = HOLD_UNCLEAR;
  static int s_readings;
  if (!count || reading->did_vibrate) return;
  Hold hold = hold_from(reading);
  if (hold != s_next) s_readings = 0;
  s_next = hold;
  s_readings++;
  if (hold == HOLD_UNCLEAR || hold == s_hold || s_readings < STEADY_READINGS) return;
  s_hold = hold;
  screen_redraw();
}

void sky_map_follow_tilt(bool is_on) {
  static bool s_is_on;
  if (is_on == s_is_on) return;
  s_is_on = is_on;
  if (is_on) {
    accel_data_service_subscribe(1, on_tilt);
    accel_service_set_sampling_rate(ACCEL_SAMPLING_10HZ);
  } else {
    accel_data_service_unsubscribe();
  }
}

// ---- From the sky to the screen

#define DISC_X 100
#define DISC_Y 118
#define DISC_RADIUS 98
// The sky ahead: this many degrees up and across.
#define AHEAD_HEIGHT 75
#define AHEAD_WIDTH 120
#define AHEAD_TOP_Y 24
#define HORIZON_Y 192

static int s_facing;  // degrees; what's drawn at the top, or in the middle of the sky ahead

static GPoint chart_centre(void) {
  return s_hold == HOLD_UPRIGHT ? GPoint(SCREEN_WIDTH / 2, HORIZON_Y) : GPoint(DISC_X, DISC_Y);
}

static double degrees_right_of_facing(double azimuth) { return wrap_180(azimuth - s_facing); }

// Pixels right and down from chart_centre().
static void offset_on_chart(double altitude, double azimuth, double *dx, double *dy) {
  if (s_hold == HOLD_UPRIGHT) {
    *dx = degrees_right_of_facing(azimuth) * SCREEN_WIDTH / AHEAD_WIDTH;
    *dy = -altitude * (HORIZON_Y - AHEAD_TOP_Y) / AHEAD_HEIGHT;
    return;
  }
  double radius = DISC_RADIUS * (90 - altitude) / 90, angle = azimuth - s_facing;
  *dx = radius * sin_degrees(angle);
  *dy = -radius * cos_degrees(angle);
  // PebbleOS turns its heading by 180 degrees when the watch is face down (its ecompass service does), so then it's
  // the way the bottom of the watch points.
  if (s_hold == HOLD_OVERHEAD) *dy = -*dy;
}

static bool place_on_chart(double altitude, double azimuth, GPoint *point) {  // false when it's out of sight
  double dx, dy;
  if (altitude < 0) return false;
  if (s_hold == HOLD_UPRIGHT) {
    double right = degrees_right_of_facing(azimuth);
    if (altitude > AHEAD_HEIGHT || right < -AHEAD_WIDTH / 2 || right > AHEAD_WIDTH / 2) return false;
  }
  offset_on_chart(altitude, azimuth, &dx, &dy);
  *point = GPoint(chart_centre().x + (int)dx, chart_centre().y + (int)dy);
  return true;
}

// ---- Labels, each only where there's still room

typedef struct { int16_t x0, y0, x1, y1; } Area;
static Area s_taken[96];
static int s_taken_count;

static bool is_free(Area area) {
  if (area.x0 < 1 || area.x1 > SCREEN_WIDTH - 2 || area.y0 < 23) return false;
  for (int i = 0; i < s_taken_count; i++) {
    const Area *taken = &s_taken[i];
    if (area.x0 < taken->x1 && taken->x0 < area.x1 && area.y0 < taken->y1 && taken->y0 < area.y1) return false;
  }
  return true;
}

static void take(int x0, int y0, int x1, int y1) {
  if (s_taken_count < (int)ARRAY_LENGTH(s_taken)) s_taken[s_taken_count++] = (Area){x0, y0, x1, y1};
}

static bool label_with(int font, GPoint point, int gap, const char *text, uint8_t colour) {
  int width = gfx_text_width_q(font, text) / 4, height = font == FONT_SMALL ? 10 : 13;
  int right = gap, left = -gap - width, middle = -width / 2;
  int below = gap, above = -gap - height, beside = -height / 2;
  const GPoint PLACES[] = {
      {right, beside},        {left, beside},        {middle, below},        {middle, above},
      {right - 2, below - 3}, {left + 2, below - 3}, {right - 2, above + 3}, {left + 2, above + 3},
  };
  for (size_t i = 0; i < ARRAY_LENGTH(PLACES); i++) {
    int x = point.x + PLACES[i].x, y = point.y + PLACES[i].y;
    if (!is_free((Area){x, y - 1, x + width, y + height + 1})) continue;
    take(x, y - 1, x + width, y + height + 1);
    gfx_text(font, x * 4, y, text, colour);
    return true;
  }
  return false;
}

// ---- The background

static void draw_sky_ahead(uint8_t colour) {  // black overhead, down to the sky's colour at the horizon
  enum { TOP = 22, BANDS = 4 };
  for (int y = TOP; y < HORIZON_Y; y++) {
    int band = (y - TOP) * BANDS / (HORIZON_Y - TOP);
    for (int x = 0; x < SCREEN_WIDTH; x++) {
      uint8_t dithered = (x + y) & 1 ? DARK_BLUE : BLACK;
      gfx_pixel(x, y, band == 0 ? BLACK : band == 1 ? dithered : band == 2 ? DARK_BLUE : colour);
    }
  }
  gfx_fill(0, HORIZON_Y, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1, GColorDarkGreenARGB8);
  gfx_hline(0, SCREEN_WIDTH - 1, HORIZON_Y, GColorMayGreenARGB8);
}

static void draw_sky_disc(uint8_t colour) {
  for (int across = -DISC_RADIUS; across <= DISC_RADIUS; across++) {
    int reach = integer_sqrt(DISC_RADIUS * DISC_RADIUS - across * across);
    gfx_hline(DISC_X - reach, DISC_X + reach, DISC_Y + across, colour);
  }
  for (int across = -DISC_RADIUS; across <= DISC_RADIUS; across++) {
    int reach = integer_sqrt(DISC_RADIUS * DISC_RADIUS - across * across);
    gfx_pixel(DISC_X - reach, DISC_Y + across, GColorLibertyARGB8);
    gfx_pixel(DISC_X + reach, DISC_Y + across, GColorLibertyARGB8);
    gfx_pixel(DISC_X + across, DISC_Y - reach, GColorLibertyARGB8);
    gfx_pixel(DISC_X + across, DISC_Y + reach, GColorLibertyARGB8);
  }
}

static void draw_background(double sun_altitude) {
  enum { DUSK = -12 };
  uint8_t colour = sun_altitude > 0 ? GColorCobaltBlueARGB8 : sun_altitude > DUSK ? GColorDukeBlueARGB8 : DARK_BLUE;
  if (s_hold == HOLD_UPRIGHT)
    draw_sky_ahead(colour);
  else
    draw_sky_disc(colour);
}

// On the rim of the disc, or along the horizon with the ones in between too.
static void draw_directions(void) {
  static const char *const NAMES[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  bool is_ahead = s_hold == HOLD_UPRIGHT;
  for (int i = 0; i < 8; i += is_ahead ? 1 : 2) {
    GPoint point;
    if (!place_on_chart(0, i * 45, &point)) continue;
    int half_width = gfx_text_width_q(FONT_ROW, NAMES[i]) / 4 / 2;
    if (is_ahead) {
      point.y += 12;
    } else {
      point.x = MIN(MAX(point.x, half_width + 2), SCREEN_WIDTH - 3 - half_width);
      point.y = MIN(point.y, SCREEN_HEIGHT - 8);
      gfx_fill(point.x - half_width - 2, point.y - 7, point.x + half_width + 1, point.y + 6, BLACK);
    }
    gfx_text(FONT_ROW, (point.x - half_width) * 4, point.y - 5, NAMES[i], i ? WHITE : RED);
    take(point.x - half_width - 2, point.y - 7, point.x + half_width + 2, point.y + 7);
  }
}

// ---- Stars

static GPoint s_star_points[ARRAY_LENGTH(STARS)];
static bool s_star_is_up[ARRAY_LENGTH(STARS)];

static void place_stars(time_t now) {
  enum { FAINT_X10 = 25 };
  double sidereal_time = astro_sidereal_degrees(now);
  for (size_t i = 0; i < ARRAY_LENGTH(STARS); i++) {
    double altitude, azimuth, under_longitude = STARS[i].right_ascension_e2 / 100.0 - sidereal_time;
    altitude_and_azimuth(STARS[i].declination_e2 / 100.0, under_longitude, &altitude, &azimuth);
    GPoint *point = &s_star_points[i];
    s_star_is_up[i] = place_on_chart(altitude, azimuth, point);
    if (s_star_is_up[i] && STARS[i].magnitude_x10 < FAINT_X10) {
      take(point->x - 1, point->y - 1, point->x + 3, point->y + 3);
    }
  }
}

static void draw_star(GPoint point, int magnitude_x10) {  // the brighter, the bigger
  gfx_pixel(point.x, point.y, magnitude_x10 < 25 ? WHITE : LIGHT_GREY);
  if (magnitude_x10 < 15) gfx_fill(point.x, point.y, point.x + 1, point.y + 1, WHITE);
  if (magnitude_x10 < 5) {
    gfx_hline(point.x - 1, point.x + 2, point.y, WHITE);
    gfx_vline(point.x, point.y - 1, point.y + 2, WHITE);
  }
}

static void draw_stars(void) {
  for (size_t i = 0; i < ARRAY_LENGTH(CONSTELLATION_LINES); i++) {
    int from = CONSTELLATION_LINES[i][0], to = CONSTELLATION_LINES[i][1];
    if (!s_star_is_up[from] || !s_star_is_up[to]) continue;
    GPoint a = s_star_points[from], b = s_star_points[to];
    gfx_line(a.x, a.y, b.x, b.y, GColorLibertyARGB8);
  }
  for (size_t i = 0; i < ARRAY_LENGTH(STARS); i++) {
    if (s_star_is_up[i]) draw_star(s_star_points[i], STARS[i].magnitude_x10);
  }
}

static void name_constellations(void) {
  for (size_t i = 0; i < ARRAY_LENGTH(CONSTELLATIONS); i++) {
    int x = 0, y = 0, stars_up = 0;
    for (int j = 0; j < 3; j++) {
      int star = CONSTELLATIONS[i].stars[j];
      stars_up += s_star_is_up[star];
      x += s_star_points[star].x;
      y += s_star_points[star].y;
    }
    if (stars_up == 3) label_with(FONT_SMALL, GPoint(x / 3, y / 3), 8, CONSTELLATIONS[i].name, LIGHT_BLUE);
  }
}

static void name_stars(void) {
  for (size_t i = 0; i < ARRAY_LENGTH(STARS); i++) {
    if (s_star_is_up[i] && STARS[i].name) label_with(FONT_SMALL, s_star_points[i], 4, STARS[i].name, LIGHT_GREY);
  }
}

// ---- The sun, the moon and the planets

enum { SUN, MOON, MERCURY, VENUS, MARS, JUPITER, SATURN, BODIES };

typedef struct {
  double altitude, azimuth;
  bool is_up;
  GPoint point;
} BodyPlace;
static BodyPlace s_bodies[BODIES];

static const struct {
  const char *name;
  uint8_t colour, radius;
} LOOKS[BODIES] = {
    [SUN] = {"Sun", YELLOW, 6},
    [MOON] = {"Moon", LIGHT_GREY, 6},
    [MERCURY] = {"Mercury", LIGHT_GREY, 3},
    [VENUS] = {"Venus", PALE_YELLOW, 4},
    [MARS] = {"Mars", GColorOrangeARGB8, 4},
    [JUPITER] = {"Jupiter", GColorRajahARGB8, 5},
    [SATURN] = {"Saturn", GColorIcterineARGB8, 4},
};

static void place_body(int body, double under_latitude, double under_longitude) {
  BodyPlace *place = &s_bodies[body];
  altitude_and_azimuth(under_latitude, under_longitude, &place->altitude, &place->azimuth);
  place->is_up = place_on_chart(place->altitude, place->azimuth, &place->point);
  if (!place->is_up) return;
  int reach = LOOKS[body].radius + 1;
  take(place->point.x - reach, place->point.y - reach, place->point.x + reach, place->point.y + reach);
}

static void place_bodies(const AstroState *astro) {
  place_body(SUN, astro->sun_latitude, astro->sun_longitude);
  place_body(MOON, astro->moon_latitude, astro->moon_longitude);
  for (int i = 0; i < PLANETS; i++) place_body(MERCURY + i, astro->planet_latitude[i], astro->planet_longitude[i]);
}

typedef struct { double east, north, up; } Direction;

static Direction direction_to(const BodyPlace *place) {
  double level = cos_degrees(place->altitude);
  return (Direction){level * sin_degrees(place->azimuth), level * cos_degrees(place->azimuth), sin_degrees(place->altitude)};
}

// Which way the moon's lit side faces on the chart, as dx and dy of length 1. It faces the sun along a great circle,
// which the round chart bends, so this looks at a point 2 degrees from the moon on the way to the sun.
static void moon_to_sun(double *dx, double *dy) {
  enum { ON_THE_WAY = 2 };
  Direction moon = direction_to(&s_bodies[MOON]), sun = direction_to(&s_bodies[SUN]);
  // the part of the sun's direction at right angles to the moon's
  double along = moon.east * sun.east + moon.north * sun.north + moon.up * sun.up;
  Direction side = {sun.east - along * moon.east, sun.north - along * moon.north, sun.up - along * moon.up};
  double length = square_root(side.east * side.east + side.north * side.north + side.up * side.up);
  double share = length > 1e-6 ? sin_degrees(ON_THE_WAY) / length : 0;
  double east = moon.east * cos_degrees(ON_THE_WAY) + side.east * share;
  double north = moon.north * cos_degrees(ON_THE_WAY) + side.north * share;
  double up = moon.up * cos_degrees(ON_THE_WAY) + side.up * share;
  double moon_x, moon_y, x, y;
  offset_on_chart(s_bodies[MOON].altitude, s_bodies[MOON].azimuth, &moon_x, &moon_y);
  offset_on_chart(asin_degrees(up), wrap_360(atan2_degrees(east, north)), &x, &y);
  length = square_root((x - moon_x) * (x - moon_x) + (y - moon_y) * (y - moon_y));
  *dx = length < 0.001 ? 1 : (x - moon_x) / length;
  *dy = length < 0.001 ? 0 : (y - moon_y) / length;
}

static bool is_in_disc(int dx, int dy, int radius) { return dx * dx + dy * dy <= radius * radius + radius; }

static void draw_disc(GPoint centre, int radius, uint8_t colour) {
  for (int dy = -radius; dy <= radius; dy++) {
    for (int dx = -radius; dx <= radius; dx++) {
      if (is_in_disc(dx, dy, radius)) gfx_pixel(centre.x + dx, centre.y + dy, colour);
    }
  }
}

static void darken_moon(double elongation) {
  double sun_x, sun_y, edge = cos_degrees(elongation);  // where light and dark meet, from the middle towards the sun
  moon_to_sun(&sun_x, &sun_y);
  int radius = LOOKS[MOON].radius;
  for (int dy = -radius; dy <= radius; dy++) {
    for (int dx = -radius; dx <= radius; dx++) {
      double towards_sun = dx * sun_x + dy * sun_y, across = dy * sun_x - dx * sun_y;
      bool is_dark = towards_sun <= edge * square_root(radius * radius - across * across);
      if (is_in_disc(dx, dy, radius) && is_dark) {
        gfx_pixel(s_bodies[MOON].point.x + dx, s_bodies[MOON].point.y + dy, DARK_GREY);
      }
    }
  }
}

static void draw_bodies(double moon_elongation) {
  for (int body = 0; body < BODIES; body++) {
    if (!s_bodies[body].is_up) continue;
    GPoint point = s_bodies[body].point;
    int radius = LOOKS[body].radius;
    if (body == SATURN) {  // its ring
      gfx_line(point.x - radius - 4, point.y + 2, point.x + radius + 4, point.y - 2, GColorBrassARGB8);
    }
    draw_disc(point, radius + 1, BLACK);
    draw_disc(point, radius, LOOKS[body].colour);
    if (body == JUPITER) gfx_hline(point.x - radius + 1, point.x + radius - 1, point.y, GColorWindsorTanARGB8);
    if (body == MOON) darken_moon(moon_elongation);
  }
}

static void name_bodies(void) {
  for (int body = 0; body < BODIES; body++) {
    if (!s_bodies[body].is_up) continue;
    int gap = LOOKS[body].radius + 3;
    if (label_with(FONT_ROW, s_bodies[body].point, gap, LOOKS[body].name, LOOKS[body].colour)) continue;
    label_with(FONT_SMALL, s_bodies[body].point, gap, LOOKS[body].name, LOOKS[body].colour);
  }
}

// ---- All of it

static void draw_corners(void) {
  enum { Y = 216 };
  char text[16];
  int top_of_watch = s_hold == HOLD_OVERHEAD ? (s_facing + 180) % 360 : s_facing;
  switch (heading_state()) {
  case HEADING_NONE: strcpy(text, "No compass"); break;
  case HEADING_UNRELIABLE: strcpy(text, "Calibrating"); break;
  case HEADING_LEARNING: snprintf(text, sizeof text, "~%d°", top_of_watch); break;
  case HEADING_GOOD: snprintf(text, sizeof text, "%d°", top_of_watch); break;
  }
  draw_right_text(FONT_SMALL, SCREEN_WIDTH - 2, Y, text, LIGHT_GREY);
  if (s_hold == HOLD_UPRIGHT) return;
  gfx_text(FONT_SMALL, 1 * 4, Y, s_hold == HOLD_OVERHEAD ? "Above you" : "Held flat", LIGHT_GREY);
}

static const AstroState *astro_now(time_t now) {
  static AstroState s_astro;
  static time_t s_worked_out_at;
  if (!s_worked_out_at || now - s_worked_out_at >= SECONDS_PER_MINUTE || now < s_worked_out_at) {
    astro_compute(now, &s_astro);
    astro_planets(now, &s_astro);
    s_worked_out_at = now;
  }
  return &s_astro;
}

void draw_sky_map_view(void) {
  draw_view_title(s_hold == HOLD_UPRIGHT ? "SKY AHEAD" : "SKY MAP");
  if (!g_place.known) {
    draw_centred_text(FONT_ROW, SCREEN_WIDTH / 2, 110, "Needs your location", LIGHT_GREY);
    return;
  }
  // Even an unreliable heading, so that the chart always turns with the watch: a corner says that it's calibrating.
  // Without a compass it faces the equator, where most of the sky's sights pass.
  s_facing = heading_state() != HEADING_NONE ? unreliable_heading() : g_place.latitude_e4 < 0 ? 0 : 180;
  time_t now = time(NULL);
  const AstroState *astro = astro_now(now);
  s_taken_count = 0;
  double sun_altitude_now, sun_azimuth;
  altitude_and_azimuth(astro->sun_latitude, astro->sun_longitude, &sun_altitude_now, &sun_azimuth);
  draw_background(sun_altitude_now);
  // Take all the places first, so that no name covers a light or a direction.
  draw_directions();
  place_stars(now);
  place_bodies(astro);
  draw_stars();
  draw_bodies(astro->moon_elongation);
  take(0, 212, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1);  // for the corners
  name_bodies();
  name_constellations();
  name_stars();
  draw_corners();
}
