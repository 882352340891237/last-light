#pragma once
#include <pebble.h>

// Single readings, for your own rows, the date row and the pop-ups over the map.

typedef enum { ITEM_LOOK_ICON, ITEM_LOOK_LABEL, ITEM_LOOK_WATCH_BATTERY, ITEM_LOOK_PHONE_BATTERY, ITEM_LOOK_TEXT } ItemLook;

// How an item looks right now: what's before the text, if anything, and the text ("" for an icon alone).
typedef struct {
  ItemLook look;
  int8_t icon;
  uint8_t icon_tint;  // 0 for its own colours
  uint8_t text_colour;  // 0 for the usual one
  const char *label;
  char text[12];
} ItemContent;

// id is one of the ITEM_ numbers. False when it has nothing to show at all, such as Bluetooth without a connection.
bool item_content(int id, ItemContent *content);
// The same, a little shorter where a pop-up has less room.
bool item_content_for_popup(int id, ItemContent *content);
int item_width(const ItemContent *content);
// The width it's given in a pop-up, wide enough for most values, so that it doesn't move when a number grows.
int item_reserved_width(int id, const ItemContent *content);

// ink is WHITE, or BLACK on a light background, where icons are drawn in black too.
void draw_item(const ItemContent *content, int x, int y, uint8_t ink);
void draw_items(const uint8_t *ids, int count, int y);  // across the screen; the last ones go when it's full. Up to 4
