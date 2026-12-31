#pragma once
#include <pebble.h>

// Whether the big time shows its seconds now, and the tick that this needs: each second only while they show, because
// waking up 60 times a minute instead of once costs battery.

void seconds_init(void (*on_minute)(struct tm *now));  // starts the tick, on_minute is called once a minute
void seconds_deinit(void);
void seconds_update(void);   // after a change of the settings or of the open view
void seconds_flicked(void);  // shows them for a little while, if they're set to that
bool seconds_need_flicks(void);
bool seconds_are_shown(void);
