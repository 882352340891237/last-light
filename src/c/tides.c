// The tide between the high and low waters the phone sends.
#include "tides.h"
#include "gfx.h"
#include "numbers.h"
#include "phone_data.h"
#include "row_parts.h"

static int height_of(int tide) {
  if (g_tide_heights_cm[tide] != UNKNOWN) return g_tide_heights_cm[tide];
  return g_place.tide_is_high >> tide & 1 ? 100 : 0;
}

int tide_level_at(time_t when, int parts) {
  if (when <= g_place.tide_times[0]) return height_of(0) * parts;
  for (int i = 0; i + 1 < g_place.tide_count; i++) {
    time_t start = g_place.tide_times[i], end = g_place.tide_times[i + 1];
    if (when > end || end <= start) continue;
    // half a cosine from one turn of the tide to the next
    int32_t angle = (int64_t)(when - start) * (TRIG_MAX_ANGLE / 2) / (end - start);
    int64_t rise = (height_of(i + 1) - height_of(i)) * parts;
    return height_of(i) * parts + (int)(rise * (TRIG_MAX_RATIO - cos_lookup(angle)) / (2 * TRIG_MAX_RATIO));
  }
  return height_of(g_place.tide_count - 1) * parts;
}

bool tide_is_rising(time_t when) {
  for (int i = 0; i < g_place.tide_count; i++) {
    if (g_place.tide_times[i] >= when) return g_place.tide_is_high >> i & 1;
  }
  return true;
}

bool tide_heights_known(void) {
  for (int i = 0; i < g_place.tide_count; i++) {
    if (g_tide_heights_cm[i] != UNKNOWN) return true;
  }
  return false;
}

// It starts two hours before the last turn of the tide, so you see which way the water is going, and jumps on at the
// next one.
static time_t graph_start(time_t now) {
  time_t last_turn = now;
  for (int i = 0; i < g_place.tide_count; i++) {
    if (g_place.tide_times[i] <= now) last_turn = g_place.tide_times[i];
  }
  return last_turn - 2 * SECONDS_PER_HOUR;
}

void draw_tide_graph(int x0, int x1, int y, uint8_t colour) {
  enum { SPAN = SECONDS_PER_DAY, TICK_HOURS = 6, SMALLEST_RANGE_CM = 10 };
  int width = x1 - x0, bottom = y + ROW_CAP_HEIGHT - 2, axis_y = bottom + 1;
  if (width < 16 || g_place.tide_count < 2) return;
  time_t now = time(NULL), start = graph_start(now);
  int lowest = INT32_MAX, highest = INT32_MIN;
  for (int x = 0; x <= width; x++) {
    int level = tide_level_at(start + (int64_t)x * SPAN / width, 1);
    lowest = MIN(lowest, level);
    highest = MAX(highest, level);
  }
  int range = MAX(highest - lowest, SMALLEST_RANGE_CM), last_y = 0;
  for (int x = 0; x <= width; x++) {
    int level = tide_level_at(start + (int64_t)x * SPAN / width, 1);
    int curve_y = bottom - (level - lowest) * (bottom - y) / range;
    gfx_vline(x0 + x, curve_y + 1, bottom, g_place.tide_stale ? DARK_GREY : DARK_BLUE);
    if (x == 0) last_y = curve_y;
    gfx_line(x0 + MAX(x - 1, 0), last_y, x0 + x, curve_y, colour);
    last_y = curve_y;
  }
  gfx_hline(x0, x1, axis_y, LIGHT_GREY);
  struct tm *local = localtime(&start);
  int32_t tick = (TICK_HOURS - local->tm_hour % TICK_HOURS) * SECONDS_PER_HOUR -
                 local->tm_min * SECONDS_PER_MINUTE - local->tm_sec;
  for (tick %= TICK_HOURS * SECONDS_PER_HOUR; tick <= SPAN; tick += TICK_HOURS * SECONDS_PER_HOUR) {
    gfx_vline(x0 + (int64_t)tick * width / SPAN, axis_y, axis_y + 2, LIGHT_GREY);
  }
  if (now >= start && now <= start + SPAN) {
    gfx_vline(x0 + (int64_t)(now - start) * width / SPAN, y, axis_y, WHITE);
  }
}
