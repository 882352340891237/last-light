#pragma once
#include <pebble.h>

// The sky map: the sun, the moon, planets and bright stars where they are around you.

void draw_sky_map_view(void);
void sky_map_follow_tilt(bool is_on);  // on while the view is open
