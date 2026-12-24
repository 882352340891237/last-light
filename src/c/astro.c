// Where the sun, the moon and the planets are.
#include "astro.h"

#define DEGREES_PER_RADIAN 57.29577951308232
#define DAYS_PER_CENTURY 36525.0
#define J2000 946728000  // 1 January 2000, 12:00 UTC, which the formulas count from

// ---- Trigonometry in degrees

double wrap_360(double degrees) {
  degrees -= (long)(degrees / 360.0) * 360.0;
  return degrees < 0 ? degrees + 360.0 : degrees;
}

double wrap_180(double degrees) { return wrap_360(degrees + 180) - 180; }

static int32_t to_trig_angle(double degrees) { return (int32_t)(wrap_360(degrees) * (TRIG_MAX_ANGLE / 360.0) + 0.5); }

double sin_degrees(double degrees) { return sin_lookup(to_trig_angle(degrees)) / (double)TRIG_MAX_RATIO; }

double cos_degrees(double degrees) { return cos_lookup(to_trig_angle(degrees)) / (double)TRIG_MAX_RATIO; }

double square_root(double value) {  // Newton's method; Pebble apps are built without the maths library
  if (value <= 0) return 0;
  double root = value > 1 ? value : 1;
  for (int i = 0; i < 40; i++) {
    double next = 0.5 * (root + value / root);
    if (next == root) break;
    root = next;
  }
  return root;
}

double atan2_degrees(double y, double x) {
  double size_x = x < 0 ? -x : x, size_y = y < 0 ? -y : y, largest = size_x > size_y ? size_x : size_y;
  if (largest == 0) return 0;
  // atan2_lookup() takes 16-bit numbers: make them as large as they can be, to lose the least
  int32_t angle = atan2_lookup((int16_t)(y / largest * 32000.0), (int16_t)(x / largest * 32000.0));
  double degrees = angle * (360.0 / TRIG_MAX_ANGLE);
  return degrees > 180 ? degrees - 360 : degrees;
}

double asin_degrees(double value) {
  if (value > 1) value = 1;
  if (value < -1) value = -1;
  return atan2_degrees(value, square_root(1 - value * value));
}

// ---- The sun: the equations of NOAA's solar calculator, with the time in centuries from J2000

static double days_since_j2000(time_t when) { return ((double)when - J2000) / SECONDS_PER_DAY; }

static double centuries_since_j2000(time_t when) { return days_since_j2000(when) / DAYS_PER_CENTURY; }

static double sun_mean_longitude(double t) { return wrap_360(280.46646 + t * (36000.76983 + t * 0.0003032)); }

static double sun_mean_anomaly(double t) { return 357.52911 + t * (35999.05029 - 0.0001537 * t); }

static double moon_node(double t) { return 125.04 - 1934.136 * t; }

static double sun_ecliptic_longitude(double t) {  // 0 at the March equinox, 90 at the June solstice
  double anomaly = sun_mean_anomaly(t);
  double from_centre = sin_degrees(anomaly) * (1.914602 - t * (0.004817 + 0.000014 * t)) +
                       sin_degrees(2 * anomaly) * (0.019993 - 0.000101 * t) + sin_degrees(3 * anomaly) * 0.000289;
  return sun_mean_longitude(t) + from_centre - 0.00569 - 0.00478 * sin_degrees(moon_node(t));
}

typedef struct { double declination, equation_of_time; } Sun;  // degrees, minutes

static Sun sun_at(time_t when) {
  double t = centuries_since_j2000(when);
  double mean_longitude = sun_mean_longitude(t), anomaly = sun_mean_anomaly(t);
  double eccentricity = 0.016708634 - t * (0.000042037 + 0.0000001267 * t);
  double mean_tilt = 23 + (26 + ((21.448 - t * (46.815 + t * (0.00059 - t * 0.001813)))) / 60) / 60;
  double tilt = mean_tilt + 0.00256 * cos_degrees(moon_node(t));  // of the Earth's axis
  double tan_half_tilt = sin_degrees(tilt / 2) / cos_degrees(tilt / 2), y = tan_half_tilt * tan_half_tilt;
  double radians = y * sin_degrees(2 * mean_longitude) - 2 * eccentricity * sin_degrees(anomaly) +
                   4 * eccentricity * y * sin_degrees(anomaly) * cos_degrees(2 * mean_longitude) -
                   0.5 * y * y * sin_degrees(4 * mean_longitude) -
                   1.25 * eccentricity * eccentricity * sin_degrees(2 * anomaly);
  return (Sun){
      .declination = asin_degrees(sin_degrees(tilt) * sin_degrees(sun_ecliptic_longitude(t))),
      .equation_of_time = 4 * DEGREES_PER_RADIAN * radians,
  };
}

