#include "numbers.h"

int32_t in_range_or(int32_t value, int32_t lowest, int32_t highest, int32_t fallback) {
  return value < lowest || value > highest ? fallback : value;
}

int integer_sqrt(int value) {
  int root = 0;
  while ((root + 1) * (root + 1) <= value) root++;
  return root;
}
