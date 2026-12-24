// Closing the app after a while without a touch, flick or button.
#include "auto_close.h"
#include "build_mode.h"
#include "message_values.h"
#include "settings.h"
#include "timers.h"

// Closing the app also closes its settings page on the phone, so it waits while that's open. Not for ever, in case the
// phone never says the page was closed.
#define SETTINGS_PAGE_LIMIT_MS (20 * 60 * 1000)

static AppTimer *s_timer;
static bool s_settings_page_is_open;

static void close_app(void *context) {
  s_timer = NULL;
  window_stack_pop_all(false);
}

void auto_close_restart(void) {
  if (!LL_APP) return;
  if (s_settings_page_is_open)
    timer_restart(&s_timer, SETTINGS_PAGE_LIMIT_MS, close_app);
  else if (g_settings.app_close_secs)
    timer_restart(&s_timer, g_settings.app_close_secs * 1000, close_app);
  else
    timer_stop(&s_timer);
}

void auto_close_receive(DictionaryIterator *message) {
  int32_t is_open;
  if (!message_int(message, MESSAGE_KEY_CFG_OPEN, &is_open)) return;
  s_settings_page_is_open = is_open;
  auto_close_restart();
}
