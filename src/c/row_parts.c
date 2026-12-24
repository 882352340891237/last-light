// Pieces that the rows and screens are built from.
#include "row_parts.h"
#include "compass.h"
#include "gfx.h"
#include "icons.h"
#include "numbers.h"

static int part_width_q(const Part *part) {
  if (part->space_q) return part->space_q;
  return part->icon == NO_ICON ? gfx_text_width_q(part->font, part->text) : gfx_icon_w(part->icon) * 4;
}

int group_width_q(const PartGroup *group) {
  int width = -PART_GAP_Q;
  for (int i = 0; i < group->count; i++) width += part_width_q(&group->parts[i]) + PART_GAP_Q;
  return group->count ? width : 0;
}

static void draw_part(int x, int y, const Part *part) {
  if (part->space_q) return;
  if (part->icon != NO_ICON) {
    y += (ROW_CAP_HEIGHT - gfx_icon_h(part->icon)) / 2;
    if (part->colour)
      gfx_icon_tinted(part->icon, x, y, part->colour);
    else
      gfx_icon(part->icon, x, y);
    return;
  }
  if (part->font == FONT_SMALL) y += (ROW_CAP_HEIGHT - gfx_letter_height(FONT_SMALL, 'U')) / 2;
  gfx_text(part->font, x * 4, y, part->text, part->colour ? part->colour : WHITE);
}

int draw_group(int x_q, int y, const PartGroup *group) {
  for (int i = 0; i < group->count; i++) {
    draw_part(x_q >> 2, y, &group->parts[i]);
    x_q += part_width_q(&group->parts[i]) + PART_GAP_Q;
  }
  return x_q - PART_GAP_Q;
}

void draw_row(int y, const PartGroup *groups, int count, int *end_q) {
  int free_q = (EDGE_RIGHT - EDGE_LEFT) * 4, x_q = EDGE_LEFT * 4;
  for (int i = 0; i < count; i++) free_q -= group_width_q(&groups[i]);
  int gap_q = count > 1 ? free_q / (count - 1) : 0;
  for (int i = 0; i < count; i++) {
    int end = draw_group(x_q, y, &groups[i]);
    if (end_q) end_q[i] = end;
    x_q += group_width_q(&groups[i]) + gap_q;
  }
}

void draw_centred_text(int font, int centre_x, int y, const char *text, uint8_t colour) {
  gfx_text(font, centre_x * 4 - gfx_text_width_q(font, text) / 2, y, text, colour);
}

void draw_right_text(int font, int right_x, int y, const char *text, uint8_t colour) {
  gfx_text(font, right_x * 4 - gfx_text_width_q(font, text), y, text, colour);
}

void draw_label_and_value(int y, const char *label, const char *value, uint8_t label_colour, uint8_t value_colour) {
  enum { SMALLEST_GAP = 6 };
  draw_right_text(FONT_ROW, EDGE_RIGHT, y, value, value_colour);
  int room_q = (EDGE_RIGHT - EDGE_LEFT - SMALLEST_GAP) * 4 - gfx_text_width_q(FONT_ROW, value);
  if (gfx_text_width_q(FONT_ROW, label) <= room_q) {
    gfx_text(FONT_ROW, EDGE_LEFT * 4, y, label, label_colour);
    return;
  }
  // beside a long value the label goes small, and loses its end if it still doesn't fit
  char shorter[24];
  snprintf(shorter, sizeof shorter, "%s", label);
  for (int length = strlen(shorter); length > 0 && gfx_text_width_q(FONT_SMALL, shorter) > room_q; length--) {
    shorter[length - 1] = 0;
  }
  gfx_text(FONT_SMALL, EDGE_LEFT * 4, y + 3, shorter, label_colour);
}

void draw_list_line(int *y, const char *label, const char *value, uint8_t label_colour, uint8_t value_colour) {
  enum { LINE_PITCH = 18 };
  draw_label_and_value(*y, label, value, label_colour, value_colour);
  *y += LINE_PITCH;
}

void draw_list_divider(int *y) {
  *y += 3;
  gfx_hline(0, SCREEN_WIDTH - 1, *y - 4, DARK_GREY);  // clear of the tails of g and y above it
}

void draw_button(int x0, int y0, int x1, int y1, const char *text, uint8_t fill, uint8_t ink) {
  if (fill == GREEN || fill == ORANGE || fill == RED) ink = BLACK;  // white is hard to read on these
  gfx_fill(x0, y0, x1, y1, fill);
  draw_centred_text(FONT_ROW, (x0 + x1) / 2, (y0 + y1) / 2 - ROW_CAP_HEIGHT / 2, text, ink);
}

