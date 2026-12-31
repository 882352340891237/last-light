#pragma once
#include <pebble.h>

// Drawing straight into the frame buffer, one byte for each pixel. Pebble's own drawing has no smooth edges for custom
// fonts and can't place text to a quarter pixel.

void gfx_init(void);
void gfx_deinit(void);
// All drawing goes between these two.
void gfx_begin(GBitmap *frame_buffer);
void gfx_end(void);

// Colours are bytes of 0b11RRGGBB: two bits each of red, green and blue, as in the frame buffer. The rest have Pebble's
// names, GColorPictonBlueARGB8 for one.
#define BLACK 0xC0
#define WHITE 0xFF
#define LIGHT_GREY 0xEA
#define DARK_GREY 0xD5
#define RED 0xF5
#define GREEN 0xDD
#define DARK_GREEN 0xC8
#define YELLOW 0xFC
#define PALE_YELLOW 0xFE
#define ORANGE 0xF8
#define LIGHT_BLUE 0xDB
#define RAIN_BLUE 0xC7
#define DARK_BLUE 0xC1

// Shapes. The ends of a range are drawn too, and one with its end before its start is empty.
void gfx_pixel(int x, int y, uint8_t colour);
uint8_t gfx_get(int x, int y);
void gfx_hline(int x0, int x1, int y, uint8_t colour);
void gfx_vline(int x, int y0, int y1, uint8_t colour);
void gfx_fill(int x0, int y0, int x1, int y1, uint8_t colour);
void gfx_line(int x0, int y0, int x1, int y1, uint8_t colour);
uint8_t gfx_blend(uint8_t under, uint8_t over, int thirds);  // 0 is all under, 3 all over
void gfx_clip(int x0, int y0, int x1, int y1);               // nothing outside is drawn until gfx_noclip()
void gfx_noclip(void);

// Text. Names ending in _q are in quarter pixels, and y is the top of the capital letters.
enum {  // as in fonts.bin
  FONT_ROW,
  FONT_SMALL,
  FONT_DATE,
  FONT_TIME,
  FONT_LCD,
  FONT_TIME_48,
  FONT_TIME_35,
  FONT_SECONDS_22,
  FONT_SECONDS_30,
  FONT_COUNT
};
void gfx_text(int font, int x_q, int y, const char *text, uint8_t colour);
int gfx_text_width_q(int font, const char *text);
// The first and last pixels that are really drawn, from where the text starts.
int gfx_text_ink_left(int font, const char *text);
int gfx_text_ink_right(int font, const char *text);
int gfx_letter_height(int font, char letter);
int gfx_letter_bottom(int font, char letter);  // from y to under its last row

// Icons, by their IC_ numbers in gen_layout.h.
void gfx_icon(int icon, int x, int y);
void gfx_icon_tinted(int icon, int x, int y, uint8_t tint);  // all of it in this colour
int gfx_icon_w(int icon);
int gfx_icon_h(int icon);
// Picks a drawing from icons3d.bin to use for an icon at this place, or -1 for the plain one. tint is 0 without one.
extern int (*g_icon_hook)(int icon, int x, int y, uint8_t tint);

// A colour that all drawing takes instead of its own, for outlines behind text; -1 for none.
extern int g_gfx_force;
