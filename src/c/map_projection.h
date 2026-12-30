#pragma once
#include <pebble.h>

// Where a place is on the small map, and which place a pixel is. The flat map covers MAP_LATN to MAP_LATS in
// MAP_H rows, and goes on to about 86 south when it has Antarctica. The Robinson map covers the whole world. Both start at the same longitude at the left edge, in the Pacific.

#define NOT_ON_MAP (-1000)

int32_t trig_angle(int32_t degrees_e4);  // any degrees x 10,000 as a Pebble angle

int32_t row_latitude_e4(bool is_robinson, int y);
int32_t pixel_longitude_e4(bool is_robinson, int x, int y);

int meridian_x(bool is_robinson, int y, double longitude);  // the column where it crosses row y
// y is NOT_ON_MAP north or south of the map's edge, and x then only says which way.
GPoint place_on_map(bool is_robinson, double latitude, double longitude);
