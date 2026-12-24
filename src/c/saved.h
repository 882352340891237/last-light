#pragma once
#include <pebble.h>

// What is kept in the watch's storage. A number can't be used again for something else: watches still hold what an
// older version saved under it.
enum {
  SAVED_SETTINGS = 1,
  SAVED_PLACE = 2,
  SAVED_BATTERY_LOG = 3,
  SAVED_VERSION = 4,
  SAVED_OWN_CITIES = 5,
  SAVED_OLD_FORECAST = 6,  // in whole degrees, from before SAVED_FORECAST; deleted when found
  SAVED_TIDE_HEIGHTS = 7,
  SAVED_SETTINGS_LENGTH = 8,
  SAVED_EXTRAS = 9,
  SAVED_CLOCKS = 10,
  SAVED_FORECAST = 11,
  SAVED_HOLIDAYS = 12,
  SAVED_READINGS = 13,
  SAVED_MORE_CITIES_COUNT = 19,
  SAVED_MORE_CITIES = 20,  // and the numbers after it, one for each CITIES_PER_KEY cities
  SAVED_GRID_NAMES = 30
};

// Deletes what this version can't read. Call it before anything is loaded.
void saved_check_version(void);
// Reads a saved struct, if its size is what this version expects; otherwise leaves it as it was and returns false.
bool saved_read(uint32_t key, void *to, size_t size);
