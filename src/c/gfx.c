// Drawing straight into the 8-bit frame buffer (one byte per pixel, 0b11RRGGBB).
// Pebble's own text renders custom fonts in 1 bit, so the face draws its own anti-aliased glyphs
// and icons here. All calls must sit between gfx_begin() and gfx_end(); everything clips to gfx_clip().
#include "gfx.h"
#include "gen_layout.h"

// ---------------------------------------------------------------- resources
// fonts.bin, made by tools/gen_assets.py: for each font a u8 glyph count, then Glyph records, then
// 2-bit-per-pixel coverage bitmaps (4 levels, so text edges are anti-aliased against whatever is
// underneath). adv_q is the advance in quarter pixels; x0/y0 place the bitmap relative to the pen
// and the top of the capitals; off is the byte offset of the bitmap in the font's data.
typedef struct __attribute__((packed)) {
  uint8_t code, adv_q;
  int8_t x0, y0;
  uint8_t w, h;
  uint16_t off;
} Glyph;

typedef struct {
  uint8_t n;
  const Glyph *glyphs;  // in memory
  uint32_t data;  // byte offset of the bitmaps in the fonts resource (they stay in flash)
} Font;

// icons.bin: a table of IconHdr, then pixels as Pebble 8-bit colours (ARGB2222, alpha 0 = transparent).
typedef struct __attribute__((packed)) {
  uint8_t w, h;
  uint16_t off;
} IconHdr;

static uint8_t *s_font_blob;  // every font's glyph table, back to back
static ResHandle s_font_res;
static uint8_t *s_gbuf;  // one glyph's bitmap, read from flash when drawn
static int s_gbuf_n;
static Font s_fonts[NUM_FONTS];
// Flat icons stay in flash too (17 KB, too much for the heap): only their small header table is in memory.
static ResHandle s_ic_res;
static uint8_t s_ic_n;
static IconHdr s_icons[48];

// 3D icons stay in flash: only their headers are in memory, and each is read when drawn.
static ResHandle s_ic3_res;
static uint16_t s_ic3_n;  // 3D icons: count; each header and its pixels are read from flash per draw
void gfx_init(void) {
  // Only the glyph tables (about 2 KB) are kept in memory: the bitmaps (12 KB) are read from flash per
  // glyph, because the app version had too little heap left for all of them.
  s_font_res = resource_get_handle(RESOURCE_ID_FONTS);
  uint8_t hd[1 + 2 * NUM_FONTS];
  resource_load_byte_range(s_font_res, 0, hd, sizeof hd);
  int nf = hd[0] < NUM_FONTS ? hd[0] : NUM_FONTS;
  uint16_t off[NUM_FONTS];
  uint8_t cnt[NUM_FONTS];
  int total = 0;
  for (int i = 0; i < nf; i++) {
    off[i] = hd[1 + 2 * i] | (hd[2 + 2 * i] << 8);
    resource_load_byte_range(s_font_res, off[i], &cnt[i], 1);
    total += cnt[i] * sizeof(Glyph);
  }
  s_font_blob = malloc(total);
  uint8_t *q = s_font_blob;
  for (int i = 0; s_font_blob && i < nf; i++) {
    resource_load_byte_range(s_font_res, off[i] + 1, q, cnt[i] * sizeof(Glyph));
    s_fonts[i].n = cnt[i];
    s_fonts[i].glyphs = (const Glyph *)q;
    s_fonts[i].data = off[i] + 1 + cnt[i] * sizeof(Glyph);
    for (int j = 0; j < cnt[i]; j++) {
      const Glyph *g = &s_fonts[i].glyphs[j];
      int n = ((g->w + 3) >> 2) * g->h;
      if (n > s_gbuf_n) s_gbuf_n = n;
    }
    q += cnt[i] * sizeof(Glyph);
  }
  s_gbuf = malloc(s_gbuf_n);
  s_ic_res = resource_get_handle(RESOURCE_ID_ICONS);
  resource_load_byte_range(s_ic_res, 0, &s_ic_n, 1);
  if (s_ic_n > 48) s_ic_n = 48;
  resource_load_byte_range(s_ic_res, 1, (uint8_t *)s_icons, s_ic_n * sizeof(IconHdr));
  s_ic3_res = resource_get_handle(RESOURCE_ID_ICONS3D);
  uint8_t n[2] = {0, 0};
  resource_load_byte_range(s_ic3_res, 0, n, 2);
  s_ic3_n = n[0] | n[1] << 8;
}

void gfx_deinit(void) {
  free(s_font_blob);
  free(s_gbuf);
}

