#pragma once
#include <pebble.h>

// The full-screen compass, and the guide to calibrating it.

void draw_compass_view(void);
bool compass_view_tap(int x, int y);  // on the middle of the dial it opens or closes the guide; false elsewhere
void close_calibration_guide(void);
