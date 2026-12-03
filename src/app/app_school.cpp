#include "app/app_school.h"
#include <stdio.h>
#include <string.h>
#include "app/app_holiday.h"
#include "app/app_text_sv.h"
#include "ics/ics_time.h"

namespace {

// ---- UTF-8 (Latin-1 range) helpers ----
unsigned next_cp(const char*& p) {
  const unsigned char c = (unsigned char)*p;
  if (c == 0) return 0;
  if (c < 0x80) {
    p++;
    return c;
  }
  if ((c & 0xE0) == 0xC0 && ((unsigned char)p[1] & 0xC0) == 0x80) {
    const unsigned cp = ((c & 0x1Fu) << 6) | ((unsigned char)p[1] & 0x3Fu);
    p += 2;
    return cp;
  }
  p++;
  return 0xFFFD;  // not Latin-1 UTF-8: never equal to anything useful
}
unsigned fold(unsigned cp) {  // lower case for A-Z and the Latin-1 capitals
  if (cp >= 'A' && cp <= 'Z') return cp + 32;
  if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) return cp + 32;
  return cp;
}
unsigned upper(unsigned cp) {
  if (cp >= 'a' && cp <= 'z') return cp - 32;
  if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) return cp - 32;
  return cp;
}
size_t put_cp(char* out, size_t cap, size_t n, unsigned cp) {  // appends if it fits; returns new length
  if (cp < 0x80) {
    if (n + 1 < cap) out[n++] = (char)cp;
  } else if (n + 2 < cap) {
    out[n++] = (char)(0xC0 | (cp >> 6));
    out[n++] = (char)(0x80 | (cp & 0x3F));
  }
  out[n] = '\0';
  return n;
}
bool is_letter(unsigned cp) {
  return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') || (cp >= 0xC0 && cp != 0xD7 && cp != 0xF7 && cp <= 0xFF);
}

struct Map {
  const char* key;  // upper case UTF-8
  const char* shown;
};
const Map kMap[] = {
    {"MO", "MO"},     {"MOFIA", "FI"}, {"MOFI", "FI"}, {"MA", "MA"},     {"ENA", "EN"},   {"VSPAB", "SP"},
    {"RLEV", "RE"},   {"HI", "HI"},    {"SA", "SA"},   {"GE", "GE"},     {"BI", "BI"},    {"FY", "FY"},
    {"KE", "KE"},     {"H\303\204", "H\303\204"},      {"OM", "OM"},     {"GY", "GY"},    {"VGY", "valGY"},
    {"BK", "BK"},     {"VTBK", "BK"},  {"MU", "MU"},   {"SL", "SL"},     {"EL", "EL"},
};

// Prefix "<name>:" (case-insensitive, Latin-1 aware). Returns the text after the colon (spaces trimmed), or
// nullptr when the summary does not start with the name.
const char* after_prefix(const char* summary, const char* name) {
  if (name == nullptr || name[0] == '\0') return nullptr;
  const char* s = summary;
  const char* n = name;
  while (*n) {
    const unsigned a = next_cp(n);
    const unsigned b = next_cp(s);
    if (b == 0 || fold(a) != fold(b)) return nullptr;
  }
  while (*s == ' ') s++;
  if (*s != ':') return nullptr;
  s++;
  while (*s == ' ') s++;
  return s;
}

// "Prov" followed by a non-letter or the end (so "Prov i matematik" yes, "Provsmakning" no).
bool starts_prov(const char* t) {
  static const char* const w = "prov";
  const char* p = t;
  for (int i = 0; i < 4; i++) {
    const unsigned c = next_cp(p);
    if (fold(c) != (unsigned)w[i]) return false;
  }
  const char* q = p;
  const unsigned c = next_cp(q);
  return c == 0 || !is_letter(c);
}

void put_item(SchoolItem* items, int& n, int& cut, const IcsOccurrence& o, const char* text) {
  if (n >= SCHOOL_MAX_ITEMS) {
    cut++;
    return;
  }
  SchoolItem& it = items[n++];
  it.all_day = o.all_day;
  it.start_min = o.start_min;
  strncpy(it.text, text, sizeof it.text - 1);
  it.text[sizeof it.text - 1] = '\0';
}

}  // namespace

