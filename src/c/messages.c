// Messages from the phone, and the hello that asks for them.
#include "messages.h"
#include <pebble.h>
#include "app_grid.h"
#include "auto_close.h"
#include "face.h"
#include "holidays.h"
#include "input.h"
#include "map.h"
#include "message_values.h"
#include "phone_data.h"
#include "plugin_readings.h"
#include "screen.h"
#include "seconds.h"
#include "settings.h"
#include "time_zones.h"
#include "timers.h"

// The longest message, all the settings at once, is about 800 bytes. Both buffers come out of the heap: when it has
// too little left, messages are dropped without a word.
#define INBOX_BYTES 1024
#define OUTBOX_BYTES 128

// ---- Hello
// The phone's part may still be starting, so a hello can go unheard.

#define FIRST_HELLO_MS 1500
#define SECOND_HELLO_MS 4000  // and twice as long for each one after that
#define MOST_HELLOS 6

static AppTimer *s_hello_timer;
static bool s_has_answered;
static int s_hellos;

static void send_hello(void *context) {
  s_hello_timer = NULL;
  if (s_has_answered) return;
  DictionaryIterator *message;
  if (app_message_outbox_begin(&message) == APP_MSG_OK) {
    dict_write_uint8(message, MESSAGE_KEY_HELLO, 1);
    app_message_outbox_send();
  }
  s_hellos++;
  if (s_hellos < MOST_HELLOS) timer_restart(&s_hello_timer, SECOND_HELLO_MS << (s_hellos - 1), send_hello);
}

void say_hello(void) {
  s_has_answered = false;
  s_hellos = 0;
  timer_stop(&s_hello_timer);
  timer_restart(&s_hello_timer, FIRST_HELLO_MS, send_hello);
}

// ---- Messages

static void on_message(DictionaryIterator *message, void *context) {
  s_has_answered = true;
  SettingsChange change = settings_receive(message);
  if (change.any) {
    apply_input_settings();
    seconds_update();
    auto_close_restart();  // its time may have changed
  }
  holidays_receive(message);
  plugin_readings_receive(message);
  phone_data_receive(message);
  cities_receive(message);
  app_grid_receive(message);
  auto_close_receive(message);
  bool has_clouds = map_receive_clouds(message);
  if (change.map || has_clouds) {
    apply_map_settings();
    refresh_map(true);
  }
  screen_redraw();
}

void messages_init(void) {
  app_message_register_inbox_received(on_message);
  app_message_open(INBOX_BYTES, OUTBOX_BYTES);
  say_hello();
}
