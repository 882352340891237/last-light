// The big time with the date under it, and the colours of the face.
#include "time_box.h"
#include "face.h"
#include "gfx.h"
#include "items.h"
#include "numbers.h"
#include "phone_data.h"
#include "row_parts.h"
#include "seconds.h"
#include "settings.h"
#include "sun.h"
#include "time_format.h"

// ---- The box

// Where things are in the box, from its top, for each TIME_ size.
static const struct {
  uint8_t height, time_y, line_y, date_y;
} BOXES[] = {
    [TIME_LARGE] = {BOX_H, BOX_TIME_Y, BOX_LINE_Y, BOX_DATE_Y},
    [TIME_MEDIUM] = {BOX_H - ROW_H, 3, 53, 56},  // as tight as it gets: the row it makes room for is worth more
    [TIME_SMALL] = {BOX_H - ROW_H, 7, 49, 54},
};

int time_box_height(void) { return BOXES[g_settings.time_size].height; }

// Pixels cut from the end of the box's row at y, for the rounded corners.
static int corner_cut(int box_y, int height, int y) {
  static const uint8_t CUT[] = {3, 1, 1};
  int row = MIN(y - (box_y + 1), box_y + height - 2 - y);
  return row < (int)ARRAY_LENGTH(CUT) ? CUT[row] : 0;
}

static void draw_background(int box_y, int size) {
  int height = BOXES[size].height;
  for (int y = box_y + 1; y <= box_y + height - 2; y++) {
    int cut = corner_cut(box_y, height, y);
    gfx_hline(cut, SCREEN_WIDTH - 1 - cut, y, WHITE);
  }
  gfx_hline(0, SCREEN_WIDTH - 1, box_y + BOXES[size].line_y, BLACK);
}

// ---- The big time

typedef struct {
  int font, x, y;
  char text[6];
  int seconds_font, seconds_x, seconds_y;
  const char *half;  // AM or PM, NULL on the 24-hour clock
  int half_x;
} BigTime;

// AM or PM and the seconds stand at the ends of the box, and the time in the middle of what they leave. Seconds that
// only show now and then keep their place, or the time would move just when you look at it.
static BigTime place_big_time(int box_y, int size, bool has_seconds, const struct tm *when) {
  enum { GAP = 4 };
  static const uint8_t SECONDS_FONTS[] = {FONT_SECONDS_22, FONT_SECONDS_30};
  int hour = g_settings.clock24 ? when->tm_hour : when->tm_hour % 12 ? when->tm_hour % 12 : 12;
  bool is_short = !g_settings.clock24 && hour < 10, is_one_line = size == TIME_SMALL && has_seconds;
  BigTime time = {.y = box_y + BOXES[size].time_y, .font = FONT_TIME};
  if (size == TIME_SMALL) {
    time.font = FONT_TIME_35;
  } else if (size == TIME_MEDIUM) {
    time.font = FONT_TIME_48;
  } else if (has_seconds && g_settings.clock24) {  // four full-size digits leave no room beside them
    time.font = FONT_TIME_48;
    time.y += (gfx_letter_height(FONT_TIME, '8') - gfx_letter_height(FONT_TIME_48, '8')) / 2;
  }
  snprintf(time.text, sizeof time.text, "%02d:%02d", hour, when->tm_min);
  if (is_short) time.text[0] = '!';  // a blank as wide as a digit in these fonts

  int left = BOX_TEXT_LEFT, right = BOX_TEXT_RIGHT;
  bool half_is_right = g_settings.ampm_on_right || has_seconds;
  if (is_one_line) half_is_right = false;
  if (!g_settings.clock24) {
    time.half = when->tm_hour < 12 ? "AM" : "PM";
    int width = gfx_text_ink_right(FONT_ROW, time.half);
    time.half_x = half_is_right ? BOX_TEXT_RIGHT - width : BOX_TEXT_LEFT;
    if (half_is_right)
      right = time.half_x - GAP;
    else
      left += width + GAP;  // AM is as wide as PM in this font
  }
  if (has_seconds && !is_one_line) {
    time.seconds_font = SECONDS_FONTS[g_settings.seconds_size];
    time.seconds_x = BOX_TEXT_RIGHT - gfx_text_ink_right(time.seconds_font, "88");
    time.seconds_y = time.y + gfx_letter_bottom(time.font, '8') - gfx_letter_bottom(time.seconds_font, '8');
    right = MIN(right, time.seconds_x + gfx_text_ink_left(time.seconds_font, "88") - GAP);
  }

  // Measured with 8s, the widest digit, and as if the hour had two digits, so that it never moves: not at 10:00 either.
  char widest[] = "88:88:88";
  if (!is_one_line) widest[5] = 0;
  if (!g_settings.clock24) widest[0] = '1';
  int ink_left = gfx_text_ink_left(time.font, widest), ink_right = gfx_text_ink_right(time.font, widest);
  bool is_against_right = size == TIME_LARGE && right == BOX_TEXT_RIGHT;  // the full-size time fills the box on its own
  time.x = is_against_right ? right - ink_right : (left + right - ink_left - ink_right) / 2;
  if (is_one_line) {
    time.seconds_font = time.font;
    time.seconds_x = time.x + gfx_text_width_q(time.font, "88:88:") / 4;
    time.seconds_y = time.y;
  }
  return time;
}