// ---------------------------------------------------------------- framebuffer
static uint8_t *s_px;  // top left pixel of the frame buffer; NULL outside gfx_begin()/gfx_end()
static int s_stride;
#define SCREEN_W 200
#define SCREEN_H 228
static int s_cx0, s_cy0, s_cx1, s_cy1;

// Kept inside the screen, so px_ptr() only has to check the clip rectangle.
void gfx_clip(int x0, int y0, int x1, int y1) {
  s_cx0 = x0 < 0 ? 0 : x0;
  s_cy0 = y0 < 0 ? 0 : y0;
  s_cx1 = x1 > SCREEN_W - 1 ? SCREEN_W - 1 : x1;
  s_cy1 = y1 > SCREEN_H - 1 ? SCREEN_H - 1 : y1;
}
void gfx_noclip(void) { gfx_clip(0, 0, SCREEN_W - 1, SCREEN_H - 1); }

// Looks the rows up once per frame rather than once per pixel: the screen is a plain rectangle.
void gfx_begin(GBitmap *fb) {
  s_px = gbitmap_get_data_row_info(fb, 0).data;
  s_stride = gbitmap_get_data_row_info(fb, 1).data - s_px;
  gfx_noclip();
}
void gfx_end(void) { s_px = NULL; }

static inline uint8_t *px_ptr(int x, int y) {
  if (!s_px || x < s_cx0 || x > s_cx1 || y < s_cy0 || y > s_cy1) return NULL;
  return s_px + y * s_stride + x;
}

int g_gfx_force = -1;  // when 0..255, everything drawn uses this one colour (outlines behind text)
void gfx_pixel(int x, int y, uint8_t c) {
  uint8_t *p = px_ptr(x, y);
  if (p) *p = g_gfx_force >= 0 ? (uint8_t)g_gfx_force : c;
}

uint8_t gfx_get(int x, int y) {
  uint8_t *p = px_ptr(x, y);
  return p ? *p : BLACK;
}

void gfx_hline(int x0, int x1, int y, uint8_t c) {
  for (int x = x0; x <= x1; x++) gfx_pixel(x, y, c);
}
void gfx_vline(int x, int y0, int y1, uint8_t c) {
  for (int y = y0; y <= y1; y++) gfx_pixel(x, y, c);
}
void gfx_fill(int x0, int y0, int x1, int y1, uint8_t c) {
  for (int y = y0; y <= y1; y++) gfx_hline(x0, x1, y, c);
}

void gfx_line(int x0, int y0, int x1, int y1, uint8_t c) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
  for (;;) {
    gfx_pixel(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * e;
    if (e2 >= dy) {
      e += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      e += dx;
      y0 += sy;
    }
  }
}

// Mix two Pebble colours (0b11RRGGBB) channel by channel: a = 0 gives bg, 3 gives fg.
uint8_t gfx_blend(uint8_t bg, uint8_t fg, int a) {
  if (a <= 0) return bg;
  if (a >= 3) return fg;
  uint8_t out = 0xC0;
  for (int sh = 0; sh < 6; sh += 2) {
    int b = (bg >> sh) & 3, f = (fg >> sh) & 3;
    int v = (b * (3 - a) + f * a + 1) / 3;
    out |= v << sh;
  }
  return out;
}

// ---------------------------------------------------------------- text
static const Glyph *find_glyph(const Font *f, uint8_t code) {
  for (int i = 0; i < f->n; i++)
    if (f->glyphs[i].code == code) return &f->glyphs[i];
  return NULL;
}

// Next Latin-1 code from UTF-8 (handles the degree sign and other 2-byte sequences).
static uint8_t next_code(const char **s) {
  const uint8_t *p = (const uint8_t *)*s;
  if (p[0] < 0x80) {
    (*s)++;
    return p[0];
  }
  if ((p[0] & 0xE0) == 0xC0 && p[1]) {
    *s += 2;
    return (uint8_t)(((p[0] & 0x1F) << 6) | (p[1] & 0x3F));
  }
  (*s)++;
  return '?';
}

int gfx_text_width_q(int font, const char *s) {
  const Font *f = &s_fonts[font];
  int w = 0;
  while (*s) {
    const Glyph *g = find_glyph(f, next_code(&s));
    if (g) w += g->adv_q;
  }
  return w;
}

int gfx_text_ink_right(int font, const char *s) {
  const Font *f = &s_fonts[font];
  int pen = 0, right = 0;
  while (*s) {
    const Glyph *g = find_glyph(f, next_code(&s));
    if (!g) continue;
    if (g->w) right = ((pen + 2) >> 2) + g->x0 + g->w;
    pen += g->adv_q;
  }
  return right;
}

