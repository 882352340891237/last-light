// Sun and moon positions, sunrise/sunset and golden hour. See astro.h for accuracy notes.
#include "astro.h"

// Trigonometry on top of Pebble's integer tables. The watch has no FPU, so doubles are emulated,
// but only a few dozen operations run each minute.
double a_fmod360(double d) {
  long n = (long)(d / 360.0);
  d -= n * 360.0;
  if (d < 0) d += 360.0;
  return d;
}

static int32_t angle_of(double deg) {
  double d = a_fmod360(deg);
  return (int32_t)(d * (TRIG_MAX_ANGLE / 360.0) + 0.5);
}

double a_sin(double deg) { return sin_lookup(angle_of(deg)) / (double)TRIG_MAX_RATIO; }
double a_cos(double deg) { return cos_lookup(angle_of(deg)) / (double)TRIG_MAX_RATIO; }

double a_sqrt(double x) {
  if (x <= 0) return 0;
  double r = x > 1 ? x : 1;
  for (int i = 0; i < 40; i++) {
    double n = 0.5 * (r + x / r);
    if (n == r) break;
    r = n;
  }
  return r;
}

double a_atan2(double y, double x) {
  double m = (y < 0 ? -y : y) > (x < 0 ? -x : x) ? (y < 0 ? -y : y) : (x < 0 ? -x : x);
  if (m == 0) return 0;
  int16_t iy = (int16_t)(y / m * 32000.0), ix = (int16_t)(x / m * 32000.0);
  int32_t a = atan2_lookup(iy, ix);  // 0..TRIG_MAX_ANGLE
  double deg = a * (360.0 / TRIG_MAX_ANGLE);
  if (deg > 180) deg -= 360;
  return deg;
}

double a_asin(double x) {
  if (x > 1) x = 1;
  if (x < -1) x = -1;
  return a_atan2(x, a_sqrt(1 - x * x));
}

static double julian_days_since_j2000(time_t t) {
  return ((double)t - 946728000.0) / 86400.0;  // 2000-01-01 12:00 UTC
}

// The sun from the NOAA solar calculator equations. T is in centuries since J2000.
static double sun_mean_lon(double T) { return a_fmod360(280.46646 + T * (36000.76983 + T * 0.0003032)); }
static double sun_anomaly(double T) { return 357.52911 + T * (35999.05029 - 0.0001537 * T); }
static double sun_node(double T) { return 125.04 - 1934.136 * T; }
static double sun_apparent_lon(
    double T) {  // along the ecliptic, degrees: 0 at the March equinox, 90 at the June solstice
  double M = sun_anomaly(T);
  double C = a_sin(M) * (1.914602 - T * (0.004817 + 0.000014 * T)) + a_sin(2 * M) * (0.019993 - 0.000101 * T) +
             a_sin(3 * M) * 0.000289;
  return sun_mean_lon(T) + C - 0.00569 - 0.00478 * a_sin(sun_node(T));
}
// The sun's declination (degrees) and the equation of time (minutes).
static void sun_noaa(double d, double *decl, double *eot) {
  double T = d / 36525.0;
  double L0 = sun_mean_lon(T), M = sun_anomaly(T), om = sun_node(T), lam = sun_apparent_lon(T);
  double e = 0.016708634 - T * (0.000042037 + 0.0000001267 * T);
  double eps0 = 23 + (26 + ((21.448 - T * (46.815 + T * (0.00059 - T * 0.001813)))) / 60) / 60;
  double eps = eps0 + 0.00256 * a_cos(om);
  *decl = a_asin(a_sin(eps) * a_sin(lam));
  double ty = a_sin(eps / 2) / a_cos(eps / 2);
  double y = ty * ty;
  const double R2D = 57.29577951308232;
  *eot = 4 * R2D *
         (y * a_sin(2 * L0) - 2 * e * a_sin(M) + 4 * e * y * a_sin(M) * a_cos(2 * L0) - 0.5 * y * y * a_sin(4 * L0) -
          1.25 * e * e * a_sin(2 * M));
}

