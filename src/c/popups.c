// Items in small boxes over the map's empty seas.
#include "popups.h"
#include "face.h"
#include "gfx.h"
#include "items.h"
#include "numbers.h"
#include "row_parts.h"
#include "settings.h"
#include "top_left.h"

#ifdef SETTINGS_PREVIEW
void preview_popup_drawn(int item, int x, int y, int width);  // in tools/preview/preview.c
#endif

#define MAX_ITEMS (sizeof g_settings.map_items)
#define MAX_SPACES 10
#define LINE_HEIGHT 15
#define GAP 2       // between two on one line, the same as between lines
#define OVERHANG 4  // in the smart orders an item may stick out this far over land, to have a line to itself

// The room for pop-ups on each kind of map, in its pixels: one line high, over ocean or Antarctica, and touching an
// edge of the map. Found from the land mask, not on the watch.
typedef struct {
  uint8_t x, y, width;
} Space;

static const Space SMALL_FLAT[] = {{0, 54, 44}, {56, 54, 30}, {91, 54, 40}, {0, 37, 28}, {0, 20, 22}, {143, 20, 23}};
static const Space SMALL_ROBINSON[] = {{0, 54, 55}, {57, 54, 109}, {0, 37, 49}, {140, 37, 26},
                                       {0, 20, 37}, {126, 20, 40}, {0, 3, 31},  {132, 3, 34}};
static const Space BIG_FLAT[] = {{0, 70, 53}, {62, 70, 62},  {126, 70, 46}, {0, 53, 51},
                                 {0, 36, 37}, {168, 36, 32}, {0, 19, 25},   {176, 19, 24}};
static const Space BIG_ROBINSON[] = {{0, 70, 66}, {77, 70, 123}, {0, 53, 56},   {175, 53, 25}, {0, 36, 48},
                                     {168, 36, 32}, {0, 19, 39}, {159, 19, 41}, {0, 2, 34},    {163, 2, 37}};
// The left ones start after the top-left items, and those with too little left are out.
static const Space TRUE_SHAPE[] = {{TOP_LEFT_WIDTH, 70, 85 - TOP_LEFT_WIDTH}, {86, 70, 114},
                                   {TOP_LEFT_WIDTH, 53, 80 - TOP_LEFT_WIDTH}, {TOP_LEFT_WIDTH, 36, 71 - TOP_LEFT_WIDTH},
                                   {180, 36, 20}, {172, 19, 28}, {176, 2, 24}};
// The one at the bottom is over Antarctica, and the ones above it are the big map's that touch a side.
static const Space HUGE_FLAT[] = {{0, 87, 200}, {0, 70, 53}, {0, 53, 51},  {0, 36, 37},
                                  {168, 36, 32}, {0, 19, 25}, {176, 19, 24}};
static const Space HUGE_ROBINSON[] = {{0, 87, 200},  {0, 70, 56}, {0, 53, 49},   {176, 53, 24}, {0, 36, 37},
                                      {164, 36, 36}, {0, 19, 31}, {167, 19, 33}, {0, 2, 25},    {172, 2, 28}};

typedef enum { SIDE_LEFT, SIDE_RIGHT, SIDE_BOTTOM } Side;

// A space on the screen, with what's still free of it.
typedef struct {
  int y, left, right;
  int items;
  Side side;
  int order;  // the lowest is filled first
} Line;

typedef struct {
  int id;
  ItemContent content;
  int width, reserved_width;
  int x, y;  // of the box
  bool is_placed;
} Popup;

static int box_padding(void) {
  return g_settings.popup_style == POPUP_BLACK_BOX && g_settings.popup_box_size != POPUP_COMPACT ? 5 : 3;
}

static int box_top(void) { return g_settings.popup_box_size == POPUP_COMPACT ? 1 : 0; }

static int box_bottom(void) { return g_settings.popup_box_size == POPUP_JOINED ? LINE_HEIGHT + 1 : LINE_HEIGHT; }

void draw_popup_box(int x0, int y0, int x1, int y1) {
  static const uint8_t ROUND[] = {3, 1, 1}, SMALL[] = {1, 0, 0};  // pixels cut from each row, from the corner
  const uint8_t *corner = g_settings.popup_small_corners ? SMALL : ROUND;
  for (int y = y0; y <= y1; y++) {
    int row = MIN(y - y0, y1 - y), cut = row < 3 ? corner[row] : 0;
    gfx_hline(x0 + cut, x1 - cut, y, BLACK);
  }
}

