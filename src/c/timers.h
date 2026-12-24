#pragma once
#include <pebble.h>

// One-off timers kept in a variable, which is NULL while the timer isn't running. The callback sets it back to NULL.

void timer_restart(AppTimer **timer, uint32_t ms, AppTimerCallback callback);  // starts one that isn't running too
void timer_stop(AppTimer **timer);
