#pragma once
#include <pebble.h>

// Days in local time. Whole days are counted from noon, so a 23- or 25-hour day can't skip or repeat a date.

time_t noon_on(int year, int month, int day);  // month 1 to 12
time_t noon_in_days(time_t from, int days);    // noon on the day `from` is in, or that many days later
bool is_same_day(time_t a, time_t b);
int days_until(time_t when);  // 0 today
