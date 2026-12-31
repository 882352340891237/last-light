// The settings: defaults, limits, saving, and reading them from the phone's messages.
#include "settings.h"
#include "build_mode.h"
#include "message_values.h"
#include "saved.h"

static const Settings DEFAULTS = {
    .compass_secs = 10,
    .app_start = VIEW_SMALL_COMPASS,
    .map_style = MAP_STYLE_ATLAS,
    .map_rounded = 1,
    .relief = 2,
    .snow = 1,
    .seasons = 1,
    .twilight_line = TWILIGHT_LINE_ON,
    .rows = {ROW_SUN, ROW_TIDES, ROW_WEATHER, ROW_HEALTH},
    .gestures =
        {VIEW_WORLD, LL_APP ? VIEW_APP_GRID : VIEW_NONE, VIEW_WEEKS, VIEW_SUN, VIEW_NEXT, VIEW_HEALTH},
    .tap_rows = 1,
    .view_secs = 60,
    .view_light = 1,
    .night = 4,
    .world_rows = {WORLD_ROW_CITY, WORLD_ROW_CLOCK_CHANGE, ROW_STATUS},
    .world_zone_style = ZONE_LIT_AND_DOTTED,
    .time_position = 2,
    .tide_graph = 1,
    .clock24 = 1,
    .disconnect_buzz = 1,
    .step_goal = 8000,
    .sleep_goal = 480,
    .cross = CROSS_ON,
    .top_left_2 = TOP_LEFT_WATCH_TIME,
    .app_close_secs = 30,
    .custom_rows =
        {{ITEM_WATCH_BATTERY, ITEM_CONNECTION, ITEM_STEPS, ITEM_HEART_RATE},
         {ITEM_TEMPERATURE, ITEM_UV, ITEM_WIND, ITEM_RAIN_CHANCE},
         {ITEM_SUNRISE, ITEM_SECOND_TIME, ITEM_SUNSET},
         {ITEM_NEXT_TIDE, ITEM_SLEEP, ITEM_DAYLIGHT_LEFT}},
    .date_left = DATE_WEEKDAY_SHORT,
    .date_right = DATE_ISO,
    .big_status = 1,
    .popup_order = POPUPS_SMART,
    .popup_style = POPUP_WHITE_TEXT,
    .chime_volume = 50,
    .seconds_size = 2,
    .extra_row = ROW_THIS_WEEK,
};

Settings g_settings;

