// Everything the watch does by itself to be felt or heard.
#include "buzz.h"
#include "build_mode.h"
#include "health.h"
#include "settings.h"

static int hour_to_count(const struct tm *time) { return time->tm_hour % 12 ? time->tm_hour % 12 : 12; }

// ---- Buzz patterns

#define LONGEST_PATTERN 64  // buzz_the_time() at 12:59
static uint32_t s_pattern[LONGEST_PATTERN];
static int s_pattern_length;

// Pebble can't change how hard it buzzes, so a strong buzz is a longer one.
static uint32_t buzz_ms(int ms) {
  return g_settings.buzz_length == BUZZ_STRONG ? ms * 8 / 5 : g_settings.buzz_length == BUZZ_GENTLE ? ms * 3 / 5 : ms;
}

static uint32_t pause_ms(int ms) {
  return g_settings.buzz_speed == BUZZ_SPEED_SLOW   ? ms * 3 / 2
         : g_settings.buzz_speed == BUZZ_SPEED_FAST ? ms * 7 / 10
                                                    : ms;
}

static void add_buzz(int ms, int pause) {
  if (s_pattern_length + 2 > LONGEST_PATTERN) return;
  s_pattern[s_pattern_length++] = buzz_ms(ms);
  s_pattern[s_pattern_length++] = pause_ms(pause);
}

static void play_pattern(void) {
  if (!s_pattern_length) return;
  VibePattern pattern = {.durations = s_pattern, .num_segments = s_pattern_length - 1};  // without the last pause
  vibes_enqueue_custom_pattern(pattern);
  s_pattern_length = 0;
}

// Like a minute repeater: long buzzes for the hour, double ones for the quarters past, short ones for the minutes
// after that. 4:38 is 4 long, 2 double, 8 short.
void buzz_the_time(void) {
  enum { PAUSE_BETWEEN_PARTS = 700 };
  time_t now = time(NULL);
  const struct tm *local = localtime(&now);
  int hours = hour_to_count(local), quarters = local->tm_min / 15, minutes = local->tm_min % 15;
  for (int i = 1; i <= hours; i++) add_buzz(350, i < hours ? 250 : PAUSE_BETWEEN_PARTS);
  for (int i = 1; i <= quarters; i++) {
    add_buzz(90, 90);
    add_buzz(90, i < quarters ? 400 : PAUSE_BETWEEN_PARTS);
  }
  for (int i = 0; i < minutes; i++) add_buzz(80, 250);
  play_pattern();
}

// ---- Tunes, on a watch with a speaker

enum { REST = 0, E3 = 52, B3 = 59, E4 = 64, F_SHARP_4 = 66, G_SHARP_4 = 68, E5 = 76, G5 = 79, A5 = 81 };  // MIDI

static SpeakerNote s_notes[48];
static int s_note_count;

static void add_note(uint8_t note, uint16_t ms) {
  if (s_note_count == ARRAY_LENGTH(s_notes)) return;
  s_notes[s_note_count++] = (SpeakerNote){.midi_note = note, .waveform = SpeakerWaveformSine, .duration_ms = ms};
}

// The Westminster Quarters (1793). They are built from five changes of four bells; one more rings each quarter, and
// the hour bell follows on the hour.
static void add_westminster(int quarter, int hours) {
  static const uint8_t CHANGES[5][4] = {
      {G_SHARP_4, F_SHARP_4, E4, B3},
      {E4, G_SHARP_4, F_SHARP_4, B3},
      {E4, F_SHARP_4, G_SHARP_4, E4},
      {G_SHARP_4, E4, F_SHARP_4, B3},
      {B3, F_SHARP_4, G_SHARP_4, E4},
  };
  static const struct {
    uint8_t count, changes[4];
  } QUARTERS[4] = {{4, {1, 2, 3, 4}}, {1, {0}}, {2, {1, 2}}, {3, {3, 4, 0}}};  // on the hour, quarter past ...
  for (int i = 0; i < QUARTERS[quarter].count; i++) {
    const uint8_t *change = CHANGES[QUARTERS[quarter].changes[i]];
    for (int bell = 0; bell < 4; bell++) add_note(change[bell], bell < 3 ? 450 : 900);
    add_note(REST, 250);
  }
  if (quarter) return;
  add_note(REST, 600);
  for (int i = 0; i < hours; i++) {
    add_note(E3, 900);
    add_note(REST, 500);
  }
}

static void play_tune(const struct tm *now) {
  int quarter = now->tm_min / 15, hours = hour_to_count(now);
  if (now->tm_min % 15 || (quarter && g_settings.chime_tune != TUNE_WESTMINSTER_QUARTERS)) return;
  s_note_count = 0;
  switch (g_settings.chime_tune) {
  case TUNE_WESTMINSTER_HOUR:
  case TUNE_WESTMINSTER_QUARTERS: add_westminster(quarter, hours); break;
  case TUNE_CUCKOO:
    for (int i = 0; i < hours; i++) {
      add_note(G5, 220);
      add_note(E5, 380);
      add_note(REST, 450);
    }
    break;
  case TUNE_BEEPS:
    add_note(A5, 140);
    add_note(REST, 120);
    add_note(A5, 140);
    break;
  }
  if (s_note_count && !speaker_is_muted()) speaker_play_notes(s_notes, s_note_count, g_settings.chime_volume);
}

// ---- Each minute

static void add_double_buzz(void) {
  add_buzz(90, 120);
  add_buzz(90, 0);
}

void chime(const struct tm *now) {
  if (LL_APP || (!g_settings.hourly_buzz && !g_settings.chime_tune) || quiet_time_is_active()) return;
  play_tune(now);
  if (now->tm_min == 0) {
    switch (g_settings.hourly_buzz) {
    case CHIME_HOUR: add_buzz(250, 0); break;
    case CHIME_HOUR_DOUBLE:
    case CHIME_QUARTERS: add_double_buzz(); break;
    case CHIME_COUNT_HOURS:
      for (int i = 0; i < hour_to_count(now); i++) add_buzz(120, 300);
      break;
    }
  } else if (now->tm_min % 15 == 0 && g_settings.hourly_buzz == CHIME_QUARTERS) {
    add_buzz(250, 0);
  }
  play_pattern();
}

// A double buzz when you haven't walked about for the time picked in settings, and again after each further stretch
// of that length. Not while you sleep.
void move_reminder(void) {
  static const uint8_t MINUTES[] = {0, 30, 45, 60, 90, 120};  // for each value of the setting
  static time_t s_buzzed_at;
  if (LL_APP || !g_settings.move_reminder_choice) return;
  int limit = MINUTES[g_settings.move_reminder_choice];
  time_t now = time(NULL);
  if (still_minutes() < limit) {
    s_buzzed_at = 0;
    return;
  }
  if (s_buzzed_at && now - s_buzzed_at < limit * SECONDS_PER_MINUTE) return;
  bool is_asleep = health_service_peek_current_activities() & (HealthActivitySleep | HealthActivityRestfulSleep);
  if (is_asleep || quiet_time_is_active()) return;
  add_buzz(150, 150);
  add_buzz(150, 0);
  play_pattern();
  s_buzzed_at = now;
}