double astro_equation_of_time(time_t when) { return sun_at(when).equation_of_time; }

bool astro_sun_crossing(time_t noon, double latitude, double longitude, double altitude, time_t *rise, time_t *set) {
  enum { HALF_DAY = 12 * 60, WHOLE_DAY = 24 * 60, ROUNDS = 3 };
  time_t utc_day = noon - noon % SECONDS_PER_DAY;
  double noon_minute = (noon - utc_day) / 60.0;
  for (int i = 0; i < 2; i++) {
    bool is_rise = i == 0;
    double minute = noon_minute;
    // the sun moves while you wait for it, so each round uses where it is at the last round's answer
    for (int round = 0; round < ROUNDS; round++) {
      Sun sun = sun_at(utc_day + (time_t)(minute * 60));
      double cos_hour_angle = (sin_degrees(altitude) - sin_degrees(latitude) * sin_degrees(sun.declination)) /
                              (cos_degrees(latitude) * cos_degrees(sun.declination));
      if (cos_hour_angle > 1 || cos_hour_angle < -1) return false;
      double hour_angle = 90 - asin_degrees(cos_hour_angle);
      double highest = HALF_DAY - 4 * longitude - sun.equation_of_time;  // 4 minutes a degree
      while (highest - noon_minute > HALF_DAY) highest -= WHOLE_DAY;
      while (highest - noon_minute < -HALF_DAY) highest += WHOLE_DAY;
      minute = is_rise ? highest - 4 * hour_angle : highest + 4 * hour_angle;
    }
    *(is_rise ? rise : set) = utc_day + (time_t)(minute * 60);
  }
  return true;
}

time_t astro_next_season(time_t after, int *season) {
  const double DEGREES_PER_DAY = 0.9856;
  double longitude = wrap_360(sun_ecliptic_longitude(centuries_since_j2000(after)));
  int quarter = (int)(longitude / 90) + 1;
  double left = quarter * 90 - longitude;
  for (int round = 0; round < 4; round++) {  // go there at the sun's mean speed, then correct what's still left
    after += (time_t)(left / DEGREES_PER_DAY * SECONDS_PER_DAY);
    left = wrap_180(quarter * 90 - sun_ecliptic_longitude(centuries_since_j2000(after)));
  }
  *season = quarter % 4;
  return after;
}

// ---- The sun and the moon now

double astro_sidereal_degrees(time_t when) {
  return wrap_360(280.46061837 + 360.98564736629 * days_since_j2000(when));
}

