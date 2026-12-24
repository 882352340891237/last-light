#pragma once
#include <pebble.h>

// The month screen, and what the week rows share with it.

void draw_calendar_view(void);
int week_column_centre_q(int column);             // where Monday (0) to Sunday (6) are drawn
uint8_t day_dot_colour(const struct tm *date);  // orange for your countdown day, red for a holiday, 0 for none
