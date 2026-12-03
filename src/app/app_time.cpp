#include "app/app_time.h"
#include "ics/ics_time.h"

static const int64_t kEpoch2000 = 946684800;  // 2000-01-01 00:00 UTC

int32_t app_epoch_to_utc_min(int64_t epoch_s) {
  int64_t s = epoch_s - kEpoch2000;
  int64_t m = s / 60;
  if (s % 60 != 0 && s < 0) m--;
  return (int32_t)m;
}

AppLocal app_local_from_epoch(int64_t epoch_s) {
  AppLocal r;
  const int32_t lm = ics_utc_to_local_min(app_epoch_to_utc_min(epoch_s));
  const int32_t day = ics_fdiv(lm, 1440);
  const int32_t mod = lm - day * 1440;
  ics_civil_from_days(day, r.y, r.m, r.d);
  r.hh = mod / 60;
  r.mm = mod % 60;
  r.wd = ics_weekday(day);
  return r;
}

// Local minutes -> UTC minutes for a time that is neither in the spring gap nor in the autumn overlap.
static bool local_to_utc_min(int32_t local_min, int32_t& utc_min) {
  const int32_t offs[2] = {120, 180};
  for (int i = 0; i < 2; i++) {
    const int32_t u = local_min - offs[i];
    if (ics_utc_to_local_min(u) == local_min) {
      utc_min = u;
      return true;
    }
  }
  return false;
}

int64_t app_next_wake_epoch(int64_t now_epoch_s) {
  const int32_t now_utc = app_epoch_to_utc_min(now_epoch_s);
  const int32_t day0 = ics_fdiv(ics_utc_to_local_min(now_utc), 1440);
  static const int32_t targets[2] = {4 * 60, 15 * 60};
  for (int k = 0; k < 3; k++) {
    for (int t = 0; t < 2; t++) {
      int32_t u;
      if (!local_to_utc_min((day0 + k) * 1440 + targets[t], u)) continue;
      const int64_t e = kEpoch2000 + (int64_t)u * 60;
      if (e >= now_epoch_s + 60) return e;
    }
  }
  return now_epoch_s + 3 * 3600;  // unreachable for valid dates; safe fallback
}

int64_t app_local_noon_epoch(int32_t day_index) {
  int32_t u;
  if (!local_to_utc_min(day_index * 1440 + 720, u)) u = day_index * 1440 + 720 - 120;
  return kEpoch2000 + (int64_t)u * 60;
}