// The largest terms from chapter 47 of Meeus's Astronomical Algorithms, which come within about 0.1 degrees.
static void compute_moon(time_t when, AstroState *state) {
  const double TILT = 23.439;
  double days = days_since_j2000(when);
  double mean_longitude = 218.3165 + 13.17639648 * days, anomaly = 134.9634 + 13.06499295 * days;
  double from_node = 93.2721 + 13.22935024 * days, elongation = 297.8502 + 12.19074912 * days;
  double sun_anomaly = 357.5291 + 0.98560028 * days;
  // clang-format off
  double longitude = wrap_360(
      mean_longitude
      + 6.289 * sin_degrees(anomaly)
      + 1.274 * sin_degrees(2 * elongation - anomaly)
      + 0.658 * sin_degrees(2 * elongation)
      + 0.214 * sin_degrees(2 * anomaly)
      - 0.185 * sin_degrees(sun_anomaly)
      - 0.114 * sin_degrees(2 * from_node)
      + 0.059 * sin_degrees(2 * elongation - 2 * anomaly)
      + 0.057 * sin_degrees(2 * elongation - sun_anomaly - anomaly)
      + 0.053 * sin_degrees(2 * elongation + anomaly)
      + 0.046 * sin_degrees(2 * elongation - sun_anomaly)
      - 0.041 * sin_degrees(sun_anomaly - anomaly)
      - 0.035 * sin_degrees(elongation)
      - 0.030 * sin_degrees(sun_anomaly + anomaly));
  double latitude =
      5.128 * sin_degrees(from_node)
      + 0.281 * sin_degrees(anomaly + from_node)
      + 0.278 * sin_degrees(anomaly - from_node)
      + 0.173 * sin_degrees(2 * elongation - from_node)
      + 0.055 * sin_degrees(2 * elongation - anomaly + from_node)
      + 0.046 * sin_degrees(2 * elongation - anomaly - from_node);
  // clang-format on
  double sin_longitude = sin_degrees(longitude), tan_latitude = sin_degrees(latitude) / cos_degrees(latitude);
  double right_ascension = atan2_degrees(
      sin_longitude * cos_degrees(TILT) - tan_latitude * sin_degrees(TILT), cos_degrees(longitude));
  state->moon_latitude = asin_degrees(
      sin_degrees(latitude) * cos_degrees(TILT) + cos_degrees(latitude) * sin_degrees(TILT) * sin_longitude);
  state->moon_longitude = wrap_180(right_ascension - astro_sidereal_degrees(when));
  state->moon_elongation = wrap_360(longitude - sun_ecliptic_longitude(centuries_since_j2000(when)));
}

void astro_compute(time_t when, AstroState *state) {
  Sun sun = sun_at(when);
  double utc_minute = (long)(when % SECONDS_PER_DAY) / 60.0;
  state->sun_latitude = sun.declination;
  state->sun_longitude = wrap_180(-(utc_minute - MINUTES_PER_DAY / 2 + sun.equation_of_time) / 4);
  compute_moon(when, state);
}

double astro_moon_km(time_t when) {  // from the same chapter
  double days = days_since_j2000(when);
  double elongation = 297.8501921 + 12.19074912 * days, sun_anomaly = 357.5291092 + 0.98560028 * days;
  double anomaly = 134.9633964 + 13.06499295 * days;
  // clang-format off
  return 385000.56
      - 20905.355 * cos_degrees(anomaly)
      - 3699.111 * cos_degrees(2 * elongation - anomaly)
      - 2955.968 * cos_degrees(2 * elongation)
      - 569.925 * cos_degrees(2 * anomaly)
      + 48.888 * cos_degrees(sun_anomaly)
      - 3.149 * cos_degrees(2 * elongation - sun_anomaly)
      + 246.158 * cos_degrees(2 * elongation - 2 * anomaly)
      - 152.138 * cos_degrees(2 * elongation - sun_anomaly - anomaly)
      - 170.733 * cos_degrees(2 * elongation + anomaly)
      - 204.586 * cos_degrees(2 * elongation - sun_anomaly)
      - 129.620 * cos_degrees(sun_anomaly - anomaly)
      + 108.743 * cos_degrees(elongation)
      + 104.755 * cos_degrees(sun_anomaly + anomaly);
  // clang-format on
}

// ---- The planets: JPL's "Approximate Positions of the Planets", good from 1800 to 2050

typedef struct { float now, per_century; } Element;
typedef struct {
  Element size;  // of the orbit, in distances from the Earth to the sun
  Element eccentricity, inclination, mean_longitude, perihelion_longitude, node_longitude;
} Orbit;

