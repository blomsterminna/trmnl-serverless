#include "app/app_holiday.h"
#include "ics/ics_time.h"

namespace {
struct Range {
  int16_t y0;
  uint8_t m0, d0;
  int16_t y1;
  uint8_t m1, d1;
  const char* name;  // Swedish, Latin-1 as UTF-8 with octal escapes
};

const Range kHolidays[] = {
    {2026, 10, 12, 2026, 10, 18, "H\303\266stlov"},
    {2026, 12, 19, 2027, 1, 6, "Jullov"},
    {2027, 2, 22, 2027, 2, 28, "Sportlov"},
    {2027, 3, 26, 2027, 3, 26, "L\303\245ngfredag"},
    {2027, 3, 29, 2027, 3, 29, "Annandag p\303\245sk"},
    {2027, 5, 6, 2027, 5, 6, "Kristi himmelsf\303\244rd"},
    {2027, 6, 6, 2027, 8, 10, "Sommarlov"},  // end to be confirmed by the maintainer
};
}  // namespace

const char* app_holiday_name(int32_t day) {
  for (unsigned i = 0; i < sizeof kHolidays / sizeof kHolidays[0]; i++) {
    const Range& r = kHolidays[i];
    if (day >= ics_days_from_civil(r.y0, r.m0, r.d0) && day <= ics_days_from_civil(r.y1, r.m1, r.d1)) return r.name;
  }
  return nullptr;
}

bool app_is_school_day(int32_t day) {
  const int wd = ics_weekday(day);  // 0 = Sunday
  return wd >= 1 && wd <= 5 && app_holiday_name(day) == nullptr;
}

int32_t app_next_school_day(int32_t day) {
  for (int i = 1; i <= 400; i++) {
    if (app_is_school_day(day + i)) return day + i;
  }
  return day + 1;
}