static void draw_seconds_text(const BigTime *time, const struct tm *when) {
  char text[4];
  snprintf(text, sizeof text, "%02d", when->tm_sec);
  gfx_text(time->seconds_font, time->seconds_x * 4, time->seconds_y, text, BLACK);
}

static void draw_big_time(int box_y, int size, bool has_seconds, const struct tm *when) {
  BigTime time = place_big_time(box_y, size, has_seconds, when);
  gfx_text(time.font, time.x * 4, time.y, time.text, BLACK);
  if (time.half) gfx_text(FONT_ROW, time.half_x * 4, time.y + 1, time.half, BLACK);
  if (!has_seconds || !seconds_are_shown()) return;
  draw_seconds_text(&time, when);
  if (time.seconds_font == time.font) {
    int colon_x_q = time.seconds_x * 4 - gfx_text_width_q(time.font, ":");
    gfx_text(time.font, colon_x_q, time.y, ":", BLACK);
  }
}

static void format_date_piece(int piece, const struct tm *date, char *text, size_t size) {
  static const char *const LONG_DAYS[] = {"Sunday",   "Monday", "Tuesday", "Wednesday",
                                          "Thursday", "Friday", "Saturday"};
  int year = date->tm_year + 1900, month = date->tm_mon + 1, day = date->tm_mday;
  const char *weekday = DAYS[date->tm_wday], *month_name = MONTHS[date->tm_mon];
  text[0] = 0;
  switch (piece) {
  case DATE_WEEKDAY_SHORT: snprintf(text, size, "%s", weekday); break;
  case DATE_WEEKDAY: snprintf(text, size, "%s", LONG_DAYS[date->tm_wday]); break;
  case DATE_ISO: snprintf(text, size, "%04d-%02d-%02d", year, month, day); break;
  case DATE_DAY_MONTH: snprintf(text, size, "%d %s", day, month_name); break;
  case DATE_MONTH_DAY: snprintf(text, size, "%s %d", month_name, day); break;
  case DATE_DMY: snprintf(text, size, "%02d/%02d/%02d", day, month, year % 100); break;
  case DATE_MDY: snprintf(text, size, "%02d/%02d/%02d", month, day, year % 100); break;
  case DATE_DAY_MONTH_YEAR: snprintf(text, size, "%d %s %04d", day, month_name, year); break;
  case DATE_WEEKDAY_DAY: snprintf(text, size, "%s %d", weekday, day); break;
  case DATE_WEEK_NUMBER: strftime(text, size, "W%V", date); break;  // ISO weeks
  case DATE_DAY_OF_YEAR: snprintf(text, size, "D%03d", date->tm_yday + 1); break;
  }
}

// What's at one end of the date line: a piece of the date, or an item.
typedef struct {
  bool is_item;
  ItemContent item;
  char text[24];
  int width_q;
} DateSlot;

