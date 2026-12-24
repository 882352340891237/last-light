#pragma once
#include <pebble.h>

// Pieces that the rows and screens are built from. A y is the top of the capital letters. Names ending in _q are in
// quarter pixels, which text is placed to.

#define SCREEN_WIDTH 200
#define SCREEN_HEIGHT 228
#define EDGE_LEFT 2
#define EDGE_RIGHT 197
#define ROW_CAP_HEIGHT 13  // of FONT_ROW

// An icon, a text or a gap. A colour of 0 is the usual one: white for text, its own colours for an icon.
typedef struct {
  int16_t icon;  // IC_, or NO_ICON
  int8_t font;
  int8_t space_q;
  uint8_t colour;
  const char *text;
} Part;
#define NO_ICON (-1)
#define ICON(id, tint) ((Part){.icon = (id), .colour = (tint)})
#define TEXT(text_font, string, text_colour) \
  ((Part){.icon = NO_ICON, .font = (text_font), .text = (string), .colour = (text_colour)})
#define SPACE_Q(quarters) ((Part){.icon = NO_ICON, .space_q = (quarters)})  // not 0; a negative one moves back

// Parts that stay together, 2 pixels apart.
#define PART_GAP_Q 8
typedef struct {
  int count;
  Part parts[5];
} PartGroup;

int group_width_q(const PartGroup *group);
int draw_group(int x_q, int y, const PartGroup *group);  // returns where it ended
// Draws groups from the left edge to the right one, with the same gap between them. x_q[], when not NULL, gets where
// each ended.
void draw_row(int y, const PartGroup *groups, int count, int *end_q);

void draw_label_and_value(int y, const char *label, const char *value, uint8_t label_colour, uint8_t value_colour);
// The same for a list down the screen: moves *y on to the next line, or past a divider.
void draw_list_line(int *y, const char *label, const char *value, uint8_t label_colour, uint8_t value_colour);
void draw_list_divider(int *y);
void draw_centred_text(int font, int centre_x, int y, const char *text, uint8_t colour);
void draw_right_text(int font, int right_x, int y, const char *text, uint8_t colour);
void draw_button(int x0, int y0, int x1, int y1, const char *text, uint8_t fill, uint8_t ink);

// An arrow of ARROW_SIZE pixels the way something from this direction goes: 180 (from the south) points up.
#define ARROW_SIZE 9
void draw_arrow(int x, int y, int from_degrees, uint8_t colour);

// A bar that is full and green once amount reaches the goal, with a mark at the usual amount (0 for none).
#define GOAL_BAR_HEIGHT 7
void draw_goal_bar(int x, int y, int width, int amount, int usual, int goal);

void fill_rounded(int x0, int y0, int x1, int y1, int radius, uint8_t colour);  // radius up to 4
void fill_triangle(GPoint a, GPoint b, GPoint c, uint8_t colour);
