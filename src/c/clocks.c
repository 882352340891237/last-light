// The stopwatch and the timer (app only).
#include "clocks.h"
#include "auto_close.h"
#include "build_mode.h"
#include "gfx.h"
#include "numbers.h"
#include "row_parts.h"
#include "saved.h"
#include "screen.h"
#include "settings.h"
#include "time_format.h"
#include "timers.h"
#include "views.h"

#define LAPS_KEPT 6
#define LAPS_SHOWN 5  // one less, to have the time that the oldest one started
#define NO_WAKEUP (-1)

// Saved as it stands in memory: don't change the fields. A time of 0 is for one that isn't running.
static struct {
  int64_t stopwatch_started_ms;
  int32_t stopwatch_ms;     // counted before that
  int32_t laps[LAPS_KEPT];  // total at the end of each, newest first
  uint8_t lap_count;
  int32_t timer_length;  // seconds
  int32_t timer_ends_at;
  int32_t timer_seconds_left;  // while it isn't running
  int32_t wakeup_id;
} s_clocks = {.wakeup_id = NO_WAKEUP, .timer_length = 300, .timer_seconds_left = 300};

static void save(void) { persist_write_data(SAVED_CLOCKS, &s_clocks, sizeof s_clocks); }

// ---- Redrawing while they run

static AppTimer *s_redraw_timer;

static void on_redraw_timer(void *context) {
  s_redraw_timer = NULL;
  if (g_view != VIEW_STOPWATCH && g_view != VIEW_TIMER) return;
  auto_close_restart();
  keep_view_open();
  clocks_keep_ticking();
}

void clocks_keep_ticking(void) {
  bool is_moving = (g_view == VIEW_STOPWATCH && s_clocks.stopwatch_started_ms) ||
                   (g_view == VIEW_TIMER && s_clocks.timer_ends_at);
  // The stopwatch shows tenths, but once you've stopped looking a redraw each second saves the battery.
  bool with_tenths = g_view == VIEW_STOPWATCH && view_was_just_used();
  if (is_moving && !s_redraw_timer) timer_restart(&s_redraw_timer, with_tenths ? 100 : 1000, on_redraw_timer);
}

// ---- The stopwatch

static int64_t now_ms(void) {
  time_t seconds;
  uint16_t ms = time_ms(&seconds, NULL);
  return (int64_t)seconds * 1000 + ms;
}

static int32_t stopwatch_total_ms(void) {
  return s_clocks.stopwatch_ms +
         (s_clocks.stopwatch_started_ms ? (int32_t)(now_ms() - s_clocks.stopwatch_started_ms) : 0);
}

static void stopwatch_start_or_stop(void) {
  if (s_clocks.stopwatch_started_ms) {
    s_clocks.stopwatch_ms = stopwatch_total_ms();
    s_clocks.stopwatch_started_ms = 0;
  } else {
    s_clocks.stopwatch_started_ms = now_ms();
  }
}

static void stopwatch_lap_or_reset(void) {
  if (s_clocks.stopwatch_started_ms) {
    memmove(&s_clocks.laps[1], &s_clocks.laps[0], (LAPS_KEPT - 1) * sizeof s_clocks.laps[0]);
    s_clocks.laps[0] = stopwatch_total_ms();
    s_clocks.lap_count = MIN(s_clocks.lap_count + 1, UINT8_MAX);
  } else {
    s_clocks.stopwatch_ms = 0;
    s_clocks.lap_count = 0;
  }
}

static void format_stopwatch(char *text, size_t size, int32_t ms, bool with_tenths) {
  int seconds = ms / 1000, minutes = seconds / 60 % 60, hours = seconds / 3600;
  if (hours)
    snprintf(text, size, "%d:%02d:%02d", hours, minutes, seconds % 60);
  else if (with_tenths)
    snprintf(text, size, "%d:%02d.%d", minutes, seconds % 60, (int)(ms % 1000 / 100));
  else
    snprintf(text, size, "%d:%02d", minutes, seconds % 60);
}

static void draw_laps(void) {  // the newest on top: its number, its own time, and the total
  for (int i = 0; i < MIN(s_clocks.lap_count, LAPS_SHOWN); i++) {
    int32_t start = i + 1 < s_clocks.lap_count ? s_clocks.laps[i + 1] : 0;
    int y = 126 + i * 20;
    char text[16];
    snprintf(text, sizeof text, "%d", s_clocks.lap_count - i);
    gfx_text(FONT_ROW, EDGE_LEFT * 4, y, text, LIGHT_GREY);
    format_stopwatch(text, sizeof text, s_clocks.laps[i] - start, true);
    draw_right_text(FONT_ROW, 118, y, text, WHITE);
    format_stopwatch(text, sizeof text, s_clocks.laps[i], true);
    draw_right_text(FONT_ROW, EDGE_RIGHT, y, text, LIGHT_GREY);
  }
}

