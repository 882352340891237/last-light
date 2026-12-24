#pragma once
#include <pebble.h>

// The stopwatch and the timer (app only). Both keep going while their view is closed, and while the app is: what's
// saved is when they started or end, and a timer also has the system open the app when it ends.

void clocks_init(void);
void clocks_keep_ticking(void);  // redraws the open one from now on, while it runs

void draw_stopwatch_view(void);
void draw_timer_view(void);
bool clocks_tap(int x, int y);  // false when the open view has nothing there

void timer_change(int direction);  // one step up or down
void timer_switch_field(void);     // between minutes and seconds
