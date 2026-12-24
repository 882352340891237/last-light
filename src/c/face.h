#pragma once
#include <pebble.h>
#include "astro.h"
#include "gen_layout.h"
#include "row_parts.h"

// Where everything on the face goes, and the map.

#define BIG_MAP_HEIGHT (SCREEN_HEIGHT - BOX_H - 3 * ROW_H)  // what the time box and three rows leave

// From the last draw_face(), for taps and for what's placed relative to the map or the time box.
extern int g_map_block_y, g_time_box_y;
extern AstroState g_astro;  // the sun and moon at the last refresh_map()

void draw_face(void);
void apply_map_settings(void);
void refresh_map(bool force);  // works out day and night again, at most every 5 minutes unless forced
int big_map_shown(void);       // BIG_MAP_: the setting, as far as the kind of map allows it
int map_block_height(void);
int row_kind_at(int y);        // the ROW_ drawn there by the last draw_face(), -1 for none
