// Events in the sky, worked out on the watch.
#include "sky.h"
#include "astro.h"
#include "dates.h"
#include "face.h"
#include "phone_data.h"

#define REFRESH_SECONDS 600
#define QUARTER_HOUR (15 * SECONDS_PER_MINUTE)
#define SUPERMOON_KM 362000  // the usual limit

// The moon looks this many degrees lower than its middle really is: it's near enough for that to matter more than its
// own width and the air bending its light.
#define MOONRISE_ALTITUDE 0.13

static SkyEvents s_events;
static time_t s_worked_out_at;

bool is_solstice(int season) { return season == JUNE_SOLSTICE || season == DECEMBER_SOLSTICE; }

void altitude_and_azimuth(double under_latitude, double under_longitude, double *altitude, double *azimuth) {
  double latitude = place_latitude(), hour_angle = place_longitude() - under_longitude;
  double sin_lat = sin_degrees(latitude), cos_lat = cos_degrees(latitude);
  double sin_dec = sin_degrees(under_latitude), cos_dec = cos_degrees(under_latitude), cos_hour = cos_degrees(hour_angle);
  *altitude = asin_degrees(sin_lat * sin_dec + cos_lat * cos_dec * cos_hour);
  *azimuth = wrap_360(atan2_degrees(-cos_dec * sin_degrees(hour_angle), cos_lat * sin_dec - sin_lat * cos_dec * cos_hour));
}

static double moon_altitude(const AstroState *state) {  // above where it rises and sets
  double altitude, azimuth;
  altitude_and_azimuth(state->moon_latitude, state->moon_longitude, &altitude, &azimuth);
  return altitude - MOONRISE_ALTITUDE;
}

static double moon_altitude_at(time_t when) {
  AstroState state;
  astro_compute(when, &state);
  return moon_altitude(&state);
}

void moon_rise_and_set(time_t from, int quarters, bool only_first, time_t *rise, time_t *set) {
  *rise = *set = 0;
  double before = moon_altitude_at(from);
  for (int i = 1; i <= quarters; i++) {
    time_t end = from + i * QUARTER_HOUR;
    double after = moon_altitude_at(end);
    if ((before < 0) != (after < 0)) {
      time_t *event = after >= 0 ? rise : set;
      if (!*event) *event = end - (time_t)(QUARTER_HOUR * after / (after - before));
      if (only_first) return;
    }
    before = after;
  }
}

time_t next_moon_phase(time_t from, double elongation) {
  AstroState state;
  astro_compute(from, &state);
  double before = wrap_180(state.moon_elongation - elongation);
  time_t start = from;
  // find the day, then the hour in it
  for (int step = SECONDS_PER_DAY, steps_left = 32;; step = SECONDS_PER_HOUR, steps_left = 24) {
    double after = before;
    for (; steps_left > 0; steps_left--) {
      astro_compute(start + step, &state);
      after = wrap_180(state.moon_elongation - elongation);
      if (before < 0 && after >= 0 && after < 90) break;  // not the jump from 180 to -180
      before = after;
      start += step;
    }
    if (!steps_left) return 0;
    if (step == SECONDS_PER_HOUR) return start + (time_t)(SECONDS_PER_HOUR * -before / (after - before));
  }
}

static time_t next_perigee(time_t from) {  // to six hours
  enum { STEP = 6 * SECONDS_PER_HOUR, STEPS = 32 * 4 };
  double before = astro_moon_km(from), distance = astro_moon_km(from + STEP);
  for (int i = 2; i <= STEPS; i++) {
    double after = astro_moon_km(from + i * STEP);
    if (distance < before && distance <= after) return from + (i - 1) * STEP;
    before = distance;
    distance = after;
  }
  return 0;
}

static const char *sun_sign_on(const struct tm *date) {
  static const char *const SIGNS[] = {"Capricorn", "Aquarius", "Pisces", "Aries", "Taurus",  "Gemini",
                                      "Cancer",    "Leo",      "Virgo",  "Libra", "Scorpio", "Sagittarius"};
  // the day in each month that the next sign starts
  static const uint8_t NEXT_SIGN_DAY[] = {20, 19, 21, 20, 21, 21, 23, 23, 23, 23, 22, 22};
  int month = date->tm_mon;
  return SIGNS[(month + (date->tm_mday >= NEXT_SIGN_DAY[month] ? 1 : 0)) % 12];
}

