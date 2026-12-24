// The one layer everything is drawn on.
#include "screen.h"
#include "compass.h"
#include "face.h"
#include "gfx.h"
#include "row_parts.h"
#include "settings.h"
#include "views.h"

static Layer *s_layer;

static void draw(Layer *layer, GContext *context) {
  // Everything goes straight into the frame buffer: Pebble's own drawing can't place text to a quarter pixel or read
  // back what's under it.
  GBitmap *frame_buffer = graphics_capture_frame_buffer(context);
  if (!frame_buffer) return;
  gfx_begin(frame_buffer);
  gfx_fill(0, 0, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1, BLACK);
  if (g_view != VIEW_NONE) {
    draw_view();
  } else {
    draw_face();
    if (g_compass_on) draw_small_compass();
  }
  gfx_end();
  graphics_release_frame_buffer(context, frame_buffer);
}

void screen_create(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, draw);
  layer_add_child(root, s_layer);
}

void screen_destroy(void) {
  layer_destroy(s_layer);
  s_layer = NULL;
}

void screen_redraw(void) {
  if (s_layer) layer_mark_dirty(s_layer);
}
