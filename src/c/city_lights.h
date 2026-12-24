#pragma once
#include <pebble.h>
#include "map.h"

// The lights of the largest cities, on the atlas map at night.

// Turns each on or off. sun_latitude_e4 and _longitude_e4 are of the place that the sun is right above.
void city_lights_update(bool is_robinson, int32_t sun_latitude_e4, int32_t sun_longitude_e4);
// frame shows this many columns of the small map, from first_column.
void city_lights_draw(GRect frame, int first_column, int columns);
