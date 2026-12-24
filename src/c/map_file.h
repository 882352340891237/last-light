#pragma once
#include <pebble.h>
#include "gen_layout.h"

// map_eq.bin (flat) and map_rb.bin (Robinson), made by tools/gen_assets.py. After the header come three bytes for each
// pixel, one kind after the other: MAP_PIXEL_ flags, then the slope of the land to the east and to the north
// (int8, x GRAD_SCALE). Then snow for the pixels that ever have any, a count, and the pixels with an off season.

typedef struct __attribute__((packed)) { uint16_t width, height, snow_count; } MapFileHeader;

#define MAP_PIXELS (MAP_W * MAP_H)
#define MAP_FLAGS_AT sizeof(MapFileHeader)
#define MAP_SLOPES_EAST_AT (MAP_FLAGS_AT + MAP_PIXELS)
#define MAP_SLOPES_NORTH_AT (MAP_SLOPES_EAST_AT + MAP_PIXELS)
#define MAP_SNOW_AT (MAP_SLOPES_NORTH_AT + MAP_PIXELS)

enum { MAP_PIXEL_LAND = 1, MAP_PIXEL_HAS_SLOPE = 8, MAP_PIXEL_INSIDE = 16 };  // inside the Robinson outline
static inline int pixel_height(uint8_t flags) { return flags >> 1 & 3; }     // 0 low, 1 hills, 2 mountains
static inline int pixel_cover(uint8_t flags) { return flags >> 5; }          // COVER_

// What covers land. At sea it's 0 for deep and 1 for shallow water.
enum { COVER_GRASS, COVER_FOREST, COVER_DRY, COVER_TUNDRA, COVER_LAKE };

// One bit for each pixel.
#define BITMAP_BYTES ((MAP_PIXELS + 7) / 8)
static inline bool get_bit(const uint8_t *bits, int index) { return bits[index >> 3] >> (index & 7) & 1; }
static inline void set_bit(uint8_t *bits, int index, bool is_set) {
  if (is_set)
    bits[index >> 3] |= 1 << (index & 7);
  else
    bits[index >> 3] &= ~(1 << (index & 7));
}
