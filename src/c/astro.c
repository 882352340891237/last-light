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
  int32_t a = atan2_lookup(iy, ix);   // 0..TRIG_MAX_ANGLE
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
  return ((double)t - 946728000.0) / 86400.0;   // 2000-01-01 12:00 UTC
}

// NOAA solar position: declination (deg) and equation of time (minutes).
// Sun declination and equation of time (minutes) from the NOAA solar calculator equations.
static void sun_noaa(double d, double *decl, double *eot) {
  double T = d / 36525.0;
  double L0 = a_fmod360(280.46646 + T * (36000.76983 + T * 0.0003032));
  double M = 357.52911 + T * (35999.05029 - 0.0001537 * T);
  double e = 0.016708634 - T * (0.000042037 + 0.0000001267 * T);
  double C = a_sin(M) * (1.914602 - T * (0.004817 + 0.000014 * T)) + a_sin(2 * M) * (0.019993 - 0.000101 * T) +
             a_sin(3 * M) * 0.000289;
  double om = 125.04 - 1934.136 * T;
  double lam = L0 + C - 0.00569 - 0.00478 * a_sin(om);
  double eps0 = 23 + (26 + ((21.448 - T * (46.815 + T * (0.00059 - T * 0.001813)))) / 60) / 60;
  double eps = eps0 + 0.00256 * a_cos(om);
  *decl = a_asin(a_sin(eps) * a_sin(lam));
  double ty = a_sin(eps / 2) / a_cos(eps / 2);
  double y = ty * ty;
  const double R2D = 57.29577951308232;
  *eot = 4 * R2D * (y * a_sin(2 * L0) - 2 * e * a_sin(M) + 4 * e * y * a_sin(M) * a_cos(2 * L0) -
                    0.5 * y * y * a_sin(4 * L0) - 1.25 * e * e * a_sin(2 * M));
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

  // Moon (simplified series, about 0.5 degrees)
  double L = 218.316 + 13.176396 * d, Mm = 134.963 + 13.064993 * d, F = 93.272 + 13.229350 * d;
  double D = 297.850 + 12.190749 * d, Ms = 357.529 + 0.98560028 * d;
  double lon = L + 6.289 * a_sin(Mm) + 1.274 * a_sin(2 * D - Mm) + 0.658 * a_sin(2 * D) + 0.214 * a_sin(2 * Mm) -
               0.186 * a_sin(Ms) - 0.114 * a_sin(2 * F);
  lon = a_fmod360(lon);
  double lat = 5.128 * a_sin(F);
  double eps = 23.439;
  double ra = a_atan2(a_sin(lon) * a_cos(eps) - (a_sin(lat) / a_cos(lat)) * a_sin(eps), a_cos(lon));
  double dec = a_asin(a_sin(lat) * a_cos(eps) + a_cos(lat) * a_sin(eps) * a_sin(lon));
  double gmst = a_fmod360(280.46061837 + 360.98564736629 * d);
  o->moon_dec = dec;
  o->moon_lon = a_fmod360(ra - gmst + 180) - 180;
  double sunlon = a_fmod360(280.46 + 0.9856474 * d + 1.915 * a_sin(357.528 + 0.9856003 * d));
  o->moon_elong = a_fmod360(lon - sunlon);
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
      double H = 90 - a_asin(cosH);   // acos, degrees
      double sol = 720 - 4 * lon - eot;
      while (sol - noon_min > 720) sol -= 1440;
      while (sol - noon_min < -720) sol += 1440;
      ev_min = which == 0 ? sol - 4 * H : sol + 4 * H;
    }
    time_t ev = ref + (time_t)(ev_min * 60);
    if (which == 0) *rise = ev; else *set = ev;
  }
  return true;
}

// Equation of time (minutes): how far the sun runs ahead of the clock (positive: solar noon comes early).
double astro_eot(time_t t) {
  double decl, eot;
  sun_noaa(julian_days_since_j2000(t), &decl, &eot);
  return eot;
}

// Earth-moon distance (km) from the main terms of the lunar theory (Meeus, chapter 47): good to a few
// hundred km, plenty to find perigee and to call a full moon a supermoon.
double astro_moon_km(time_t t) {
  double d = julian_days_since_j2000(t);
  double D = 297.8501921 + 12.19074912 * d, M = 357.5291092 + 0.98560028 * d, Mp = 134.9633964 + 13.06499295 * d;
  return 385000.56 - 20905.355 * a_cos(Mp) - 3699.111 * a_cos(2 * D - Mp) - 2955.968 * a_cos(2 * D) -
         569.925 * a_cos(2 * Mp) + 48.888 * a_cos(M) - 3.149 * a_cos(2 * D - M) + 246.158 * a_cos(2 * D - 2 * Mp) -
         152.138 * a_cos(2 * D - M - Mp) - 170.733 * a_cos(2 * D + Mp) - 204.586 * a_cos(2 * D - M) - 129.620 * a_cos(M - Mp) +
         108.743 * a_cos(D) + 104.755 * a_cos(M + Mp);
}
