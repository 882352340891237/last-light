// The rows of the face.
#include "rows.h"
#include "battery.h"
#include "dates.h"
#include "gen_layout.h"
#include "gfx.h"
#include "health.h"
#include "holidays.h"
#include "icons.h"
#include "items.h"
#include "numbers.h"
#include "phone_data.h"
#include "row_parts.h"
#include "settings.h"
#include "sun.h"
#include "tides.h"
#include "time_format.h"
#include "units.h"
#include "view_calendar.h"
#include "weather_graph.h"

#define TEXT_BYTES 10

static uint8_t label_colour(uint8_t value_colour) { return g_settings.grey_labels ? LIGHT_GREY : value_colour; }

static uint8_t label_icon_tint(void) { return g_settings.grey_labels ? LIGHT_GREY : 0; }

static void draw_sun_row(int y) {
  char sunrise[TEXT_BYTES] = "--:--", sunset[TEXT_BYTES] = "--:--", middle[TEXT_BYTES];
  time_t rise, set;
  if (g_place.known && sun_times_on(noon_in_days(time(NULL), 0), &rise, &set)) {
    format_clock(sunrise, sizeof sunrise, rise);
    format_clock(sunset, sizeof sunset, set);
  }
  Part middle_label = ICON(IC_GLOBE, 0);
  if (g_settings.sun_row_middle)
    middle_label = TEXT(FONT_SMALL, sun_countdown(middle, sizeof middle) ? "DAY" : "NGT", 0);
  else
    format_second_time(middle, sizeof middle);
  PartGroup groups[] = {
      {2, {ICON(IC_SUN_UP, 0), TEXT(FONT_ROW, sunrise, 0)}},
      {2, {middle_label, TEXT(FONT_ROW, middle, 0)}},
      {2, {ICON(IC_SUN_DOWN, 0), TEXT(FONT_ROW, sunset, 0)}},
  };
  draw_row(y, groups, ARRAY_LENGTH(groups), NULL);
}

bool rain_is_soon(void) {
  enum { HOURS = 3, LIKELY = 50 };
  if (!g_forecast.start) return false;
  int this_hour = (time(NULL) - g_forecast.start) / SECONDS_PER_HOUR;
  for (int hour = this_hour; hour < this_hour + HOURS; hour++) {
    if (hour < 0 || hour >= FORECAST_HOURS || g_forecast.rain[hour] == RAIN_UNKNOWN) continue;
    if (g_forecast.rain[hour] >= LIKELY) return true;
  }
  return false;
}

static int groups_width_q(const PartGroup *groups, int count) {
  int width = 0;
  for (int i = 0; i < count; i++) width += group_width_q(&groups[i]);
  return width;
}

