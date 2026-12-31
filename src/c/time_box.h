#pragma once
#include <pebble.h>

// The big time with the date under it, and the colours you can give this box and the rest of the face.

// Everything on the face is drawn white on black, and this box black on white. Then the greys are replaced: that
// keeps the drawing code, and the smooth edges of text, the same whatever the colours are.

void draw_time_box(int y);                             // the local time, in the size picked
void draw_time_box_for(int y, const struct tm *when);  // another place's, always BOX_H high and without seconds
int time_box_height(void);                             // the local time's, with a line above and below
void recolour_time_box(int y, int height);
void redraw_seconds(int box_y);  // over a face that's already drawn: only these few pixels change each second
void recolour_face(GRect map);  // the rows and the top left, leaving the map and the time box alone

// The ends of the date line, inside the box.
#define BOX_TEXT_LEFT 4
#define BOX_TEXT_RIGHT 195
