// Steps, sleep, heart rate and time without moving.
#include "health.h"
#include "numbers.h"
#include "screen.h"

#define REFRESH_SECONDS 300
#define WALKING_STEPS_A_MINUTE 30

Health g_health;
static bool s_has_news = true;

void health_event(HealthEventType event, void *context) {
  if (event == HealthEventHeartRateUpdate) {
    // these can come every few seconds, so only redraw when the number on screen changes
    static HealthValue s_last_heart_rate = -1;
    HealthValue heart_rate = health_service_peek_current_value(HealthMetricHeartRateBPM);
    if (heart_rate == s_last_heart_rate) return;
    s_last_heart_rate = heart_rate;
  } else {
    s_has_news = true;
  }
  screen_redraw();
}

// The system's own average of sleep comes out wrong, even negative, so this is the last week's, without empty nights.
static int32_t average_sleep(time_t today) {
  int32_t sum = 0, nights = 0;
  for (int days_ago = 1; days_ago <= 7; days_ago++) {
    time_t day = today - days_ago * SECONDS_PER_DAY;
    int32_t sleep = health_service_sum(HealthMetricSleepSeconds, day, day + SECONDS_PER_DAY);
    if (sleep <= 0) continue;
    sum += sleep;
    nights++;
  }
  return nights ? sum / nights : 0;
}

void health_refresh(void) {
  static time_t s_refreshed_at, s_sleep_averaged_on;
  time_t now = time(NULL), today = time_start_of_today();
  if (!s_has_news && now - s_refreshed_at < REFRESH_SECONDS && now >= s_refreshed_at) return;
  g_health.steps = health_service_sum_today(HealthMetricStepCount);
  g_health.usual_steps = health_service_sum_averaged(
      HealthMetricStepCount, today, today + SECONDS_PER_DAY, HealthServiceTimeScopeDailyWeekdayOrWeekend);
  // The system counts a night towards the day you wake up. Asking for the night's own hours doesn't work: it spreads
  // each day's total evenly over that day.
  g_health.sleep = health_service_sum_today(HealthMetricSleepSeconds);
  if (s_sleep_averaged_on != today) {
    g_health.usual_sleep = average_sleep(today);
    s_sleep_averaged_on = today;
  }
  s_refreshed_at = now;
  s_has_news = false;
}

void format_steps(char *text, size_t size, int steps) {
  if (steps < 10000)
    snprintf(text, size, "%d", steps);
  else
    snprintf(text, size, "%d.%dk", steps / 1000, steps % 1000 / 100);
}

int still_minutes(void) {
  static HealthMinuteData s_minutes[LONGEST_STILL_MINUTES];
  time_t end = time(NULL), start = end - LONGEST_STILL_MINUTES * SECONDS_PER_MINUTE;
  int count = health_service_get_minute_history(s_minutes, LONGEST_STILL_MINUTES, &start, &end);
  if (!count) return -1;
  for (int i = count - 1; i >= 0; i--) {
    if (s_minutes[i].is_invalid || s_minutes[i].steps < WALKING_STEPS_A_MINUTE) continue;
    return (end - start) / SECONDS_PER_MINUTE - (i + 1);
  }
  return LONGEST_STILL_MINUTES;
}

int16_t g_hourly_steps[HOURS_A_DAY];
uint8_t g_hourly_heart_rate[HOURS_A_DAY];

// From the history of single minutes, because the system spreads a sum over part of a day evenly over the day.
static void read_hour(int hour, time_t start, time_t end) {
  static HealthMinuteData s_minutes[MINUTES_PER_HOUR];
  int count = start < end ? health_service_get_minute_history(s_minutes, MINUTES_PER_HOUR, &start, &end) : 0;
  int steps = 0, heart_rate_sum = 0, heart_rates = 0;
  for (int i = 0; i < count; i++) {
    if (s_minutes[i].is_invalid) continue;
    steps += s_minutes[i].steps;
    if (!s_minutes[i].heart_rate_bpm) continue;
    heart_rate_sum += s_minutes[i].heart_rate_bpm;
    heart_rates++;
  }
  g_hourly_steps[hour] = MIN(steps, 32000);
  g_hourly_heart_rate[hour] = heart_rates ? heart_rate_sum / heart_rates : 0;
}

void hourly_health_refresh(void) {
  static time_t s_day;
  static int s_hours_done;  // hours that are over have been read for good
  time_t now = time(NULL), today = time_start_of_today();
  if (today != s_day) {
    s_day = today;
    s_hours_done = 0;
  }
  int this_hour = MIN((now - today) / SECONDS_PER_HOUR, HOURS_A_DAY - 1);
  for (int hour = s_hours_done; hour <= this_hour; hour++) {
    time_t start = today + hour * SECONDS_PER_HOUR;
    read_hour(hour, start, MIN(start + SECONDS_PER_HOUR, now));
  }
  s_hours_done = MAX(s_hours_done, this_hour);
}
