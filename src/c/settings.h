#pragma once
#include <pebble.h>

// The settings, and what their numbers mean. The numbers are saved on the watch and in the phone's copy of the
// settings page (src/pkjs/config.js), so a number can never be given a new meaning: add new ones at the end.

// What a row can show: rows[] and the first part of world_rows[].
enum {
  ROW_EMPTY,
  ROW_SUN,
  ROW_WEATHER,
  ROW_TIDES,
  ROW_HEALTH,
  ROW_LAST_WEEK,
  ROW_THIS_WEEK,
  ROW_NEXT_WEEK,
  ROW_STATUS,  // battery, connection, heart rate
  ROW_WEATHER_GRAPH,
  ROW_WEATHER_GRAPH_TALL,  // takes its own row and the one below
  ROW_CUSTOM_1,
  ROW_CUSTOM_2,
  ROW_CUSTOM_3,
  ROW_CUSTOM_4,
  ROW_COUNT
};
// Rows that only the world time screen offers.
enum { WORLD_ROW_CITY = 20, WORLD_ROW_CITIES_1, WORLD_ROW_CITIES_2, WORLD_ROW_CLOCK_CHANGE };

// Screens, and the other things a tap, swipe or flick can do: gestures[], flick_views[] and app_start.
enum {
  VIEW_NONE,
  VIEW_WEEKS,          // three weeks in the face's rows
  VIEW_SMALL_COMPASS,  // over the corner of the map
  VIEW_WORLD,
  VIEW_SUN,
  VIEW_WEATHER,
  VIEW_HEALTH,
  VIEW_TIDES,
  VIEW_CALENDAR,
  VIEW_APP_GRID,
  VIEW_COMPASS,
  VIEW_NEXT,  // whichever screen comes after the open one
  VIEW_SKY,
  VIEW_BUZZ_TIME,  // no screen: buzzes the time
  VIEW_STOPWATCH,
  VIEW_TIMER,
  VIEW_SKY_MAP,
  VIEW_COUNT
};
enum { GESTURE_TAP_MAP, GESTURE_TAP_TIME, GESTURE_UP, GESTURE_DOWN, GESTURE_LEFT, GESTURE_RIGHT, GESTURE_COUNT };

// Single readings for your own rows, the date row and the pop-ups over the map.
enum {
  ITEM_NONE,
  ITEM_WATCH_BATTERY,
  ITEM_WATCH_TIME_LEFT,
  ITEM_PHONE_BATTERY,
  ITEM_PHONE_TIME_LEFT,
  ITEM_CONNECTION,
  ITEM_HEART_RATE,
  ITEM_STEPS,
  ITEM_SLEEP,
  ITEM_TEMPERATURE,
  ITEM_UV,
  ITEM_WIND,
  ITEM_RAIN_CHANCE,
  ITEM_SUNRISE,
  ITEM_SUNSET,
  ITEM_NEXT_SUN_EVENT,
  ITEM_DAYLIGHT_LEFT,
  ITEM_SECOND_TIME,
  ITEM_NEXT_TIDE,
  ITEM_HIGH_TIDE,
  ITEM_LOW_TIDE,
  ITEM_ELEVATION,
  ITEM_SOLAR_NOON,
  ITEM_SOLAR_TIME,
  ITEM_EQUATION_OF_TIME,
  ITEM_NEXT_SEASON,
  ITEM_ZODIAC_SIGN,
  ITEM_MOON_AGE,
  ITEM_MOONRISE,
  ITEM_NEW_MOON,
  ITEM_FULL_MOON,
  ITEM_PERIGEE,
  ITEM_FISHING_TIME,
  ITEM_ACTIVE_TIME,
  ITEM_DISTANCE,
  ITEM_CALORIES,
  ITEM_DEEP_SLEEP,
  ITEM_TIME_STILL,
  ITEM_TIDE_HEIGHT,
  ITEM_SEA_TEMPERATURE,
  ITEM_WAVES,
  ITEM_RAIN_IN,
  ITEM_PRESSURE,
  ITEM_HUMIDITY,
  ITEM_DEW_POINT,
  ITEM_AIR_QUALITY,
  ITEM_COUNTDOWN,
  ITEM_NEXT_HOLIDAY,
  ITEM_ALARM,
  ITEM_COUNT,
  // Readings of other Pebble plugins: the phone (plugins.js) decides which plugin each number means.
  FIRST_PLUGIN_ITEM = 200,
  PLUGIN_ITEMS_END = 245
};

