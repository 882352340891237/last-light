#pragma once
#include <pebble.h>

// Fonts in fonts.bin
enum { FONT_ROW = 0, FONT_SMALL = 1, FONT_DATE = 2, FONT_TIME = 3, FONT_LCD = 4, NUM_FONTS = 5 };

void gfx_init(void);
void gfx_deinit(void);

// Framebuffer drawing. Call gfx_begin() with the captured framebuffer, gfx_end() before releasing it.
void gfx_begin(GBitmap *fb);
void gfx_end(void);

// Pen positions are in quarter pixels. y is the top of the capital letters.
int gfx_text(int font, int x_q, int cap_y, const char *s, uint8_t colour);
int gfx_text_width_q(int font, const char *s);
// Width in pixels of the ink of s, and the ink's right edge relative to the pen start.
int gfx_text_ink_right(int font, const char *s);
int gfx_text_ink_left(int font, const char *s);
int gfx_glyph_h(int font, char c);

void gfx_icon(int id, int x, int y);
void gfx_icon_tinted(int id, int x, int y, uint8_t tint);   // every visible pixel drawn in tint
// Optional: swaps an icon for another (the 3D style). tint 0 = untinted; returns -1 to keep the icon.
extern int (*g_icon_hook)(int id, int x, int y, uint8_t tint);
int gfx_icon_w(int id);
int gfx_icon_h(int id);

extern int g_gfx_force;   // >= 0: every pixel drawn takes this colour (for outlines)
void gfx_pixel(int x, int y, uint8_t c);
uint8_t gfx_get(int x, int y);
void gfx_hline(int x0, int x1, int y, uint8_t c);
void gfx_vline(int x, int y0, int y1, uint8_t c);
void gfx_fill(int x0, int y0, int x1, int y1, uint8_t c);
void gfx_line(int x0, int y0, int x1, int y1, uint8_t c);
uint8_t gfx_blend(uint8_t bg, uint8_t fg, int a);   // a = 0..3

// Clip rectangle for all drawing (inclusive).
void gfx_clip(int x0, int y0, int x1, int y1);
void gfx_noclip(void);

#define C_BLACK 0xC0
#define C_WHITE 0xFF
#define C_LGREY 0xEA
#define C_DGREY 0xD5
#define C_RED   0xF5   // (255,85,85)
#define C_GREEN 0xDD   // (85,255,85)
#define C_YELLOW 0xFC
#define C_ORANGE 0xF8
#define C_LYELLOW 0xFE   // (255,255,170)
