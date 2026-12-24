#pragma once
#include <pebble.h>

// These work out one of the two twice, so never call something that draws or changes anything in them.
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

// The value, or fallback when it's outside lowest to highest.
int32_t in_range_or(int32_t value, int32_t lowest, int32_t highest, int32_t fallback);
int integer_sqrt(int value);  // rounded down

// For Pebble's sines and cosines, where 65536 is 1.
static inline int32_t multiply_q16(int32_t a, int32_t b) { return (int64_t)a * b >> 16; }
