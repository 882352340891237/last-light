#pragma once

extern int g_map_y;
#include <pebble.h>
#include "astro.h"

typedef struct {
  uint8_t proj;      // 0 flat, 1 Robinson
  uint8_t style;     // 0 colour, 1 no colour, 2 atlas (greens, sea depth, deserts, city lights)
  uint8_t border;    // 0 none, 1 white, 2 grey
  uint8_t rounded;   // rounded map corners
  uint8_t sun3d;           // the sun marker as a lit ball (3D icon style)
  uint8_t small_corners;   // 1: cut just the corner pixel (matches the pop-ups' small corners)
  uint8_t relief;    // 0 off, 1 height tint only, 2 tint + sun hillshade
  uint8_t snow;      // seasonal snow on/off
  uint8_t line;      // solid line through the middle of twilight (sun 9 degrees below the horizon)
  uint8_t dark;      // night darkness A-D (0-3)
  uint8_t clouds;    // draw the cloud grid from the phone
  uint8_t cross;     // your location: 0 none, 1 crosshair (on Robinson the up-down line follows the meridian), 2 straight up-down line
} MapOptions;

// Where the sun marker was last drawn on screen (its centre); g_sun_sx is -1000 when it wasn't.
extern int g_sun_sx, g_sun_sy;
void map_init(void);
void map_deinit(void);
void map_set_options(const MapOptions *o);
// Recompute the day/night, snow and relief layer. Cheap enough to run every few minutes.
void map_update(time_t now, const AstroState *a);
// Draw into the framebuffer (between gfx_begin and gfx_end).
void map_draw(const AstroState *a, bool have_loc, double lat, double lon);
// Draw the map scaled into another rectangle (big map view), with the sun, moon and an optional marker.
void map_draw_scaled(int x0, int y0, int w, int h, const AstroState *a, bool mark, double lat, double lon);
void map_draw_scaled_crop(int x0, int y0, int w, int h, int sx0, int sw, const AstroState *a, bool mark, double lat, double lon);
void map_zone_lines(int x0, int y0, int w, int h, double lon_w, double lon_e, uint8_t col);   // dashed time zone edges on the scaled full map
int map_row_span(int y, int *x0);   // Robinson: first inside column and width of a row of the small map
// Extra places dotted on the next map_draw_scaled (lat_e2, lon_e2 pairs); the caller clears it afterwards.
extern const int16_t *g_map_pts;
extern int g_map_npts;
// Cloud cover grid from the phone: 36 x 14 cells of 10 degrees, centres at lon -175..175, lat 75..-55; 0-255.
#define CLOUD_W 36
#define CLOUD_H 14
void map_set_clouds(const uint8_t *grid, int n);
void map_clear_clouds(void);