static void draw_weather_row(int y) {
  enum { GROUPS = 4, WIND = 2, SMALLEST_GAP = 4 };
  bool is_stale = weather_is_stale(time(NULL)), has_grey_labels = g_settings.grey_labels;
  uint8_t colour = is_stale ? LIGHT_GREY : WHITE, icon_tint = is_stale ? LIGHT_GREY : 0;
  uint8_t label = label_colour(colour), wind_tint = has_grey_labels ? LIGHT_GREY : icon_tint;
  uint8_t umbrella_tint = !is_stale && rain_is_soon() ? LIGHT_BLUE : icon_tint;

  char temperature[TEXT_BYTES], uv[TEXT_BYTES] = "-", wind[TEXT_BYTES] = "--", rain[TEXT_BYTES];
  format_temperature(temperature, sizeof temperature, temperature_shown_x10());
  if (g_place.uv >= 0) snprintf(uv, sizeof uv, "%d", g_place.uv);
  if (g_place.wind >= 0) snprintf(wind, sizeof wind, "%d", to_shown_wind(g_place.wind));
  format_rain_chance(rain, sizeof rain);
  if (has_grey_labels) {  // the units are then parts of their own
    *strstr(temperature, "°") = 0;
    *strchr(rain, '%') = 0;
  }
  PartGroup groups[GROUPS] = {
      {2, {ICON(weather_icon(), icon_tint), TEXT(FONT_ROW, temperature, colour), TEXT(FONT_ROW, "°", label)}},
      {2, {TEXT(FONT_SMALL, "UV", label), TEXT(FONT_ROW, uv, colour)}},
      {2, {ICON(wind_icon(), wind_tint), TEXT(FONT_ROW, wind, colour), SPACE_Q((ARROW_SIZE + 1) * 4)}},
      {2, {ICON(IC_UMBRELLA, umbrella_tint), TEXT(FONT_ROW, rain, colour), TEXT(FONT_ROW, "%", label)}},
  };
  if (has_grey_labels) groups[0].count = groups[3].count = 3;

  bool has_arrow = g_place.wind_from >= 0 && g_place.wind >= 1;
  if (has_arrow) {
    groups[WIND].count = 3;
    int room_q = (EDGE_RIGHT - EDGE_LEFT - (GROUPS - 1) * SMALLEST_GAP) * 4;
    if (groups_width_q(groups, GROUPS) > room_q) {  // of everything in the row, the arrow is missed the least
      groups[WIND].count = 2;
      has_arrow = false;
    }
  }
  int ends_q[GROUPS];
  draw_row(y, groups, GROUPS, ends_q);
  if (has_arrow) draw_arrow((ends_q[WIND] >> 2) - ARROW_SIZE, y, g_place.wind_from, colour);
}

// ---- Tides

#define NO_TIDE (-1)

static bool is_high_tide(int tide) { return g_place.tide_is_high >> tide & 1; }

static int first_tide_after(time_t when, int from, bool any_kind, bool is_high) {
  for (int tide = from; tide < g_place.tide_count; tide++) {
    if (g_place.tide_times[tide] >= when && (any_kind || is_high_tide(tide) == is_high)) return tide;
  }
  return NO_TIDE;
}

static uint8_t tide_colour(bool is_stale) { return is_stale ? LIGHT_GREY : WHITE; }

static void draw_water_arrow(int y, uint8_t colour) {
  draw_arrow(EDGE_RIGHT - ARROW_SIZE + 1, y, (g_place.tide_bearing + 180) % 360, colour);
}

// The gap that puts 5 pixels between the ink of "HI" or "LO" and of the time: the letters' own margins differ, and a
// 12-hour time can start with a space.
static Part gap_after_word(const char *word, const char *time_text) {
  int word_margin_q = gfx_text_width_q(FONT_ROW, word) - gfx_text_ink_right(FONT_ROW, word) * 4;
  int gap_q = 5 * 4 - word_margin_q - gfx_text_ink_left(FONT_ROW, time_text) * 4 - 2 * PART_GAP_Q;
  return SPACE_Q(gap_q ? gap_q : 1);
}

static void format_tide_time(char *text, size_t size, int tide) {
  if (tide == NO_TIDE)
    snprintf(text, size, "--:--");
  else
    format_clock(text, size, g_place.tide_times[tide]);
}

// The next two tides, each with its height. A wave icon says high or low, to leave room for the height.
static void draw_tide_row_with_heights(int y, bool is_stale) {
  uint8_t colour = tide_colour(is_stale);
  char times[2][TEXT_BYTES], heights[2][TEXT_BYTES] = {"", ""};
  PartGroup groups[3] = {[2] = {1, {SPACE_Q(ARROW_SIZE * 4)}}};
  int tide = NO_TIDE;
  for (int i = 0; i < 2; i++) {
    bool is_high = i == 0;  // to have an icon for each when there are no tides
    if (i == 0 || tide != NO_TIDE) tide = first_tide_after(time(NULL), tide + 1, true, false);
    if (tide != NO_TIDE) {
      is_high = is_high_tide(tide);
      if (g_tide_heights_cm[tide] != UNKNOWN) format_height(heights[i], TEXT_BYTES, g_tide_heights_cm[tide]);
    }
    format_tide_time(times[i], TEXT_BYTES, tide);
    groups[i] = (PartGroup){
        3,
        {ICON(is_high ? IC_TIDE_HI : IC_TIDE_LO, is_stale ? LIGHT_GREY : 0), TEXT(FONT_ROW, times[i], colour),
         TEXT(FONT_SMALL, heights[i], label_colour(colour))}};
  }
  // Big tides in feet are wide: the arrow goes first, then the unit.
  const int room_q = (EDGE_RIGHT - EDGE_LEFT) * 4;
  bool has_arrow = g_place.tide_bearing >= 0 && groups_width_q(groups, 3) <= room_q;
  if (groups_width_q(groups, 2) > room_q) {
    for (int i = 0; i < 2; i++) heights[i][strcspn(heights[i], "mf")] = 0;
  }
  draw_row(y, groups, has_arrow ? 3 : 2, NULL);
  if (has_arrow) draw_water_arrow(y, colour);
}

