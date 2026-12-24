// Times, dates and lengths of time as text.
#include "time_format.h"
#include "dates.h"
#include "settings.h"

const char *const DAYS[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
const char *const MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

static int hour12(int hour) { return hour % 12 ? hour % 12 : 12; }

void format_minute_of_day(char *text, size_t size, int minute) {
  int hour = minute / 60;
  snprintf(text, size, g_settings.clock24 ? "%02d:%02d" : "%2d:%02d", g_settings.clock24 ? hour : hour12(hour), minute % 60);
}

static int minute_of_day(time_t when) {
  struct tm *local = localtime(&when);
  return local->tm_hour * 60 + local->tm_min;
}

void format_clock(char *text, size_t size, time_t when) { format_minute_of_day(text, size, minute_of_day(when)); }

const char *am_pm(int hour, bool tight) {
  if (g_settings.clock24) return "";
  if (tight) return hour < 12 ? "a." : "p.";
  return hour < 12 ? "am" : "pm";
}

static void format_with_am_pm(char *text, size_t size, time_t when, bool tight) {
  if (!when) {
    snprintf(text, size, "--:--");
    return;
  }
  int minute = minute_of_day(when), hour = minute / 60;
  int shown_hour = g_settings.clock24 ? hour : hour12(hour);
  snprintf(text, size, g_settings.clock24 ? "%02d:%02d" : "%d:%02d%s", shown_hour, minute % 60, am_pm(hour, tight));
}

void format_time(char *text, size_t size, time_t when) { format_with_am_pm(text, size, when, false); }

void format_time_tight(char *text, size_t size, time_t when) { format_with_am_pm(text, size, when, true); }

void format_hour(char *text, size_t size, int hour) {
  if (g_settings.clock24)
    snprintf(text, size, "%02d", hour);
  else
    snprintf(text, size, "%d%s", hour12(hour), am_pm(hour, false));
}

void format_date(char *text, size_t size, time_t when) {
  if (!when) {
    snprintf(text, size, "--");
    return;
  }
  struct tm *date = localtime(&when);
  const char *weekday = DAYS[date->tm_wday], *month_name = MONTHS[date->tm_mon];
  int day = date->tm_mday, month = date->tm_mon + 1;
  switch (g_settings.date_format) {
  case 1: snprintf(text, size, "%s %s %d", weekday, month_name, day); break;
  case 2: snprintf(text, size, "%s %d/%d", weekday, day, month); break;
  case 3: snprintf(text, size, "%s %d/%d", weekday, month, day); break;
  case 4: snprintf(text, size, "%s %02d-%02d", weekday, month, day); break;
  default: snprintf(text, size, "%s %d %s", weekday, day, month_name);
  }
}

void format_short_date(char *text, size_t size, time_t when) {
  struct tm *date = localtime(&when);
  snprintf(text, size, "%s %d", DAYS[date->tm_wday], date->tm_mday);
}

void format_days_until(char *text, size_t size, time_t when) {
  if (when)
    snprintf(text, size, "%dd", days_until(when));
  else
    snprintf(text, size, "--");
}

void format_hours_minutes(char *text, size_t size, int seconds) {
  snprintf(text, size, "%dh%02d", seconds / SECONDS_PER_HOUR, seconds % SECONDS_PER_HOUR / SECONDS_PER_MINUTE);
}

void format_sleep(char *text, size_t size, int seconds) {
  if (seconds > 0)
    format_hours_minutes(text, size, seconds);
  else
    snprintf(text, size, "-h--");
}

void format_equation_of_time(char *text, size_t size, int seconds) {
  snprintf(text, size, "%c%dm%02d", seconds < 0 ? '-' : '+', abs(seconds) / 60, abs(seconds) % 60);
}

int second_time_zone_offset(time_t now) {
  bool has_changed = g_settings.second_change_at && now >= g_settings.second_change_at;
  return has_changed ? g_settings.second_offset_later : g_settings.second_offset_now;
}

void format_second_time(char *text, size_t size) {
  time_t now = time(NULL), shifted = now + second_time_zone_offset(now) * SECONDS_PER_MINUTE;
  struct tm *there = gmtime(&shifted);
  format_minute_of_day(text, size, there->tm_hour * 60 + there->tm_min);
}
