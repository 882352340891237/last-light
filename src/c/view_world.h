#pragma once

// The world time screen: a map with a city for every time zone in use, one of them picked, and its time.

void draw_world_view(void);
void world_go_home(void);  // to your own time zone
void world_go_to_utc(void);
void world_step(int direction);  // 1 to the next time zone east, -1 west
