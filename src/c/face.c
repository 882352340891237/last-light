// Where everything on the face goes, and the map.
#include "face.h"
#include "gfx.h"
#include "map.h"
#include "numbers.h"
#include "phone_data.h"
#include "popups.h"
#include "rows.h"
#include "settings.h"
#include "time_box.h"
#include "top_left.h"
#include "views.h"

#define ROWS 5  // the last one only with a smaller time
#define MAP_REFRESH_SECONDS 300  // the edge of the night moves less than a pixel in this time
#define HIDDEN_ROW_Y (-100)

int g_map_block_y, g_time_box_y;
AstroState g_astro;
static int s_row_y[ROWS];  // the top of the row's capital letters, HIDDEN_ROW_Y when the map has taken its place

void apply_map_settings(void) {
  bool line = g_settings.twilight_line == TWILIGHT_LINE_ON ||
              (g_settings.twilight_line == TWILIGHT_LINE_AUTO && g_settings.map_style == MAP_STYLE_NO_COLOUR);
  MapOptions options = {
      .projection = g_settings.map_projection,
      .style = g_settings.map_style,
      .border = g_settings.map_border,
      .rounded = g_settings.map_rounded,
      .small_corners = g_settings.popup_small_corners,
      .relief = g_settings.relief,
      .snow = g_settings.snow,
      .seasons = g_settings.seasons,
      .twilight_line = line,
      .night = g_settings.night,
      .clouds = g_settings.clouds,
      .cloud_style = g_settings.cloud_style,
      .cross = g_settings.cross,
      .has_antarctica = g_settings.map_projection == MAP_FLAT && big_map_shown() == BIG_MAP_HUGE,
  };
  map_set_options(&options);
}

void refresh_map(bool force) {
  static time_t s_refreshed_at;
  time_t now = time(NULL);
  astro_compute(now, &g_astro);
  if (force || now - s_refreshed_at >= MAP_REFRESH_SECONDS || now < s_refreshed_at) {
    map_update(now, &g_astro);
    s_refreshed_at = now;
  }
}

int big_map_shown(void) {
  // a flat map has no other shape: wider would lose its left and right ends
  bool has_size = g_settings.map_projection == MAP_ROBINSON || g_settings.big_map != BIG_MAP_TRUE_SHAPE;
  return has_size ? g_settings.big_map : BIG_MAP_BIG;
}

int map_block_height(void) {
  switch (big_map_shown()) {
  case BIG_MAP_OFF: return MAP_Y + MAP_H + 1;
  case BIG_MAP_HUGE: return BIG_MAP_HEIGHT + ROW_H;
  default: return BIG_MAP_HEIGHT;
  }
}

static uint8_t picked_row(int row) { return row < ROWS - 1 ? g_settings.rows[row] : g_settings.extra_row; }

// The screen is a stack of blocks: the map, the time box and the rows. The settings give the map's and the time box's
// places in it, and the rows fill the others. The full-size time takes the last row's place, a big map another one, a
// huge one another two.
static void compute_layout(void) {
  enum { BLOCKS = ROWS + 2 };
  int map_place = g_settings.map_position, time_place = g_settings.time_position;
  if (time_place == map_place) time_place = (time_place + 1) % BLOCKS;
  int rows_for_map = big_map_shown() == BIG_MAP_OFF ? 0 : big_map_shown() == BIG_MAP_HUGE ? 2 : 1;
  int rows_shown = ROWS - rows_for_map - (g_settings.time_size == TIME_LARGE);
  int y = 0, row = 0;
  for (int place = 0; place < BLOCKS; place++) {
    if (place == map_place) {
      g_map_block_y = y;
      y += map_block_height();
    } else if (place == time_place) {
      g_time_box_y = y;
      y += time_box_height();
    } else if (row >= rows_shown) {
      s_row_y[row++] = HIDDEN_ROW_Y;
    } else {
      // a row at the very top or bottom goes one pixel nearer the edge, to have the map's 2 pixels around it
      bool is_first = y == 0, is_last = y == SCREEN_HEIGHT - ROW_H;
      s_row_y[row++] = y + (is_first ? 1 : is_last ? 3 : 2);
      y += ROW_H;
    }
  }
}

// A big map leaves no room for the items at its top left. If no row shows them either, the lowest one becomes the
// battery row (a setting, on to begin with). So does it when the battery row was picked for a row the map has taken.
static int row_kind_shown(int row) {
  int lowest = -1;
  bool is_lost = false;
  for (int i = 0; i < ROWS; i++) {
    bool is_hidden = s_row_y[i] == HIDDEN_ROW_Y, is_status = picked_row(i) == ROW_STATUS;
    if (is_status && !is_hidden) return picked_row(row);
    is_lost |= is_status && !(i == ROWS - 1 && g_settings.time_size == TIME_LARGE);  // that one isn't offered at all
    if (!is_hidden && (lowest < 0 || s_row_y[i] > s_row_y[lowest])) lowest = i;
  }
  bool top_left_is_covered = big_map_shown() == BIG_MAP_BIG || big_map_shown() == BIG_MAP_HUGE;
  bool is_needed = is_lost || (top_left_is_covered && g_settings.big_status);
  return is_needed && row == lowest ? ROW_STATUS : picked_row(row);
}

