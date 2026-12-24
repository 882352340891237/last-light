#pragma once
#include <pebble.h>

// The heading, held steady, and the small compass over the corner of the map.

typedef enum {
  HEADING_NONE,        // nothing yet, or the compass isn't available
  HEADING_UNRELIABLE,  // it needs calibrating
  HEADING_LEARNING,    // good enough to use, and still getting better
  HEADING_GOOD
} HeadingState;

HeadingState heading_state(void);
bool compass_has_heading(void);  // learning or good
// Degrees clockwise from true north, or from magnetic north until the phone has sent a place. 0 without a heading.
int compass_heading(void);
int unreliable_heading(void);  // the same, but whatever the state

extern bool g_compass_on;  // the small one is showing
void open_small_compass(void);
void close_small_compass(void);
void small_compass_stay_open(void);
void draw_small_compass(void);

// For a full-screen view that follows the compass. It takes the place of the small one.
void compass_start(void);
void compass_stop(void);
