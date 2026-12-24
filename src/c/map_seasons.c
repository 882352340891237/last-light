// Snow, sea ice, dry grass and autumn leaves.
#include "map_seasons.h"
#include "gen_layout.h"
#include "map_file.h"
#include "numbers.h"

static uint8_t s_snow[BITMAP_BYTES], s_off_season[BITMAP_BYTES];

bool pixel_has_snow(int pixel) { return get_bit(s_snow, pixel); }

bool pixel_is_off_season(int pixel) { return get_bit(s_off_season, pixel); }

uint8_t pixel_hash(int pixel, int salt) {
  uint32_t hash = (uint32_t)(pixel * 2 + salt) * 2654435761u;
  hash ^= hash >> 15;
  hash *= 2246822519u;
  return hash >> 24;
}

// ---- Between two months
// The data is for the middle of each month.

typedef struct {
  int first, second;  // January is 0
  int second_weight;  // out of 256
} Months;

static Months months_around(int day_of_year) {
  enum { MID_JANUARY = 15 };
  int months_q8 = (day_of_year - MID_JANUARY) * 25600 / 3044;  // a month is 30.44 days
  if (months_q8 < 0) return (Months){.first = 11, .second = 0, .second_weight = months_q8 + 256};
  int first = (months_q8 >> 8) % 12;
  return (Months){.first = first, .second = (first + 1) % 12, .second_weight = months_q8 & 255};
}

static int between(Months months, int first, int second) {
  return first * (256 - months.second_weight) + second * months.second_weight;
}

// ---- Reading the file, some pixels at a time to need little memory

#define PIXELS_AT_ONCE 32

typedef struct __attribute__((packed)) {
  uint16_t pixel;
  uint8_t cover[12];  // sixteenths of the pixel with snow, for each month
} SnowRecord;

typedef struct __attribute__((packed)) {
  uint16_t pixel;
  uint16_t months;  // one bit for each month off season, January the lowest
} SeasonRecord;

// About half a pixel must have snow to be white. With less, the map had far more white than satellite pictures. Each
// pixel has its own limit between 35% and 65%, so the snow line is ragged, and moves a little each day instead of
// jumping from month to month.
static void read_snow(ResHandle file, size_t at, int count, Months months) {
  SnowRecord records[PIXELS_AT_ONCE];
  for (int i = 0; i < count; i += PIXELS_AT_ONCE) {
    int read = MIN(count - i, PIXELS_AT_ONCE);
    resource_load_byte_range(file, at + i * sizeof *records, (uint8_t *)records, read * sizeof *records);
    for (int j = 0; j < read; j++) {
      const SnowRecord *record = &records[j];
      int cover = between(months, record->cover[months.first], record->cover[months.second]);  // out of 16 x 256
      int limit_percent = 35 + pixel_hash(record->pixel, SALT_SNOW_LINE) * 31 / 256;
      if (cover * 100 >= limit_percent * 16 * 256) set_bit(s_snow, record->pixel, true);
    }
  }
}

static void read_seasons(ResHandle file, size_t at, int count, Months months) {
  SeasonRecord records[PIXELS_AT_ONCE];
  for (int i = 0; i < count; i += PIXELS_AT_ONCE) {
    int read = MIN(count - i, PIXELS_AT_ONCE);
    resource_load_byte_range(file, at + i * sizeof *records, (uint8_t *)records, read * sizeof *records);
    for (int j = 0; j < read; j++) {
      const SeasonRecord *record = &records[j];
      int share = between(months, record->months >> months.first & 1, record->months >> months.second & 1);
      if (share > pixel_hash(record->pixel, SALT_SEASON_START)) set_bit(s_off_season, record->pixel, true);
    }
  }
}

// Drops some of the pixels with few neighbours like them, so that an area fades out instead of ending in a hard line.
// The neighbours are counted as they were before, from copies of the rows above and here.
static void thin_season_edges(void) {
  static bool s_above[MAP_W + 2], s_here[MAP_W + 2];  // with an empty column either side
  memset(s_here, 0, sizeof s_here);
  for (int y = 0; y < MAP_H; y++) {
    memcpy(s_above, s_here, sizeof s_above);
    for (int x = 0; x < MAP_W; x++) s_here[x + 1] = pixel_is_off_season(y * MAP_W + x);
    for (int x = 0; x < MAP_W; x++) {
      if (!s_here[x + 1]) continue;
      int pixel = y * MAP_W + x;
      int neighbours = s_above[x] + s_above[x + 1] + s_above[x + 2] + s_here[x] + s_here[x + 2];
      for (int below = MAX(x - 1, 0); y + 1 < MAP_H && below <= MIN(x + 1, MAP_W - 1); below++) {
        neighbours += pixel_is_off_season((y + 1) * MAP_W + below);
      }
      if ((pixel_hash(pixel, SALT_SEASON_EDGE) & 7) > neighbours) set_bit(s_off_season, pixel, false);
    }
  }
}

void map_seasons_update(ResHandle map_file, int day_of_year) {
  memset(s_snow, 0, sizeof s_snow);
  memset(s_off_season, 0, sizeof s_off_season);
  Months months = months_around(day_of_year);
  MapFileHeader header;
  resource_load_byte_range(map_file, 0, (uint8_t *)&header, sizeof header);
  read_snow(map_file, MAP_SNOW_AT, header.snow_count, months);
  size_t seasons_at = MAP_SNOW_AT + header.snow_count * sizeof(SnowRecord);
  uint16_t season_count = 0;
  resource_load_byte_range(map_file, seasons_at, (uint8_t *)&season_count, sizeof season_count);
  read_seasons(map_file, seasons_at + sizeof season_count, season_count, months);
  thin_season_edges();
}
