#include "app/app_people.h"
#include <stdio.h>
#include <string.h>
#include "app/app_text_sv.h"
#include "ics/ics_time.h"

namespace {

struct Entry {
  int bmd, year, fi, sv;  // 0 = empty
  bool anniversary;
  const char* name;
  int nlen;
};

bool leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
int dim(int y, int m) {
  static const int d[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return (m == 2 && leap(y)) ? 29 : d[m - 1];
}

bool all_digits(const char* s, int n) {
  for (int i = 0; i < n; i++) {
    if (s[i] < '0' || s[i] > '9') return false;
  }
  return true;
}

// "" -> 0, "MMDD" -> m*100+d (29 February allowed). Returns false on any other text.
bool parse_md(const char* s, int n, int& out) {
  if (n == 0) {
    out = 0;
    return true;
  }
  if (n != 4 || !all_digits(s, 4)) return false;
  const int m = (s[0] - '0') * 10 + (s[1] - '0'), d = (s[2] - '0') * 10 + (s[3] - '0');
  if (m < 1 || m > 12 || d < 1 || d > dim(2024, m)) return false;
  out = m * 100 + d;
  return true;
}

bool parse_year(const char* s, int n, int& out) {
  if (n == 0) {
    out = 0;
    return true;
  }
  if (n != 4 || !all_digits(s, 4)) return false;
  out = (s[0] - '0') * 1000 + (s[1] - '0') * 100 + (s[2] - '0') * 10 + (s[3] - '0');
  return out >= 1900 && out <= 2099;
}

enum NameCheck { NC_OK, NC_FORMAT, NC_CHARSET };
NameCheck check_name(const char* s, int n) {
  if (n < 1 || n > 32) return NC_FORMAT;
  const unsigned char* p = (const unsigned char*)s;
  int i = 0;
  while (i < n) {
    if (p[i] < 0x20 || p[i] == 0x7F) return NC_FORMAT;
    if (p[i] < 0x80) {
      i++;
    } else if ((p[i] & 0xE0) == 0xC0 && i + 1 < n && (p[i + 1] & 0xC0) == 0x80) {
      const unsigned cp = ((p[i] & 0x1Fu) << 6) | (p[i + 1] & 0x3Fu);
      if (cp < 0x80 || cp > 0xFF) return NC_CHARSET;
      i += 2;
    } else {
      return NC_CHARSET;
    }
  }
  return NC_OK;
}

PeopleCheck parse_entry(const char* s, size_t n, Entry& e) {
  const char* f[6];
  int fl[6];
  int nf = 0;
  const char* start = s;
  for (size_t i = 0; i <= n; i++) {
    if (i == n || s[i] == ';') {
      if (nf >= 6) return PEOPLE_BAD_FORMAT;
      f[nf] = start;
      fl[nf] = (int)(s + i - start);
      nf++;
      start = s + i + 1;
    }
  }
  if (nf != 5 && nf != 6) return PEOPLE_BAD_FORMAT;
  e.anniversary = false;
  if (nf == 6) {  // kind: empty or B = birthday, A = anniversary
    if (fl[5] == 1 && f[5][0] == 'A') e.anniversary = true;
    else if (!(fl[5] == 0 || (fl[5] == 1 && f[5][0] == 'B'))) return PEOPLE_BAD_FORMAT;
  }
  const NameCheck nc = check_name(f[1], fl[1]);
  if (nc == NC_CHARSET) return PEOPLE_BAD_CHARSET;
  if (nc != NC_OK) return PEOPLE_BAD_FORMAT;
  if (!parse_md(f[0], fl[0], e.bmd) || !parse_year(f[2], fl[2], e.year) || !parse_md(f[3], fl[3], e.fi) ||
      !parse_md(f[4], fl[4], e.sv))
    return PEOPLE_BAD_FORMAT;
  if (e.bmd == 0 && e.fi == 0 && e.sv == 0) return PEOPLE_BAD_FORMAT;
  if (e.anniversary && (e.bmd == 0 || e.fi != 0 || e.sv != 0)) return PEOPLE_BAD_FORMAT;
  e.name = f[1];
  e.nlen = fl[1];
  return PEOPLE_OK;
}

// A 29 February entry is shown on 28 February in years that are not leap years.
bool matches(int md, int y, int m, int d) {
  if (md == 0) return false;
  if (md == 229 && !leap(y)) return m == 2 && d == 28;
  return md == m * 100 + d;
}

}  // namespace

PeopleCheck app_people_check(const char* people) {
  if (people == nullptr) return PEOPLE_BAD_FORMAT;
  const size_t len = strlen(people);
  if (len > APP_PEOPLE_MAX) return PEOPLE_TOO_LONG;
  const char* p = people;
  for (;;) {
    const char* bar = strchr(p, '|');
    const size_t n = bar ? (size_t)(bar - p) : strlen(p);
    Entry e;
    const PeopleCheck r = parse_entry(p, n, e);
    if (r != PEOPLE_OK) return r;
    if (!bar) break;
    p = bar + 1;
  }
  return PEOPLE_OK;
}

int app_people_upcoming(const char* people, int y, int m, int d, AppPeopleLine* out, int max) {
  if (people == nullptr || max <= 0 || app_people_check(people) != PEOPLE_OK) return 0;
  const int32_t day0 = ics_days_from_civil(y, m, d);
  int count = 0;
  for (int off = 0; off <= 15 && count < max; off++) {
    int yy, mm, dd;
    ics_civil_from_days(day0 + off, yy, mm, dd);
    for (int pass = 0; pass < 2; pass++) {  // 0 birthdays, 1 name days
      const char* p = people;
      for (;;) {
        const char* bar = strchr(p, '|');
        const size_t n = bar ? (size_t)(bar - p) : strlen(p);
        Entry e;
        parse_entry(p, n, e);  // already validated above
        const bool hit = pass == 0 ? matches(e.bmd, yy, mm, dd)
                                   : (!e.anniversary && (matches(e.fi, yy, mm, dd) || matches(e.sv, yy, mm, dd)));
        if (hit && count < max) {
          AppPeopleLine& L = out[count++];
          L.offset = off;
          const int age = (pass == 0 && e.year > 0) ? yy - e.year : 0;
          char when[24];
          if (off == 1) snprintf(when, sizeof when, "i morgon");
          else snprintf(when, sizeof when, "om %d dagar", off);
          if (pass == 0 && e.anniversary) {
            L.kind = PK_ANNIVERSARY;
            if (off == 0) {
              if (age > 0) snprintf(L.text, sizeof L.text, "Idag: %.*s, %d \303\245r! Grattis!", e.nlen, e.name, age);
              else snprintf(L.text, sizeof L.text, "Idag: %.*s! Grattis!", e.nlen, e.name);
            } else if (age > 0) {
              snprintf(L.text, sizeof L.text, "%d.%d %.*s, %d \303\245r (%s)", dd, mm, e.nlen, e.name, age, when);
            } else {
              snprintf(L.text, sizeof L.text, "%d.%d %.*s (%s)", dd, mm, e.nlen, e.name, when);
            }
          } else if (pass == 0) {
            L.kind = PK_BIRTHDAY;
            if (off == 0) {
              if (age > 0) snprintf(L.text, sizeof L.text, "Idag: Grattis %.*s, %d \303\245r!", e.nlen, e.name, age);
              else snprintf(L.text, sizeof L.text, "Idag: Grattis %.*s!", e.nlen, e.name);
            } else if (age > 0) {
              snprintf(L.text, sizeof L.text, "%d.%d %.*s fyller %d (%s)", dd, mm, e.nlen, e.name, age, when);
            } else {
              snprintf(L.text, sizeof L.text, "%d.%d %.*s fyller \303\245r (%s)", dd, mm, e.nlen, e.name, when);
            }
          } else {
            L.kind = PK_NAMEDAY;
            if (off == 0) snprintf(L.text, sizeof L.text, "Idag: Namnsdag %.*s", e.nlen, e.name);
            else snprintf(L.text, sizeof L.text, "%d.%d Namnsdag: %.*s", dd, mm, e.nlen, e.name);
          }
        }
        if (!bar) break;
        p = bar + 1;
      }
    }
  }
  return count;
}

AppCeleb app_people_icon(const char* people, int y, int m, int d) {
  bool bd0 = false, an0 = false, bd13 = false, an13 = false;
  if (people != nullptr && app_people_check(people) == PEOPLE_OK) {
    const int32_t day0 = ics_days_from_civil(y, m, d);
    for (int off = 0; off <= 3; off++) {
      int yy, mm, dd;
      ics_civil_from_days(day0 + off, yy, mm, dd);
      const char* p = people;
      for (;;) {
        const char* bar = strchr(p, '|');
        const size_t n = bar ? (size_t)(bar - p) : strlen(p);
        Entry e;
        parse_entry(p, n, e);  // already validated above
        if (matches(e.bmd, yy, mm, dd)) {
          if (e.anniversary) (off == 0 ? an0 : an13) = true;
          else (off == 0 ? bd0 : bd13) = true;
        }
        if (!bar) break;
        p = bar + 1;
      }
    }
  }
  if (bd0) return CE_CAKE;
  if (an0) return CE_HEARTS;
  if (bd13) return CE_BALLOONS;
  if (an13) return CE_HEARTS;
  if (m == 12 && d >= 1 && d <= 26) return CE_TREE;
  return CE_NONE;
}

const char* app_upcoming_empty_text(int lines, bool have_time) {
  return (have_time && lines <= 0) ? SV_NOTHING_SOON : nullptr;
}
