#pragma once
#include <pebble.h>
#include "map.h"

// Works out the colour of each pixel of the small map: the land, the light at that place, snow, clouds and the
// twilight line.

void map_shading_set_options(const MapOptions *options);
bool map_shading_receive_clouds(const uint8_t *cells, int count);
void map_shading_update(time_t now, const AstroState *astro);

uint8_t map_pixel_colour(int x, int y);
int map_rows(void);  // MAP_H, or more with Antarctica
bool is_on_map(int x, int y);  // false outside the Robinson outline too
