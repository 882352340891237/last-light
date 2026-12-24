// The health screen.
#include "view_health.h"
#include <pebble.h>
#include "dates.h"
#include "gen_layout.h"
#include "gfx.h"
#include "health.h"
#include "numbers.h"
#include "phone_data.h"
#include "row_parts.h"
#include "settings.h"
#include "time_format.h"
#include "units.h"
#include "views.h"

#define CHART_TOP 70
#define CHART_BOTTOM 108

static int hour_x(int hour) { return EDGE_LEFT + 2 + hour * 8; }

// A bar for each hour of today so far: steps, or your average heart rate (a setting).
static void draw_chart(void) {
  bool is_heart = g_settings.health_chart == 1;
  hourly_health_refresh();
  int this_hour = MIN((time(NULL) - time_start_of_today()) / SECONDS_PER_HOUR, HOURS_A_DAY - 1);
  int values[HOURS_A_DAY], lowest = UINT8_MAX, highest = 1;
  for (int hour = 0; hour <= this_hour; hour++) {
    values[hour] = is_heart ? g_hourly_heart_rate[hour] : g_hourly_steps[hour];
    highest = MAX(highest, values[hour]);
    if (values[hour]) lowest = MIN(lowest, values[hour]);
  }
  lowest = MIN(lowest, highest);
  int floor = is_heart ? MAX(lowest - 10, 0) : 0;  // for heart rates not 0, or they'd all look the same

  char text[16] = "";
  if (is_heart)
    snprintf(text, sizeof text, "%d-%d bpm", floor + 10, highest);
  else if (highest > 1)
    snprintf(text, sizeof text, "top %d", highest);
  gfx_text(FONT_SMALL, EDGE_LEFT * 4, 56, is_heart ? "Heart rate each hour" : "Steps each hour", LIGHT_GREY);
  if (highest > floor) draw_right_text(FONT_SMALL, EDGE_RIGHT, 56, text, LIGHT_GREY);

  for (int hour = 0; hour <= this_hour; hour++) {
    int x = hour_x(hour);
    uint8_t colour = is_heart ? RED : hour == this_hour ? LIGHT_GREY : WHITE;
    if (values[hour] > floor && highest > floor) {
      int height = (values[hour] - floor) * (CHART_BOTTOM - CHART_TOP) / (highest - floor);
      gfx_fill(x, CHART_BOTTOM - height, x + 5, CHART_BOTTOM, colour);
    } else {
      gfx_hline(x, x + 5, CHART_BOTTOM, DARK_GREY);
    }
  }
  for (int hour = 0; hour < HOURS_A_DAY; hour += 6) {
    format_hour(text, sizeof text, hour);
    gfx_text(FONT_SMALL, hour_x(hour) * 4, CHART_BOTTOM + 4, text, LIGHT_GREY);
  }
}

static void draw_heart_rate(void) {
  char text[12] = NO_VALUE_TEXT;
  int heart_rate = health_service_peek_current_value(HealthMetricHeartRateBPM);
  if (heart_rate > 0) snprintf(text, sizeof text, "%d bpm", heart_rate);
  draw_label_and_value(130, "Heart", text, LIGHT_GREY, WHITE);
  gfx_icon(IC_HEART, EDGE_RIGHT - gfx_text_width_q(FONT_ROW, text) / 4 - 14, 131);
}

static void draw_sleep(void) {
  char text[24] = NO_VALUE_TEXT;
  if (g_health.sleep > 0) {
    char all[8], deep[8];
    format_hours_minutes(all, sizeof all, g_health.sleep);
    format_hours_minutes(deep, sizeof deep, health_service_sum_today(HealthMetricSleepRestfulSeconds));
    snprintf(text, sizeof text, "%s  deep %s", all, deep);
  }
  draw_label_and_value(148, "Sleep", text, LIGHT_GREY, WHITE);
  int goal = g_settings.sleep_goal * SECONDS_PER_MINUTE;
  draw_goal_bar(EDGE_LEFT, 166, EDGE_RIGHT - EDGE_LEFT, g_health.sleep, g_health.usual_sleep, goal);
}

static void draw_activity(void) {
  bool is_us = g_settings.units == UNITS_US;
  int metres = health_service_sum_today(HealthMetricWalkedDistanceMeters);
  int tenths = is_us ? metres * 10 / 1609 : metres / 100;
  char text[24], active[8];
  snprintf(text, sizeof text, "%d.%d %s", tenths / 10, tenths % 10, is_us ? "mi" : "km");
  draw_label_and_value(178, "Distance", text, LIGHT_GREY, WHITE);
  format_hours_minutes(active, sizeof active, health_service_sum_today(HealthMetricActiveSeconds));
  int kilocalories = health_service_sum_today(HealthMetricActiveKCalories);
  snprintf(text, sizeof text, "%s  %d kcal", active, kilocalories);
  draw_label_and_value(195, "Active", text, LIGHT_GREY, WHITE);
}

// Where you are now, and how much you've climbed today, from the phone's GPS.
static void draw_elevation(void) {
  time_t now = time(NULL), measured_at = g_place.elevation_at;
  bool is_today = is_same_day(measured_at, now);
  bool is_old = !is_today || now - measured_at > 2 * SECONDS_PER_HOUR;
  char text[24] = NO_VALUE_TEXT;
  if (g_place.elevation != UNKNOWN) {
    int gain = is_today && g_place.elevation_gain != UNKNOWN ? g_place.elevation_gain : 0;
    const char *unit = g_settings.units == UNITS_US ? "ft" : "m";
    snprintf(
        text, sizeof text, "%d %s  +%d", to_shown_elevation(g_place.elevation), unit, to_shown_elevation(gain));
  }
  draw_label_and_value(212, "Elevation", text, LIGHT_GREY, is_old ? LIGHT_GREY : WHITE);
}

void draw_health_view(void) {
  draw_view_title("HEALTH");
  health_refresh();
  char text[24];
  int goal = g_settings.step_goal;
  snprintf(text, sizeof text, "%d / %d", (int)g_health.steps, goal);
  draw_label_and_value(26, "Steps", text, LIGHT_GREY, WHITE);
  draw_goal_bar(EDGE_LEFT, 44, EDGE_RIGHT - EDGE_LEFT, g_health.steps, g_health.usual_steps, goal);
  draw_chart();
  draw_heart_rate();
  draw_sleep();
  draw_activity();
  draw_elevation();
}