static void draw_tide_row(int y) {
  time_t now = time(NULL);
  int high = first_tide_after(now, 0, false, true), low = first_tide_after(now, 0, false, false);
  bool is_stale = g_place.tide_stale || high == NO_TIDE || low == NO_TIDE;
  if (g_settings.show_tide_heights && tide_heights_known()) {
    draw_tide_row_with_heights(y, is_stale);
    return;
  }
  uint8_t colour = tide_colour(is_stale), label = label_colour(colour);
  char high_text[TEXT_BYTES], low_text[TEXT_BYTES];
  format_tide_time(high_text, sizeof high_text, high);
  format_tide_time(low_text, sizeof low_text, low);
  PartGroup high_group = {
      3, {TEXT(FONT_ROW, "HI", label), gap_after_word("HI", high_text), TEXT(FONT_ROW, high_text, colour)}};
  PartGroup low_group = {
      3, {TEXT(FONT_ROW, "LO", label), gap_after_word("LO", low_text), TEXT(FONT_ROW, low_text, colour)}};
  bool has_arrow = g_place.tide_bearing >= 0;
  if (has_arrow) draw_water_arrow(y, colour);

  if (g_settings.tide_graph) {  // the graph, then the two in the order they come
    int next = first_tide_after(now, 0, true, false);
    bool high_is_first = next == NO_TIDE || is_high_tide(next);
    const PartGroup *first = high_is_first ? &high_group : &low_group, *second = high_is_first ? &low_group : &high_group;
    int second_x_q = (EDGE_RIGHT - (has_arrow ? ARROW_SIZE + 2 : 0)) * 4 - group_width_q(second);
    int first_x_q = second_x_q - 7 * 4 - group_width_q(first);
    draw_group(first_x_q, y, first);
    draw_group(second_x_q, y, second);
    draw_tide_graph(EDGE_LEFT, first_x_q / 4 - 5, y, is_stale ? LIGHT_GREY : LIGHT_BLUE);
    return;
  }
  uint8_t icon_tint = is_stale ? LIGHT_GREY : 0;
  PartGroup groups[] = {
      {4, {ICON(IC_TIDE_HI, icon_tint), high_group.parts[0], high_group.parts[1], high_group.parts[2]}},
      {4, {ICON(IC_TIDE_LO, icon_tint), low_group.parts[0], low_group.parts[1], low_group.parts[2]}},
      {1, {SPACE_Q(ARROW_SIZE * 4)}},
  };
  draw_row(y, groups, has_arrow ? 3 : 2, NULL);
}

// ---- Health, weeks, weather graph, battery

