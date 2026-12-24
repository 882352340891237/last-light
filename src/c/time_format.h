#pragma once
#include <pebble.h>

// Times, dates and lengths of time as text, on the 12- or 24-hour clock picked in settings.

extern const char *const DAYS[];    // "Sun" first
extern const char *const MONTHS[];  // "Jan" first

// "09:05", or " 9:05" on the 12-hour clock: the space keeps a column of times in line.
void format_minute_of_day(char *text, size_t size, int minute);
void format_clock(char *text, size_t size, time_t when);

// On the full-screen views, where there's room for am and pm: "09:05", "9:05am", or "9:05a." when tight. "--:--" for 0.
void format_time(char *text, size_t size, time_t when);
void format_time_tight(char *text, size_t size, time_t when);
void format_hour(char *text, size_t size, int hour);  // under a graph: "09", "9am"
const char *am_pm(int hour, bool tight);              // "" on the 24-hour clock

void format_date(char *text, size_t size, time_t when);        // "Fri 9 Jan", as picked in settings; "--" for 0
void format_short_date(char *text, size_t size, time_t when);  // "Fri 9"
void format_days_until(char *text, size_t size, time_t when);  // "3d"; "--" for 0
void format_hours_minutes(char *text, size_t size, int seconds);  // "7h05"
void format_sleep(char *text, size_t size, int seconds);          // the same; "-h--" for none
void format_equation_of_time(char *text, size_t size, int seconds);  // "+3m05"

int second_time_zone_offset(time_t now);  // minutes from UTC
void format_second_time(char *text, size_t size);
