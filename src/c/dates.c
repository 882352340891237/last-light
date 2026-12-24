// Days in local time.
#include "dates.h"

time_t noon_on(int year, int month, int day) {
  struct tm date = {.tm_year = year - 1900, .tm_mon = month - 1, .tm_mday = day, .tm_hour = 12};
  return mktime(&date);
}

time_t noon_in_days(time_t from, int days) {
  struct tm date = *localtime(&from);
  date.tm_mday += days;
  date.tm_hour = 12;
  date.tm_min = date.tm_sec = 0;
  return mktime(&date);
}

bool is_same_day(time_t a, time_t b) {
  struct tm first = *localtime(&a), *second = localtime(&b);
  return first.tm_yday == second->tm_yday && first.tm_year == second->tm_year;
}

int days_until(time_t when) {
  int seconds = noon_in_days(when, 0) - noon_in_days(time(NULL), 0);
  return (seconds + SECONDS_PER_DAY / 2) / SECONDS_PER_DAY;
}
