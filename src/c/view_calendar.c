// The month screen.
#include "view_calendar.h"
#include "dates.h"
#include "gfx.h"
#include "holidays.h"
#include "row_parts.h"
#include "views.h"

int week_column_centre_q(int column) { return EDGE_LEFT * 4 + (EDGE_RIGHT - EDGE_LEFT) * 4 * (2 * column + 1) / 14; }

uint8_t day_dot_colour(const struct tm *date) {
  int year = date->tm_year + 1900, month = date->tm_mon + 1;
  if (is_countdown_day(year, month, date->tm_mday)) return ORANGE;
  return holiday_name_on(year, month, date->tm_mday) ? RED : 0;
}

static void draw_day(int column, int y, const struct tm *date, bool is_this_month, bool is_today) {
  int centre_q = week_column_centre_q(column), centre = centre_q >> 2;
  uint8_t colour = !is_this_month ? DARK_GREY : column >= 5 ? LIGHT_GREY : WHITE;
  if (is_today) {
    gfx_fill(centre - 12, y - 4, centre + 12, y + ROW_CAP_HEIGHT + 3, WHITE);
    colour = BLACK;
  }
  char text[4];
  snprintf(text, sizeof text, "%d", date->tm_mday);
  gfx_text(FONT_ROW, centre_q - gfx_text_width_q(FONT_ROW, text) / 2, y, text, colour);
  uint8_t dot = is_this_month ? day_dot_colour(date) : 0;
  if (dot) gfx_fill(centre - 1, y + ROW_CAP_HEIGHT + 5, centre + 1, y + ROW_CAP_HEIGHT + 6, dot);
}

void draw_calendar_view(void) {
  static const char *const MONTH_NAMES[] = {"January", "February", "March",     "April",   "May",      "June",
                                            "July",    "August",   "September", "October", "November", "December"};
  static const char *const WEEKDAYS[] = {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"};
  enum { WEEKS = 6, FIRST_WEEK_Y = 46, WEEK_HEIGHT = 27 };
  time_t now = time(NULL);
  struct tm today = *localtime(&now);
  char title[24];
  snprintf(title, sizeof title, "%s %d", MONTH_NAMES[today.tm_mon], today.tm_year + 1900);
  draw_view_title(title);
  for (int column = 0; column < 7; column++) {
    const char *name = WEEKDAYS[column];
    gfx_text(
        FONT_SMALL, week_column_centre_q(column) - gfx_text_width_q(FONT_SMALL, name) / 2, 27, name,
        column >= 5 ? DARK_GREY : LIGHT_GREY);
  }
  time_t first = noon_in_days(now, 1 - today.tm_mday);
  int first_column = (localtime(&first)->tm_wday + 6) % 7;
  for (int i = 0; i < WEEKS * 7; i++) {
    time_t noon = noon_in_days(first, i - first_column);
    struct tm date = *localtime(&noon);
    bool is_this_month = date.tm_mon == today.tm_mon;
    draw_day(i % 7, FIRST_WEEK_Y + i / 7 * WEEK_HEIGHT, &date, is_this_month, is_this_month && date.tm_mday == today.tm_mday);
  }
}
