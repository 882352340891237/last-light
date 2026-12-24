// Single readings, for your own rows, the date row and the pop-ups over the map.
#include "items.h"
#include "battery.h"
#include "dates.h"
#include "gen_layout.h"
#include "gfx.h"
#include "health.h"
#include "holidays.h"
#include "icons.h"
#include "phone_data.h"
#include "plugin_readings.h"
#include "row_parts.h"
#include "rows.h"
#include "settings.h"
#include "sky.h"
#include "sun.h"
#include "tides.h"
#include "time_format.h"
#include "units.h"

#define TEXT_SIZE sizeof((ItemContent *)0)->text
#define MAX_ITEMS 4

static void set_label(ItemContent *item, const char *label) {
  item->look = ITEM_LOOK_LABEL;
  item->label = label;
}

static void set_number(ItemContent *item, int number, bool is_known) {
  snprintf(item->text, TEXT_SIZE, is_known ? "%d" : NO_VALUE_TEXT, number);
}

static void set_clock(ItemContent *item, time_t when) {
  if (when)
    format_clock(item->text, TEXT_SIZE, when);
  else
    strcpy(item->text, "--:--");
}

static void set_sun_event(ItemContent *item, int id) {
  time_t now = time(NULL), rise = 0, set = 0, when = 0;
  bool is_rise = id != ITEM_SUNSET;
  if (g_place.known && id == ITEM_NEXT_SUN_EVENT) {
    when = next_sun_event(now, 1, &is_rise);
  } else if (g_place.known && sun_times_on(noon_in_days(now, 0), &rise, &set)) {
    when = is_rise ? rise : set;
  }
  item->icon = is_rise ? IC_SUN_UP : IC_SUN_DOWN;
  set_clock(item, when);
}

static void set_tide(ItemContent *item, int id) {
  time_t now = time(NULL);
  item->icon = id == ITEM_LOW_TIDE ? IC_TIDE_LO : IC_TIDE_HI;
  set_clock(item, 0);
  for (int i = 0; i < g_place.tide_count; i++) {
    bool is_high = g_place.tide_is_high >> i & 1;
    if (g_place.tide_times[i] < now || (id != ITEM_NEXT_TIDE && is_high != (id == ITEM_HIGH_TIDE))) continue;
    item->icon = is_high ? IC_TIDE_HI : IC_TIDE_LO;
    set_clock(item, g_place.tide_times[i]);
    return;
  }
}

static void set_next_moon_event(ItemContent *item) {
  enum { QUARTERS = 26 * 4 };  // a little over a lunar day
  time_t rise = 0, set = 0;
  if (g_place.known) moon_rise_and_set(time(NULL), QUARTERS, true, &rise, &set);
  set_label(item, set ? "MS" : "MR");
  set_clock(item, set ? set : rise);
}

static void set_fishing_time(ItemContent *item) {
  // a major time lasts two hours and a minor one an hour, so this shows one until it's over
  enum { MAJOR_HALF = SECONDS_PER_HOUR, MINOR_HALF = SECONDS_PER_HOUR / 2 };
  const SkyEvents *sky = sky_events();
  time_t now = time(NULL), next = 0;
  set_label(item, "FISH");
  for (int i = 0; i < 2; i++) {
    if (sky->major[i] && sky->major[i] + MAJOR_HALF > now && (!next || sky->major[i] < next)) {
      next = sky->major[i];
      item->label = "MAJOR";
    }
    if (sky->minor[i] && sky->minor[i] + MINOR_HALF > now && (!next || sky->minor[i] < next)) {
      next = sky->minor[i];
      item->label = "MINOR";
    }
  }
  set_clock(item, next);
}

static void set_distance(ItemContent *item) {
  int metres = health_service_sum_today(HealthMetricWalkedDistanceMeters);
  item->look = ITEM_LOOK_TEXT;
  if (g_settings.units == UNITS_US)
    snprintf(item->text, TEXT_SIZE, "%d.%dmi", metres / 1609, metres % 1609 * 10 / 1609);
  else
    snprintf(item->text, TEXT_SIZE, "%d.%dkm", metres / 1000, metres % 1000 / 100);
}

