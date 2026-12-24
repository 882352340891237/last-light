// The weather screen: now, today's high and low, the air, and a graph of the next 24 hours.
#include "view_weather.h"
#include <pebble.h>
#include "gfx.h"
#include "icons.h"
#include "numbers.h"
#include "phone_data.h"
#include "row_parts.h"
#include "time_format.h"
#include "units.h"
#include "views.h"
#include "weather_graph.h"

static void format_degrees(char *text, size_t size, int celsius_x10) {
  if (celsius_x10 == UNKNOWN)
    snprintf(text, size, NO_VALUE_TEXT);
  else
    format_temperature(text, size, celsius_x10);
}

// from_degrees as for draw_arrow().
static void draw_line_with_arrow(int y, const char *label, const char *value, uint8_t colour, int from_degrees) {
  draw_label_and_value(y, label, value, LIGHT_GREY, colour);
  draw_arrow(EDGE_RIGHT - gfx_text_width_q(FONT_ROW, value) / 4 - ARROW_SIZE - 4, y, from_degrees, colour);
}

static void draw_now(uint8_t colour) {
  char text[24], high[8], low[8];
  gfx_icon_tinted(weather_icon(), EDGE_LEFT, 30, colour);
  format_temperature(text, sizeof text, g_place.temperature_x10);
  gfx_text(FONT_DATE, (EDGE_LEFT + 16) * 4, 27, text, colour);
  bool has_both = g_forecast.high_x10 != UNKNOWN && g_forecast.low_x10 != UNKNOWN;
  format_degrees(high, sizeof high, has_both ? g_forecast.high_x10 : UNKNOWN);
  format_degrees(low, sizeof low, has_both ? g_forecast.low_x10 : UNKNOWN);
  snprintf(text, sizeof text, "H %s  L %s", high, low);
  draw_right_text(FONT_ROW, EDGE_RIGHT, 30, text, colour);

  format_degrees(text, sizeof text, g_place.feels_like_x10);
  draw_label_and_value(50, "Feels like", text, LIGHT_GREY, colour);
  if (g_place.wind >= 0)
    snprintf(text, sizeof text, "%d %s", to_shown_wind(g_place.wind), wind_unit_name());
  else
    strcpy(text, NO_VALUE_TEXT);
  if (g_place.wind >= 1 && g_place.wind_from >= 0)
    draw_line_with_arrow(67, "Wind", text, colour, g_place.wind_from);
  else
    draw_label_and_value(67, "Wind", text, LIGHT_GREY, colour);

  strcpy(text, "UV " NO_VALUE_TEXT);
  if (g_place.uv >= 0) snprintf(text, sizeof text, "UV %d", g_place.uv);
  gfx_text(FONT_ROW, EDGE_LEFT * 4, 84, text, colour);
  strcpy(text, "Rain " NO_VALUE_TEXT);
  if (g_place.rain >= 0) snprintf(text, sizeof text, "Rain %d%%", g_place.rain);
  draw_right_text(FONT_ROW, EDGE_RIGHT, 84, text, colour);
}

static void format_next_rain(char *text, size_t size) {
  char when[12];
  bool is_raining = !strcmp(format_rain_change(when, sizeof when), "DRY");
  if (!strcmp(when, "none"))
    snprintf(text, size, "dry 6h+");
  else if (when[0] >= '0' && when[0] <= '9')
    snprintf(text, size, is_raining ? "dry in %s" : "in %s", when);
  else
    snprintf(text, size, "%s", when);
}

static void draw_air(uint8_t colour) {
  bool is_fresh = extras_are_fresh();
  uint8_t extras_colour = is_fresh ? colour : LIGHT_GREY;
  char text[24], number[12];
  format_next_rain(text, sizeof text);
  draw_label_and_value(101, "Next rain", text, LIGHT_GREY, extras_colour);

  format_pressure(number, sizeof number);
  bool has_pressure = strcmp(number, NO_VALUE_TEXT);
  snprintf(text, sizeof text, has_pressure ? "%s %s" : "%s", number, pressure_unit_name());
  if (is_fresh && pressure_trend())
    draw_line_with_arrow(118, "Pressure", text, colour, pressure_trend() > 0 ? 180 : 0);  // up for rising
  else
    draw_label_and_value(118, "Pressure", text, LIGHT_GREY, extras_colour);

  strcpy(number, NO_VALUE_TEXT);
  if (humidity_now() >= 0) snprintf(number, sizeof number, "%d%%", humidity_now());
  char dew_point[8];
  format_degrees(dew_point, sizeof dew_point, is_fresh ? g_extras.dew_point_x10 : UNKNOWN);
  snprintf(text, sizeof text, "%s  dew %s", number, dew_point);
  draw_label_and_value(135, "Humidity", text, LIGHT_GREY, colour);

  strcpy(text, NO_VALUE_TEXT);
  if (is_fresh && g_extras.air_quality >= 0) {
    snprintf(text, sizeof text, "%d %s", g_extras.air_quality, air_quality_word(g_extras.air_quality));
  }
  draw_label_and_value(152, "AQI", text, LIGHT_GREY, extras_colour);
}

