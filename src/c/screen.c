// The one layer everything is drawn on.
#include "screen.h"
#include "compass.h"
#include "face.h"
#include "gfx.h"
#include "row_parts.h"
#include "seconds.h"
#include "settings.h"
#include "time_box.h"
#include "views.h"

static Layer *s_layer;
static bool s_is_waiting, s_only_seconds;  // to be drawn, and nothing but the seconds

static void draw(Layer *layer, GContext *context) {
  // Everything goes straight into the frame buffer: Pebble's own drawing can't place text to a quarter pixel or read
  // back what's under it.
  GBitmap *frame_buffer = graphics_capture_frame_buffer(context);
  if (!frame_buffer) return;
  gfx_begin(frame_buffer);
  bool only_seconds = s_only_seconds && g_view == VIEW_NONE && !g_compass_on && seconds_are_shown();
  s_is_waiting = s_only_seconds = false;
  if (only_seconds) {
    redraw_seconds(g_time_box_y);
    gfx_end();
    graphics_release_frame_buffer(context, frame_buffer);
    return;
  }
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
  s_only_seconds = false;
  s_is_waiting = true;
  if (s_layer) layer_mark_dirty(s_layer);
}

void screen_redraw_seconds(void) {
  if (s_is_waiting) return;  // everything will be drawn anyway
  s_only_seconds = true;
  if (s_layer) layer_mark_dirty(s_layer);
}