static void set_time_still(ItemContent *item) {
  int minutes = still_minutes();
  set_label(item, "STILL");
  if (minutes < 0)
    strcpy(item->text, NO_VALUE_TEXT);
  else if (minutes >= LONGEST_STILL_MINUTES)
    strcpy(item->text, "2h+");
  else
    snprintf(item->text, TEXT_SIZE, "%dm", minutes);
}

static void set_pressure(ItemContent *item) {
  static const char *const LABELS[] = {
      [PRESSURE_HPA] = "HPA", [PRESSURE_INHG] = "INHG", [PRESSURE_MMHG] = "MMHG", [PRESSURE_KPA] = "KPA"};
  set_label(item, LABELS[pressure_unit()]);
  format_pressure(item->text, TEXT_SIZE);
  if (strcmp(item->text, NO_VALUE_TEXT) && pressure_trend()) strcat(item->text, pressure_trend() > 0 ? "+" : "-");
}

static void set_extra_temperature(ItemContent *item, const char *label, int celsius_x10) {
  set_label(item, label);
  if (celsius_x10 != UNKNOWN && extras_are_fresh())
    format_temperature(item->text, TEXT_SIZE, celsius_x10);
  else
    strcpy(item->text, NO_VALUE_TEXT);
}

static void set_countdown(ItemContent *item) {
  int32_t date = g_settings.countdown_date;
  set_label(item, g_settings.countdown_name[0] ? g_settings.countdown_name : "DAYS");
  format_days_until(item->text, TEXT_SIZE, date ? noon_on(date / 10000, date / 100 % 100, date % 100) : 0);
}

// The next alarm in the watch's own Alarms app, with the day when it's more than a day away.
static void set_alarm(ItemContent *item) {
  time_t when;
  set_label(item, "ALARM");
  if (!alarm_service_peek_next(&when)) {
    strcpy(item->text, "off");
    return;
  }
  set_clock(item, when);
  if (when - time(NULL) < SECONDS_PER_DAY) return;
  char clock[8];
  format_clock(clock, sizeof clock, when);
  snprintf(item->text, TEXT_SIZE, "%s %s", DAYS[localtime(&when)->tm_wday], clock[0] == ' ' ? clock + 1 : clock);
}

static void set_plugin_reading(ItemContent *item, int id) {
  const PluginReading *reading = plugin_reading(id);
  set_label(item, reading && reading->label[0] ? reading->label : "PLUG");
  snprintf(item->text, TEXT_SIZE, "%s", reading && reading->text[0] ? reading->text : NO_VALUE_TEXT);
}

