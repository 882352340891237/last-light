// Public holidays and the day you count down to.
#include "holidays.h"
#include "dates.h"
#include "message_values.h"
#include "numbers.h"
#include "saved.h"
#include "settings.h"

#define MAX_HOLIDAYS 20
#define NAME_LENGTH 8

// The holidays of the country you're in, from the phone (holidays.js), kept so they last while the phone is away.
// Saved as it stands in memory: don't change the fields.
static struct {
  uint32_t from, until;  // yyyymmdd. Between these a day that isn't listed isn't a holiday
  uint8_t count;
  struct {
    uint8_t year, month, day;  // year from 2000
    char name[NAME_LENGTH + 1];
  } days[MAX_HOLIDAYS];
} s_holidays;

void holidays_load(void) { saved_read(SAVED_HOLIDAYS, &s_holidays, sizeof s_holidays); }

static uint32_t read_uint32(const uint8_t *bytes) {
  return bytes[0] | bytes[1] << 8 | bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

// HOLS: from (uint32), until (uint32), count, then for each holiday its year from 2000, month, day and name.
void holidays_receive(DictionaryIterator *message) {
  const Tuple *tuple = message_bytes(message, MESSAGE_KEY_HOLS);
  if (!tuple) return;
  enum { HEADER_BYTES = 9, HOLIDAY_BYTES = 3 + NAME_LENGTH };
  const uint8_t *bytes = tuple->value->data;
  memset(&s_holidays, 0, sizeof s_holidays);  // a short message means "no list": forget the old one
  if (tuple->length >= HEADER_BYTES) {
    s_holidays.from = read_uint32(bytes);
    s_holidays.until = read_uint32(bytes + 4);
    s_holidays.count = MIN(MIN(bytes[8], MAX_HOLIDAYS), (tuple->length - HEADER_BYTES) / HOLIDAY_BYTES);
    for (int i = 0; i < s_holidays.count; i++) {
      const uint8_t *holiday = bytes + HEADER_BYTES + i * HOLIDAY_BYTES;
      s_holidays.days[i].year = holiday[0];
      s_holidays.days[i].month = holiday[1];
      s_holidays.days[i].day = holiday[2];
      memcpy(s_holidays.days[i].name, holiday + 3, NAME_LENGTH);
    }
  }
  persist_write_data(SAVED_HOLIDAYS, &s_holidays, sizeof s_holidays);
}

// Western Easter Sunday, by the "anonymous Gregorian" method. The letters are the ones it's always written with.
static time_t easter_noon(int year) {
  int a = year % 19, b = year / 100, c = year % 100, d = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3;
  int h = (19 * a + b - d - g + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7;
  int m = (a + 11 * h + 22 * l) / 451, month_and_day = h + l - 7 * m + 114;
  return noon_on(year, month_and_day / 31, month_and_day % 31 + 1);
}

const char *holiday_name_on(int year, int month, int day) {
  uint32_t date = year * 10000 + month * 100 + day;
  if (s_holidays.from && date >= s_holidays.from && date <= s_holidays.until) {
    for (int i = 0; i < s_holidays.count; i++) {
      if (s_holidays.days[i].year + 2000 == year && s_holidays.days[i].month == month && s_holidays.days[i].day == day) {
        return s_holidays.days[i].name;
      }
    }
    return NULL;
  }
  // No list for this day, so only the four that most countries with public holidays have.
  if (month == 1 && day == 1) return "NEW YR";
  if (month == 12 && day == 25) return "XMAS";
  time_t after_easter = noon_on(year, month, day) - easter_noon(year);
  // half a day either way, for a clock change in between
  int days_after = (after_easter + (after_easter > 0 ? SECONDS_PER_DAY / 2 : -SECONDS_PER_DAY / 2)) / SECONDS_PER_DAY;
  if (days_after == 0) return "EASTER";
  if (days_after == -2) return "GOOD FRI";
  return NULL;
}

const char *next_holiday(time_t *when) {
  time_t noon = noon_in_days(time(NULL), 0);
  for (int i = 0; i < 370; i++) {
    time_t day = noon + (time_t)i * SECONDS_PER_DAY;
    struct tm *date = localtime(&day);
    const char *name = holiday_name_on(date->tm_year + 1900, date->tm_mon + 1, date->tm_mday);
    if (name) {
      *when = day;
      return name;
    }
  }
  return NULL;
}

bool is_countdown_day(int year, int month, int day) {
  return g_settings.countdown_date && g_settings.countdown_date == year * 10000 + month * 100 + day;
}
