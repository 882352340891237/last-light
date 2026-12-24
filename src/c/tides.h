#pragma once
#include <pebble.h>

// The tide between the high and low waters the phone sends.

bool tide_heights_known(void);
bool tide_is_rising(time_t when);
// In centimetres, or in this many parts of one. Without heights, 0 for a low and 100 for a high.
int tide_level_at(time_t when, int parts);
// A small graph of a day in a row, with a line at the present.
void draw_tide_graph(int x0, int x1, int y, uint8_t colour);