// What date_left and date_right can be: one of these, or DATE_SLOT_ITEM plus an ITEM_ number.
enum {
  DATE_NONE,
  DATE_WEEKDAY_SHORT,
  DATE_WEEKDAY,
  DATE_ISO,
  DATE_DAY_MONTH,
  DATE_MONTH_DAY,
  DATE_DMY,
  DATE_MDY,
  DATE_DAY_MONTH_YEAR,
  DATE_WEEKDAY_DAY,
  DATE_WEEK_NUMBER,
  DATE_DAY_OF_YEAR,
  DATE_PIECE_COUNT,
  DATE_SLOT_ITEM = 100
};

enum { UNITS_METRIC, UNITS_US };
enum { MAP_FLAT, MAP_ROBINSON };
enum { MAP_STYLE_RELIEF, MAP_STYLE_NO_COLOUR, MAP_STYLE_ATLAS, MAP_STYLE_HEIGHTS };
enum { CROSS_OFF, CROSS_ON, CROSS_STRAIGHT };  // straight: the up-down line doesn't bend with the Robinson map
enum { TWILIGHT_LINE_OFF, TWILIGHT_LINE_ON, TWILIGHT_LINE_AUTO };  // auto: only on the map without colours
// Big: across the whole screen, taking the top row. Huge: two rows, which gives the flat map
// room for Antarctica. True shape: huge's shape at big's height.
enum { BIG_MAP_OFF, BIG_MAP_BIG, BIG_MAP_HUGE, BIG_MAP_TRUE_SHAPE };
enum { TOP_LEFT_WATCH_BATTERY, TOP_LEFT_WATCH_TIME, TOP_LEFT_PHONE_BATTERY, TOP_LEFT_PHONE_TIME };
enum { POPUPS_LEFT_TO_RIGHT, POPUPS_RIGHT_TO_LEFT, POPUPS_LEFT_FIRST, POPUPS_RIGHT_FIRST, POPUPS_SMART, POPUPS_BOTH_SIDES };
enum { POPUP_BLACK_BOX, POPUP_WHITE_TEXT, POPUP_BLACK_TEXT };
enum { POPUP_ROOMY, POPUP_COMPACT, POPUP_JOINED };  // joined: no gaps between neighbours
enum { ZONE_DOTTED, ZONE_LIT, ZONE_PLAIN, ZONE_LIT_AND_DOTTED };
enum { CHIME_OFF, CHIME_HOUR, CHIME_HOUR_DOUBLE, CHIME_COUNT_HOURS, CHIME_QUARTERS };
enum { TUNE_OFF, TUNE_WESTMINSTER_HOUR, TUNE_WESTMINSTER_QUARTERS, TUNE_CUCKOO, TUNE_BEEPS };
enum { TIME_LARGE, TIME_MEDIUM, TIME_SMALL };
enum { SECONDS_OFF, SECONDS_ON_FLICK, SECONDS_ALWAYS };  // on a flick: while the backlight is on too
enum { BUZZ_NORMAL, BUZZ_STRONG, BUZZ_GENTLE };
enum { BUZZ_SPEED_NORMAL, BUZZ_SPEED_SLOW, BUZZ_SPEED_FAST };