void app_subject_code(const char* summary, char* out, size_t cap, bool* hidden) {
  if (hidden) *hidden = false;
  if (cap == 0) return;
  out[0] = '\0';
  char key[40];
  size_t kn = 0;
  key[0] = '\0';
  const char* p = summary ? summary : "";
  unsigned chars = 0;
  char unk[14];
  size_t un = 0;
  unk[0] = '\0';
  for (;;) {
    const unsigned char c = (unsigned char)*p;
    if (c == 0 || c == '.' || c == ' ' || c == '(' || (c >= '0' && c <= '9')) break;
    const unsigned cp = upper(next_cp(p));
    if (kn + 3 < sizeof key) kn = put_cp(key, sizeof key, kn, cp);
    if (chars < 6) un = put_cp(unk, sizeof unk, un, cp);
    chars++;
  }
  if (kn == 0) {
    snprintf(out, cap, "?");
    return;
  }
  // Hidden like "Varattu": the code VARATTU and any code starting with RESERV (RESERVERAD, ...), any case.
  if (hidden && (strcmp(key, "VARATTU") == 0 || strncmp(key, "RESERV", 6) == 0)) *hidden = true;
  for (unsigned i = 0; i < sizeof kMap / sizeof kMap[0]; i++) {
    if (strcmp(key, kMap[i].key) == 0) {
      snprintf(out, cap, "%s", kMap[i].shown);
      return;
    }
  }
  snprintf(out, cap, "%s", unk);
}

int32_t app_school_shown_day(const AppLocal& now, int& offset) {
  const int32_t today = ics_days_from_civil(now.y, now.m, now.d);
  if (now.hh < 12) {
    offset = 0;
    return today;
  }
  const int32_t next = app_next_school_day(today);
  offset = (int)(next - today);
  return next;
}

void app_school_clear(SchoolDay& d) { memset(&d, 0, sizeof d); }

static void set_names(SchoolDay& d, const char* const names[SCHOOL_BOXES]) {
  for (int i = 0; i < SCHOOL_BOXES; i++) {
    SchoolBox& b = d.box[i];
    b.first_start = b.last_end = -1;
    if (names[i] != nullptr && names[i][0] != '\0') {
      b.present = true;
      strncpy(b.name, names[i], sizeof b.name - 1);
    }
  }
}

void app_names_only(SchoolDay& d, const char* n1, const char* n2, const char* n3) {
  app_school_clear(d);
  const char* names[SCHOOL_BOXES] = {n1, n2, n3};
  set_names(d, names);
}

void app_school_begin(SchoolDay& d, const AppLocal& now, const char* n1, const char* n2, const char* n3) {
  app_school_clear(d);
  const char* names[SCHOOL_BOXES] = {n1, n2, n3};
  set_names(d, names);
  d.day = app_school_shown_day(now, d.offset);
  d.next_day = app_next_school_day(d.day);
  d.valid = true;
  const char* hol = app_holiday_name(d.day);
  d.box[0].holiday = hol;  // the third box (family only) is unaffected
  d.box[1].holiday = hol;
}

void app_school_add_lessons(SchoolBox& b, const IcsOccurrence* occ, int n, int32_t day) {
  int last_idx = -1;
  char prev[14] = {0};
  for (int i = 0; i < n; i++) {
    const IcsOccurrence& o = occ[i];
    if (o.all_day || ics_days_from_civil(o.date.y, o.date.m, o.date.d) != day) continue;
    char code[14];
    bool hidden = false;
    app_subject_code(o.title, code, sizeof code, &hidden);
    if (hidden) continue;
    if (b.first_start < 0 || o.start_min < b.first_start) b.first_start = o.start_min;
    if (o.end_min > b.last_end) b.last_end = o.end_min;
    if (last_idx >= 0 && strcmp(prev, code) == 0) {  // consecutive, same code: merge
      if (o.end_min > b.lessons[last_idx].end_min) b.lessons[last_idx].end_min = o.end_min;
      continue;
    }
    strncpy(prev, code, sizeof prev - 1);
    if (b.n_lessons >= SCHOOL_MAX_LESSONS) {
      b.lessons_cut++;
      last_idx = -1;
      continue;
    }
    SchoolLesson& l = b.lessons[b.n_lessons];
    l.start_min = o.start_min;
    l.end_min = o.end_min;
    snprintf(l.code, sizeof l.code, "%s", code);
    last_idx = b.n_lessons++;
  }
}