void draw_arrow(int x, int y, int from_degrees, uint8_t colour) {
  // Eight directions, from two drawings and quarter turns of them: a line at any other angle comes out lopsided at
  // this size. One number for each row of pixels, the leftmost in the highest bit.
  static const uint16_t UP[ARROW_SIZE] = {0x010, 0x038, 0x054, 0x092, 0x010, 0x010, 0x010, 0x010, 0x010};
  static const uint16_t UP_RIGHT[ARROW_SIZE] = {0x00F, 0x003, 0x005, 0x009, 0x010, 0x020, 0x040, 0x080, 0x100};
  if (g_compass_on && compass_has_heading()) {
    from_degrees = (from_degrees - compass_heading() + 720) % 360;  // while you see a compass, it points the real way
  }
  int eighths = ((from_degrees + 180) % 360 + 22) / 45 % 8;
  const uint16_t *drawing = eighths & 1 ? UP_RIGHT : UP;
  y += (ROW_CAP_HEIGHT - ARROW_SIZE) / 2;
  for (int row = 0; row < ARROW_SIZE; row++) {
    for (int column = 0; column < ARROW_SIZE; column++) {
      if (!(drawing[row] >> (ARROW_SIZE - 1 - column) & 1)) continue;
      int dx = column, dy = row;
      for (int turn = 0; turn < eighths / 2; turn++) {
        int old_dx = dx;
        dx = ARROW_SIZE - 1 - dy;
        dy = old_dx;
      }
      gfx_pixel(x + dx, y + dy, colour);
    }
  }
}

static void draw_flat_bar(int x, int y, int width, int fill_x, int mark_x, uint8_t colour) {
  enum { BOTTOM = GOAL_BAR_HEIGHT - 1 };
  gfx_hline(x, x + width, y, colour);
  gfx_hline(x, x + width, y + BOTTOM, colour);
  gfx_vline(x, y, y + BOTTOM, colour);
  gfx_vline(x + width, y, y + BOTTOM, colour);
  gfx_fill(x, y, fill_x, y + BOTTOM, colour);
  if (mark_x < 0) return;
  gfx_vline(mark_x, y - 2, y + BOTTOM + 2, colour);
  if (mark_x <= fill_x) gfx_vline(mark_x, y, y + BOTTOM, BLACK);
}

// A pixel taller, with rounded ends and no outline. The two rows furthest from the sun are shaded.
static void draw_3d_bar(int x, int y, int width, int fill_x, int mark_x, uint8_t colour) {
  enum { BOTTOM = GOAL_BAR_HEIGHT };
  int32_t light = light_direction(x + width / 2, y + BOTTOM / 2) * TRIG_MAX_ANGLE / LIGHT_DIRECTIONS;
  bool from_above = cos_lookup(light) >= 0;
  uint8_t shade = colour == WHITE ? LIGHT_GREY : DARK_GREEN;
  for (int row = 0; row <= BOTTOM; row++) {
    bool is_end_row = row == 0 || row == BOTTOM, is_shaded = from_above ? row >= BOTTOM - 1 : row <= 1;
    int x0 = x + is_end_row, x1 = x + width - is_end_row;
    gfx_hline(x0, x1, y + row, DARK_GREY);
    gfx_hline(x0, MIN(fill_x, x1), y + row, is_shaded ? shade : colour);
  }
  if (mark_x < 0) return;
  gfx_vline(mark_x, y - 2, y + BOTTOM + 2, LIGHT_GREY);
  if (mark_x <= fill_x) gfx_vline(mark_x, y, y + BOTTOM, DARK_GREY);
}

void draw_goal_bar(int x, int y, int width, int amount, int usual, int goal) {
  int fill_x = x + width * MIN(amount * 1000 / goal, 1000) / 1000;
  int mark_x = usual > 0 ? x + width * MIN(usual * 1000 / goal, 1000) / 1000 : -1;
  (icons_are_3d() ? draw_3d_bar : draw_flat_bar)(x, y, width, fill_x, mark_x, amount >= goal ? GREEN : WHITE);
}

void fill_rounded(int x0, int y0, int x1, int y1, int radius, uint8_t colour) {
  static const uint8_t CUT[5][4] = {{0}, {1}, {1, 0}, {2, 1, 0}, {2, 1, 0, 0}};  // pixels off each row, by radius
  for (int y = y0; y <= y1; y++) {
    int row = MIN(y - y0, y1 - y), cut = row < radius ? CUT[radius][row] : 0;
    gfx_hline(x0 + cut, x1 - cut, y, colour);
  }
}

// Which side of the line from a to b the point is on: positive, negative, or 0 on the line.
static int side_of(GPoint a, GPoint b, int x, int y) { return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x); }

void fill_triangle(GPoint a, GPoint b, GPoint c, uint8_t colour) {
  int turn = side_of(a, b, c.x, c.y);
  if (!turn) return;
  if (turn < 0) {  // the other way round, so that inside is always the positive side
    GPoint swapped = b;
    b = c;
    c = swapped;
  }
  for (int y = MIN(MIN(a.y, b.y), c.y); y <= MAX(MAX(a.y, b.y), c.y); y++) {
    for (int x = MIN(MIN(a.x, b.x), c.x); x <= MAX(MAX(a.x, b.x), c.x); x++) {
      if (side_of(a, b, x, y) >= 0 && side_of(b, c, x, y) >= 0 && side_of(c, a, x, y) >= 0) gfx_pixel(x, y, colour);
    }
  }
}