// One line for each setting that is a single number: its message key, its field, the lowest and highest value, and
// whether the map must be drawn again. A value out of range becomes the default, so nothing the phone sends (or an
// older version saved) can index past a table.
typedef struct {
  const uint32_t *key;
  uint8_t offset, size;
  bool changes_map;
  int32_t lowest, highest;
} Rule;
#define FIELD(field) offsetof(Settings, field), sizeof(((Settings *)0)->field)
static const Rule RULES[] = {
    {&MESSAGE_KEY_COMPASS, FIELD(compass), false, 0, 1},
    {&MESSAGE_KEY_COMPASS_SECS, FIELD(compass_secs), false, 5, 30},
    {&MESSAGE_KEY_UNITS, FIELD(units), true, 0, UNITS_US},
    {&MESSAGE_KEY_APP_START, FIELD(app_start), true, 0, VIEW_COUNT - 1},
    {&MESSAGE_KEY_MAP_STYLE, FIELD(map_style), true, 0, MAP_STYLE_HEIGHTS},
    {&MESSAGE_KEY_MAP_PROJ, FIELD(map_projection), true, 0, MAP_ROBINSON},
    {&MESSAGE_KEY_MAP_BORDER, FIELD(map_border), true, 0, 2},
    {&MESSAGE_KEY_MAP_ROUND, FIELD(map_rounded), true, 0, 1},
    {&MESSAGE_KEY_RELIEF, FIELD(relief), true, 0, 2},
    {&MESSAGE_KEY_SNOW, FIELD(snow), true, 0, 1},
    {&MESSAGE_KEY_SEASONS, FIELD(seasons), true, 0, 1},
    {&MESSAGE_KEY_TWILIGHT_LINE, FIELD(twilight_line), true, 0, TWILIGHT_LINE_AUTO},
    {&MESSAGE_KEY_ROW1, FIELD(rows[0]), false, 0, ROW_COUNT - 1},
    {&MESSAGE_KEY_ROW2, FIELD(rows[1]), false, 0, ROW_COUNT - 1},
    {&MESSAGE_KEY_ROW3, FIELD(rows[2]), false, 0, ROW_COUNT - 1},
    {&MESSAGE_KEY_ROW4, FIELD(rows[3]), false, 0, ROW_COUNT - 1},
    {&MESSAGE_KEY_G_TAPMAP, FIELD(gestures[GESTURE_TAP_MAP]), false, 0, VIEW_COUNT - 1},
    {&MESSAGE_KEY_G_TAPTIME, FIELD(gestures[GESTURE_TAP_TIME]), false, 0, VIEW_COUNT - 1},
    {&MESSAGE_KEY_G_UP, FIELD(gestures[GESTURE_UP]), false, 0, VIEW_COUNT - 1},
    {&MESSAGE_KEY_G_DOWN, FIELD(gestures[GESTURE_DOWN]), false, 0, VIEW_COUNT - 1},
    {&MESSAGE_KEY_G_LEFT, FIELD(gestures[GESTURE_LEFT]), false, 0, VIEW_COUNT - 1},
    {&MESSAGE_KEY_G_RIGHT, FIELD(gestures[GESTURE_RIGHT]), false, 0, VIEW_COUNT - 1},
    {&MESSAGE_KEY_TAP_ROWS, FIELD(tap_rows), false, 0, 1},
    {&MESSAGE_KEY_VIEW_SECS, FIELD(view_secs), false, 5, 120},
    {&MESSAGE_KEY_WROW1, FIELD(world_rows[0]), false, 0, WORLD_ROW_CLOCK_CHANGE},
    {&MESSAGE_KEY_WROW2, FIELD(world_rows[1]), false, 0, WORLD_ROW_CLOCK_CHANGE},
    {&MESSAGE_KEY_WROW3, FIELD(world_rows[2]), false, 0, WORLD_ROW_CLOCK_CHANGE},
    {&MESSAGE_KEY_BIG_MAP, FIELD(big_map), true, 0, BIG_MAP_TRUE_SHAPE},
    {&MESSAGE_KEY_CLOUD_STYLE, FIELD(cloud_style), true, 0, 3},
    {&MESSAGE_KEY_VIEW_LIGHT, FIELD(view_light), false, 0, 1},
    {&MESSAGE_KEY_FLICK1, FIELD(flick_views[0]), false, 0, VIEW_COUNT - 1},
    {&MESSAGE_KEY_FLICK2, FIELD(flick_views[1]), false, 0, VIEW_COUNT - 1},
    {&MESSAGE_KEY_FLICK3, FIELD(flick_views[2]), false, 0, VIEW_COUNT - 1},
    {&MESSAGE_KEY_FLICK4, FIELD(flick_views[3]), false, 0, VIEW_COUNT - 1},
    {&MESSAGE_KEY_NIGHT, FIELD(night), true, 0, 5},
    {&MESSAGE_KEY_CLOUDS, FIELD(clouds), true, 0, 1},
    {&MESSAGE_KEY_POS_MAP, FIELD(map_position), false, 0, 6},
    {&MESSAGE_KEY_POS_TIME, FIELD(time_position), false, 0, 6},
    {&MESSAGE_KEY_TL1, FIELD(old_top_left_1), false, 0, 1},
    {&MESSAGE_KEY_TL2, FIELD(old_top_left_2), false, 0, 2},
    {&MESSAGE_KEY_TIDE_GRAPH, FIELD(tide_graph), false, 0, 1},
    {&MESSAGE_KEY_FEELS, FIELD(show_feels_like), false, 0, 1},
    {&MESSAGE_KEY_CLOCK24, FIELD(clock24), false, 0, 1},
    {&MESSAGE_KEY_VIBE_BT, FIELD(disconnect_buzz), false, 0, 1},
    {&MESSAGE_KEY_SECOND_OFF, FIELD(second_offset_now), false, -720, 840},
    {&MESSAGE_KEY_SECOND_OFF2, FIELD(second_offset_later), false, -720, 840},
    {&MESSAGE_KEY_SECOND_NEXT, FIELD(second_change_at), false, 0, INT32_MAX},
    {&MESSAGE_KEY_STEP_GOAL, FIELD(step_goal), false, 1000, 50000},
    {&MESSAGE_KEY_SLEEP_GOAL, FIELD(sleep_goal), false, 120, 900},
    {&MESSAGE_KEY_CROSS, FIELD(cross), true, 0, CROSS_STRAIGHT},
    {&MESSAGE_KEY_TLA, FIELD(top_left_1), true, 0, TOP_LEFT_PHONE_TIME},
    {&MESSAGE_KEY_TLB, FIELD(top_left_2), true, 0, TOP_LEFT_PHONE_TIME},
    {&MESSAGE_KEY_SUN_MID, FIELD(sun_row_middle), true, 0, 1},
    {&MESSAGE_KEY_HOUR_BUZZ, FIELD(hourly_buzz), true, 0, CHIME_QUARTERS},
    {&MESSAGE_KEY_STATUS_X, FIELD(status_third), true, 0, 13},
    {&MESSAGE_KEY_APP_QUIT, FIELD(app_close_secs), true, 0, 240},
    {&MESSAGE_KEY_DATE_L, FIELD(date_left), false, 0, DATE_SLOT_ITEM + ITEM_COUNT - 1},
    {&MESSAGE_KEY_DATE_R, FIELD(date_right), false, 0, DATE_SLOT_ITEM + ITEM_COUNT - 1},
    {&MESSAGE_KEY_BIG_STATUS, FIELD(big_status), false, 0, 1},
    {&MESSAGE_KEY_POP_ORDER, FIELD(popup_order), false, 0, POPUPS_BOTH_SIDES},
    {&MESSAGE_KEY_POP_STYLE, FIELD(popup_style), false, 0, POPUP_BLACK_TEXT},
    {&MESSAGE_KEY_POP_JOIN, FIELD(old_popup_join), false, 0, 1},
    {&MESSAGE_KEY_POP_BOX, FIELD(popup_box_size), false, 0, POPUP_JOINED},
    {&MESSAGE_KEY_POP_CORNER, FIELD(popup_small_corners), true, 0, 1},
    {&MESSAGE_KEY_ICON_STYLE, FIELD(icon_style), false, 0, 1},
    {&MESSAGE_KEY_GREY_LBL, FIELD(grey_labels), false, 0, 1},
    {&MESSAGE_KEY_BOX_COL, FIELD(time_box_colour), false, 0, 7},
    {&MESSAGE_KEY_BOX_SUN, FIELD(time_box_follows_sun), false, 0, 1},
    {&MESSAGE_KEY_BOX_INK, FIELD(time_box_ink), false, 0, 7},
    {&MESSAGE_KEY_WZONE, FIELD(world_zone_style), false, 0, ZONE_LIT_AND_DOTTED},
    {&MESSAGE_KEY_TIDE_HTS, FIELD(show_tide_heights), false, 0, 1},
    {&MESSAGE_KEY_CD_DATE, FIELD(countdown_date), false, INT32_MIN, INT32_MAX},
    {&MESSAGE_KEY_HEALTH_CHART, FIELD(health_chart), false, 0, 1},
    {&MESSAGE_KEY_WIND_UNIT, FIELD(wind_unit), false, 0, 4},
    {&MESSAGE_KEY_PRESS_UNIT, FIELD(pressure_unit), false, 0, 4},
    {&MESSAGE_KEY_DAY_FMT, FIELD(date_format), false, 0, 4},
    {&MESSAGE_KEY_BUZZ_LEN, FIELD(buzz_length), false, 0, BUZZ_GENTLE},
    {&MESSAGE_KEY_BUZZ_SPEED, FIELD(buzz_speed), false, 0, BUZZ_SPEED_FAST},
    {&MESSAGE_KEY_CHIME_TUNE, FIELD(chime_tune), false, 0, TUNE_BEEPS},
    {&MESSAGE_KEY_CHIME_VOL, FIELD(chime_volume), false, 10, 100},
    {&MESSAGE_KEY_FACE_COL, FIELD(face_colour), false, 0, 9},
    {&MESSAGE_KEY_FACE_INK, FIELD(face_ink), false, 0, 7},
    {&MESSAGE_KEY_TEMP_UNIT, FIELD(temp_unit), false, 0, 2},
    {&MESSAGE_KEY_MOVE_BUZZ, FIELD(move_reminder_choice), false, 0, 5},
    {&MESSAGE_KEY_AMPM_RIGHT, FIELD(ampm_on_right), false, 0, 1},
    {&MESSAGE_KEY_SECONDS, FIELD(seconds), false, 0, SECONDS_ALWAYS},
    {&MESSAGE_KEY_SECONDS_SIZE, FIELD(seconds_size), false, 0, 2},
    {&MESSAGE_KEY_TIME_SIZE, FIELD(time_size), false, 0, TIME_SMALL},
    {&MESSAGE_KEY_ROW5, FIELD(extra_row), false, 0, ROW_COUNT - 1},
};