// Saved as it stands in memory, so fields are never moved, resized or removed, and new ones go at the end: a copy
// saved by an older version is then the start of this one. The scenario older_settings in tests/watch checks this.
typedef struct {
  uint8_t compass;       // not used since flick_views
  uint8_t compass_secs;  // how long the small compass stays
  uint8_t units;
  uint8_t app_start;  // the screen the app opens on, VIEW_NONE for the face
  uint8_t map_style, map_projection;
  uint8_t map_border;  // 0 none, 1 white, 2 grey
  uint8_t map_rounded;
  uint8_t relief;  // 0 off, 1 height colours, 2 height colours and hills lit by the sun
  uint8_t snow;
  uint8_t twilight_line;
  uint8_t rows[4];  // rows[0] is the row above the time
  uint8_t gestures[GESTURE_COUNT];
  uint8_t tap_rows;  // tapping a row opens its screen
  uint8_t view_secs;  // how long a screen stays open. In the app only when app_close_secs is 0
  uint8_t world_rows[3];
  uint8_t big_map;
  uint8_t cloud_style;  // 0 dithered, 1 light veil, 2 checkered, 3 soft
  uint8_t view_light;   // keeps the backlight on while a screen is open
  uint8_t flick_views[4];  // only the first is still used
  uint8_t night;           // how dark the night side is, 0 to 5
  uint8_t clouds;
  uint8_t map_position, time_position;  // places from the top, 0 to 5, among the map, the time and the four rows
  uint8_t old_top_left_1, old_top_left_2;  // became top_left_1 and _2: settings_load() carries them over
  uint8_t tide_graph;  // a small tide curve in the tide row, instead of wave icons
  uint8_t show_feels_like;
  uint8_t clock24;
  uint8_t disconnect_buzz;
  // The second time zone in minutes from UTC: now, and after its next clock change, which is at second_change_at
  // (0 none). The phone works them out again each day, so the watch is right even when it's away for a while.
  int16_t second_offset_now, second_offset_later;
  int32_t second_change_at;
  uint16_t step_goal;
  uint16_t sleep_goal;  // minutes
  uint8_t cross;        // where you are on the map
  uint8_t top_left_1, top_left_2;
  uint8_t sun_row_middle;  // 0 the second time zone, 1 daylight or night left
  uint8_t hourly_buzz;
  uint8_t status_third;   // third place in the battery row, see draw_status_row()
  uint8_t app_close_secs;  // the app closes after this long without a touch or button, 0 never
  uint8_t custom_rows[4][4];
  uint8_t unused_corners[4], unused_ocean[3];  // items in fixed places on the map, before map_items
  uint8_t date_left, date_right;
  uint8_t big_status;    // with a big map, the last row becomes the battery row if no other row is
  uint8_t map_items[8];  // pop-ups over the map
  uint8_t popup_order, popup_style;
  uint8_t old_popup_join;  // became POPUP_JOINED
  uint8_t popup_box_size;
  uint8_t popup_small_corners;  // cuts one pixel instead of a rounder corner, on the map too
  uint8_t icon_style;           // 0 3D, 1 flat
  uint8_t grey_labels;          // small labels and icons in grey
  uint8_t time_box_colour;      // index into PAPERS in time_box.c
  uint8_t time_box_follows_sun;  // your colour by day, pale yellow in golden hour, black at night
  uint8_t time_box_ink;          // index into INKS in time_box.c, 0 automatic
  uint8_t world_zone_style;
  uint8_t show_tide_heights;  // in the tide row
  int32_t countdown_date;     // yyyymmdd, 0 none
  char countdown_name[8];
  uint8_t unused_planets;
  uint8_t health_chart;   // 0 steps each hour, 1 heart rate
  uint8_t wind_unit;      // 0 goes with units, then WIND_ in units.h
  uint8_t pressure_unit;  // 0 goes with units, then PRESSURE_ in units.h
  uint8_t date_format;    // see format_date()
  uint8_t buzz_length, buzz_speed;
  uint8_t chime_tune;
  uint8_t chime_volume;
  uint8_t face_colour;  // 0 black, 1 the time box's colour, then PAPERS from the start
  uint8_t face_ink;
  uint8_t seasons;    // sea ice, dry grass and autumn leaves on the map
  uint8_t temp_unit;  // 0 goes with units, 1 Celsius, 2 Fahrenheit
  uint8_t move_reminder_choice;  // see move_reminder()
  uint8_t ampm_on_right;  // of the big time, instead of its left
  uint8_t seconds;        // SECONDS_, when the big time shows them
  uint8_t seconds_size;   // 0 small, 1 medium, 2 large
  uint8_t time_size;      // TIME_
  uint8_t extra_row;      // the fifth row, under rows[3]. Only a smaller time leaves room for it
} Settings;

extern Settings g_settings;

void settings_load(void);

typedef struct { bool any, map; } SettingsChange;  // map: something the map picture depends on
// Takes the settings out of a message and saves them.
SettingsChange settings_receive(DictionaryIterator *message);
