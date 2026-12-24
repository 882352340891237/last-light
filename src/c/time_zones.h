#pragma once
#include <pebble.h>
#include "gen_tzmap.h"

// Cities and time zones for the world time screen. In order: your own cities, the rest of the cities on Casio's
// world time watches, then one city for each set of clock rules in the time zone map (tools/gen_tzmap.py), so that
// every offset in use has at least one.

#define MAX_OWN_CITIES 6
#define MAX_MORE_CITIES 49
#define MAX_CITIES (MAX_OWN_CITIES + MAX_MORE_CITIES + TZ_PATTERN_COUNT)

// Saved, and sent by the phone, as it stands in memory: don't change the fields.
typedef struct {
  char code[4];
  char name[12];
  int16_t latitude_e2, longitude_e2;  // degrees x 100
  int16_t offset, later_offset;       // minutes from UTC, now and after the next clock change
  int32_t change_at;                  // when that is, 0 for none
} City;

void cities_load(void);
void cities_receive(DictionaryIterator *message);
int city_count(void);
int own_city_count(void);
const City *city_at(int index);
int city_offset(const City *city, time_t now);
bool city_is_open_ocean(const City *city);

// Fills cities[] (room for MAX_CITIES) with the index of one city for each UTC offset in use now, west to east, and
// returns how many. Your own cities come before better known ones.
int zones_in_use(int *cities);

// The offset now, in minutes, for a pattern number in the time zone map.
int time_zone_pattern_offset(int pattern);
void time_zone_patterns_refresh(void);
