// The batteries and heart rate to the left of the small map.
#include "top_left.h"
#include "battery.h"
#include "gen_layout.h"
#include "gfx.h"
#include "icons.h"
#include "numbers.h"
#include "phone_data.h"
#include "popups.h"
#include "row_parts.h"
#include "settings.h"

#define LINES TL_ROWS
#define TEXT_BYTES 12
enum { LINE_1, LINE_2, LINE_HEART_RATE };

// The column has room for two letters beside an icon, so a time left becomes 9h, <d (10 hours to a day), 9d,
// 9w (whole weeks from 10 days) or ch (charging).
static void shorten_time_left(char *text) {
  int number = atoi(text), length = strlen(text);
  char unit = length ? text[length - 1] : 0;
  if (!strcmp(text, "chg"))
    strcpy(text, "ch");
  else if (unit == 'h' && number >= 10)
    strcpy(text, "<d");
  else if (unit == 'd' && number >= 10)
    snprintf(text, TEXT_BYTES, "%dw", MIN(number / 7, 9));
}

static void battery_line_text(int which, char *text) {
  battery_text(which, text, TEXT_BYTES);
  if (which == TOP_LEFT_WATCH_TIME || which == TOP_LEFT_PHONE_TIME) shorten_time_left(text);
}

static void draw_line_icon(int line, int x, int y) {
  int which = line == LINE_1 ? g_settings.top_left_1 : g_settings.top_left_2;
  bool is_phone = which == TOP_LEFT_PHONE_BATTERY || which == TOP_LEFT_PHONE_TIME;
  bool is_time = which == TOP_LEFT_WATCH_TIME || which == TOP_LEFT_PHONE_TIME;
  if (line == LINE_HEART_RATE)
    gfx_icon(IC_HEART, x + 2, y + 1);
  else if (line == LINE_2 && is_time) {  // line 1 already has the battery, so this is where Bluetooth shows
    if (g_phone_connected) gfx_icon(IC_BT, x + 3, y);
  } else if (is_phone)
    draw_phone_icon(x + 3, y, g_phone_charging);
  else
    draw_battery_icon(x + 3, y, g_watch_battery.charge_percent, g_watch_battery.is_charging);
}

static void draw_lines(int block_y, int block_height, bool with_boxes, int dx, int dy) {
  char text[3][TEXT_BYTES];
  battery_line_text(g_settings.top_left_1, text[LINE_1]);
  battery_line_text(g_settings.top_left_2, text[LINE_2]);
  HealthValue heart_rate = health_service_peek_current_value(HealthMetricHeartRateBPM);
  snprintf(text[LINE_HEART_RATE], TEXT_BYTES, heart_rate > 0 ? "%d" : "--", (int)heart_rate);

  int step = LINES == 3 ? (block_height - 10) / 3 : (block_height - 10) / 2;
  int first_y = block_y + (block_height - (LINES - 1) * step - 12) / 2 + 1 + dy;
  // boxes first, so that one line's box can't cover the text of another
  for (int pass = with_boxes ? 0 : 1; pass < 2; pass++) {
    for (int line = 0; line < LINES; line++) {
      bool has_icon = strlen(text[line]) < 3;  // three figures need the icon's room
      int y = first_y + line * step, text_x = dx + (has_icon ? 13 : 2);
      if (pass == 0) {
        draw_popup_box(dx, y - 2, text_x + gfx_text_width_q(FONT_ROW, text[line]) / 4 + 2, y + 12);
        continue;
      }
      if (has_icon) draw_line_icon(line, dx, y);
      bool is_bare_heart_rate = line == LINE_HEART_RATE && !has_icon;  // in red, since the heart is gone
      gfx_text(FONT_ROW, text_x * 4, y, text[line], is_bare_heart_rate ? RED : WHITE);
    }
  }
}

void draw_top_left(int block_y, int block_height, bool is_over_map) {
  bool with_boxes = is_over_map && g_settings.popup_style == POPUP_BLACK_BOX;
  if (is_over_map && !with_boxes) {  // like the pop-ups' text, but always white: the icons are
    g_gfx_force = BLACK;
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++)
        if (dx || dy) draw_lines(block_y, block_height, false, dx, dy);
    g_gfx_force = -1;
  }
  draw_lines(block_y, block_height, with_boxes, 0, 0);
}
