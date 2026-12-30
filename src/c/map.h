#pragma once
#include <pebble.h>
#include "astro.h"

// The world map with day and night on it. map_update() works out a colour for each pixel of the small map, which takes
// a while, and map_draw() then draws that at any size, with the sun, the moon and places on top.

typedef struct {
  uint8_t projection;     // MAP_FLAT or MAP_ROBINSON
  uint8_t style;          // MAP_STYLE_
  uint8_t border;         // 0 none, 1 white, 2 grey
  uint8_t rounded;        // cuts the corners
  uint8_t small_corners;  // by a single pixel
  uint8_t relief;         // 0 off, 1 height colours, 2 height colours and hills lit by the sun
  uint8_t snow;
  uint8_t seasons;        // sea ice, dry grass and autumn leaves
  uint8_t twilight_line;  // on or off
  uint8_t night;          // how dark, 0 to 5
  uint8_t clouds;
  uint8_t cloud_style;
  uint8_t cross;  // CROSS_
  bool has_antarctica;  // works out the rows below the flat map's 60 south too
} MapOptions;

void map_set_options(const MapOptions *options);
bool map_receive_clouds(DictionaryIterator *message);  // true when there were any
void map_update(time_t now, const AstroState *astro);

typedef struct { int16_t latitude_e2, longitude_e2; } MapDot;

typedef struct {
  GRect frame;                // where on the screen
  int first_column, columns;  // the part of the small map to show; 0 columns for all of it
  int usual_height;           // of the MAP_H rows in the frame, when Antarctica goes on below them; 0 for all of it
  const AstroState *astro;
  bool has_cross;  // drawn at this place
  double latitude, longitude;
  const MapDot *dots;
  int dot_count;
} MapPicture;

void map_draw(const MapPicture *picture);
// The middle of the last sun drawn, which also lights the 3D icons. g_sun_x is SUN_NOT_SHOWN when there's none.
extern int g_sun_x, g_sun_y;
#define SUN_NOT_SHOWN (-1000)

int map_equator_width(int *first_column);  // without the black either side of the Robinson map
