#pragma once
#include <pebble.h>

// The rows of the face. The world time screen has some too.

// kind is one of the ROW_ numbers. A tall graph also covers the next row. leave_out_weather: a weather row is on
// screen too, so the graph needn't say what's in it.
void draw_row_kind(int y, int kind, bool is_tall, bool leave_out_weather);
bool rain_is_soon(void);