bool item_content(int id, ItemContent *item) {
  *item = (ItemContent){.look = ITEM_LOOK_ICON};
  char *text = item->text;
  if (id >= FIRST_PLUGIN_ITEM && id < PLUGIN_ITEMS_END) {
    set_plugin_reading(item, id);
    return true;
  }
  switch (id) {
  case ITEM_WATCH_BATTERY:
  case ITEM_WATCH_TIME_LEFT:
    item->look = ITEM_LOOK_WATCH_BATTERY;
    battery_text(id == ITEM_WATCH_BATTERY ? TOP_LEFT_WATCH_BATTERY : TOP_LEFT_WATCH_TIME, text, TEXT_SIZE);
    break;
  case ITEM_PHONE_BATTERY:
  case ITEM_PHONE_TIME_LEFT:
    if (g_phone_percent < 0) return false;
    item->look = ITEM_LOOK_PHONE_BATTERY;
    battery_text(id == ITEM_PHONE_BATTERY ? TOP_LEFT_PHONE_BATTERY : TOP_LEFT_PHONE_TIME, text, TEXT_SIZE);
    break;
  case ITEM_CONNECTION:
    if (!g_phone_connected) return false;
    item->icon = IC_BT;
    break;

  case ITEM_HEART_RATE: {
    int heart_rate = health_service_peek_current_value(HealthMetricHeartRateBPM);
    item->icon = IC_HEART;
    set_number(item, heart_rate, heart_rate > 0);
    break;
  }
  case ITEM_STEPS:
    item->icon = IC_WALK;
    health_refresh();
    format_steps(text, TEXT_SIZE, g_health.steps);
    break;
  case ITEM_SLEEP:
    item->icon = IC_SLEEP;
    health_refresh();
    format_sleep(text, TEXT_SIZE, g_health.sleep);
    break;
  case ITEM_ACTIVE_TIME:
    set_label(item, "ACT");
    snprintf(
        text, TEXT_SIZE, "%dm", (int)health_service_sum_today(HealthMetricActiveSeconds) / SECONDS_PER_MINUTE);
    break;
  case ITEM_DISTANCE: set_distance(item); break;
  case ITEM_CALORIES:
    item->look = ITEM_LOOK_TEXT;
    snprintf(text, TEXT_SIZE, "%dkcal", (int)health_service_sum_today(HealthMetricActiveKCalories));
    break;
  case ITEM_DEEP_SLEEP:
    set_label(item, "DEEP");
    format_sleep(text, TEXT_SIZE, health_service_sum_today(HealthMetricSleepRestfulSeconds));
    break;
  case ITEM_TIME_STILL: set_time_still(item); break;

  case ITEM_TEMPERATURE:
    item->icon = weather_icon();
    format_temperature(text, TEXT_SIZE, temperature_shown_x10());
    break;
  case ITEM_UV:
    set_label(item, "UV");
    snprintf(text, TEXT_SIZE, g_place.uv >= 0 ? "%d" : "-", g_place.uv);
    break;
  case ITEM_WIND:
    item->icon = wind_icon();
    set_number(item, to_shown_wind(g_place.wind), g_place.wind >= 0);
    break;
  case ITEM_RAIN_CHANCE:
    item->icon = IC_UMBRELLA;
    if (rain_is_soon()) item->icon_tint = LIGHT_BLUE;
    format_rain_chance(text, TEXT_SIZE);
    break;
  case ITEM_RAIN_IN: set_label(item, format_rain_change(text, TEXT_SIZE)); break;
  case ITEM_PRESSURE: set_pressure(item); break;
  case ITEM_HUMIDITY:
    set_label(item, "HUM");
    snprintf(text, TEXT_SIZE, humidity_now() >= 0 ? "%d%%" : "--%%", humidity_now());
    break;
  case ITEM_DEW_POINT: set_extra_temperature(item, "DEW", g_extras.dew_point_x10); break;
  case ITEM_AIR_QUALITY:
    set_label(item, "AQI");
    set_number(item, g_extras.air_quality, g_extras.air_quality >= 0 && extras_are_fresh());
    break;
  case ITEM_ELEVATION:
    set_label(item, "ALT");
    if (g_place.elevation == UNKNOWN)
      strcpy(text, "--m");
    else
      snprintf(
          text, TEXT_SIZE, g_settings.units == UNITS_US ? "%dft" : "%dm", to_shown_elevation(g_place.elevation));
    break;

  case ITEM_NEXT_TIDE:
  case ITEM_HIGH_TIDE:
  case ITEM_LOW_TIDE: set_tide(item, id); break;
  case ITEM_TIDE_HEIGHT: {
    bool is_known = g_place.tide_count >= 2 && !g_place.tide_stale && tide_heights_known();
    item->icon = tide_is_rising(time(NULL)) ? IC_TIDE_HI : IC_TIDE_LO;
    format_height(text, TEXT_SIZE, is_known ? tide_level_at(time(NULL), 1) : UNKNOWN);
    break;
  }
  case ITEM_SEA_TEMPERATURE: set_extra_temperature(item, "SEA", g_extras.sea_temperature_x10); break;
  case ITEM_WAVES:
    set_label(item, "WAVE");
    format_height(text, TEXT_SIZE, extras_are_fresh() ? g_extras.wave_height_cm : UNKNOWN);
    break;

  case ITEM_SUNRISE:
  case ITEM_SUNSET:
  case ITEM_NEXT_SUN_EVENT: set_sun_event(item, id); break;
  case ITEM_DAYLIGHT_LEFT: item->icon = sun_countdown(text, TEXT_SIZE) ? IC_SUN_DOWN : IC_SUN_UP; break;
  case ITEM_SOLAR_NOON:
    set_label(item, "NOON");
    set_clock(item, g_place.known ? sky_events()->solar_noon : 0);
    break;
  case ITEM_SOLAR_TIME:
    set_label(item, "SOLAR");
    if (g_place.known)
      format_minute_of_day(text, TEXT_SIZE, sky_events()->solar_minute_of_day);
    else
      set_clock(item, 0);
    break;
  case ITEM_EQUATION_OF_TIME:
    set_label(item, "EoT");
    format_equation_of_time(text, TEXT_SIZE, sky_events()->equation_of_time_seconds);
    break;
  case ITEM_NEXT_SEASON:
    set_label(item, is_solstice(sky_events()->season) ? "SOLST" : "EQNX");
    format_days_until(text, TEXT_SIZE, sky_events()->season_at);
    break;
  case ITEM_ZODIAC_SIGN:
    item->look = ITEM_LOOK_TEXT;
    snprintf(text, TEXT_SIZE, "%s", sky_events()->sun_sign);
    break;
  case ITEM_MOON_AGE:
    set_label(item, "MOON");
    snprintf(text, TEXT_SIZE, "%dd", (sky_events()->moon_age_days_x10 + 5) / 10);
    break;
  case ITEM_MOONRISE: set_next_moon_event(item); break;
  case ITEM_NEW_MOON:
    set_label(item, "NEW");
    format_days_until(text, TEXT_SIZE, sky_events()->new_moon);
    break;
  case ITEM_FULL_MOON:
    set_label(item, "FULL");
    format_days_until(text, TEXT_SIZE, sky_events()->full_moon);
    break;
  case ITEM_PERIGEE: {
    const SkyEvents *sky = sky_events();
    set_label(item, sky->is_supermoon ? "SUPER" : "PERI");
    format_days_until(text, TEXT_SIZE, sky->is_supermoon ? sky->full_moon : sky->perigee);
    break;
  }
  case ITEM_FISHING_TIME: set_fishing_time(item); break;

  case ITEM_SECOND_TIME:
    item->icon = IC_GLOBE;
    format_second_time(text, TEXT_SIZE);
    break;
  case ITEM_COUNTDOWN: set_countdown(item); break;
  case ITEM_NEXT_HOLIDAY: {
    time_t when = 0;
    const char *name = next_holiday(&when);
    set_label(item, name ? name : "HOL");
    format_days_until(text, TEXT_SIZE, when);
    break;
  }
  case ITEM_ALARM: set_alarm(item); break;
  default: return false;
  }
  return true;
}