void draw_stopwatch_view(void) {
  draw_view_title("STOPWATCH");
  bool is_running = s_clocks.stopwatch_started_ms;
  uint8_t ink = is_running ? WHITE : LIGHT_GREY;
  int32_t ms = stopwatch_total_ms();
  char text[16];
  format_stopwatch(text, sizeof text, ms, false);
  if (ms < SECONDS_PER_HOUR * 1000) {
    char tenths[4];  // small, after the time: the big font has no point
    snprintf(tenths, sizeof tenths, ".%d", (int)(ms % 1000 / 100));
    enum { GAP_Q = 8 };
    int width_q = gfx_text_width_q(FONT_TIME, text);
    int x_q = SCREEN_WIDTH / 2 * 4 - (width_q + gfx_text_width_q(FONT_ROW, tenths) + GAP_Q) / 2;
    gfx_text(FONT_TIME, x_q, 36, text, ink);
    gfx_text(FONT_ROW, x_q + width_q + GAP_Q, 79, tenths, ink);
  } else {
    draw_centred_text(FONT_DATE, SCREEN_WIDTH / 2, 56, text, ink);
  }
  draw_button(EDGE_LEFT, 96, 98, 118, is_running ? "Stop" : "Start", is_running ? RED : GREEN, WHITE);
  draw_button(102, 96, EDGE_RIGHT, 118, is_running ? "Lap" : "Reset", DARK_GREY, WHITE);
  draw_laps();
}

// ---- The timer

#define LONGEST_TIMER_MINUTES (24 * 60)  // a second less than this

static AppTimer *s_end_timer;

static void cancel_wakeup(void) {
  if (s_clocks.wakeup_id >= 0) wakeup_cancel(s_clocks.wakeup_id);
  s_clocks.wakeup_id = NO_WAKEUP;
}

static void timer_ended(void) {
  static const uint32_t PATTERN[] = {600, 200, 600, 200, 600, 200, 1000};
  vibes_enqueue_custom_pattern((VibePattern){.durations = PATTERN, .num_segments = ARRAY_LENGTH(PATTERN)});
  s_clocks.timer_ends_at = 0;
  s_clocks.timer_seconds_left = 0;
  cancel_wakeup();
  save();
}

static void on_end_timer(void *context) {
  s_end_timer = NULL;
  if (s_clocks.timer_ends_at) timer_ended();
  screen_redraw();
}

static int32_t timer_seconds_left(void) {
  return s_clocks.timer_ends_at ? MAX(s_clocks.timer_ends_at - (int32_t)time(NULL), 0) : s_clocks.timer_seconds_left;
}

static void timer_start(void) {
  if (s_clocks.timer_seconds_left <= 0) s_clocks.timer_seconds_left = s_clocks.timer_length;
  if (s_clocks.timer_seconds_left <= 0) return;
  s_clocks.timer_ends_at = time(NULL) + s_clocks.timer_seconds_left;
  cancel_wakeup();
  // The system refuses this for a timer that ends very soon. It then buzzes when the app is next opened.
  WakeupId wakeup = wakeup_schedule(s_clocks.timer_ends_at, 1, false);
  s_clocks.wakeup_id = wakeup >= 0 ? wakeup : NO_WAKEUP;
  timer_stop(&s_end_timer);
  timer_restart(&s_end_timer, s_clocks.timer_seconds_left * 1000, on_end_timer);
}

static void timer_pause(void) {
  s_clocks.timer_seconds_left = timer_seconds_left();
  s_clocks.timer_ends_at = 0;
  cancel_wakeup();
  timer_stop(&s_end_timer);
}

// ---- Setting the timer: the buttons change either the minutes or the seconds, by a step you can pick

static const uint8_t STEPS[] = {1, 5, 10, 60};  // the last, an hour, only for the minutes
static bool s_sets_seconds;
static uint8_t s_step;
static int s_last_colon_x = SCREEN_WIDTH / 2;  // as last drawn, for telling the two apart on a tap

static int step_count(void) { return s_sets_seconds ? 3 : 4; }

static void next_step(void) { s_step = (s_step + 1) % step_count(); }

static void switch_field(void) {
  s_sets_seconds = !s_sets_seconds;
  if (s_step >= step_count()) s_step = 0;
}

static void change_length(int direction) {
  int minutes = s_clocks.timer_seconds_left / 60, seconds = s_clocks.timer_seconds_left % 60;
  int change = direction * STEPS[s_step];
  if (s_sets_seconds)
    seconds = (seconds + change + 60) % 60;
  else
    minutes = (minutes + change + LONGEST_TIMER_MINUTES) % LONGEST_TIMER_MINUTES;
  s_clocks.timer_seconds_left = s_clocks.timer_length = minutes * 60 + seconds;
}