// ---- The graph: like the one for a row (weather_graph.c), with room for hours and thicker lines

#define GRAPH_LEFT (EDGE_LEFT + 1)
#define GRAPH_RIGHT (EDGE_RIGHT - 1)
#define GRAPH_TOP 174
#define GRAPH_BOTTOM 204

static int hour_x(int hour) { return GRAPH_LEFT + hour * (GRAPH_RIGHT - GRAPH_LEFT) / (GRAPH_HOURS - 1); }

static void draw_rain_bars(const ForecastSpan *span) {
  for (int hour = 0; hour < span->hours; hour++) {
    int rain = g_forecast.rain[span->first + hour], x = hour_x(hour);
    if (rain == RAIN_UNKNOWN || !rain) continue;
    int height = rain * (GRAPH_BOTTOM - GRAPH_TOP) / 100;
    gfx_fill(MAX(x - 2, GRAPH_LEFT), GRAPH_BOTTOM - height, MIN(x + 2, GRAPH_RIGHT), GRAPH_BOTTOM, RAIN_BLUE);
  }
}

static void draw_temperature_line(const ForecastSpan *span) {
  enum { SMALLEST_RANGE_X2 = 8, INSET = 6 };
  int lowest = span->lowest, highest = span->highest, last_x = -1, last_y = 0;
  if (highest - lowest < SMALLEST_RANGE_X2) {  // a steady day keeps a flat line
    lowest -= SMALLEST_RANGE_X2 / 2;
    highest += SMALLEST_RANGE_X2 / 2;
  }
  for (int hour = 0; hour < span->hours; hour++) {
    int temperature = g_forecast.temperature_x2[span->first + hour];
    if (temperature == TEMPERATURE_UNKNOWN_X2) {
      last_x = -1;
      continue;
    }
    int height = (temperature - lowest) * (GRAPH_BOTTOM - GRAPH_TOP - 2 * INSET) / (highest - lowest);
    int x = hour_x(hour), y = GRAPH_BOTTOM - INSET - height;
    if (last_x >= 0) {
      gfx_line(last_x, last_y, x, y, ORANGE);
      gfx_line(last_x, last_y + 1, x, y + 1, ORANGE);
    }
    last_x = x;
    last_y = y;
  }
}

static void draw_graph(void) {
  gfx_hline(GRAPH_LEFT, GRAPH_RIGHT, GRAPH_BOTTOM + 1, DARK_GREY);
  ForecastSpan span;
  if (!forecast_span(&span)) {
    gfx_text(FONT_ROW, EDGE_LEFT * 4, 180, "No hourly data yet", LIGHT_GREY);
    return;
  }
  draw_rain_bars(&span);
  draw_temperature_line(&span);
  char text[8];
  format_temperature(text, sizeof text, span.highest * 5);
  gfx_text(FONT_SMALL, GRAPH_LEFT * 4, GRAPH_TOP - 2, text, ORANGE);
  format_temperature(text, sizeof text, span.lowest * 5);
  gfx_text(FONT_SMALL, GRAPH_LEFT * 4, GRAPH_BOTTOM - 12, text, ORANGE);
  for (int hour = 0; hour < GRAPH_HOURS; hour += 6) {
    time_t when = g_forecast.start + (span.first + hour) * SECONDS_PER_HOUR;
    format_hour(text, sizeof text, localtime(&when)->tm_hour);
    gfx_vline(hour_x(hour), GRAPH_BOTTOM + 1, GRAPH_BOTTOM + 3, LIGHT_GREY);
    int left_q = hour ? hour_x(hour) * 4 - gfx_text_width_q(FONT_SMALL, text) / 2 : GRAPH_LEFT * 4;
    gfx_text(FONT_SMALL, left_q, GRAPH_BOTTOM + 6, text, LIGHT_GREY);
  }
}

void draw_weather_view(void) {
  uint8_t colour = weather_is_stale(time(NULL)) ? LIGHT_GREY : WHITE;
  draw_view_title("WEATHER");
  draw_now(colour);
  draw_air(colour);
  draw_graph();
}
