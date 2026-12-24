// One-off timers kept in a variable.
#include "timers.h"

void timer_restart(AppTimer **timer, uint32_t ms, AppTimerCallback callback) {
  if (!*timer || !app_timer_reschedule(*timer, ms)) *timer = app_timer_register(ms, callback, NULL);
}

void timer_stop(AppTimer **timer) {
  if (*timer) app_timer_cancel(*timer);
  *timer = NULL;
}
