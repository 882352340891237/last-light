#pragma once
#include <pebble.h>

// Reading numbers out of a message from the phone. JavaScript picks the size and sign of each number itself.

int32_t tuple_int(const Tuple *tuple);
// These find a key in the message. The first two return false, and leave *value alone, when it isn't there.
// message_int16 stores fallback for a number outside lowest to highest.
bool message_int(DictionaryIterator *message, uint32_t key, int32_t *value);
bool message_int16(
    DictionaryIterator *message, uint32_t key, int32_t lowest, int32_t highest, int16_t fallback, int16_t *value);
const Tuple *message_bytes(DictionaryIterator *message, uint32_t key);  // NULL when it isn't there
