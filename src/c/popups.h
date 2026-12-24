#pragma once
#include <pebble.h>

// Items in small boxes over the map's empty seas.

// The map's place on the screen.
void draw_popups(GRect map);
void draw_popup_box(int x0, int y0, int x1, int y1);
