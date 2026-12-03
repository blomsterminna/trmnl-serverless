#include "app/app_moon.h"
#include <math.h>
#include "app/app_time.h"
#include "ics/ics_time.h"

namespace {
const double kRad = 3.14159265358979323846 / 180.0;
double sd(double deg) { return sin(deg * kRad); }
}  // namespace

int64_t app_full_moon_epoch(int n) {
  const double k = n + 0.5;
  const double T = k / 1236.85;
  const double T2 = T * T, T3 = T2 * T, T4 = T3 * T;
  double jde = 2451550.09766 + 29.530588861 * k + 0.00015437 * T2 - 0.000000150 * T3 + 0.00000000073 * T4;
  const double E = 1 - 0.002516 * T - 0.0000074 * T2;
  const double M = 2.5534 + 29.10535670 * k - 0.0000014 * T2 - 0.00000011 * T3;
  const double Mp = 201.5643 + 385.81693528 * k + 0.0107582 * T2 + 0.00001238 * T3 - 0.000000058 * T4;
  const double F = 160.7108 + 390.67050284 * k - 0.0016118 * T2 - 0.00000227 * T3 + 0.000000011 * T4;
  const double Om = 124.7746 - 1.56375588 * k + 0.0020672 * T2 + 0.00000215 * T3;
  const double E2 = E * E;
  double c = 0;
  c += -0.40614 * sd(Mp);
  c += 0.17302 * E * sd(M);
  c += 0.01614 * sd(2 * Mp);
  c += 0.01043 * sd(2 * F);
  c += 0.00734 * E * sd(Mp - M);
  c += -0.00515 * E * sd(Mp + M);
  c += 0.00209 * E2 * sd(2 * M);
  c += -0.00111 * sd(Mp - 2 * F);
  c += -0.00057 * sd(Mp + 2 * F);
  c += 0.00056 * E * sd(2 * Mp + M);
  c += -0.00042 * sd(3 * Mp);
  c += 0.00042 * E * sd(M + 2 * F);
  c += 0.00038 * E * sd(M - 2 * F);
  c += -0.00024 * E * sd(2 * Mp - M);
  c += -0.00017 * sd(Om);
  c += -0.00007 * sd(Mp + 2 * M);
  c += 0.00004 * sd(2 * Mp - 2 * F);
  c += 0.00004 * sd(3 * M);
  c += 0.00003 * sd(Mp + M - 2 * F);
  c += 0.00003 * sd(2 * Mp + 2 * F);
  c += -0.00003 * sd(Mp + M + 2 * F);
  c += 0.00003 * sd(Mp - M + 2 * F);
  c += -0.00002 * sd(Mp - M - 2 * F);
  c += -0.00002 * sd(3 * Mp + M);
  c += 0.00002 * sd(4 * Mp);
  const double A1 = 299.77 + 0.107408 * k - 0.009173 * T2;
  const double A2 = 251.88 + 0.016321 * k;
  const double A3 = 251.83 + 26.651886 * k;
  const double A4 = 349.42 + 36.412478 * k;
  const double A5 = 84.66 + 18.206239 * k;
  const double A6 = 141.74 + 53.303771 * k;
  const double A7 = 207.14 + 2.453732 * k;
  const double A8 = 154.84 + 7.306860 * k;
  const double A9 = 34.52 + 27.261239 * k;
  const double A10 = 207.19 + 0.121824 * k;
  const double A11 = 291.34 + 1.844379 * k;
  const double A12 = 161.72 + 24.198154 * k;
  const double A13 = 239.56 + 25.513099 * k;
  const double A14 = 331.55 + 3.592518 * k;
  c += 0.000325 * sd(A1) + 0.000165 * sd(A2) + 0.000164 * sd(A3) + 0.000126 * sd(A4) + 0.000110 * sd(A5) +
       0.000062 * sd(A6) + 0.000060 * sd(A7) + 0.000056 * sd(A8) + 0.000047 * sd(A9) + 0.000042 * sd(A10) +
       0.000040 * sd(A11) + 0.000037 * sd(A12) + 0.000035 * sd(A13) + 0.000023 * sd(A14);
  jde += c;
  const double jd_ut = jde - 69.0 / 86400.0;  // DeltaT about 69 s in 2025-2026
  return (int64_t)floor((jd_ut - 2440587.5) * 86400.0 + 0.5);
}

int app_full_moon_near(int64_t epoch_s) {
  const double jd = (double)epoch_s / 86400.0 + 2440587.5;
  const int n0 = (int)floor((jd - 2451550.09766) / 29.530588861);
  int best = n0;
  int64_t bestd = -1;
  for (int n = n0 - 1; n <= n0 + 1; n++) {
    int64_t d = app_full_moon_epoch(n) - epoch_s;
    if (d < 0) d = -d;
    if (bestd < 0 || d < bestd) {
      bestd = d;
      best = n;
    }
  }
  return best;
}

AppMoon app_moon_message(int64_t now) {
  const AppLocal l = app_local_from_epoch(now);
  const int32_t day = ics_days_from_civil(l.y, l.m, l.d);
  const int64_t b0 = app_local_noon_epoch(day), b1 = app_local_noon_epoch(day + 1),
                b2 = app_local_noon_epoch(day + 2);
  const int n0 = app_full_moon_near(now);
  for (int n = n0 - 1; n <= n0 + 2; n++) {
    const int64_t f = app_full_moon_epoch(n);
    if (f >= b0 && f < b1) return MOON_TONIGHT;
    if (f >= b1 && f < b2) return MOON_TOMORROW;
  }
  return MOON_NONE;
}