int gfx_text(int font, int x_q, int cap_y, const char *s, uint8_t colour) {
  const Font *f = &s_fonts[font];
  int pen = x_q;
  while (*s) {
    const Glyph *g = find_glyph(f, next_code(&s));
    if (!g) continue;
    if (g->w) {
      int gx = ((pen + 2) >> 2) + g->x0, gy = cap_y + g->y0;
      int rb = (g->w + 3) >> 2;
      if (!s_gbuf) break;
      const uint8_t *d = s_gbuf;
      resource_load_byte_range(s_font_res, f->data + g->off, s_gbuf, rb * g->h);
      for (int y = 0; y < g->h; y++) {
        for (int x = 0; x < g->w; x++) {
          int a = (d[y * rb + (x >> 2)] >> (6 - 2 * (x & 3))) & 3;
          if (!a) continue;
          uint8_t *p = px_ptr(gx + x, gy + y);
          if (p) *p = g_gfx_force >= 0 ? (a >= 2 ? (uint8_t)g_gfx_force : *p) : gfx_blend(*p, colour, a);
        }
      }
    }
    pen += g->adv_q;
  }
  return pen;
}

// ---------------------------------------------------------------- icons
int gfx_icon_w(int id) { return id >= 0 && id < s_ic_n ? s_icons[id].w : 0; }
int gfx_icon_h(int id) { return id >= 0 && id < s_ic_n ? s_icons[id].h : 0; }

static void icon_draw(int id, int x, int y, bool tuple_int, uint8_t t) {
  if (id < 0 || id >= s_ic_n) return;
  const IconHdr *ic = &s_icons[id];
  uint32_t base = 1 + s_ic_n * sizeof(IconHdr) + ic->off;
  uint8_t d[256];  // one row at a time
  for (int j = 0; j < ic->h; j++) {
    resource_load_byte_range(s_ic_res, base + j * ic->w, d, ic->w);
    for (int i = 0; i < ic->w; i++) {
      uint8_t c = d[i];
      if (!(c & 0xC0)) continue;
      gfx_pixel(x + i, y + j, tuple_int ? t : c);
    }
  }
}

static bool icon3_draw(int v, int x, int y, bool tuple_int, uint8_t t) {
  if (v < 0 || v >= s_ic3_n) return false;
  IconHdr hd;
  if (resource_load_byte_range(s_ic3_res, 2 + v * sizeof(IconHdr), (uint8_t *)&hd, sizeof hd) != sizeof hd)
    return false;
  const IconHdr *ic = &hd;
  uint8_t px[256];
  int n = ic->w * ic->h;
  if (n > (int)sizeof px) return false;
  resource_load_byte_range(s_ic3_res, 2 + s_ic3_n * sizeof(IconHdr) + ic->off, px, n);
  for (int j = 0; j < ic->h; j++)
    for (int i = 0; i < ic->w; i++) {
      uint8_t c = px[j * ic->w + i];
      if (c & 0xC0) gfx_pixel(x + i, y + j, tuple_int ? t : c);
    }
  return true;
}
int (*g_icon_hook)(int id, int x, int y, uint8_t tuple_int);
void gfx_icon(int id, int x, int y) {
  int v = g_icon_hook ? g_icon_hook(id, x, y, 0) : -1;
  if (!icon3_draw(v, x, y, false, 0)) icon_draw(id, x, y, false, 0);
}
void gfx_icon_tinted(int id, int x, int y, uint8_t tuple_int) {
  int v =
      g_icon_hook ? g_icon_hook(id, x, y, g_gfx_force >= 0 ? 0 : tuple_int) : -1;  // outlines follow the shaded shape
  if (v >= 0 && g_gfx_force < 0) {
    if (icon3_draw(v, x, y, false, 0)) return;
  }  // a tint the shaded icon already has (blue umbrella)
  else if (icon3_draw(v, x, y, true, tuple_int))
    return;
  icon_draw(id, x, y, true, tuple_int);
}

int gfx_text_ink_left(int font, const char *s) {  // first inked column, px from the pen start
  const Font *f = &s_fonts[font];
  int pen = 0;
  while (*s) {
    const Glyph *g = find_glyph(f, next_code(&s));
    if (!g) continue;
    if (g->w) return ((pen + 2) >> 2) + g->x0;
    pen += g->adv_q;
  }
  return 0;
}

int gfx_glyph_h(int font, char c) {
  const Glyph *g = find_glyph(&s_fonts[font], (uint8_t)c);
  return g ? g->h : 0;
}