static DateSlot date_slot(int value, const struct tm *date) {
  DateSlot slot = {.is_item = value >= DATE_SLOT_ITEM};
  if (!slot.is_item) {
    format_date_piece(value, date, slot.text, sizeof slot.text);
    slot.width_q = gfx_text_width_q(FONT_DATE, slot.text);
  } else if (item_content(value - DATE_SLOT_ITEM, &slot.item)) {
    slot.width_q = item_width(&slot.item) * 4;
  }
  return slot;
}

static void draw_date_slot(const DateSlot *slot, int x_q, int y) {
  if (!slot->width_q) return;
  if (slot->is_item)
    draw_item(&slot->item, x_q / 4, y + 2, BLACK);  // smaller letters, centred on the date's
  else
    gfx_text(FONT_DATE, x_q, y, slot->text, BLACK);
}

static void draw_date_line(int y, const struct tm *date) {
  const int ROOM_Q = (BOX_TEXT_RIGHT - BOX_TEXT_LEFT - 8) * 4;
  DateSlot left = date_slot(g_settings.date_left, date), right = date_slot(g_settings.date_right, date);
  if (left.width_q + right.width_q > ROOM_Q && g_settings.date_left == DATE_WEEKDAY) {
    left = date_slot(DATE_WEEKDAY_SHORT, date);
  }
  if (left.width_q + right.width_q <= ROOM_Q) draw_date_slot(&left, BOX_TEXT_LEFT * 4, y);
  draw_date_slot(&right, BOX_TEXT_RIGHT * 4 - right.width_q, y);
}

static void draw_box(int y, int size, bool has_seconds, const struct tm *when) {
  draw_background(y, size);
  draw_big_time(y, size, has_seconds, when);
  draw_date_line(y + BOXES[size].date_y, when);
}

void draw_time_box_for(int y, const struct tm *when) { draw_box(y, TIME_LARGE, false, when); }

void draw_time_box(int y) {
  time_t now = time(NULL);
  struct tm local = *localtime(&now);  // a copy, because the items in the date line use localtime() too
  draw_box(y, g_settings.time_size, g_settings.seconds != SECONDS_OFF, &local);
}

// ---- Colours

// By the settings' numbers: white, pale yellow, peach, mint, LCD olive, sky blue, grey, black.
static const uint8_t PAPERS[8] = {WHITE,
                                  PALE_YELLOW,
                                  GColorRajahARGB8,
                                  GColorMediumAquamarineARGB8,
                                  GColorBrassARGB8,
                                  LIGHT_BLUE,
                                  LIGHT_GREY,
                                  BLACK};
// Automatic, black, white, grey, red, blue, green, orange.
#define INK_AUTOMATIC 0
static const uint8_t INKS[8] = {INK_AUTOMATIC, BLACK, WHITE, DARK_GREY, GColorRedARGB8, GColorBlueARGB8, GColorDarkGreenARGB8, ORANGE};

static uint8_t time_box_paper(void) {
  enum { NIGHT_ALTITUDE = -4, GOLDEN_ALTITUDE = 6 };  // degrees, the usual limits of the golden hour
  if (g_settings.time_box_follows_sun && g_place.known) {
    double altitude = sun_altitude();
    if (altitude <= NIGHT_ALTITUDE) return BLACK;
    if (altitude <= GOLDEN_ALTITUDE) return PALE_YELLOW;
  }
  return PAPERS[g_settings.time_box_colour];
}

static bool is_light(uint8_t colour) { return (colour >> 4 & 3) + (colour >> 2 & 3) + (colour & 3) >= 5; }

// The ink picked, or a readable one when it's automatic or would vanish on this paper.
static uint8_t ink_on(uint8_t paper, uint8_t picked, bool paper_is_light) {
  if (picked != INK_AUTOMATIC && picked != paper) return picked;
  return paper_is_light ? BLACK : WHITE;
}

static bool is_grey(uint8_t colour) { return (colour >> 4 & 3) == (colour & 3) && (colour >> 2 & 3) == (colour & 3); }

// Replaces black, the greys and white by the steps from one colour to the other. Colours stay as they are.
static void recolour_greys(int x0, int x1, int y, uint8_t for_black, uint8_t for_white) {
  uint8_t steps[4];
  for (int grey = 0; grey < 4; grey++) {
    steps[grey] = 0xC0;
    for (int shift = 0; shift <= 4; shift += 2) {
      int from = for_black >> shift & 3, to = for_white >> shift & 3;
      steps[grey] |= (from * 3 + (to - from) * grey + 1) / 3 << shift;
    }
  }
  for (int x = x0; x <= x1; x++) {
    uint8_t colour = gfx_get(x, y);
    if (is_grey(colour)) gfx_pixel(x, y, steps[colour & 3]);
  }
}