static void draw_health_row(int y) {
  enum { STEPS_BAR_X = 52, STEPS_END = 92, SLEEP_X = 103, SLEEP_BAR_X = 156, TEXT_TO_BAR = 3 };
  char steps[TEXT_BYTES], sleep[TEXT_BYTES];
  health_refresh();
  format_steps(steps, sizeof steps, g_health.steps);
  format_sleep(sleep, sizeof sleep, g_health.sleep);
  int bar_y = y + (ROW_CAP_HEIGHT - GOAL_BAR_HEIGHT) / 2;

  PartGroup steps_group = {2, {ICON(IC_WALK, label_icon_tint()), TEXT(FONT_ROW, steps, 0)}};
  int text_end = draw_group(EDGE_LEFT * 4, y, &steps_group) >> 2;
  int bar_x = MAX(text_end + TEXT_TO_BAR, STEPS_BAR_X);
  draw_goal_bar(bar_x, bar_y, STEPS_END - bar_x, g_health.steps, g_health.usual_steps, g_settings.step_goal);

  PartGroup sleep_group = {2, {ICON(IC_SLEEP, label_icon_tint()), TEXT(FONT_ROW, sleep, 0)}};
  text_end = draw_group(SLEEP_X * 4, y, &sleep_group) >> 2;
  bar_x = MAX(text_end + TEXT_TO_BAR, SLEEP_BAR_X);
  draw_goal_bar(
      bar_x, bar_y, EDGE_RIGHT - bar_x, g_health.sleep, g_health.usual_sleep,
      g_settings.sleep_goal * SECONDS_PER_MINUTE);
}

static void draw_week_row(int y, int week) {  // -1 last week, 0 this one, 1 the next
  time_t now = time(NULL);
  int weekday = (localtime(&now)->tm_wday + 6) % 7;  // from Monday
  for (int column = 0; column < 7; column++) {
    int days = week * 7 + column - weekday;
    time_t noon = noon_in_days(now, days);
    struct tm date = *localtime(&noon);
    char text[TEXT_BYTES];
    snprintf(text, sizeof text, "%d", date.tm_mday);
    int centre_q = week_column_centre_q(column), width_q = gfx_text_width_q(FONT_ROW, text);
    uint8_t colour = column >= 5 ? LIGHT_GREY : WHITE;
    if (days == 0) {
      int x0 = (centre_q >> 2) - 12, x1 = (centre_q >> 2) + 12;
      gfx_fill(x0 + 1, y - 2, x1 - 1, y + ROW_CAP_HEIGHT + 1, WHITE);
      gfx_vline(x0, y - 1, y + ROW_CAP_HEIGHT, WHITE);
      gfx_vline(x1, y - 1, y + ROW_CAP_HEIGHT, WHITE);
      colour = BLACK;
    }
    gfx_text(FONT_ROW, centre_q - width_q / 2, y, text, colour);
    uint8_t dot = day_dot_colour(&date);
    if (dot) {  // beside the number: rows are too close together for a dot under it, as the calendar screen has
      int x = (centre_q + width_q / 2) >> 2;
      gfx_fill(x + 2, y, x + 3, y + 1, dot);
    }
  }
}

static void draw_weather_graph_row(int y, bool is_tall, bool leave_out_weather) {
  bool is_stale = weather_is_stale(time(NULL));
  int bottom = is_tall ? y + ROW_H + 9 : y + 9, graph_x = EDGE_LEFT;
  if (!leave_out_weather) {
    uint8_t colour = is_stale ? LIGHT_GREY : WHITE, icon_tint = is_stale ? LIGHT_GREY : 0;
    char temperature[TEXT_BYTES], rain[TEXT_BYTES];
    format_temperature(temperature, sizeof temperature, temperature_shown_x10());
    PartGroup now_group = {2, {ICON(weather_icon(), icon_tint), TEXT(FONT_ROW, temperature, colour)}};
    PartGroup widest = {2, {ICON(weather_icon(), icon_tint), TEXT(FONT_ROW, "-88°", colour)}};
    draw_group(EDGE_LEFT * 4, y, &now_group);
    if (is_tall) {
      format_rain_chance(rain, sizeof rain);
      PartGroup rain_group = {2, {ICON(IC_UMBRELLA, icon_tint), TEXT(FONT_ROW, rain, colour)}};
      draw_group(EDGE_LEFT * 4, y + ROW_H, &rain_group);
    }
    graph_x = (EDGE_LEFT * 4 + group_width_q(&widest)) / 4 + 4;  // the same place whatever the temperature
  }
  draw_weather_graph(graph_x, EDGE_RIGHT, y, bottom, is_tall, is_stale);
}

