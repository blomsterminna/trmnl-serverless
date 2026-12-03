#include "ics/ics_time.h"

int32_t ics_fdiv(int32_t a, int32_t b) {
  int32_t q = a / b;
  if ((a % b != 0) && ((a < 0) != (b < 0))) q--;
  return q;
}

int32_t ics_days_from_civil(int y, int m, int d) {
  y -= (m <= 2);
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (unsigned)((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1);
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int)doe - 719468 - 10957;  // 10957 = days 1970-01-01..2000-01-01
}

void ics_civil_from_days(int32_t days, int& y, int& m, int& d) {
  const int32_t z = days + 10957 + 719468;
  const int32_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int yy = (int)yoe + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = (int)(doy - (153 * mp + 2) / 5 + 1);
  m = (int)(mp < 10 ? mp + 3 : mp - 9);
  y = yy + (m <= 2);
}

static bool is_leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

bool ics_valid_date(int y, int m, int d) {
  if (y < 2000 || y > 2099 || m < 1 || m > 12 || d < 1) return false;
  static const uint8_t dim[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int max = dim[m - 1] + ((m == 2 && is_leap(y)) ? 1 : 0);
  return d <= max;
}

int ics_weekday(int32_t days) { return (int)(((days % 7) + 7 + 6) % 7); }

static int32_t last_sunday_day(int y, int m) {  // m is 3 or 10, both have 31 days
  const int32_t d31 = ics_days_from_civil(y, m, 31);
  return d31 - ics_weekday(d31);
}

int32_t ics_utc_to_local_min(int32_t utc_min) {
  int y, m, d;
  ics_civil_from_days(ics_fdiv(utc_min, 1440), y, m, d);
  const int32_t start = last_sunday_day(y, 3) * 1440 + 60;
  const int32_t end = last_sunday_day(y, 10) * 1440 + 60;
  return utc_min + ((utc_min >= start && utc_min < end) ? 180 : 120);
}
