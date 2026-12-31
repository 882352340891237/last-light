// Drawing straight into the frame buffer.
#include "gfx.h"
#include "numbers.h"

#define SCREEN_RIGHT 199
#define SCREEN_BOTTOM 227

// ---- Pixels

int g_gfx_force = -1;
static uint8_t *s_pixels;  // the top left one; NULL outside gfx_begin() and gfx_end()
static int s_row_bytes;
static int s_clip_x0, s_clip_y0, s_clip_x1, s_clip_y1;  // always inside the screen, so pixel_at() needs no other check

void gfx_clip(int x0, int y0, int x1, int y1) {
  s_clip_x0 = MAX(x0, 0);
  s_clip_y0 = MAX(y0, 0);
  s_clip_x1 = MIN(x1, SCREEN_RIGHT);
  s_clip_y1 = MIN(y1, SCREEN_BOTTOM);
}

void gfx_noclip(void) { gfx_clip(0, 0, SCREEN_RIGHT, SCREEN_BOTTOM); }

void gfx_begin(GBitmap *frame_buffer) {
  // asked once and not for each pixel, which would be slow; this screen's rows are all the same length
  s_pixels = gbitmap_get_data_row_info(frame_buffer, 0).data;
  s_row_bytes = gbitmap_get_data_row_info(frame_buffer, 1).data - s_pixels;
  gfx_noclip();
}

void gfx_end(void) { s_pixels = NULL; }

static inline uint8_t *pixel_at(int x, int y) {
  if (!s_pixels || x < s_clip_x0 || x > s_clip_x1 || y < s_clip_y0 || y > s_clip_y1) return NULL;
  return s_pixels + y * s_row_bytes + x;
}

void gfx_pixel(int x, int y, uint8_t colour) {
  uint8_t *pixel = pixel_at(x, y);
  if (pixel) *pixel = g_gfx_force >= 0 ? g_gfx_force : colour;
}

uint8_t gfx_get(int x, int y) {
  const uint8_t *pixel = pixel_at(x, y);
  return pixel ? *pixel : BLACK;
}

uint8_t gfx_blend(uint8_t under, uint8_t over, int thirds) {
  if (thirds <= 0) return under;
  if (thirds >= 3) return over;  // most of a letter
  uint8_t blended = 0xC0;
  for (int shift = 0; shift < 6; shift += 2) {
    int from = under >> shift & 3, to = over >> shift & 3;
    blended |= (from * (3 - thirds) + to * thirds + 1) / 3 << shift;
  }
  return blended;
}

// ---- Shapes

void gfx_hline(int x0, int x1, int y, uint8_t colour) {
  x0 = MAX(x0, s_clip_x0);
  x1 = MIN(x1, s_clip_x1);
  uint8_t *pixel = pixel_at(x0, y);
  if (pixel && x0 <= x1) memset(pixel, g_gfx_force >= 0 ? g_gfx_force : colour, x1 - x0 + 1);
}

void gfx_vline(int x, int y0, int y1, uint8_t colour) {
  for (int y = y0; y <= y1; y++) gfx_pixel(x, y, colour);
}

void gfx_fill(int x0, int y0, int x1, int y1, uint8_t colour) {
  for (int y = y0; y <= y1; y++) gfx_hline(x0, x1, y, colour);
}

void gfx_line(int x0, int y0, int x1, int y1, uint8_t colour) {  // Bresenham's algorithm
  int dx = abs(x1 - x0), dy = -abs(y1 - y0), step_x = x0 < x1 ? 1 : -1, step_y = y0 < y1 ? 1 : -1, error = dx + dy;
  while (true) {
    gfx_pixel(x0, y0, colour);
    if (x0 == x1 && y0 == y1) return;
    int doubled = 2 * error;
    if (doubled >= dy) {
      error += dy;
      x0 += step_x;
    }
    if (doubled <= dx) {
      error += dx;
      y0 += step_y;
    }
  }
}

// ---- Text
// fonts.bin, made by tools/gen_assets.py: how many fonts (uint8) and where each starts (uint16). A font is how many
// letters it has (uint8), a Letter for each, and then their pictures at two bits a pixel.

typedef struct __attribute__((packed)) {
  uint8_t code;       // Latin-1
  uint8_t advance_q;  // to the next letter
  int8_t left, top;   // of the picture, from the pen and from the top of the capitals
  uint8_t width, height;
  uint16_t picture_at;
} Letter;