bool item_content_for_popup(int id, ItemContent *item) {
  if (!item_content(id, item)) return false;
  if (id == ITEM_HEART_RATE && strlen(item->text) >= 3) {  // three figures: in red, instead of the heart
    item->look = ITEM_LOOK_TEXT;
    item->text_colour = RED;
  }
  if (id == ITEM_STEPS && g_health.steps >= 10000) {
    snprintf(item->text, TEXT_SIZE, "%dk", (int)g_health.steps / 1000);
  }
  return true;
}

static int lead_width(const ItemContent *item) {  // of what's before the text
  switch (item->look) {
  case ITEM_LOOK_TEXT: return 0;
  case ITEM_LOOK_WATCH_BATTERY:
  case ITEM_LOOK_PHONE_BATTERY: return 10;
  case ITEM_LOOK_LABEL: return gfx_text_width_q(FONT_SMALL, item->label) / 4 + 1;
  default: return gfx_icon_w(item->icon) + (item->text[0] ? 1 : 0);
  }
}

int item_width(const ItemContent *item) { return lead_width(item) + gfx_text_width_q(FONT_ROW, item->text) / 4; }

int item_reserved_width(int id, const ItemContent *item) {
  const char *widest;
  switch (id) {
  case ITEM_WATCH_BATTERY:
  case ITEM_PHONE_BATTERY: widest = "100"; break;
  case ITEM_HEART_RATE: widest = "88"; break;
  case ITEM_STEPS: widest = "88.8k"; break;
  case ITEM_SLEEP: widest = "18h88"; break;
  case ITEM_TEMPERATURE: widest = "-88°"; break;
  case ITEM_UV: widest = "18"; break;
  case ITEM_WIND: widest = "188"; break;
  case ITEM_RAIN_CHANCE: widest = "100%"; break;
  case ITEM_SUNRISE:
  case ITEM_SUNSET:
  case ITEM_NEXT_SUN_EVENT:
  case ITEM_SECOND_TIME:
  case ITEM_NEXT_TIDE:
  case ITEM_HIGH_TIDE:
  case ITEM_LOW_TIDE: widest = "88:88"; break;
  default: return item_width(item);
  }
  ItemContent usual = *item;
  if (id == ITEM_HEART_RATE) usual.look = ITEM_LOOK_ICON;  // two figures and the heart are wider than three
  strcpy(usual.text, widest);
  int width = item_width(item), usual_width = item_width(&usual);
  return usual_width > width ? usual_width : width;
}

