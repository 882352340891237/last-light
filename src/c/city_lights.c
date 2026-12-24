// The lights of the largest cities, on the atlas map at night.
#include "city_lights.h"
#include "gen_layout.h"
#include "gfx.h"
#include "map_file.h"
#include "map_projection.h"
#include "numbers.h"

#define MAX_CITIES_LIT 260

// cities_eq.bin (flat) and cities_rb.bin (Robinson): how many (uint16), then these.
typedef struct { uint8_t x, y, is_big; } CityLight;
static CityLight s_cities[MAX_CITIES_LIT];
static uint8_t s_is_on[(MAX_CITIES_LIT + 7) / 8];
static uint16_t s_count;
static int s_loaded_projection = -1;

static void load(bool is_robinson) {
  if (s_loaded_projection == is_robinson) return;
  s_loaded_projection = is_robinson;
  ResHandle file = resource_get_handle(is_robinson ? RESOURCE_ID_CITIES_RB : RESOURCE_ID_CITIES_EQ);
  resource_load_byte_range(file, 0, (uint8_t *)&s_count, sizeof s_count);
  s_count = MIN(s_count, MAX_CITIES_LIT);
  resource_load_byte_range(file, sizeof s_count, (uint8_t *)s_cities, s_count * sizeof *s_cities);
}

// They come on one by one through dusk and go off the same way at dawn: each has its own fixed height of the sun for
// it, from 3 to 9 degrees below the horizon, and big ones a degree earlier. So nothing flickers, and in the far north
// in midsummer there are lights at midnight only.
void city_lights_update(bool is_robinson, int32_t sun_latitude_e4, int32_t sun_longitude_e4) {
  enum { SIN_OF_TENTH_DEGREE_X10 = 1144 };  // x TRIG_MAX_RATIO; near enough for small angles
  load(is_robinson);
  int32_t sun_angle = trig_angle(sun_latitude_e4);
  for (int i = 0; i < s_count; i++) {
    const CityLight *city = &s_cities[i];
    int32_t latitude = trig_angle(row_latitude_e4(is_robinson, city->y));
    int32_t hour_angle = trig_angle(pixel_longitude_e4(is_robinson, city->x, city->y) - sun_longitude_e4);
    int32_t sin_altitude = multiply_q16(sin_lookup(latitude), sin_lookup(sun_angle)) +
                           multiply_q16(multiply_q16(cos_lookup(latitude), cos_lookup(sun_angle)), cos_lookup(hour_angle));
    int limit_degrees_x10 = -30 - i * 37 % 61 + (city->is_big ? 10 : 0);  // 37 scatters them
    set_bit(s_is_on, i, sin_altitude < limit_degrees_x10 * SIN_OF_TENTH_DEGREE_X10 / 10);
  }
}

void city_lights_draw(GRect frame, int first_column, int columns) {
  for (int i = 0; i < s_count; i++) {
    const CityLight *city = &s_cities[i];
    if (!get_bit(s_is_on, i)) continue;
    int x = frame.origin.x + (2 * (city->x - first_column) + 1) * frame.size.w / (2 * columns);
    int y = frame.origin.y + (2 * city->y + 1) * frame.size.h / (2 * MAP_H);
    gfx_pixel(x, y, city->is_big ? PALE_YELLOW : ORANGE);
  }
}