static GRect map_frame(void) {
  int height = map_block_height() - 2;
  switch (big_map_shown()) {
  case BIG_MAP_OFF: return GRect(MAP_X, g_map_block_y + MAP_Y, MAP_W, MAP_H);
  case BIG_MAP_TRUE_SHAPE: {  // the huge map's shape at the big map's height, against the right edge
    int width = height * SCREEN_WIDTH / (BIG_MAP_HEIGHT + ROW_H - 2);
    return GRect(SCREEN_WIDTH - width, g_map_block_y, width, height);
  }
  default: return GRect(0, g_map_block_y, SCREEN_WIDTH, height);
  }
}

static void draw_map_block(void) {
  int big_map = big_map_shown();
  MapPicture picture = {
      .frame = map_frame(),
      .astro = &g_astro,
      .has_cross = g_place.known && g_settings.cross != CROSS_OFF,
      .latitude = place_latitude(),
      .longitude = place_longitude(),
  };
  if (big_map == BIG_MAP_HUGE && g_settings.map_projection == MAP_FLAT) {
    picture.usual_height = BIG_MAP_HEIGHT - 2;  // the big map as it is, with Antarctica in the room it gains
  } else if (big_map == BIG_MAP_HUGE || big_map == BIG_MAP_TRUE_SHAPE) {
    picture.columns = map_equator_width(&picture.first_column);
  }
  map_draw(&picture);
  if (big_map == BIG_MAP_OFF) {
    draw_popups(picture.frame);
    draw_top_left(g_map_block_y, map_block_height(), false);
  } else {  // over all of the block, beside a map in its true shape too
    draw_popups(GRect(0, g_map_block_y, SCREEN_WIDTH, picture.frame.size.h));
    if (big_map == BIG_MAP_TRUE_SHAPE) draw_top_left(g_map_block_y, BIG_MAP_HEIGHT - 1, true);
  }
}

static int kind_of_row(int row) {  // with the three weeks, when a swipe has opened them
  enum { WEEKS = 3 };
  int kind = row_kind_shown(row);
  if (!g_weeks_shown || row == 0) return kind;
  if (row <= WEEKS) return ROW_LAST_WEEK + row - 1;
  return kind >= ROW_LAST_WEEK && kind <= ROW_NEXT_WEEK ? ROW_EMPTY : kind;  // not the same week twice
}

// Whether the row right under this one can be covered by a tall graph.
static bool has_room_below(int row) {
  return row + 1 < ROWS && s_row_y[row + 1] - s_row_y[row] > 0 && s_row_y[row + 1] - s_row_y[row] <= ROW_H + 1 &&
         !g_weeks_shown && row_kind_shown(row + 1) != ROW_STATUS;
}

static int8_t s_drawn_kinds[ROWS];  // ROW_, the tall graph's for the row it covers too

int row_kind_at(int y) {
  for (int row = 0; row < ROWS; row++)
    if (y >= s_row_y[row] - 3 && y < s_row_y[row] + 14) return s_drawn_kinds[row];
  return -1;
}

static void draw_rows(void) {
  bool weather_row_shown = false;
  for (int row = 0; row < ROWS; row++) {
    if (s_row_y[row] != HIDDEN_ROW_Y && kind_of_row(row) == ROW_WEATHER) weather_row_shown = true;
  }
  for (int row = 0; row < ROWS; row++) {
    if (s_row_y[row] == HIDDEN_ROW_Y) continue;
    bool is_tall = kind_of_row(row) == ROW_WEATHER_GRAPH_TALL && has_room_below(row);
    draw_row_kind(s_row_y[row], kind_of_row(row), is_tall, weather_row_shown);
    s_drawn_kinds[row] = kind_of_row(row);
    if (is_tall) s_drawn_kinds[++row] = ROW_WEATHER_GRAPH_TALL;
  }
}

void draw_face(void) {
  compute_layout();
  draw_time_box(g_time_box_y);
  draw_map_block();  // after the box, which the tail of a letter in the lowest pop-ups hangs over
  recolour_time_box(g_time_box_y, time_box_height());
  draw_rows();
  GRect map = big_map_shown() == BIG_MAP_OFF
                  ? GRect(MAP_X, g_map_block_y + MAP_Y, SCREEN_WIDTH - MAP_X, MAP_H)
                  : GRect(0, g_map_block_y, SCREEN_WIDTH, map_block_height() - 1);
  recolour_face(map);
}
