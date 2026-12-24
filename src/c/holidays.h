#pragma once
#include <pebble.h>

// Public holidays and the day you count down to. Months are 1 to 12, years in full.

void holidays_load(void);
void holidays_receive(DictionaryIterator *message);
const char *holiday_name_on(int year, int month, int day);  // short, or NULL
const char *next_holiday(time_t *when);                     // from today on; NULL when there's none in a year
bool is_countdown_day(int year, int month, int day);
