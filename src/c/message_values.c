// Reading numbers out of a message from the phone.
#include "message_values.h"
#include "numbers.h"

int32_t tuple_int(const Tuple *tuple) {
  if (tuple->type == TUPLE_CSTRING) return atoi(tuple->value->cstring);
  bool is_signed = tuple->type == TUPLE_INT;
  if (tuple->length == 1) return is_signed ? tuple->value->int8 : tuple->value->uint8;
  if (tuple->length == 2) return is_signed ? tuple->value->int16 : tuple->value->uint16;
  return tuple->value->int32;
}

bool message_int(DictionaryIterator *message, uint32_t key, int32_t *value) {
  const Tuple *tuple = dict_find(message, key);
  if (tuple) *value = tuple_int(tuple);
  return tuple != NULL;
}

bool message_int16(
    DictionaryIterator *message, uint32_t key, int32_t lowest, int32_t highest, int16_t fallback, int16_t *value) {
  int32_t number;
  if (!message_int(message, key, &number)) return false;
  *value = in_range_or(number, lowest, highest, fallback);
  return true;
}

const Tuple *message_bytes(DictionaryIterator *message, uint32_t key) {
  const Tuple *tuple = dict_find(message, key);
  return tuple && tuple->type == TUPLE_BYTE_ARRAY ? tuple : NULL;
}
