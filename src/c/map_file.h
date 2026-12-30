#pragma once
#include <pebble.h>
#include "gen_layout.h"

// map_eq.bin (flat, with the rows of Antarctica that only the huge size shows) and map_rb.bin (Robinson). They're made by
// tools/gen_assets.py, gen_seasons.py and gen_antarctica.py, and tools/map_data.py describes the same layout.

typedef struct __attribute__((packed)) { uint16_t width, rows, slope_count, snow_count; } MapFileHeader;
typedef struct __attribute__((packed)) { int8_t east, north; } MapSlope;  // x GRAD_SCALE

typedef struct __attribute__((packed)) {
  uint16_t pixel;
  uint8_t cover[12];  // sixteenths of the pixel with snow, for each month
} SnowRecord;

typedef struct __attribute__((packed)) {
  uint16_t pixel;
  uint16_t months;  // one bit for each month off season, January the lowest
} SeasonRecord;

// After the header: a byte of flags for each pixel, a MapSlope for each one that has a slope, the SnowRecords, how many
// SeasonRecords there are (uint16_t), and those. The lists save a lot: most pixels are sea, or flat, or never change.
static inline size_t map_slopes_at(const MapFileHeader *header) { return sizeof *header + header->width * header->rows; }
static inline size_t map_snow_at(const MapFileHeader *header) {
  return map_slopes_at(header) + header->slope_count * sizeof(MapSlope);
}

enum { MAP_PIXEL_LAND = 1, MAP_PIXEL_HAS_SLOPE = 8, MAP_PIXEL_INSIDE = 16 };  // inside the Robinson outline
static inline int pixel_height(uint8_t flags) { return flags >> 1 & 3; }     // 0 low, 1 hills, 2 mountains
static inline int pixel_cover(uint8_t flags) { return flags >> 5; }          // COVER_

// What covers land. At sea it's 0 for deep and 1 for shallow water.
enum { COVER_GRASS, COVER_FOREST, COVER_DRY, COVER_TUNDRA, COVER_LAKE, COVER_ICE };

// One bit for each pixel.
#define MOST_ROWS (MAP_H + MAP_SOUTH_H)
#define MOST_PIXELS (MAP_W * MOST_ROWS)
#define BITMAP_BYTES ((MOST_PIXELS + 7) / 8)
static inline bool get_bit(const uint8_t *bits, int index) { return bits[index >> 3] >> (index & 7) & 1; }
static inline void set_bit(uint8_t *bits, int index, bool is_set) {
  if (is_set)
    bits[index >> 3] |= 1 << (index & 7);
  else
    bits[index >> 3] &= ~(1 << (index & 7));
}
