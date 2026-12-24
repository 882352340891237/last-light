#pragma once
#include <pebble.h>

// How full the watch's and the phone's batteries are, and how long they should last.

extern BatteryChargeState g_watch_battery;

void battery_load(void);  // also reads the battery for the first time
void battery_changed(BatteryChargeState state);
// One of the TOP_LEFT_ numbers in settings.h as text: "88", "14h", "9d", "chg" while charging, "--" unknown.
void battery_text(int which, char *text, size_t size);