typedef struct {
  int count;
  Letter *letters;
  uint32_t pictures_at;  // in the file
} Font;

// The pictures (12 KB) stay in the file, and each is read when it's drawn: with them in memory, the app version had
// too little left to run.
static ResHandle s_font_file;
static Font s_fonts[FONT_COUNT];
static uint8_t *s_picture;  // room for the largest

static int picture_row_bytes(const Letter *letter) { return (letter->width + 3) / 4; }

static void load_fonts(void) {
  s_font_file = resource_get_handle(RESOURCE_ID_FONTS);
  struct __attribute__((packed)) {
    uint8_t count;
    uint16_t starts[FONT_COUNT];
  } header;
  resource_load_byte_range(s_font_file, 0, (uint8_t *)&header, sizeof header);
  int largest = 0;
  for (int i = 0; i < FONT_COUNT; i++) {
    uint8_t count = 0;
    resource_load_byte_range(s_font_file, header.starts[i], &count, 1);
    size_t letters_at = header.starts[i] + 1, size = count * sizeof(Letter);
    Letter *letters = malloc(size);
    if (!letters) return;
    resource_load_byte_range(s_font_file, letters_at, (uint8_t *)letters, size);
    s_fonts[i] = (Font){.count = count, .letters = letters, .pictures_at = letters_at + size};
    for (int j = 0; j < count; j++) largest = MAX(largest, picture_row_bytes(&letters[j]) * letters[j].height);
  }
  s_picture = malloc(largest);
}

static const Letter *find_letter(int font, uint8_t code) {
  for (int i = 0; i < s_fonts[font].count; i++) {
    if (s_fonts[font].letters[i].code == code) return &s_fonts[font].letters[i];
  }
  return NULL;
}

// Takes the next letter off a UTF-8 text. The fonts only have Latin-1, which is one or two bytes in UTF-8.
static const Letter *next_letter(int font, const char **text) {
  const uint8_t *bytes = (const uint8_t *)*text;
  bool is_two_bytes = (bytes[0] & 0xE0) == 0xC0 && bytes[1];
  *text += is_two_bytes ? 2 : 1;
  return find_letter(font, is_two_bytes ? (bytes[0] & 0x1F) << 6 | (bytes[1] & 0x3F) : bytes[0] < 0x80 ? bytes[0] : '?');
}

static int to_pixel(int x_q) { return (x_q + 2) >> 2; }

static void draw_letter(const Font *font, const Letter *letter, int x, int y, uint8_t colour) {
  int row_bytes = picture_row_bytes(letter);
  resource_load_byte_range(s_font_file, font->pictures_at + letter->picture_at, s_picture, row_bytes * letter->height);
  for (int row = 0; row < letter->height; row++) {
    for (int column = 0; column < letter->width; column++) {
      int thirds = s_picture[row * row_bytes + column / 4] >> (6 - column % 4 * 2) & 3;
      if (!thirds) continue;
      uint8_t *pixel = pixel_at(x + column, y + row);
      if (!pixel) continue;
      if (g_gfx_force < 0)
        *pixel = gfx_blend(*pixel, colour, thirds);
      else if (thirds >= 2)
        *pixel = g_gfx_force;
    }
  }
}

void gfx_text(int font, int x_q, int y, const char *text, uint8_t colour) {
  if (!s_picture) return;
  while (*text) {
    const Letter *letter = next_letter(font, &text);
    if (!letter) continue;
    draw_letter(&s_fonts[font], letter, to_pixel(x_q) + letter->left, y + letter->top, colour);
    x_q += letter->advance_q;
  }
}

int gfx_text_width_q(int font, const char *text) {
  int width_q = 0;
  while (*text) {
    const Letter *letter = next_letter(font, &text);
    if (letter) width_q += letter->advance_q;
  }
  return width_q;
}

int gfx_text_ink_left(int font, const char *text) {
  int x_q = 0;
  while (*text) {
    const Letter *letter = next_letter(font, &text);
    if (!letter) continue;
    if (letter->width) return to_pixel(x_q) + letter->left;
    x_q += letter->advance_q;
  }
  return 0;
}

int gfx_text_ink_right(int font, const char *text) {
  int x_q = 0, right = 0;
  while (*text) {
    const Letter *letter = next_letter(font, &text);
    if (!letter) continue;
    if (letter->width) right = to_pixel(x_q) + letter->left + letter->width;
    x_q += letter->advance_q;
  }
  return right;
}