void app_school_route_family(SchoolDay& d, const IcsOccurrence* occ, int n) {
  for (int i = 0; i < n; i++) {
    const IcsOccurrence& o = occ[i];
    const int32_t day = ics_days_from_civil(o.date.y, o.date.m, o.date.d);
    if (day != d.day && day != d.next_day) continue;
    int target = -1;
    const char* text = o.title;
    for (int k = 0; k < SCHOOL_BOXES; k++) {
      const char* rest = d.box[k].present ? after_prefix(o.title, d.box[k].name) : nullptr;
      if (rest != nullptr) {
        target = k;
        text = rest;
        break;
      }
    }
    if (day == d.next_day && day != d.day) {
      if (target >= 0 && starts_prov(text)) d.box[target].exam_next = true;
      continue;
    }
    if (target >= 0) put_item(d.box[target].items, d.box[target].n_items, d.box[target].items_cut, o, text);
    else put_item(d.all, d.n_all, d.all_cut, o, text);
  }
}

AppWalk app_walk(const SchoolDay& d) {
  if (!d.valid) return WALK_NONE;
  const SchoolBox& a = d.box[0];
  const SchoolBox& b = d.box[1];
  if (!a.present || !b.present || !a.ok || !b.ok) return WALK_NONE;
  const bool sa = a.holiday == nullptr && a.n_lessons > 0;
  const bool sb = b.holiday == nullptr && b.n_lessons > 0;
  if (!sa && !sb) return WALK_NONE;  // no school for both: no suggestion
  if (d.family_ok && a.exam_next != b.exam_next) return a.exam_next ? WALK_CHILD2 : WALK_CHILD1;  // exam eve
  if (!sa) return WALK_CHILD1;  // no school for one child: that child walks
  if (!sb) return WALK_CHILD2;
  if (a.last_end != b.last_end) return a.last_end < b.last_end ? WALK_CHILD1 : WALK_CHILD2;
  return (d.day % 2 == 0) ? WALK_CHILD1 : WALK_CHILD2;  // tie: alternate by day number parity
}

void app_walk_text(const SchoolDay& d, AppWalk w, char* out, size_t cap) {
  if (cap == 0) return;
  out[0] = '\0';
  if (w == WALK_NONE) return;
  const char* name = d.box[w == WALK_CHILD1 ? 0 : 1].name;
  snprintf(out, cap, "F\303\266rslag: %s g\303\245r ut med Bud efter skolan", name);
}

void app_fmt_hm(char* out, size_t cap, int minutes) { snprintf(out, cap, "%d.%02d", minutes / 60, minutes % 60); }

void app_fmt_hours(char* out, size_t cap, int first, int last) {
  char a[12], b[12];
  app_fmt_hm(a, sizeof a, first);
  app_fmt_hm(b, sizeof b, last);
  snprintf(out, cap, "%s-%s", a, b);
}

void app_school_heading(const SchoolDay& d, char* out, size_t cap) {
  if (cap == 0) return;
  out[0] = '\0';
  if (!d.valid) return;
  const int wd = ics_weekday(d.day);
  if (d.offset == 0) {
    snprintf(out, cap, "Idag");
  } else if (d.offset == 1) {
    snprintf(out, cap, "Imorgon");
  } else if (d.offset <= 6) {
    snprintf(out, cap, "%s", sv_weekday(wd));
  } else {
    int y, m, dd;
    ics_civil_from_days(d.day, y, m, dd);
    snprintf(out, cap, "%s %d.%d", sv_weekday(wd), dd, m);
  }
}

const char* app_school_empty_text(const SchoolDay& d, int box, char* buf, size_t cap) {
  if (box < 0 || box >= SCHOOL_BOXES || !d.valid) return nullptr;
  const SchoolBox& b = d.box[box];
  if (!b.present || !b.ok) return nullptr;
  if (box < 2) {
    if (b.holiday != nullptr || b.n_lessons > 0) return nullptr;
    return "Ingen skola";
  }
  if (b.n_items > 0) return nullptr;
  if (d.offset == 0) return "Inget idag";
  if (d.offset == 1) return "Inget imorgon";
  char wd[16];
  snprintf(wd, sizeof wd, "%s", sv_weekday(ics_weekday(d.day)));
  if (wd[0] >= 'A' && wd[0] <= 'Z') wd[0] = (char)(wd[0] + 32);
  snprintf(buf, cap, "Inget p\303\245 %s", wd);
  return buf;
}

void app_item_line(const SchoolItem& it, char* out, size_t cap) {
  if (it.all_day) {
    snprintf(out, cap, "! %s", it.text);
  } else {
    char t[12];
    app_fmt_hm(t, sizeof t, it.start_min);
    snprintf(out, cap, "! %s %s", t, it.text);
  }
}