// Planets: JPL's "approximate positions of the planets" Keplerian elements (valid 1800-2050, well under a
// degree here), heliocentric orbit -> geocentric equatorial -> the point on Earth with the planet overhead.
// Rows: a (au), e, I, L, longitude of perihelion, longitude of node; each value then its change per century.
static const float PL_EL[6][12] = {
    {0.38709927f, 0.00000037f, 0.20563593f, 0.00001906f, 7.00497902f, -0.00594749f, 252.25032350f, 149472.67411175f,
     77.45779628f, 0.16047689f, 48.33076593f, -0.12534081f},
    {0.72333566f, 0.00000390f, 0.00677672f, -0.00004107f, 3.39467605f, -0.00078890f, 181.97909950f, 58517.81538729f,
     131.60246718f, 0.00268329f, 76.67984255f, -0.27769418f},
    {1.00000261f, 0.00000562f, 0.01671123f, -0.00004392f, -0.00001531f, -0.01294668f, 100.46457166f, 35999.37244981f,
     102.93768193f, 0.32327364f, 0.0f, 0.0f},  // Earth-Moon
    {1.52371034f, 0.00001847f, 0.09339410f, 0.00007882f, 1.84969142f, -0.00813131f, -4.55343205f, 19140.30268499f,
     -23.94362959f, 0.44441088f, 49.55953891f, -0.29257343f},
    {5.20288700f, -0.00011607f, 0.04838624f, -0.00013253f, 1.30439695f, -0.00183714f, 34.39644051f, 3034.74612775f,
     14.72847983f, 0.21252668f, 100.47390909f, 0.20469106f},
    {9.53667594f, -0.00125060f, 0.05386179f, -0.00050991f, 2.48599187f, 0.00193609f, 49.95424423f, 1222.49362201f,
     92.59887831f, -0.41897216f, 113.66242448f, -0.28867794f},
};
static void planet_xyz(int k, double T, double *x, double *y, double *z) {  // heliocentric ecliptic, au
  const float *p = PL_EL[k];
  double a = p[0] + p[1] * T, e = p[2] + p[3] * T, I = p[4] + p[5] * T;
  double L = p[6] + p[7] * T, wb = p[8] + p[9] * T, N = p[10] + p[11] * T;
  double w = wb - N, M = a_fmod360(L - wb + 180) - 180, ed = e * 57.29577951;
  double E = M + ed * a_sin(M);
  for (int i = 0; i < 6; i++) E += (M - (E - ed * a_sin(E))) / (1 - e * a_cos(E));
  double xp = a * (a_cos(E) - e), yp = a * a_sqrt(1 - e * e) * a_sin(E);
  double cw = a_cos(w), sw = a_sin(w), cN = a_cos(N), sN = a_sin(N), cI = a_cos(I), sI = a_sin(I);
  *x = (cw * cN - sw * sN * cI) * xp + (-sw * cN - cw * sN * cI) * yp;
  *y = (cw * sN + sw * cN * cI) * xp + (-sw * sN + cw * cN * cI) * yp;
  *z = (sw * sI) * xp + (cw * sI) * yp;
}
static void unused_planets(double d, double gmst, AstroState *o) {
  double T = d / 36525.0, ex, ey, ez;
  planet_xyz(2, T, &ex, &ey, &ez);
  static const uint8_t which[5] = {0, 1, 3, 4, 5};
  for (int i = 0; i < 5; i++) {
    double x, y, z;
    planet_xyz(which[i], T, &x, &y, &z);
    x -= ex;
    y -= ey;
    z -= ez;
    double eps = 23.43928, ye = y * a_cos(eps) - z * a_sin(eps), ze = y * a_sin(eps) + z * a_cos(eps);
    double r = a_sqrt(x * x + ye * ye + ze * ze);
    o->pl_dec[i] = a_asin(ze / r);
    o->pl_lon[i] = a_fmod360(a_atan2(ye, x) - gmst + 180) - 180;
  }
}

// Sub-solar and sub-lunar points and the moon's elongation at time t. The map uses the sub-solar
// point to get the sun's altitude at each pixel; the moon is drawn at its sub-lunar point in its phase.
void astro_compute(time_t t, AstroState *o) {
  double d = julian_days_since_j2000(t);
  double decl, eot;
  sun_noaa(d, &decl, &eot);
  long sod = (long)(t % 86400);
  double utcmin = sod / 60.0;
  o->sun_dec = decl;
  double sl = -(utcmin - 720 + eot) / 4;
  o->sun_lon = a_fmod360(sl + 180) - 180;

  // Moon: the largest terms of the lunar theory (Meeus, chapter 47), within about 0.1 degrees
  double L = 218.3165 + 13.17639648 * d, Mm = 134.9634 + 13.06499295 * d, F = 93.2721 + 13.22935024 * d;
  double D = 297.8502 + 12.19074912 * d, Ms = 357.5291 + 0.98560028 * d;
  double lon = L + 6.289 * a_sin(Mm) + 1.274 * a_sin(2 * D - Mm) + 0.658 * a_sin(2 * D) + 0.214 * a_sin(2 * Mm) -
               0.185 * a_sin(Ms) - 0.114 * a_sin(2 * F) + 0.059 * a_sin(2 * D - 2 * Mm) +
               0.057 * a_sin(2 * D - Ms - Mm) + 0.053 * a_sin(2 * D + Mm) + 0.046 * a_sin(2 * D - Ms) -
               0.041 * a_sin(Ms - Mm) - 0.035 * a_sin(D) - 0.030 * a_sin(Ms + Mm);
  lon = a_fmod360(lon);
  double lat = 5.128 * a_sin(F) + 0.281 * a_sin(Mm + F) + 0.278 * a_sin(Mm - F) + 0.173 * a_sin(2 * D - F) +
               0.055 * a_sin(2 * D - Mm + F) + 0.046 * a_sin(2 * D - Mm - F);
  double eps = 23.439;
  double ra = a_atan2(a_sin(lon) * a_cos(eps) - (a_sin(lat) / a_cos(lat)) * a_sin(eps), a_cos(lon));
  double dec = a_asin(a_sin(lat) * a_cos(eps) + a_cos(lat) * a_sin(eps) * a_sin(lon));
  double gmst = a_fmod360(280.46061837 + 360.98564736629 * d);
  o->moon_dec = dec;
  o->moon_lon = a_fmod360(ra - gmst + 180) - 180;
  o->moon_elong = a_fmod360(lon - sun_apparent_lon(d / 36525.0));
}
void astro_planets(time_t t, AstroState *o) {
  double d = julian_days_since_j2000(t);
  unused_planets(d, a_fmod360(280.46061837 + 360.98564736629 * d), o);
}

