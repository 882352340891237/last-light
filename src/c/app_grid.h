#pragma once
#include <pebble.h>

// The grid of up to nine apps to open (app only). The Pebble phone app opens them, when Last Light on the phone asks.

void app_grid_load(void);
void app_grid_receive(DictionaryIterator *message);
void app_grid_draw(void);
void app_grid_tap(int x, int y);
