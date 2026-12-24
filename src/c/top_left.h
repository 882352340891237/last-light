#pragma once
#include <pebble.h>

// The batteries and heart rate to the left of the small map (or over a true-shape Robinson map's ocean).

#define TOP_LEFT_WIDTH 46

void draw_top_left(int block_y, int block_height, bool is_over_map);