void timer_change(int direction) {
  if (s_clocks.timer_ends_at) return;
  change_length(direction);
  save();
  open_view(VIEW_TIMER);
}

void timer_switch_field(void) {
  if (s_clocks.timer_ends_at) return;
  switch_field();
  open_view(VIEW_TIMER);
}

// ---- Drawing the timer

// From an hour, h:mm:ss is too wide for the clock font. These digits look the same and can be any width.
#define DIGIT_HEIGHT 46
#define STROKE 6
#define COLON_ADVANCE (2 * STROKE + 1)
enum {
  SEGMENT_TOP = 1,
  SEGMENT_TOP_RIGHT = 2,
  SEGMENT_BOTTOM_RIGHT = 4,
  SEGMENT_BOTTOM = 8,
  SEGMENT_BOTTOM_LEFT = 16,
  SEGMENT_TOP_LEFT = 32,
  SEGMENT_MIDDLE = 64
};

static int digits_width(const char *text, int digit_width) {
  int width = -STROKE;
  for (; *text; text++) width += *text == ':' ? COLON_ADVANCE : digit_width + STROKE;
  return width;
}

static void draw_digit(int x, int y, int digit, int width, uint8_t colour) {
  static const uint8_t SEGMENTS[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  int segments = SEGMENTS[digit], right = x + width - 1, bottom = y + DIGIT_HEIGHT - 1, middle = y + DIGIT_HEIGHT / 2;
  for (int i = 0; i < STROKE; i++) {  // line by line from the outside in; the ends are cut at 45 degrees
    int inset = i < STROKE / 2 ? STROKE / 2 - i : i - STROKE / 2 + 1;
    int from_middle = i > STROKE / 2 ? i - STROKE / 2 : 0;
    if (segments & SEGMENT_TOP) gfx_hline(x + 1 + i, right - 1 - i, y + i, colour);
    if (segments & SEGMENT_BOTTOM) gfx_hline(x + 1 + i, right - 1 - i, bottom - i, colour);
    if (segments & SEGMENT_MIDDLE) gfx_hline(x + 1 + inset, right - 1 - inset, middle - STROKE / 2 + i, colour);
    if (segments & SEGMENT_TOP_LEFT) gfx_vline(x + i, y + 1 + i, middle - 1 - from_middle, colour);
    if (segments & SEGMENT_TOP_RIGHT) gfx_vline(right - i, y + 1 + i, middle - 1 - from_middle, colour);
    if (segments & SEGMENT_BOTTOM_LEFT) gfx_vline(x + i, middle + 1 + from_middle, bottom - 1 - i, colour);
    if (segments & SEGMENT_BOTTOM_RIGHT) gfx_vline(right - i, middle + 1 + from_middle, bottom - 1 - i, colour);
  }
}

static void draw_digits(int x, int y, const char *text, int digit_width, uint8_t colour) {
  for (; *text; text++) {
    if (*text != ':') {
      draw_digit(x, y, *text - '0', digit_width, colour);
      x += digit_width + STROKE;
      continue;
    }
    int upper = y + DIGIT_HEIGHT / 4, lower = upper + DIGIT_HEIGHT / 2;
    gfx_fill(x + 1, upper - STROKE / 2, x + STROKE, upper + STROKE / 2, colour);
    gfx_fill(x + 1, lower - STROKE / 2, x + STROKE, lower + STROKE / 2, colour);
    x += COLON_ADVANCE;
  }
}

// Draws the time left, with a line under the part that the buttons change.
static void draw_time_left(int seconds, uint8_t ink, bool can_change) {
  char text[12], minutes[8];  // minutes: all before the seconds, so h:mm from an hour
  if (seconds >= SECONDS_PER_HOUR)
    snprintf(minutes, sizeof minutes, "%d:%02d", seconds / 3600, seconds / 60 % 60);
  else
    snprintf(minutes, sizeof minutes, "%d", seconds / 60);
  snprintf(text, sizeof text, "%s:%02d", minutes, seconds % 60);
  int x_q, width_q, minutes_width_q, colon_width_q;
  if (seconds < SECONDS_PER_HOUR) {
    width_q = gfx_text_width_q(FONT_TIME, text);
    minutes_width_q = gfx_text_width_q(FONT_TIME, minutes);
    colon_width_q = gfx_text_width_q(FONT_TIME, ":");
    x_q = SCREEN_WIDTH / 2 * 4 - width_q / 2;
    gfx_text(FONT_TIME, x_q, 36, text, ink);
  } else {
    int digit_width = 26;
    while (digits_width(text, digit_width) > EDGE_RIGHT - EDGE_LEFT - 4) digit_width--;
    int width = digits_width(text, digit_width), x = SCREEN_WIDTH / 2 - width / 2;
    draw_digits(x, 42, text, digit_width, ink);
    x_q = x * 4;
    width_q = width * 4;
    minutes_width_q = (digits_width(minutes, digit_width) + STROKE) * 4;
    colon_width_q = COLON_ADVANCE * 4;
  }
  s_last_colon_x = (x_q + minutes_width_q + colon_width_q / 2) / 4;
  if (!can_change) return;
  int start_q = s_sets_seconds ? x_q + minutes_width_q + colon_width_q : x_q;
  int end_q = s_sets_seconds ? x_q + width_q : x_q + minutes_width_q;
  gfx_fill(start_q / 4, 98, end_q / 4, 100, ORANGE);
}

void draw_timer_view(void) {
  draw_view_title("TIMER");
  int seconds = timer_seconds_left();
  bool is_running = s_clocks.timer_ends_at, is_done = !is_running && !seconds && s_clocks.timer_length;
  draw_time_left(seconds, is_done ? RED : is_running ? WHITE : LIGHT_GREY, !is_running);
  char text[24];
  if (is_running) {
    char end[10];
    format_time(end, sizeof end, s_clocks.timer_ends_at);
    snprintf(text, sizeof text, "ends %s", end);
    draw_centred_text(FONT_ROW, SCREEN_WIDTH / 2, 103, text, LIGHT_GREY);
  } else if (is_done) {
    draw_centred_text(FONT_ROW, SCREEN_WIDTH / 2, 103, "Done", RED);
  }
  bool step_is_hour = STEPS[s_step] == 60;
  const char *unit = s_sets_seconds ? "s" : step_is_hour ? "h" : "min";
  uint8_t fill = is_running ? BLACK : DARK_GREY, ink = is_running ? DARK_GREY : WHITE;  // it can't be changed now
  snprintf(text, sizeof text, "-%d %s", step_is_hour ? 1 : STEPS[s_step], unit);
  draw_button(EDGE_LEFT, 122, 98, 168, text, fill, ink);
  text[0] = '+';
  draw_button(102, 122, EDGE_RIGHT, 168, text, fill, ink);
  draw_button(EDGE_LEFT, 174, 98, 220, is_running ? "Pause" : "Start", is_running ? ORANGE : GREEN, WHITE);
  draw_button(102, 174, EDGE_RIGHT, 220, "Reset", DARK_GREY, WHITE);
}

// ---- Taps

static void tap_stopwatch(bool is_left) {
  if (is_left)
    stopwatch_start_or_stop();
  else
    stopwatch_lap_or_reset();
}

static void tap_timer(int x, int y, bool is_left) {
  bool is_running = s_clocks.timer_ends_at;
  if (y < 116) {  // the time: picks the minutes or the seconds, or for the picked one the next step
    if (is_running) return;
    if ((x >= s_last_colon_x) == s_sets_seconds)
      next_step();
    else
      switch_field();
  } else if (y < 172) {
    if (!is_running) change_length(is_left ? -1 : 1);
  } else if (!is_left) {
    timer_pause();
    s_clocks.timer_seconds_left = s_clocks.timer_length;
  } else if (is_running) {
    timer_pause();
  } else {
    timer_start();
  }
}

bool clocks_tap(int x, int y) {
  if (y < 30) return false;
  bool is_left = x < SCREEN_WIDTH / 2;
  if (g_view == VIEW_STOPWATCH)
    tap_stopwatch(is_left);
  else
    tap_timer(x, y, is_left);
  save();
  open_view(g_view);
  return true;
}

// ---- Starting up

static void on_wakeup(WakeupId id, int32_t cookie) {
  s_clocks.wakeup_id = NO_WAKEUP;
  if (s_clocks.timer_ends_at && s_clocks.timer_ends_at <= time(NULL) + 1) timer_ended();
  open_view(VIEW_TIMER);
}

void clocks_init(void) {
  if (!LL_APP) return;
  saved_read(SAVED_CLOCKS, &s_clocks, sizeof s_clocks);
  wakeup_service_subscribe(on_wakeup);
  if (launch_reason() == APP_LAUNCH_WAKEUP) {
    s_clocks.wakeup_id = NO_WAKEUP;
    timer_ended();
    open_view(VIEW_TIMER);
  } else if (s_clocks.timer_ends_at) {
    int32_t seconds = s_clocks.timer_ends_at - time(NULL);
    if (seconds > 0)
      timer_restart(&s_end_timer, seconds * 1000, on_end_timer);
    else
      timer_ended();
  }
}
