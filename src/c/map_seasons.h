#pragma once
#include <pebble.h>

// Snow, sea ice, dry grass and autumn leaves, from averages for each month of the year.

void map_seasons_update(ResHandle map_file, int rows, int day_of_year);
bool pixel_has_snow(int pixel);
// Sea that is frozen, open land that is brown, or forest in autumn colours.
bool pixel_is_off_season(int pixel);

// A fixed random byte for each pixel, so that a change over some weeks reaches each at its own time. Each use has its
// own salt: with the same one, the snow line and the turning leaves would show the same pattern.
enum { SALT_SNOW_LINE = 1, SALT_SEASON_START, SALT_SEASON_EDGE, SALT_TREES };
uint8_t pixel_hash(int pixel, int salt);