static int status_row_third_item(void) {
  // by status_third; 0 is the battery that the row doesn't start with, when it's known
  static const uint8_t ITEMS[] = {ITEM_NONE,        ITEM_STEPS,     ITEM_SECOND_TIME, ITEM_TEMPERATURE,   ITEM_NEXT_SUN_EVENT,
                                  ITEM_NONE,        ITEM_UV,        ITEM_WIND,        ITEM_RAIN_CHANCE,   ITEM_NEXT_TIDE,
                                  ITEM_SLEEP,       ITEM_DAYLIGHT_LEFT, ITEM_SUNRISE, ITEM_SUNSET};
  if (g_settings.status_third) return ITEMS[g_settings.status_third];
  if (g_phone_percent < 0) return ITEM_NONE;
  return g_settings.top_left_1 >= TOP_LEFT_PHONE_BATTERY ? ITEM_WATCH_BATTERY : ITEM_PHONE_BATTERY;
}

// The two top-left items, a third one, and the heart rate at the right edge. The third moves left when it's wide.
static void draw_status_row(int y) {
  enum { ICON_WIDTH = 10, HEART_WIDTH = 11 };
  ItemContent third, heart;
  bool has_third = item_content(status_row_third_item(), &third);
  item_content(ITEM_HEART_RATE, &heart);
  int heart_x = EDGE_RIGHT - gfx_text_width_q(FONT_ROW, heart.text) / 4 - HEART_WIDTH;
  int third_x = MIN(104, heart_x - 5 - (has_third ? item_width(&third) : 0));
  int second_x = has_third ? MIN(52, third_x - 46) : 72;

  char text[TEXT_BYTES];
  if (g_settings.top_left_1 >= TOP_LEFT_PHONE_BATTERY)
    draw_phone_icon(EDGE_LEFT, y, g_phone_charging);
  else
    draw_battery_icon(EDGE_LEFT, y, g_watch_battery.charge_percent, g_watch_battery.is_charging);
  battery_text(g_settings.top_left_1, text, sizeof text);
  gfx_text(FONT_ROW, (EDGE_LEFT + ICON_WIDTH) * 4, y, text, WHITE);

  if (g_settings.top_left_2 == TOP_LEFT_WATCH_BATTERY)
    draw_battery_icon(second_x, y, g_watch_battery.charge_percent, g_watch_battery.is_charging);
  else if (g_settings.top_left_2 == TOP_LEFT_PHONE_BATTERY)
    draw_phone_icon(second_x, y, g_phone_charging);
  else if (g_phone_connected)
    gfx_icon(IC_BT, second_x, y);
  battery_text(g_settings.top_left_2, text, sizeof text);
  gfx_text(FONT_ROW, (second_x + ICON_WIDTH) * 4, y, text, WHITE);

  if (has_third) draw_item(&third, third_x, y, WHITE);
  gfx_text(FONT_ROW, (heart_x + HEART_WIDTH) * 4, y, heart.text, WHITE);
  gfx_icon(IC_HEART, heart_x, y + 1);
}

void draw_row_kind(int y, int kind, bool is_tall, bool leave_out_weather) {
  switch (kind) {
  case ROW_SUN: draw_sun_row(y); break;
  case ROW_WEATHER: draw_weather_row(y); break;
  case ROW_TIDES: draw_tide_row(y); break;
  case ROW_HEALTH: draw_health_row(y); break;
  case ROW_LAST_WEEK:
  case ROW_THIS_WEEK:
  case ROW_NEXT_WEEK: draw_week_row(y, kind - ROW_THIS_WEEK); break;
  case ROW_STATUS: draw_status_row(y); break;
  case ROW_WEATHER_GRAPH:
  case ROW_WEATHER_GRAPH_TALL: draw_weather_graph_row(y, is_tall, leave_out_weather); break;
  case ROW_CUSTOM_1:
  case ROW_CUSTOM_2:
  case ROW_CUSTOM_3:
  case ROW_CUSTOM_4: draw_items(g_settings.custom_rows[kind - ROW_CUSTOM_1], 4, y); break;
  }
}
