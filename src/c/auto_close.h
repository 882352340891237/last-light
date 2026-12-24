#pragma once
#include <pebble.h>

// The app closes by itself after a while without a touch, flick or button (a setting). Does nothing on the face.

void auto_close_restart(void);
void auto_close_receive(DictionaryIterator *message);  // the phone says when its settings page opens and closes
