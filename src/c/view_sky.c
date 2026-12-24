// The sky screen: solar time, the next season, the moon and fishing times.
#include "view_sky.h"
#include <pebble.h>
#include "build_mode.h"
#include "gfx.h"
#include "phone_data.h"
#include "row_parts.h"
#include "sky.h"
#include "time_format.h"
#include "views.h"

static void draw_two_times(int *y, const char *label, const time_t times[2]) {
  char first[10], second[10], text[24];
  format_time_tight(first, sizeof first, times[0]);
  format_time_tight(second, sizeof second, times[1]);
  snprintf(text, sizeof text, "%s %s", first, second);
  draw_list_line(y, label, text, LIGHT_GREY, WHITE);
}

void draw_sky_view(void) {
  draw_view_title("SKY");
  const SkyEvents *sky = sky_events();
  int y = 26;
  char text[24];

  format_time(text, sizeof text, g_place.known ? sky->solar_noon : 0);
  draw_list_line(&y, "Solar noon", text, LIGHT_GREY, WHITE);
  if (g_place.known) {
    format_minute_of_day(text, sizeof text, sky->solar_minute_of_day);
    strcat(text, am_pm(sky->solar_minute_of_day / 60, false));
  } else {
    strcpy(text, "--:--");
  }
  draw_list_line(&y, "Solar time", text, LIGHT_GREY, WHITE);
  format_equation_of_time(text, sizeof text, sky->equation_of_time_seconds);
  draw_list_line(&y, "Sun vs clock", text, LIGHT_GREY, WHITE);
  format_date(text, sizeof text, sky->season_at);
  draw_list_line(&y, is_solstice(sky->season) ? "Solstice" : "Equinox", text, LIGHT_GREY, WHITE);
  draw_list_line(&y, "Sun sign", sky->sun_sign, LIGHT_GREY, WHITE);

  draw_list_divider(&y);
  snprintf(text, sizeof text, "%d.%d days", sky->moon_age_days_x10 / 10, sky->moon_age_days_x10 % 10);
  draw_list_line(&y, "Moon age", text, LIGHT_GREY, WHITE);
  format_date(text, sizeof text, sky->new_moon);
  draw_list_line(&y, "New moon", text, LIGHT_GREY, WHITE);
  format_date(text, sizeof text, sky->is_supermoon ? sky->full_moon : sky->perigee);
  draw_list_line(
      &y, sky->is_supermoon ? "Supermoon" : "Perigee", text, sky->is_supermoon ? YELLOW : LIGHT_GREY, WHITE);

  draw_list_divider(&y);
  draw_two_times(&y, "Major", sky->major);
  draw_two_times(&y, "Minor", sky->minor);
  // on the face there's no touch: a flick setting opens the map there
  if (LL_APP) draw_centred_text(FONT_SMALL, SCREEN_WIDTH / 2, 216, "Tap for the sky map", LIGHT_GREY);
}
