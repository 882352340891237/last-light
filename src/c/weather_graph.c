// The next 24 hours of the forecast.
#include "weather_graph.h"
#include "gfx.h"
#include "numbers.h"
#include "phone_data.h"
#include "row_parts.h"
#include "units.h"

bool forecast_span(ForecastSpan *span) {
  *span = (ForecastSpan){.first = -1, .lowest = INT8_MAX, .highest = INT8_MIN};
  if (!g_forecast.start) return false;
  int first = (time(NULL) - g_forecast.start) / SECONDS_PER_HOUR;
  if (first < 0 || first >= FORECAST_HOURS) return false;
  span->first = first;
  span->hours = MIN(GRAPH_HOURS, FORECAST_HOURS - first);
  for (int i = 0; i < span->hours; i++) {
    int temperature = g_forecast.temperature_x2[first + i];
    if (temperature == TEMPERATURE_UNKNOWN_X2) continue;
    span->lowest = MIN(span->lowest, temperature);
    span->highest = MAX(span->highest, temperature);
  }
  return span->highest >= span->lowest;
}

static void draw_temperature_label(int right_x, int y, int celsius_x2, uint8_t colour) {
  char text[8];
  format_temperature(text, sizeof text, celsius_x2 * 5);
  // on a black patch, so that the line and the bars never run through it
  gfx_fill(right_x - gfx_text_width_q(FONT_SMALL, text) / 4 - 1, y + 1, right_x, y + 10, BLACK);
  draw_right_text(FONT_SMALL, right_x + 1, y, text, colour);
}

void draw_weather_graph(int x0, int x1, int top, int bottom, bool is_tall, bool is_stale) {
  enum { SMALLEST_RANGE_X2 = 8, TICK_HOURS = 6 };
  uint8_t axis_colour = is_stale ? DARK_GREY : LIGHT_GREY, line_colour = is_stale ? LIGHT_GREY : ORANGE;
  uint8_t rain_colour = is_stale ? DARK_GREY : RAIN_BLUE;
  int width = x1 - x0;
  gfx_hline(x0, x1, bottom + 1, axis_colour);
  ForecastSpan span;
  bool has_temperatures = forecast_span(&span);
  if (span.first < 0) return;
  for (int i = 0; i < span.hours; i++) {
    int rain = g_forecast.rain[span.first + i];
    int height = rain == RAIN_UNKNOWN ? 0 : rain * (bottom - top) / 100;
    int left = x0 + i * width / GRAPH_HOURS, right = x0 + (i + 1) * width / GRAPH_HOURS - 1;
    if (height) gfx_fill(left, bottom - height + 1, right, bottom, rain_colour);
  }
  for (int i = 0; i <= GRAPH_HOURS; i++) {
    time_t when = g_forecast.start + (span.first + i) * SECONDS_PER_HOUR;
    if (localtime(&when)->tm_hour % TICK_HOURS) continue;
    gfx_vline(x0 + i * width / GRAPH_HOURS, bottom + 1, bottom + 3, axis_colour);
  }
  if (!has_temperatures) return;
  int lowest = span.lowest, highest = span.highest;
  if (highest - lowest < SMALLEST_RANGE_X2) {  // a steady day stays a flat line, in the middle
    int middle = (highest + lowest) / 2;
    lowest = middle - SMALLEST_RANGE_X2 / 2;
    highest = middle + SMALLEST_RANGE_X2 / 2;
  }
  int inset = is_tall ? 6 : 1, last_x = -1, last_y = 0;
  for (int i = 0; i < span.hours; i++) {
    int temperature = g_forecast.temperature_x2[span.first + i];
    if (temperature == TEMPERATURE_UNKNOWN_X2) {
      last_x = -1;
      continue;
    }
    int x = x0 + i * width / (GRAPH_HOURS - 1);
    int y = bottom - inset - (temperature - lowest) * (bottom - top - 2 * inset) / (highest - lowest);
    if (last_x >= 0) gfx_line(last_x, last_y, x, y, line_colour);
    last_x = x;
    last_y = y;
  }
  if (!is_tall) return;
  draw_temperature_label(x1, top - 2, span.highest, line_colour);
  draw_temperature_label(x1, bottom - 10, span.lowest, line_colour);
}