enum { ORBIT_EARTH = 2 };
static const Orbit ORBITS[PLANETS + 1] = {
    {{0.38709927f, 0.00000037f}, {0.20563593f, 0.00001906f}, {7.00497902f, -0.00594749f},
     {252.25032350f, 149472.67411175f}, {77.45779628f, 0.16047689f}, {48.33076593f, -0.12534081f}},  // Mercury
    {{0.72333566f, 0.00000390f}, {0.00677672f, -0.00004107f}, {3.39467605f, -0.00078890f},
     {181.97909950f, 58517.81538729f}, {131.60246718f, 0.00268329f}, {76.67984255f, -0.27769418f}},  // Venus
    {{1.00000261f, 0.00000562f}, {0.01671123f, -0.00004392f}, {-0.00001531f, -0.01294668f},
     {100.46457166f, 35999.37244981f}, {102.93768193f, 0.32327364f}, {0.0f, 0.0f}},  // Earth, with the moon
    {{1.52371034f, 0.00001847f}, {0.09339410f, 0.00007882f}, {1.84969142f, -0.00813131f},
     {-4.55343205f, 19140.30268499f}, {-23.94362959f, 0.44441088f}, {49.55953891f, -0.29257343f}},  // Mars
    {{5.20288700f, -0.00011607f}, {0.04838624f, -0.00013253f}, {1.30439695f, -0.00183714f},
     {34.39644051f, 3034.74612775f}, {14.72847983f, 0.21252668f}, {100.47390909f, 0.20469106f}},  // Jupiter
    {{9.53667594f, -0.00125060f}, {0.05386179f, -0.00050991f}, {2.48599187f, 0.00193609f},
     {49.95424423f, 1222.49362201f}, {92.59887831f, -0.41897216f}, {113.66242448f, -0.28867794f}},  // Saturn
};

typedef struct { double x, y, z; } Position;  // from the sun, in the plane of the Earth's orbit

static double element_at(Element element, double centuries) { return element.now + element.per_century * centuries; }

static Position position_in_orbit(const Orbit *orbit, double centuries) {
  double size = element_at(orbit->size, centuries), eccentricity = element_at(orbit->eccentricity, centuries);
  double inclination = element_at(orbit->inclination, centuries);
  double perihelion_longitude = element_at(orbit->perihelion_longitude, centuries);
  double node = element_at(orbit->node_longitude, centuries), perihelion = perihelion_longitude - node;
  double mean_anomaly = wrap_180(element_at(orbit->mean_longitude, centuries) - perihelion_longitude);
  // Kepler's equation, by Newton's method
  double eccentricity_degrees = eccentricity * DEGREES_PER_RADIAN;
  double anomaly = mean_anomaly + eccentricity_degrees * sin_degrees(mean_anomaly);
  for (int round = 0; round < 6; round++) {
    double error = mean_anomaly - (anomaly - eccentricity_degrees * sin_degrees(anomaly));
    anomaly += error / (1 - eccentricity * cos_degrees(anomaly));
  }
  // in the plane of its own orbit, and from there into the Earth's
  double along = size * (cos_degrees(anomaly) - eccentricity);
  double across = size * square_root(1 - eccentricity * eccentricity) * sin_degrees(anomaly);
  double cos_perihelion = cos_degrees(perihelion), sin_perihelion = sin_degrees(perihelion);
  double cos_node = cos_degrees(node), sin_node = sin_degrees(node);
  double cos_inclination = cos_degrees(inclination), sin_inclination = sin_degrees(inclination);
  return (Position){
      .x = (cos_perihelion * cos_node - sin_perihelion * sin_node * cos_inclination) * along +
           (-sin_perihelion * cos_node - cos_perihelion * sin_node * cos_inclination) * across,
      .y = (cos_perihelion * sin_node + sin_perihelion * cos_node * cos_inclination) * along +
           (-sin_perihelion * sin_node + cos_perihelion * cos_node * cos_inclination) * across,
      .z = sin_perihelion * sin_inclination * along + cos_perihelion * sin_inclination * across,
  };
}

void astro_planets(time_t when, AstroState *state) {
  const double TILT = 23.43928;
  double centuries = centuries_since_j2000(when), sidereal_degrees = astro_sidereal_degrees(when);
  Position earth = position_in_orbit(&ORBITS[ORBIT_EARTH], centuries);
  for (int planet = 0; planet < PLANETS; planet++) {
    int orbit = planet < ORBIT_EARTH ? planet : planet + 1;
    Position position = position_in_orbit(&ORBITS[orbit], centuries);
    // as seen from the Earth, and turned from its orbit to its equator
    double x = position.x - earth.x, from_y = position.y - earth.y, from_z = position.z - earth.z;
    double y = from_y * cos_degrees(TILT) - from_z * sin_degrees(TILT);
    double z = from_y * sin_degrees(TILT) + from_z * cos_degrees(TILT);
    state->planet_latitude[planet] = asin_degrees(z / square_root(x * x + y * y + z * z));
    state->planet_longitude[planet] = wrap_180(atan2_degrees(y, x) - sidereal_degrees);
  }
}
