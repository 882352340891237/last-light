#pragma once
#include <pebble.h>

// Steps, sleep, heart rate and time without moving.

typedef struct {
  int32_t steps, usual_steps;  // today so far, and by the end of a usual day like this
  int32_t sleep, usual_sleep;  // seconds, last night
} Health;
extern Health g_health;  // as of the last health_refresh()

void health_refresh(void);  // asks the system again only after news from it, or after 5 minutes
void health_event(HealthEventType event, void *context);
void format_steps(char *text, size_t size, int steps);  // "9876", "12.3k"

// Each hour of today, as of the last hourly_health_refresh().
#define HOURS_A_DAY 24
extern int16_t g_hourly_steps[HOURS_A_DAY];
extern uint8_t g_hourly_heart_rate[HOURS_A_DAY];  // average, 0 for none
void hourly_health_refresh(void);

// Minutes since you last walked about, up to LONGEST_STILL_MINUTES; -1 if the watch doesn't know.
#define LONGEST_STILL_MINUTES 120
int still_minutes(void);
