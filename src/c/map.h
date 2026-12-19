#pragma once

extern int g_map_y;
#include <pebble.h>
#include "astro.h"

typedef struct {
  uint8_t proj;      // 0 flat, 1 Robinson
  uint8_t style;     // 0 colour, 1 no colour
  uint8_t border;    // 0 none, 1 white, 2 grey
  uint8_t rounded;   // rounded map corners
  uint8_t relief;    // 0 off, 1 height tint only, 2 tint + sun hillshade
  uint8_t snow;      // seasonal snow on/off
  uint8_t line;      // solid line through the middle of twilight (sun 9 degrees below the horizon)
} MapOptions;

void map_init(void);
void map_deinit(void);
void map_set_options(const MapOptions *o);
// Recompute the day/night, snow and relief layer. Cheap enough to run every few minutes.
void map_update(time_t now, const AstroState *a);
// Draw into the framebuffer (between gfx_begin and gfx_end).
void map_draw(const AstroState *a, bool have_loc, double lat, double lon);