static void recolour_box_rows(int x0, int x1, int y0, int y1, int box_y, int height) {
  uint8_t paper = time_box_paper(), ink = ink_on(paper, INKS[g_settings.time_box_ink], paper != BLACK);
  if (paper == WHITE && ink == BLACK) return;
  for (int y = y0; y <= y1; y++) {
    int cut = corner_cut(box_y, height, y);
    recolour_greys(MAX(x0, cut), MIN(x1, SCREEN_WIDTH - 1 - cut), y, ink, paper);
  }
}

void recolour_time_box(int box_y, int height) {
  recolour_box_rows(0, SCREEN_WIDTH - 1, box_y + 1, box_y + height - 2, box_y, height);
}

void redraw_seconds(int box_y) {
  time_t now = time(NULL);
  const struct tm *local = localtime(&now);
  BigTime time = place_big_time(box_y, g_settings.time_size, true, local);
  // The place of an 8, and a pixel around it: some digits reach one further.
  int x0 = time.seconds_x + gfx_text_ink_left(time.seconds_font, "88") - 1;
  int x1 = time.seconds_x + gfx_text_ink_right(time.seconds_font, "88");
  int y0 = time.seconds_y - 1, y1 = time.seconds_y + gfx_letter_bottom(time.seconds_font, '8');
  gfx_fill(x0, y0, x1, y1, WHITE);
  draw_seconds_text(&time, local);
  recolour_box_rows(x0, x1, y0, y1, box_y, time_box_height());
}

static bool is_pale_colour(uint8_t colour) { return !is_grey(colour) && is_light(colour); }

void recolour_face(GRect map) {
  enum { COLOUR_BLACK, COLOUR_AS_TIME_BOX, COLOUR_FIRST_PAPER };
  if (g_settings.face_colour == COLOUR_BLACK && g_settings.face_ink == INK_AUTOMATIC) return;
  uint8_t paper = g_settings.face_colour == COLOUR_BLACK         ? BLACK
                  : g_settings.face_colour == COLOUR_AS_TIME_BOX ? time_box_paper()
                                                                 : PAPERS[g_settings.face_colour - COLOUR_FIRST_PAPER];
  uint8_t ink = ink_on(paper, INKS[g_settings.face_ink], is_light(paper));
  // On light paper, pale colours such as the sun icon's yellow would fade away, so the black pixels beside them become
  // ink. That needs the rows above and below as they were before they were recoloured.
  static uint8_t above[SCREEN_WIDTH], row[SCREEN_WIDTH], below[SCREEN_WIDTH];
  memset(above, BLACK, sizeof above);
  for (int x = 0; x < SCREEN_WIDTH; x++) row[x] = gfx_get(x, 0);
  for (int y = 0; y < SCREEN_HEIGHT; y++) {
    for (int x = 0; x < SCREEN_WIDTH; x++) below[x] = y + 1 < SCREEN_HEIGHT ? gfx_get(x, y + 1) : BLACK;
    bool is_time_box = y >= g_time_box_y && y < g_time_box_y + time_box_height();
    bool crosses_map = y >= map.origin.y && y < map.origin.y + map.size.h;
    int end = is_time_box ? 0 : crosses_map ? map.origin.x : SCREEN_WIDTH;  // the map reaches the right edge
    recolour_greys(0, end - 1, y, paper, ink);
    for (int x = 0; x < end && is_light(paper); x++) {
      if (row[x] != BLACK) continue;
      bool beside_pale = (x > 0 && is_pale_colour(row[x - 1])) ||
                         (x < SCREEN_WIDTH - 1 && is_pale_colour(row[x + 1])) || is_pale_colour(above[x]) ||
                         is_pale_colour(below[x]);
      if (beside_pale) gfx_pixel(x, y, ink);
    }
    memcpy(above, row, sizeof row);
    memcpy(row, below, sizeof below);
  }
}
