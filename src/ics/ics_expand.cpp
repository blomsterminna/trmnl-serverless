#include <string.h>

#include "ics/ics_parser.h"
#include "ics/ics_time.h"

static bool is_holiday(int32_t day, const int32_t* hol, size_t n) {
  for (size_t i = 0; i < n; i++)
    if (hol[i] == day) return true;
  return false;
}

static int32_t sort_key(const IcsOccurrence& o) {
  return ics_days_from_civil(o.date.y, o.date.m, o.date.d) * 1440 + o.start_min;
}

int IcsParser::expand(IcsDate from, IcsDate to, const IcsDate* holidays, size_t n_holidays,
                      IcsOccurrence* out, size_t cap) const {
  if (err_ != ICS_OK || cap == 0) return 0;
  const int32_t from_day = ics_days_from_civil(from.y, from.m, from.d);
  const int32_t to_day = ics_days_from_civil(to.y, to.m, to.d);

  // Holidays as day numbers (bounded copy; extra entries beyond 64 are ignored).
  int32_t hol[64];
  size_t nh = 0;
  for (size_t i = 0; i < n_holidays && nh < 64; i++)
    hol[nh++] = ics_days_from_civil(holidays[i].y, holidays[i].m, holidays[i].d);

  size_t n = 0;
  for (size_t ei = 0; ei < n_events_ && n < cap; ei++) {
    const IcsEvent& e = events_[ei];
    const int32_t s_day = ics_fdiv(e.start_min, 1440);
    const int32_t dur = e.end_min > e.start_min ? e.end_min - e.start_min : 0;
    const int32_t last_min = dur > 0 ? e.end_min - 1 : e.start_min;  // all-day end is exclusive
    const int32_t span = ics_fdiv(last_min, 1440) - s_day;           // extra dates covered

    int32_t k = 0;
    if (e.weekly && from_day - span > s_day) k = (from_day - span - s_day) / 7;  // floor, safe

    for (;; k++) {
      const int32_t st = e.start_min + k * 7 * 1440;
      const int32_t d0 = s_day + k * 7;
      if (!e.weekly && k > 0) break;
      if (e.weekly && st > e.until_min) break;
      if (d0 > to_day) break;

      bool excluded = false;
      if (e.weekly) {
        for (uint16_t x = 0; x < e.ex_cnt; x++) {
          const int32_t ex = exdates_[e.ex_off + x];
          if (ex >= 0 ? ex == st : d0 == -ex - 1) {
            excluded = true;
            break;
          }
        }
      }
      if (!excluded) {
        for (int32_t day = d0; day <= d0 + span && n < cap; day++) {
          if (day < from_day || day > to_day) continue;
          if (e.weekly && is_holiday(day, hol, nh)) continue;
          IcsOccurrence& o = out[n++];
          int y, m, d;
          ics_civil_from_days(day, y, m, d);
          o.date.y = (int16_t)y;
          o.date.m = (uint8_t)m;
          o.date.d = (uint8_t)d;
          o.all_day = e.all_day;
          if (e.all_day) {
            o.start_min = 0;
            o.end_min = 0;
          } else {
            o.start_min = (int16_t)(day == d0 ? st - d0 * 1440 : 0);
            o.end_min = (int16_t)(day == d0 + span ? (dur > 0 ? st + dur - day * 1440 : o.start_min) : 1440);
          }
          memcpy(o.title, e.title, sizeof(o.title));
        }
      }
      if (!e.weekly) break;
    }
  }

  // Insertion sort by date, then start time (n is small).
  for (size_t i = 1; i < n; i++) {
    IcsOccurrence t = out[i];
    const int32_t key = sort_key(t);
    size_t j = i;
    while (j > 0 && sort_key(out[j - 1]) > key) {
      out[j] = out[j - 1];
      j--;
    }
    out[j] = t;
  }
  return (int)n;
}
