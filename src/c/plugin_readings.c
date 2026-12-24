// Readings from other Pebble plugins on the phone.
#include "plugin_readings.h"
#include "message_values.h"
#include "saved.h"

#define MAX_READINGS 12

static PluginReading s_readings[MAX_READINGS];

void plugin_readings_load(void) { saved_read(SAVED_READINGS, s_readings, sizeof s_readings); }

// PLUGS: for each reading its id, a label and a text, filled up with zeros but without one after a full label.
void plugin_readings_receive(DictionaryIterator *message) {
  enum { RECORD_BYTES = 19, LABEL_AT = 1, LABEL_BYTES = 5, TEXT_AT = 6, TEXT_BYTES = 11 };
  const Tuple *tuple = message_bytes(message, MESSAGE_KEY_PLUGS);
  if (!tuple) return;
  memset(s_readings, 0, sizeof s_readings);
  for (int i = 0; i < MAX_READINGS && (i + 1) * RECORD_BYTES <= tuple->length; i++) {
    const uint8_t *record = tuple->value->data + i * RECORD_BYTES;
    s_readings[i].id = record[0];
    memcpy(s_readings[i].label, record + LABEL_AT, LABEL_BYTES);
    memcpy(s_readings[i].text, record + TEXT_AT, TEXT_BYTES);
  }
  persist_write_data(SAVED_READINGS, s_readings, sizeof s_readings);
}

const PluginReading *plugin_reading(int id) {
  for (int i = 0; i < MAX_READINGS; i++) {
    if (s_readings[i].id == id) return &s_readings[i];
  }
  return NULL;
}
