// The watch's storage.
#include "saved.h"

// Settings can grow without a new version (see settings.h). Raise this only for a change that can't be carried over.
#define SAVED_FORMAT_VERSION 1

void saved_check_version(void) {
  if (persist_exists(SAVED_OLD_FORECAST)) persist_delete(SAVED_OLD_FORECAST);
  if (persist_read_int(SAVED_VERSION) == SAVED_FORMAT_VERSION) return;
  persist_delete(SAVED_SETTINGS);
  persist_delete(SAVED_SETTINGS_LENGTH);
  persist_delete(SAVED_PLACE);
  persist_delete(SAVED_BATTERY_LOG);
  persist_write_int(SAVED_VERSION, SAVED_FORMAT_VERSION);
}

bool saved_read(uint32_t key, void *to, size_t size) {
  if (persist_get_size(key) != (int)size) return false;
  persist_read_data(key, to, size);
  return true;
}
