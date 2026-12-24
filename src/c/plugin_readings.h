#pragma once
#include <pebble.h>

// Readings from other Pebble plugins on the phone, which rows and pop-ups can show.

// Saved as it stands in memory: don't change the fields.
typedef struct {
  uint8_t id;  // FIRST_PLUGIN_ITEM to PLUGIN_ITEMS_END, 0 for an empty place
  char label[6];
  char text[12];
} PluginReading;

void plugin_readings_load(void);
void plugin_readings_receive(DictionaryIterator *message);
const PluginReading *plugin_reading(int id);  // NULL until the phone has sent one
