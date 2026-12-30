// Where a place is on the small map, and which place a pixel is.
#include "map_projection.h"
#include "astro.h"
#include "gen_layout.h"
#include "map_file.h"

#define FLAT_SOUTH_END (MAP_LATN - (double)(MAP_LATN - MAP_LATS) * MOST_ROWS / MAP_H)  // with Antarctica
#define ONE_Q16 65536
#define HALF_TURN_E4 1800000
#define LEFT_EDGE_E4 (MAP_CUT_E6 / 100)
#define LEFT_EDGE_DEGREES (MAP_CUT_E6 / 1e6)

int32_t trig_angle(int32_t degrees_e4) {
  int32_t angle = (int64_t)degrees_e4 * TRIG_MAX_ANGLE / (2 * HALF_TURN_E4) % TRIG_MAX_ANGLE;
  return angle < 0 ? angle + TRIG_MAX_ANGLE : angle;
}

int32_t row_latitude_e4(bool is_robinson, int y) {
  if (is_robinson) return ROB_LAT_E4[y];
  return MAP_LATN * 10000 - (2 * y + 1) * (MAP_LATN - MAP_LATS) * 10000 / (2 * MAP_H);
}

int32_t pixel_longitude_e4(bool is_robinson, int x, int y) {
  int32_t from_left;
  if (is_robinson) {
    // -1 to 1 across the row, which ROB_XF_Q16 says how much of the map's width it takes
    int32_t across_q16 = (2 * x + 1) * ONE_Q16 / MAP_W - ONE_Q16;
    int64_t across_row_q16 = (int64_t)across_q16 * ONE_Q16 / ROB_XF_Q16[y];
    from_left = (across_row_q16 + ONE_Q16) * HALF_TURN_E4 / ONE_Q16;
  } else {
    from_left = (int64_t)(2 * x + 1) * HALF_TURN_E4 / MAP_W;
  }
  int32_t longitude = LEFT_EDGE_E4 + from_left;
  while (longitude >= HALF_TURN_E4) longitude -= 2 * HALF_TURN_E4;
  while (longitude < -HALF_TURN_E4) longitude += 2 * HALF_TURN_E4;
  return longitude;
}

int meridian_x(bool is_robinson, int y, double longitude) {
  double from_left = wrap_360(longitude - LEFT_EDGE_DEGREES);
  if (!is_robinson) return (int)(from_left / 360 * MAP_W);
  double across_row = from_left / 180 - 1;
  return (int)((across_row * ROB_XF_Q16[y] / ONE_Q16 + 1) / 2 * MAP_W);
}

GPoint place_on_map(bool is_robinson, double latitude, double longitude) {
  double north = is_robinson ? ROB_LATN : MAP_LATN, south = is_robinson ? ROB_LATS : FLAT_SOUTH_END;
  if (latitude > north || latitude < south) return GPoint(meridian_x(is_robinson, MAP_H / 2, longitude), NOT_ON_MAP);
  int y = 0;
  if (is_robinson) {
    int32_t latitude_e4 = latitude * 10000;
    while (y < MAP_H - 1 && ROB_LAT_E4[y + 1] >= latitude_e4) y++;
  } else {
    y = (MAP_LATN - latitude) / (MAP_LATN - MAP_LATS) * MAP_H;
  }
  return GPoint(meridian_x(is_robinson, y, longitude), y);
}
