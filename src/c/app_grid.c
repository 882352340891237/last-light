// The grid of apps to open (app only).
#include "app_grid.h"
#include "gfx.h"
#include "numbers.h"
#include "row_parts.h"
#include "saved.h"
#include "screen.h"
#include "settings.h"
#include "views.h"

#define COLUMNS 3
#define MAX_APPS (COLUMNS * COLUMNS)
#define NAME_BYTES 16
#define TILE_WIDTH 63
#define TILE_HEIGHT 72
#define COLUMN_PITCH 66
#define ROW_PITCH 75
#define TILE_TEXT_WIDTH_Q (60 * 4)

// The name on each tile, empty for one that isn't used. "#12Sky" is a tile named Sky for Last Light's own screen 12.
static char s_names[MAX_APPS][NAME_BYTES];

void app_grid_load(void) {
  if (persist_exists(SAVED_GRID_NAMES)) persist_read_data(SAVED_GRID_NAMES, s_names, sizeof s_names);
}

// LAUNCH_NAMES: the names, with | between them.
void app_grid_receive(DictionaryIterator *message) {
  const Tuple *tuple = dict_find(message, MESSAGE_KEY_LAUNCH_NAMES);
  if (!tuple || tuple->type != TUPLE_CSTRING) return;
  memset(s_names, 0, sizeof s_names);
  const char *text = tuple->value->cstring;
  for (int i = 0; i < MAX_APPS && *text; i++) {
    int length = strcspn(text, "|");
    memcpy(s_names[i], text, MIN(length, NAME_BYTES - 1));
    text += length;
    if (*text) text++;
  }
  persist_write_data(SAVED_GRID_NAMES, s_names, sizeof s_names);
}

// Tiles close up, so an unused one leaves no hole: this is the app behind the nth tile on screen, or -1.
static int app_on_tile(int tile) {
  for (int app = 0; app < MAX_APPS; app++) {
    if (s_names[app][0] && tile-- == 0) return app;
  }
  return -1;
}

static const char *shown_name(int app) {
  const char *name = s_names[app];
  return *name == '#' ? name + 1 + strspn(name + 1, "0123456789") : name;
}

static int own_screen(int app) {  // VIEW_NONE for another app
  int view = s_names[app][0] == '#' ? atoi(s_names[app] + 1) : VIEW_NONE;
  return view > VIEW_NONE && view < VIEW_COUNT ? view : VIEW_NONE;
}

// How many letters of the text fit across a tile.
static int letters_that_fit(const char *text) {
  int fit = 0;
  for (int length = 1; length <= (int)strlen(text) && length < NAME_BYTES - 1; length++) {
    char start[NAME_BYTES] = {0};
    memcpy(start, text, length);
    if (gfx_text_width_q(FONT_SMALL, start) <= TILE_TEXT_WIDTH_Q) fit = length;
  }
  return fit;
}

// Where to break a name over two lines: at a space when there's one, or else where the first line is full. A long
// word leaves at least three letters for the second line ("Stopwa" "tch").
static int line_break(const char *name) {
  int length = strlen(name), fit = letters_that_fit(name);
  if (fit == length) return length;
  for (int i = fit; i > 0; i--) {
    if (name[i] == ' ') return i;
  }
  return length - fit < 3 && fit > 4 ? length - 3 : fit;
}

static void draw_centred(int font, int centre_x, int y, const char *text, uint8_t colour) {
  gfx_text(font, centre_x * 4 - gfx_text_width_q(font, text) / 2, y, text, colour);
}

static void draw_tile(int tile, const char *name) {
  int x0 = 2 + tile % COLUMNS * COLUMN_PITCH, y0 = 2 + tile / COLUMNS * ROW_PITCH;
  int x1 = x0 + TILE_WIDTH, y1 = y0 + TILE_HEIGHT, centre = x0 + 32;
  gfx_hline(x0, x1, y0, DARK_GREY);
  gfx_hline(x0, x1, y1, DARK_GREY);
  gfx_vline(x0, y0, y1, DARK_GREY);
  gfx_vline(x1, y0, y1, DARK_GREY);
  char letter[2] = {name[0], 0};
  draw_centred(FONT_ROW, centre, y0 + 16, letter, WHITE);
  int cut = line_break(name);
  char line[NAME_BYTES] = {0};
  memcpy(line, name, cut);
  draw_centred(FONT_SMALL, centre, y0 + 40, line, WHITE);
  const char *rest = name + cut + strspn(name + cut, " ");
  memset(line, 0, sizeof line);
  memcpy(line, rest, letters_that_fit(rest));
  draw_centred(FONT_SMALL, centre, y0 + 54, line, LIGHT_GREY);
}

void app_grid_draw(void) {
  if (app_on_tile(0) < 0) {
    gfx_text(FONT_ROW, 6 * 4, 90, "Pick apps on the", WHITE);
    gfx_text(FONT_ROW, 6 * 4, 108, "settings page", WHITE);
  }
  for (int tile = 0; tile < MAX_APPS; tile++) {
    int app = app_on_tile(tile);
    if (app >= 0) draw_tile(tile, shown_name(app));
  }
}

void app_grid_tap(int x, int y) {
  int column = MIN((x - 2) / COLUMN_PITCH, COLUMNS - 1), row = MIN((y - 2) / ROW_PITCH, COLUMNS - 1);
  int app = app_on_tile(row * COLUMNS + column);
  if (app < 0) return;
  if (own_screen(app) != VIEW_NONE) {
    open_view(own_screen(app));
    return;
  }
  DictionaryIterator *message;
  if (app_message_outbox_begin(&message) != APP_MSG_OK) return;
  dict_write_uint8(message, MESSAGE_KEY_LAUNCH_GO, app);
  app_message_outbox_send();
}
