#pragma once
#include <pebble.h>

// Opening, closing and moving between the full-screen views, and the two things that open over the face: three weeks
// in place of the rows, and the small compass. All of them close by themselves after a time from the settings.

extern uint8_t g_view;  // the open full-screen view, or VIEW_NONE
extern bool g_weeks_shown;

void open_view(int view);        // any VIEW_ number; VIEW_NEXT past the last view goes back to the face
void open_previous_view(void);   // back to the face from the first one
void open_start_view(int view);  // this one stays open until you close it
void close_view(void);           // the full-screen one only
void close_everything(void);
bool anything_is_open(void);
void keep_view_open(void);  // starts its time again, and redraws it
bool view_was_just_used(void);  // opened or touched within the time a view stays open

void draw_view(void);
// The top line of a view: its title, the time, and a mark for each view with this one's lit.
void draw_view_title(const char *title);
