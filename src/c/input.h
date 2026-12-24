#pragma once
#include <pebble.h>

// Flicks, taps, swipes and buttons.

void apply_input_settings(void);  // listens only to what the settings use, to save the battery
void set_up_buttons(void *context);  // for window_set_click_config_provider(), app only
