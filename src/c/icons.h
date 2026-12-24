#pragma once
#include <pebble.h>

// Icons with more to them than one drawing: batteries, weather by day and by night, and the 3D style, where the sun
// on the map lights every icon.

#define LIGHT_DIRECTIONS 16

bool icons_are_3d(void);
// Which side of a point on the screen the sun on the map is: 0 above, and on clockwise.
int light_direction(int x, int y);
// For g_icon_hook: the 3D drawing for this icon at this place, or -1 to keep the flat one.
int swap_for_3d_icon(int icon, int x, int y, uint8_t tint);

void draw_battery_icon(int x, int y, int percent, bool is_charging);
void draw_phone_icon(int x, int y, bool is_charging);
int weather_icon(void);
int wind_icon(void);
// Lights the raised parts of the small compass.
void light_compass_plate(int x, int y, int size, GPoint centre, int radius);