static void work_out_solar_time(time_t now, time_t noon) {
  double longitude = place_longitude(), equation_of_time = astro_equation_of_time(now);
  s_events.equation_of_time_seconds = (int)(equation_of_time * 60);
  int minute = (int)(now % SECONDS_PER_DAY / 60 + 4 * longitude + equation_of_time) % MINUTES_PER_DAY;
  s_events.solar_minute_of_day = (minute + MINUTES_PER_DAY) % MINUTES_PER_DAY;
  // the sun is over your meridian once each UTC day; pick the time nearest to the local day's noon
  time_t utc_day = noon - noon % SECONDS_PER_DAY;
  s_events.solar_noon = utc_day + (time_t)((MINUTES_PER_DAY / 2 - 4 * longitude - astro_equation_of_time(noon)) * 60);
  if (s_events.solar_noon - noon > SECONDS_PER_DAY / 2) s_events.solar_noon -= SECONDS_PER_DAY;
  if (noon - s_events.solar_noon > SECONDS_PER_DAY / 2) s_events.solar_noon += SECONDS_PER_DAY;
}

static void work_out_fishing_times(time_t now) {
  enum { TIMES = 2, LONGEST_WAIT = 36 * 4 };  // quarters: with one of a kind today, the second is tomorrow
  int majors = 0, minors = 0;
  memset(s_events.major, 0, sizeof s_events.major);
  memset(s_events.minor, 0, sizeof s_events.minor);
  if (!g_place.known) return;
  time_t start = (now - SECONDS_PER_HOUR) / QUARTER_HOUR * QUARTER_HOUR;
  AstroState state;
  astro_compute(start, &state);
  // how far west of you the moon is: 0 at its highest, 180 at its lowest
  double west_before = wrap_180(place_longitude() - state.moon_longitude), altitude_before = moon_altitude(&state);
  for (int i = 1; i <= LONGEST_WAIT && (majors < TIMES || minors < TIMES); i++) {
    time_t end = start + i * QUARTER_HOUR;
    astro_compute(end, &state);
    double west_after = wrap_180(place_longitude() - state.moon_longitude), altitude_after = moon_altitude(&state);
    bool passed_highest = west_before < 0 && west_after >= 0 && west_after - west_before < 90;
    bool passed_lowest = west_before > 90 && west_after < -90;
    if (majors < TIMES && (passed_highest || passed_lowest)) {
      double still_to_go = passed_highest ? -west_before : 180 - west_before;
      double moved = wrap_180(west_after - west_before);
      s_events.major[majors++] = end - QUARTER_HOUR + (time_t)(QUARTER_HOUR * still_to_go / moved);
    }
    if (minors < TIMES && (altitude_before < 0) != (altitude_after < 0)) {
      double since = altitude_after / (altitude_after - altitude_before);
      s_events.minor[minors++] = end - (time_t)(QUARTER_HOUR * since);
    }
    west_before = west_after;
    altitude_before = altitude_after;
  }
}

const SkyEvents *sky_events(void) {
  time_t now = time(NULL), noon = noon_in_days(now, 0);
  bool is_new_day = !s_worked_out_at || !is_same_day(s_worked_out_at, now);
  if (s_worked_out_at && now >= s_worked_out_at && now - s_worked_out_at < REFRESH_SECONDS) return &s_events;
  s_worked_out_at = now;
  work_out_solar_time(now, noon);
  s_events.sun_sign = sun_sign_on(localtime(&now));
  s_events.moon_age_days_x10 = (int)(g_astro.moon_elongation / 360 * 295.3);
  if (is_new_day) {  // these take a while
    s_events.season_at = astro_next_season(noon - SECONDS_PER_DAY / 2, &s_events.season);  // today's still counts
    s_events.new_moon = next_moon_phase(now, 0);
    s_events.full_moon = next_moon_phase(now, 180);
    s_events.perigee = next_perigee(now);
    s_events.is_supermoon = s_events.full_moon && astro_moon_km(s_events.full_moon) < SUPERMOON_KM;
  }
  work_out_fishing_times(now);
  return &s_events;
}

void sky_events_expire(void) {
  if (s_worked_out_at) s_worked_out_at -= REFRESH_SECONDS;  // and not to 0, which would also redo the slow ones
}