int gfx_letter_height(int font, char code) {
  const Letter *letter = find_letter(font, code);
  return letter ? letter->height : 0;
}

int gfx_letter_bottom(int font, char code) {
  const Letter *letter = find_letter(font, code);
  return letter ? letter->top + letter->height : 0;
}

// ---- Icons
// icons.bin (plain) and icons3d.bin, from tools/gen_assets.py and tools/gen_icons3d.py: how many (uint8, and uint16 for
// the 3D ones), an IconHeader for each, then a byte for each pixel: a colour, or 0 for see-through. They stay in the
// files too.

typedef struct __attribute__((packed)) {
  uint8_t width, height;
  uint16_t pixels_at;
} IconHeader;

#define MAX_ICONS 48
#define WIDEST_ICON 256
static ResHandle s_icon_file, s_icon_3d_file;
static uint8_t s_icon_count;
static uint16_t s_icon_3d_count;
static IconHeader s_icons[MAX_ICONS];
int (*g_icon_hook)(int icon, int x, int y, uint8_t tint);

static void load_icons(void) {
  s_icon_file = resource_get_handle(RESOURCE_ID_ICONS);
  resource_load_byte_range(s_icon_file, 0, &s_icon_count, sizeof s_icon_count);
  s_icon_count = MIN(s_icon_count, MAX_ICONS);
  resource_load_byte_range(s_icon_file, sizeof s_icon_count, (uint8_t *)s_icons, s_icon_count * sizeof *s_icons);
  s_icon_3d_file = resource_get_handle(RESOURCE_ID_ICONS3D);
  resource_load_byte_range(s_icon_3d_file, 0, (uint8_t *)&s_icon_3d_count, sizeof s_icon_3d_count);
}

int gfx_icon_w(int icon) { return icon >= 0 && icon < s_icon_count ? s_icons[icon].width : 0; }

int gfx_icon_h(int icon) { return icon >= 0 && icon < s_icon_count ? s_icons[icon].height : 0; }

static void draw_icon_pixels(ResHandle file, uint32_t at, IconHeader size, int x, int y, uint8_t tint) {
  uint8_t row[WIDEST_ICON];
  for (int dy = 0; dy < size.height; dy++) {
    resource_load_byte_range(file, at + dy * size.width, row, size.width);
    for (int dx = 0; dx < size.width; dx++) {
      if (row[dx]) gfx_pixel(x + dx, y + dy, tint ? tint : row[dx]);
    }
  }
}

static void draw_plain_icon(int icon, int x, int y, uint8_t tint) {
  if (icon < 0 || icon >= s_icon_count) return;
  uint32_t pixels_at = sizeof s_icon_count + s_icon_count * sizeof(IconHeader);
  draw_icon_pixels(s_icon_file, pixels_at + s_icons[icon].pixels_at, s_icons[icon], x, y, tint);
}

static void draw_3d_icon(int icon, int x, int y, uint8_t tint) {
  IconHeader header;
  uint32_t headers_at = sizeof s_icon_3d_count, pixels_at = headers_at + s_icon_3d_count * sizeof header;
  resource_load_byte_range(s_icon_3d_file, headers_at + icon * sizeof header, (uint8_t *)&header, sizeof header);
  draw_icon_pixels(s_icon_3d_file, pixels_at + header.pixels_at, header, x, y, tint);
}

void gfx_icon(int icon, int x, int y) {
  int icon_3d = g_icon_hook ? g_icon_hook(icon, x, y, 0) : -1;
  if (icon_3d >= 0)
    draw_3d_icon(icon_3d, x, y, 0);
  else
    draw_plain_icon(icon, x, y, 0);
}

void gfx_icon_tinted(int icon, int x, int y, uint8_t tint) {
  bool is_outline = g_gfx_force >= 0;
  int icon_3d = g_icon_hook ? g_icon_hook(icon, x, y, is_outline ? 0 : tint) : -1;
  if (icon_3d < 0)
    draw_plain_icon(icon, x, y, tint);
  else
    draw_3d_icon(icon_3d, x, y, is_outline ? tint : 0);  // the hook only picks one that has the tint's colour already
}

// ----

void gfx_init(void) {
  load_fonts();
  load_icons();
}

void gfx_deinit(void) {
  for (int i = 0; i < FONT_COUNT; i++) free(s_fonts[i].letters);
  free(s_picture);
}
