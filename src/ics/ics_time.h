// Calendar arithmetic. Day 0 = 2000-01-01 (a Saturday). Local minutes = day*1440 + minute of day.
#pragma once
#include <stdint.h>

int32_t ics_fdiv(int32_t a, int32_t b);  // floor division
int32_t ics_days_from_civil(int y, int m, int d);
void ics_civil_from_days(int32_t days, int& y, int& m, int& d);
bool ics_valid_date(int y, int m, int d);  // year 2000..2099 only
int ics_weekday(int32_t days);             // 0 = Sunday
// Europe/Helsinki: UTC+2, UTC+3 from last Sunday of March 01:00 UTC to last Sunday of October 01:00 UTC.
int32_t ics_utc_to_local_min(int32_t utc_min);
