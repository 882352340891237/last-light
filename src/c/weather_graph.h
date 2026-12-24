#pragma once
#include <pebble.h>

// The next 24 hours of the forecast: a line for the temperature over bars for the chance of rain.

#define GRAPH_HOURS 24

typedef struct {
  int first;            // index into g_forecast of the current hour
  int hours;            // in the forecast from there, up to GRAPH_HOURS
  int lowest, highest;  // temperature, Celsius x 2
} ForecastSpan;

// False when the forecast has no temperatures for the coming hours.
bool forecast_span(ForecastSpan *span);

// In a row. A tall graph has room for the highest and lowest temperature.
void draw_weather_graph(int x0, int x1, int top, int bottom, bool is_tall, bool is_stale);
