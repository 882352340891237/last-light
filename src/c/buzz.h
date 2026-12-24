#pragma once
#include <pebble.h>

// Everything the watch does by itself to be felt or heard. Only the face does the two that run each minute: with the
// app open as well you'd get them twice.

void buzz_the_time(void);
void chime(const struct tm *now);  // once a minute
void move_reminder(void);          // once a minute