static int32_t field_get(const Settings *settings, const Rule *rule) {
  const void *field = (const uint8_t *)settings + rule->offset;
  if (rule->size == 1) return *(const uint8_t *)field;
  if (rule->size == 4) return *(const int32_t *)field;
  return rule->lowest < 0 ? *(const int16_t *)field : *(const uint16_t *)field;
}

static void field_set(const Rule *rule, int32_t value) { memcpy((uint8_t *)&g_settings + rule->offset, &value, rule->size); }

static bool is_item_id(int id) { return id < ITEM_COUNT || (id >= FIRST_PLUGIN_ITEM && id < PLUGIN_ITEMS_END); }

static void remove_unknown_items(uint8_t *ids, int count) {
  for (int i = 0; i < count; i++)
    if (!is_item_id(ids[i])) ids[i] = ITEM_NONE;
}

static bool is_date_slot(int value) { return value < DATE_PIECE_COUNT || value > DATE_SLOT_ITEM; }

static void keep_in_range(void) {
  for (size_t i = 0; i < ARRAY_LENGTH(RULES); i++) {
    int32_t value = field_get(&g_settings, &RULES[i]);
    if (value < RULES[i].lowest || value > RULES[i].highest) field_set(&RULES[i], field_get(&DEFAULTS, &RULES[i]));
  }
  if (!is_date_slot(g_settings.date_left)) g_settings.date_left = DEFAULTS.date_left;
  if (!is_date_slot(g_settings.date_right)) g_settings.date_right = DEFAULTS.date_right;
  for (int i = 0; i < 3; i++) {
    uint8_t *row = &g_settings.world_rows[i];
    if (*row >= ROW_COUNT && *row < WORLD_ROW_CITY) *row = DEFAULTS.world_rows[i];
  }
  remove_unknown_items(g_settings.custom_rows[0], sizeof g_settings.custom_rows);
  remove_unknown_items(g_settings.map_items, sizeof g_settings.map_items);
  if (g_settings.old_popup_join) {
    g_settings.popup_box_size = POPUP_JOINED;
    g_settings.old_popup_join = 0;
  }
}