#define USE(spaces) (*count = ARRAY_LENGTH(spaces), spaces)
static const Space *spaces_on_map(int *count) {
  bool is_robinson = g_settings.map_projection == MAP_ROBINSON;
  switch (big_map_shown()) {
  case BIG_MAP_OFF: return is_robinson ? USE(SMALL_ROBINSON) : USE(SMALL_FLAT);
  case BIG_MAP_BIG: return is_robinson ? USE(BIG_ROBINSON) : USE(BIG_FLAT);
  case BIG_MAP_TRUE_SHAPE: return USE(TRUE_SHAPE);
  default: return is_robinson ? USE(HUGE_ROBINSON) : USE(HUGE_FLAT);
  }
}
#undef USE

// Left to right and right to left go line by line from the bottom. The others go up one side first: the left (then the
// bottom and up the right, when smart) or the right.
static int filling_order(const Space *space, Side side, bool at_right) {
  int from_bottom = (100 - space->y) * 512, from_left = space->x, from_right = 255 - (space->x + space->width);
  const int NEXT_SIDE = 65536;
  switch (g_settings.popup_order) {
  case POPUPS_RIGHT_TO_LEFT: return from_bottom + from_right;
  case POPUPS_LEFT_FIRST: return (side == SIDE_LEFT ? 0 : NEXT_SIDE) + from_bottom + from_left;
  case POPUPS_RIGHT_FIRST: return (at_right ? 0 : NEXT_SIDE) + from_bottom + from_right;
  case POPUPS_SMART:
  case POPUPS_BOTH_SIDES:
    return (side == SIDE_LEFT ? 0 : side == SIDE_BOTTOM ? 1 : 2) * NEXT_SIDE + from_bottom + from_left;
  default: return from_bottom + from_left;
  }
}

static int find_lines(GRect map, Line *lines) {
  int count;
  const Space *spaces = spaces_on_map(&count);
  int border = g_settings.map_border && g_settings.map_projection == MAP_FLAT ? 1 : 0;
  for (int i = 0; i < count; i++) {
    const Space *space = &spaces[i];
    bool at_left = space->x == 0, at_right = space->x + space->width >= map.size.w;
    bool after_top_left = big_map_shown() == BIG_MAP_TRUE_SHAPE && space->x == TOP_LEFT_WIDTH;
    bool at_bottom = space->y + LINE_HEIGHT >= map.size.h, at_top = space->y < 3;
    Line line = {
        .y = map.origin.y + space->y + (at_bottom ? -border : at_top ? border : 0),
        .left = map.origin.x + space->x + (at_left ? border : 0),
        .right = map.origin.x + space->x + space->width - 1 - (at_right ? border : 0),
        .side = at_left || after_top_left ? SIDE_LEFT : at_right ? SIDE_RIGHT : SIDE_BOTTOM,
    };
    line.order = filling_order(space, line.side, at_right);
    int j = i;
    for (; j > 0 && lines[j - 1].order > line.order; j--) lines[j] = lines[j - 1];
    lines[j] = line;
  }
  return count;
}

static bool is_smart(void) { return g_settings.popup_order >= POPUPS_SMART; }

static int find_popups(Popup *popups) {
  int count = 0;
  for (size_t i = 0; i < MAX_ITEMS; i++) {
    Popup popup = {.id = g_settings.map_items[i]};
    if (!item_content_for_popup(popup.id, &popup.content)) continue;
    popup.width = item_width(&popup.content) + 2 * box_padding();
    popup.reserved_width = item_reserved_width(popup.id, &popup.content) + 2 * box_padding();
    int j = count++;
    if (is_smart()) {  // the widest lowest, where there's most room
      for (; j > 0 && popups[j - 1].reserved_width < popup.reserved_width; j--) popups[j] = popups[j - 1];
    }
    popups[j] = popup;
  }
  return count;
}

static bool place_on(Popup *popup, Line *line, int width, bool is_whole_line_only) {
  if (is_whole_line_only && line->items) return false;
  int overhang = is_smart() && !line->items ? OVERHANG : 0;
  if (line->right - line->left + 1 + overhang < width) return false;
  if (line->side == SIDE_RIGHT) {  // from the right edge, and at the right end of its reserved place
    popup->x = line->right + 1 - popup->width;
    line->right -= width + GAP;
  } else {
    popup->x = line->left;
    line->left += width + GAP;
  }
  popup->y = line->y;
  popup->is_placed = true;
  line->items++;
  return true;
}

