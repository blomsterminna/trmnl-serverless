// SPEC-0004 wake schedule and local time (pure logic, host-testable).
// Europe/Helsinki handling reuses ics_utc_to_local_min (SPEC-0001); valid for years 2000..2099.
#pragma once
#include <stdint.h>

struct AppLocal {
  int y, m, d, hh, mm;
  int wd;  // 0 = Sunday
};

int32_t app_epoch_to_utc_min(int64_t epoch_s);  // minutes since 2000-01-01 00:00 UTC
AppLocal app_local_from_epoch(int64_t epoch_s);
// Next 04:00 or 15:00 local time that is at least 60 s after now (UTC epoch seconds).
int64_t app_next_wake_epoch(int64_t now_epoch_s);
// 12:00 local time of the civil day with this index (days since 2000-01-01); never in a DST gap.
int64_t app_local_noon_epoch(int32_t day_index);
