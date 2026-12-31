#pragma once
#include <pebble.h>

// The one layer everything is drawn on: a full-screen view when one is open, otherwise the face.

void screen_create(Window *window);
void screen_destroy(void);
void screen_redraw(void);
void screen_redraw_seconds(void);  // each second, instead of the whole face