static void place(Popup *popup, Side own_side, Line *lines, int line_count) {
  bool one_a_line = g_settings.popup_order >= POPUPS_LEFT_FIRST;
  // Tries a line to itself first, then sharing one; each at the reserved width, then at the width it has now.
  for (int attempt = one_a_line ? 0 : 2; attempt < 4; attempt++) {
    int width = attempt & 1 ? popup->width : popup->reserved_width;
    if (g_settings.popup_order != POPUPS_BOTH_SIDES) {
      for (int i = 0; i < line_count; i++)
        if (place_on(popup, &lines[i], width, attempt < 2)) return;
      continue;
    }
    const Side SIDES[] = {own_side, own_side == SIDE_LEFT ? SIDE_RIGHT : SIDE_LEFT, SIDE_BOTTOM};
    for (size_t side = 0; side < ARRAY_LENGTH(SIDES); side++) {
      for (int i = 0; i < line_count; i++)
        if (lines[i].side == SIDES[side] && place_on(popup, &lines[i], width, attempt < 2)) return;
    }
  }
}

// Fills the gap between two boxes that are above or beside each other.
static void join_boxes(const Popup *a, const Popup *b) {
  int a_right = a->x + a->width - 1, b_right = b->x + b->width - 1;
  if (b->y > a->y && b->y - a->y <= LINE_HEIGHT + 2) {
    gfx_fill(MAX(a->x, b->x), a->y + LINE_HEIGHT - 3, MIN(a_right, b_right), b->y + 2, BLACK);
  }
  if (b->y == a->y && b->x > a_right && b->x - a_right <= GAP + 1) {
    gfx_fill(a_right - 3, a->y, b->x + 3, a->y + box_bottom(), BLACK);
  }
}

static void draw_boxes(const Popup *popups, int count) {
  for (int i = 0; i < count; i++) {
    const Popup *popup = &popups[i];
    if (popup->is_placed) {
      draw_popup_box(popup->x, popup->y + box_top(), popup->x + popup->width - 1, popup->y + box_bottom());
    }
  }
  if (g_settings.popup_box_size != POPUP_JOINED) return;
  for (int i = 0; i < count; i++)
    for (int j = 0; j < count; j++)
      if (popups[i].is_placed && popups[j].is_placed) join_boxes(&popups[i], &popups[j]);
}

// Text without a box gets an outline, to be readable over any part of the map: 2 pixels of black around white text
// (without the corners, so it looks round), 1 of white around black.
static void draw_outline(const Popup *popup) {
  int reach = g_settings.popup_style == POPUP_WHITE_TEXT ? 2 : 1;
  g_gfx_force = g_settings.popup_style == POPUP_BLACK_TEXT ? WHITE : BLACK;
  for (int dy = -reach; dy <= reach; dy++) {
    for (int dx = -reach; dx <= reach; dx++) {
      bool is_corner = abs(dx) == 2 && abs(dy) == 2;
      if ((dx || dy) && !is_corner) draw_item(&popup->content, popup->x + box_padding() + dx, popup->y + 2 + dy, WHITE);
    }
  }
  g_gfx_force = -1;
}

void draw_popups(GRect map) {
  Popup popups[MAX_ITEMS];
  Line lines[MAX_SPACES];
  int count = find_popups(popups);
  if (!count) return;
  int line_count = find_lines(map, lines);
  for (int i = 0; i < count; i++) place(&popups[i], i < (count + 1) / 2 ? SIDE_LEFT : SIDE_RIGHT, lines, line_count);
  // all boxes or outlines before any text, so that one can't cover the text of another
  if (g_settings.popup_style == POPUP_BLACK_BOX) draw_boxes(popups, count);
  for (int i = 0; i < count; i++) {
    if (popups[i].is_placed && g_settings.popup_style != POPUP_BLACK_BOX) draw_outline(&popups[i]);
  }
  uint8_t ink = g_settings.popup_style == POPUP_BLACK_TEXT ? BLACK : WHITE;
  for (int i = 0; i < count; i++) {
    const Popup *popup = &popups[i];
    if (!popup->is_placed) continue;
    int x = popup->x + box_padding(), y = popup->y + 2;
    draw_item(&popup->content, x, y, ink);
#ifdef SETTINGS_PREVIEW
    preview_popup_drawn(popup->id, x, y, item_width(&popup->content));
#endif
  }
}