bool astro_sun_events(time_t local_noon, double lat, double lon, time_t *rise, time_t *set) {
  return astro_sun_alt_events(local_noon, lat, lon, -0.833, rise, set);
}

bool astro_sun_alt_events(time_t local_noon, double lat, double lon, double alt, time_t *rise, time_t *set) {
  // local_noon: noon of the wanted local day, as a UTC timestamp. Events are refined once each.
  time_t ref = local_noon - (local_noon % 86400);
  double noon_min = (local_noon - ref) / 60.0;
  for (int which = 0; which < 2; which++) {
    double ev_min = noon_min;
    for (int it = 0; it < 3; it++) {
      double decl, eot;
      sun_noaa(julian_days_since_j2000(ref + (time_t)(ev_min * 60)), &decl, &eot);
      double cosH = (a_sin(alt) - a_sin(lat) * a_sin(decl)) / (a_cos(lat) * a_cos(decl));
      if (cosH > 1 || cosH < -1) return false;
      double H = 90 - a_asin(cosH);  // acos, degrees
      double sol = 720 - 4 * lon - eot;
      while (sol - noon_min > 720) sol -= 1440;
      while (sol - noon_min < -720) sol += 1440;
      ev_min = which == 0 ? sol - 4 * H : sol + 4 * H;
    }
    time_t ev = ref + (time_t)(ev_min * 60);
    if (which == 0)
      *rise = ev;
    else
      *set = ev;
  }
  return true;
}

// Equation of time (minutes): how far the sun runs ahead of the clock (positive: solar noon comes early).
double astro_eot(time_t t) {
  double decl, eot;
  sun_noaa(julian_days_since_j2000(t), &decl, &eot);
  return eot;
}

// The next equinox or solstice after t: when the sun's longitude reaches the next multiple of 90 degrees.
// kind: 0 March equinox, 1 June solstice, 2 September equinox, 3 December solstice.
time_t astro_next_season(time_t t, int *kind) {
  double lam = a_fmod360(sun_apparent_lon(julian_days_since_j2000(t) / 36525.0));
  int q = (int)(lam / 90) + 1;
  double left = q * 90 - lam;
  for (int i = 0; i < 4; i++) {  // the sun moves about 0.9856 degrees a day: step there, then correct
    t += (time_t)(left / 0.9856 * 86400);
    left = a_fmod360(q * 90 - sun_apparent_lon(julian_days_since_j2000(t) / 36525.0) + 180) - 180;
  }
  *kind = q % 4;
  return t;
}

// Earth-moon distance (km) from the main terms of the lunar theory (Meeus, chapter 47): good to a few
// hundred km, plenty to find perigee and to call a full moon a supermoon.
double astro_moon_km(time_t t) {
  double d = julian_days_since_j2000(t);
  double D = 297.8501921 + 12.19074912 * d, M = 357.5291092 + 0.98560028 * d, Mp = 134.9633964 + 13.06499295 * d;
  return 385000.56 - 20905.355 * a_cos(Mp) - 3699.111 * a_cos(2 * D - Mp) - 2955.968 * a_cos(2 * D) -
         569.925 * a_cos(2 * Mp) + 48.888 * a_cos(M) - 3.149 * a_cos(2 * D - M) + 246.158 * a_cos(2 * D - 2 * Mp) -
         152.138 * a_cos(2 * D - M - Mp) - 170.733 * a_cos(2 * D + Mp) - 204.586 * a_cos(2 * D - M) -
         129.620 * a_cos(M - Mp) + 108.743 * a_cos(D) + 104.755 * a_cos(M + Mp);
}