void draw_item(const ItemContent *item, int x, int y, uint8_t ink) {
  uint8_t colour = item->text_colour && ink == WHITE ? item->text_colour : ink;
  switch (item->look) {
  case ITEM_LOOK_TEXT: break;
  case ITEM_LOOK_WATCH_BATTERY:
    draw_battery_icon(x, y, g_watch_battery.charge_percent, g_watch_battery.is_charging);
    break;
  case ITEM_LOOK_PHONE_BATTERY: draw_phone_icon(x, y, g_phone_charging); break;
  case ITEM_LOOK_LABEL:
    gfx_text(FONT_SMALL, x * 4, y + (ROW_CAP_HEIGHT - gfx_letter_height(FONT_SMALL, 'A')) / 2, item->label, ink);
    break;
  case ITEM_LOOK_ICON: {
    int icon_y = item->icon == IC_HEART ? y + 1 : y;
    uint8_t tint = item->icon_tint ? item->icon_tint : ink == WHITE ? 0 : ink;
    if (tint)
      gfx_icon_tinted(item->icon, x, icon_y, tint);
    else
      gfx_icon(item->icon, x, icon_y);
  }
  }
  gfx_text(FONT_ROW, (x + lead_width(item)) * 4, y, item->text, colour);
}

void draw_items(const uint8_t *ids, int count, int y) {
  enum { SMALLEST_GAP = 6 };
  ItemContent items[MAX_ITEMS];
  int shown = 0, room = EDGE_RIGHT - EDGE_LEFT;
  for (int i = 0; i < count && shown < MAX_ITEMS; i++) {
    if (!item_content(ids[i], &items[shown])) continue;
    int needed = item_width(&items[shown]) + (shown ? SMALLEST_GAP : 0);
    if (needed > room) break;
    room -= needed;
    shown++;
  }
  int gap = shown > 1 ? room / (shown - 1) + SMALLEST_GAP : 0, x = EDGE_LEFT;
  for (int i = 0; i < shown; i++) {
    bool is_last = i > 0 && i == shown - 1;
    draw_item(&items[i], is_last ? EDGE_RIGHT - item_width(&items[i]) : x, y, WHITE);
    x += item_width(&items[i]) + gap;
  }
}