// Bytes of Settings up to the last field's end, without the padding after it.
#define NEWEST_FIELD extra_row
#define SETTINGS_LENGTH ((int)(offsetof(Settings, NEWEST_FIELD) + sizeof g_settings.NEWEST_FIELD))

static void save(void) {
  persist_write_data(SAVED_SETTINGS, &g_settings, sizeof g_settings);
  persist_write_int(SAVED_SETTINGS_LENGTH, SETTINGS_LENGTH);
}

void settings_load(void) {
  g_settings = DEFAULTS;
  // An older version's copy is shorter: the fields it doesn't have keep their defaults. The first versions didn't save
  // the length, and ended before `cross`. A longer copy is from a newer version, and is not used.
  int length = persist_exists(SAVED_SETTINGS_LENGTH) ? persist_read_int(SAVED_SETTINGS_LENGTH)
                                                     : (int)offsetof(Settings, cross);
  if (length > 0 && length <= SETTINGS_LENGTH && persist_get_size(SAVED_SETTINGS) >= length) {
    persist_read_data(SAVED_SETTINGS, &g_settings, length);
  }
  if (length > 0 && length <= (int)offsetof(Settings, top_left_1)) {
    g_settings.top_left_1 = g_settings.old_top_left_1 == 1 ? TOP_LEFT_PHONE_BATTERY : TOP_LEFT_WATCH_BATTERY;
    g_settings.top_left_2 = g_settings.old_top_left_2 == 1   ? TOP_LEFT_WATCH_BATTERY
                            : g_settings.old_top_left_2 == 2 ? TOP_LEFT_PHONE_BATTERY
                                                             : TOP_LEFT_WATCH_TIME;
  }
  keep_in_range();
}

SettingsChange settings_receive(DictionaryIterator *message) {
  SettingsChange change = {false, false};
  Tuple *tuple;
  for (size_t i = 0; i < ARRAY_LENGTH(RULES); i++) {
    if (!(tuple = dict_find(message, *RULES[i].key))) continue;
    field_set(&RULES[i], tuple_int(tuple));
    change.any = true;
    change.map |= RULES[i].changes_map;
  }
  static const struct {
    const uint32_t *key;
    uint8_t offset, size;
  } LISTS[] = {
      {&MESSAGE_KEY_CUSTOM, FIELD(custom_rows)},
      {&MESSAGE_KEY_MAP_ITEMS, FIELD(map_items)},
  };
  for (size_t i = 0; i < ARRAY_LENGTH(LISTS); i++) {
    if (!(tuple = dict_find(message, *LISTS[i].key)) || tuple->length != LISTS[i].size) continue;
    memcpy((uint8_t *)&g_settings + LISTS[i].offset, tuple->value->data, LISTS[i].size);
    change.any = true;
  }
  if ((tuple = dict_find(message, MESSAGE_KEY_CD_NAME)) && tuple->type == TUPLE_CSTRING) {
    strncpy(g_settings.countdown_name, tuple->value->cstring, sizeof g_settings.countdown_name - 1);  // the last byte stays 0
    change.any = true;
  }
  if (dict_find(message, MESSAGE_KEY_RESET)) {
    g_settings = DEFAULTS;
    change.any = change.map = true;
  }
  if (change.any) {
    keep_in_range();
    save();
  }
  return change;
}
