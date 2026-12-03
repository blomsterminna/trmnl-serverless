// SPEC-0006 host tests: subject codes, merge, day selection, holidays, family routing and rule C.
// Synthetic names, subjects and times only.
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "app/app_holiday.h"
#include "app/app_school.h"
#include "ics/ics_time.h"

static int day_of(int y, int m, int d) { return ics_days_from_civil(y, m, d); }

static AppLocal local(int y, int m, int d, int hh, int mm) {
  AppLocal l;
  l.y = y;
  l.m = m;
  l.d = d;
  l.hh = hh;
  l.mm = mm;
  l.wd = ics_weekday(day_of(y, m, d));
  return l;
}

static IcsOccurrence occ(int y, int m, int d, int s, int e, const char* title, bool all_day = false) {
  IcsOccurrence o;
  memset(&o, 0, sizeof o);
  o.date.y = (int16_t)y;
  o.date.m = (uint8_t)m;
  o.date.d = (uint8_t)d;
  o.start_min = (int16_t)s;
  o.end_min = (int16_t)e;
  o.all_day = all_day;
  snprintf(o.title, sizeof o.title, "%s", title);
  return o;
}

static bool latin1_ok(const char* s) {
  const unsigned char* p = (const unsigned char*)s;
  while (*p) {
    if (*p < 0x80) p++;
    else if ((*p & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80 && (((*p & 0x1F) << 6) | (p[1] & 0x3F)) <= 0xFF) p += 2;
    else return false;
  }
  return true;
}

static const char* code_of(const char* summary, bool* hidden = nullptr) {
  static char c[16];
  app_subject_code(summary, c, sizeof c, hidden);
  return c;
}

static void test_subject_codes_table(void) {
  static const char* const pairs[][2] = {
      {"MO.7 xx", "MO"},   {"MOFIA 3", "FI"},  {"MOFI.2", "FI"},   {"MA.7 grupp", "MA"}, {"MA7 (grupp, sal)", "MA"},
      {"ENA.2", "EN"},     {"VSPAB 1", "SP"},  {"RLEV.1", "RE"},   {"HI", "HI"},          {"SA.3", "SA"},
      {"GE 2", "GE"},      {"BI.1", "BI"},     {"FY.4", "FY"},     {"KE.2", "KE"},        {"H\303\204.2", "H\303\204"},
      {"OM 1", "OM"},      {"GY.1", "GY"},     {"VGY1", "valGY"},  {"VGY.2 x", "valGY"},  {"BK.1", "BK"},
      {"VTBK 2", "BK"},    {"MU.1", "MU"},     {"SL (x)", "SL"},   {"EL.1", "EL"},
      {"ma.7 grupp", "MA"}, {"mofia 3", "FI"}, {"h\303\244.2", "H\303\204"},                  // lower case
  };
  for (size_t i = 0; i < sizeof pairs / sizeof pairs[0]; i++) {
    TEST_ASSERT_EQUAL_STRING(pairs[i][1], code_of(pairs[i][0]));
    TEST_ASSERT_TRUE(latin1_ok(code_of(pairs[i][0])));
  }
}

static void test_subject_codes_unknown_hidden_empty(void) {
  TEST_ASSERT_EQUAL_STRING("XYZ", code_of("xyz.3 q"));                    // unknown: the code itself
  TEST_ASSERT_EQUAL_STRING("ABCDEF", code_of("ABCDEFGH.1"));              // at most 6 characters
  TEST_ASSERT_EQUAL_STRING("\303\205\303\204\303\226ABC", code_of("\303\245\303\244\303\266abcdef.1"));  // 6 characters, not bytes
  TEST_ASSERT_EQUAL_STRING("?", code_of("123"));                          // no letters before the digit
  TEST_ASSERT_EQUAL_STRING("?", code_of(""));
  TEST_ASSERT_EQUAL_STRING("?", code_of(" MA"));
  TEST_ASSERT_EQUAL_STRING("?", code_of("(MA)"));
  bool hidden = false;
  code_of("Varattu", &hidden);
  TEST_ASSERT_TRUE(hidden);
  code_of("VARATTU (x)", &hidden);
  TEST_ASSERT_TRUE(hidden);
  code_of("varattu.1", &hidden);
  TEST_ASSERT_TRUE(hidden);
  code_of("VarattuX", &hidden);  // a different word is not hidden
  TEST_ASSERT_FALSE(hidden);
  code_of("MA.1", &hidden);
  TEST_ASSERT_FALSE(hidden);
}

static void test_reserved_codes_hidden(void) {
  bool hidden = false;
  static const char* const hide[] = {"Reserverad", "RESERVERAD", "RESERVERAD (x)", "reserv.1", "Reserv", "ReSeRv 3", "RESERVERAD.2 grupp"};
  for (size_t i = 0; i < sizeof hide / sizeof hide[0]; i++) {
    hidden = false;
    code_of(hide[i], &hidden);
    TEST_ASSERT_TRUE(hidden);
  }
  static const char* const keep[] = {"RESE", "RES", "MA.1", "Varat", "VarattuX", "RLEV.1", "Reser"};
  for (size_t i = 0; i < sizeof keep / sizeof keep[0]; i++) {
    hidden = true;
    code_of(keep[i], &hidden);
    TEST_ASSERT_FALSE(hidden);
  }
  // A reserved lesson counts for neither the hours nor the last lesson end.
  SchoolBox b;
  memset(&b, 0, sizeof b);
  b.first_start = b.last_end = -1;
  const IcsOccurrence o[] = {
      occ(2026, 12, 1, 7 * 60, 7 * 60 + 45, "RESERVERAD"),    // before the first real lesson
      occ(2026, 12, 1, 8 * 60 + 20, 9 * 60 + 5, "MA.7 g"),
      occ(2026, 12, 1, 12 * 60 + 30, 13 * 60 + 15, "Reserverad (x)"),
      occ(2026, 12, 1, 13 * 60 + 20, 15 * 60, "reserv.2"),
  };
  app_school_add_lessons(b, o, 4, day_of(2026, 12, 1));
  TEST_ASSERT_EQUAL_INT(1, b.n_lessons);
  TEST_ASSERT_EQUAL_INT(8 * 60 + 20, b.first_start);
  TEST_ASSERT_EQUAL_INT(9 * 60 + 5, b.last_end);
  char h[24];
  app_fmt_hours(h, sizeof h, b.first_start, b.last_end);
  TEST_ASSERT_EQUAL_STRING("8.20-9.05", h);
  // Only reserved lessons: no lessons, no hours.
  SchoolBox e;
  memset(&e, 0, sizeof e);
  e.first_start = e.last_end = -1;
  const IcsOccurrence v[] = {occ(2026, 12, 1, 480, 540, "RESERVERAD")};
  app_school_add_lessons(e, v, 1, day_of(2026, 12, 1));
  TEST_ASSERT_EQUAL_INT(0, e.n_lessons);
  TEST_ASSERT_EQUAL_INT(-1, e.first_start);
  TEST_ASSERT_EQUAL_INT(-1, e.last_end);
}

static void test_reserved_does_not_change_rule_c(void) {
  SchoolDay d;
  app_school_begin(d, local(2026, 12, 1, 4, 0), "Alfa", "Beta", "");
  d.box[0].ok = d.box[1].ok = true;
  d.family_ok = true;
  // Child 1 really ends at 13:15 but has a RESERVERAD entry until 15:00; child 2 ends at 14:20.
  const IcsOccurrence a[] = {occ(2026, 12, 1, 8 * 60, 13 * 60 + 15, "MA.1"), occ(2026, 12, 1, 13 * 60 + 20, 15 * 60, "RESERVERAD")};
  const IcsOccurrence b[] = {occ(2026, 12, 1, 8 * 60, 14 * 60 + 20, "MA.1")};
  app_school_add_lessons(d.box[0], a, 2, d.day);
  app_school_add_lessons(d.box[1], b, 1, d.day);
  TEST_ASSERT_EQUAL_INT(13 * 60 + 15, d.box[0].last_end);
  TEST_ASSERT_EQUAL_INT(WALK_CHILD1, app_walk(d));  // child 1 ends earlier; the reserved entry does not count
  // A day with only reserved lessons is "no school" for rule C.
  SchoolDay e;
  app_school_begin(e, local(2026, 12, 1, 4, 0), "Alfa", "Beta", "");
  e.box[0].ok = e.box[1].ok = true;
  const IcsOccurrence r[] = {occ(2026, 12, 1, 8 * 60, 14 * 60, "RESERVERAD")};
  app_school_add_lessons(e.box[0], r, 1, e.day);
  app_school_add_lessons(e.box[1], b, 1, e.day);
  TEST_ASSERT_EQUAL_INT(WALK_CHILD1, app_walk(e));  // child 1 has no school: walks
}

static void test_merge_and_hours(void) {
  SchoolBox b;
  memset(&b, 0, sizeof b);
  b.first_start = b.last_end = -1;
  const IcsOccurrence o[] = {
      occ(2026, 12, 1, 8 * 60 + 20, 9 * 60 + 5, "MA.7 g"),       occ(2026, 12, 1, 9 * 60 + 15, 10 * 60, "MA.7 g"),
      occ(2026, 12, 1, 10 * 60 + 15, 11 * 60, "MOFIA 3"),         occ(2026, 12, 1, 11 * 60 + 5, 11 * 60 + 50, "MOFI.2"),
      occ(2026, 12, 1, 12 * 60 + 30, 13 * 60 + 15, "MA.7 g"),     occ(2026, 12, 1, 13 * 60 + 20, 14 * 60 + 20, "Varattu"),
      occ(2026, 12, 2, 8 * 60, 9 * 60, "BI.1"),                    // another day: ignored
      occ(2026, 12, 1, 0, 0, "Utflykt", true),                      // all-day: not a lesson
  };
  app_school_add_lessons(b, o, 8, day_of(2026, 12, 1));
  TEST_ASSERT_EQUAL_INT(3, b.n_lessons);
  TEST_ASSERT_EQUAL_STRING("MA", b.lessons[0].code);
  TEST_ASSERT_EQUAL_INT(8 * 60 + 20, b.lessons[0].start_min);   // merged at the first start
  TEST_ASSERT_EQUAL_INT(10 * 60, b.lessons[0].end_min);
  TEST_ASSERT_EQUAL_STRING("FI", b.lessons[1].code);            // MOFIA and MOFI merge after mapping
  TEST_ASSERT_EQUAL_INT(10 * 60 + 15, b.lessons[1].start_min);
  TEST_ASSERT_EQUAL_INT(11 * 60 + 50, b.lessons[1].end_min);
  TEST_ASSERT_EQUAL_STRING("MA", b.lessons[2].code);            // not consecutive with the first MA
  TEST_ASSERT_EQUAL_INT(8 * 60 + 20, b.first_start);
  TEST_ASSERT_EQUAL_INT(13 * 60 + 15, b.last_end);              // Varattu does not count
  char h[24];
  app_fmt_hours(h, sizeof h, b.first_start, b.last_end);
  TEST_ASSERT_EQUAL_STRING("8.20-13.15", h);
  app_fmt_hours(h, sizeof h, 8 * 60 + 20, 14 * 60 + 20);
  TEST_ASSERT_EQUAL_STRING("8.20-14.20", h);
  app_fmt_hm(h, sizeof h, 14 * 60 + 5);
  TEST_ASSERT_EQUAL_STRING("14.05", h);
  // Only hidden lessons: no lessons, no hours.
  SchoolBox e;
  memset(&e, 0, sizeof e);
  e.first_start = e.last_end = -1;
  const IcsOccurrence v[] = {occ(2026, 12, 1, 480, 540, "Varattu")};
  app_school_add_lessons(e, v, 1, day_of(2026, 12, 1));
  TEST_ASSERT_EQUAL_INT(0, e.n_lessons);
  TEST_ASSERT_EQUAL_INT(-1, e.first_start);
}

static void test_lesson_cap(void) {
  SchoolBox b;
  memset(&b, 0, sizeof b);
  b.first_start = b.last_end = -1;
  static const char* const names[] = {"MA", "FI", "EN", "SA", "BI", "FY", "KE", "GE", "HI", "MU", "SL", "EL", "OM", "GY"};
  IcsOccurrence o[14];
  for (int i = 0; i < 14; i++) o[i] = occ(2026, 12, 1, 480 + i * 50, 520 + i * 50, names[i]);
  app_school_add_lessons(b, o, 14, day_of(2026, 12, 1));
  TEST_ASSERT_EQUAL_INT(SCHOOL_MAX_LESSONS, b.n_lessons);
  TEST_ASSERT_EQUAL_INT(2, b.lessons_cut);
}

static void test_day_selection(void) {
  int off = -1;
  // Tuesday 2026-12-01: before 12:00 today, from 12:00 the next school day.
  TEST_ASSERT_EQUAL_INT(day_of(2026, 12, 1), app_school_shown_day(local(2026, 12, 1, 4, 0), off));
  TEST_ASSERT_EQUAL_INT(0, off);
  TEST_ASSERT_EQUAL_INT(day_of(2026, 12, 1), app_school_shown_day(local(2026, 12, 1, 11, 59), off));
  TEST_ASSERT_EQUAL_INT(0, off);
  TEST_ASSERT_EQUAL_INT(day_of(2026, 12, 2), app_school_shown_day(local(2026, 12, 1, 12, 0), off));
  TEST_ASSERT_EQUAL_INT(1, off);
  TEST_ASSERT_EQUAL_INT(day_of(2026, 12, 2), app_school_shown_day(local(2026, 12, 1, 15, 0), off));
  // Friday afternoon: Monday. Saturday and Sunday afternoons: Monday. Weekend mornings: that day.
  TEST_ASSERT_EQUAL_INT(day_of(2026, 11, 30), app_school_shown_day(local(2026, 11, 27, 15, 0), off));
  TEST_ASSERT_EQUAL_INT(3, off);
  TEST_ASSERT_EQUAL_INT(day_of(2026, 11, 28), app_school_shown_day(local(2026, 11, 28, 4, 0), off));  // Saturday morning
  TEST_ASSERT_EQUAL_INT(0, off);
  TEST_ASSERT_EQUAL_INT(day_of(2026, 11, 30), app_school_shown_day(local(2026, 11, 28, 15, 0), off));
  TEST_ASSERT_EQUAL_INT(2, off);
  TEST_ASSERT_EQUAL_INT(day_of(2026, 11, 30), app_school_shown_day(local(2026, 11, 29, 15, 0), off));  // Sunday
  TEST_ASSERT_EQUAL_INT(1, off);
  // Holidays are skipped: Friday 18 December afternoon -> Thursday 7 January 2027 (Jullov 19.12-6.1).
  TEST_ASSERT_EQUAL_INT(day_of(2027, 1, 7), app_school_shown_day(local(2026, 12, 18, 15, 0), off));
  TEST_ASSERT_EQUAL_INT(20, off);
  TEST_ASSERT_EQUAL_INT(day_of(2026, 12, 18), app_school_shown_day(local(2026, 12, 17, 15, 0), off));  // Thursday -> Friday
  TEST_ASSERT_EQUAL_INT(1, off);
}

static void test_headings(void) {
  SchoolDay d;
  char h[40];
  app_school_begin(d, local(2026, 12, 1, 4, 0), "A", "B", "");
  app_school_heading(d, h, sizeof h);
  TEST_ASSERT_EQUAL_STRING("Idag", h);
  app_school_begin(d, local(2026, 12, 1, 15, 0), "A", "B", "");
  app_school_heading(d, h, sizeof h);
  TEST_ASSERT_EQUAL_STRING("Imorgon", h);
  app_school_begin(d, local(2026, 11, 27, 15, 0), "A", "B", "");  // Friday afternoon: Monday
  app_school_heading(d, h, sizeof h);
  TEST_ASSERT_EQUAL_STRING("M\303\245ndag", h);
  app_school_begin(d, local(2026, 12, 18, 15, 0), "A", "B", "");  // after Jullov
  app_school_heading(d, h, sizeof h);
  TEST_ASSERT_EQUAL_STRING("Torsdag 7.1", h);
  TEST_ASSERT_TRUE(latin1_ok(h));
}

static void test_holiday_table(void) {
  struct C {
    int y, m, d;
    const char* name;
  };
  static const C hol[] = {
      {2026, 10, 12, "H\303\266stlov"},  {2026, 10, 18, "H\303\266stlov"},  {2026, 12, 19, "Jullov"}, {2026, 12, 31, "Jullov"},
      {2027, 1, 1, "Jullov"},            {2027, 1, 6, "Jullov"},            {2027, 2, 22, "Sportlov"}, {2027, 2, 28, "Sportlov"},
      {2027, 3, 26, "L\303\245ngfredag"}, {2027, 3, 29, "Annandag p\303\245sk"}, {2027, 5, 6, "Kristi himmelsf\303\244rd"},
      {2027, 6, 6, "Sommarlov"},         {2027, 8, 10, "Sommarlov"},
  };
  for (size_t i = 0; i < sizeof hol / sizeof hol[0]; i++) {
    const char* n = app_holiday_name(day_of(hol[i].y, hol[i].m, hol[i].d));
    TEST_ASSERT_NOT_NULL(n);
    TEST_ASSERT_EQUAL_STRING(hol[i].name, n);
    TEST_ASSERT_TRUE(latin1_ok(n));
  }
  // Just outside each range.
  static const C none[] = {{2026, 10, 9, ""},  {2026, 10, 19, ""}, {2026, 12, 18, ""}, {2027, 1, 7, ""},  {2027, 2, 19, ""},
                           {2027, 3, 1, ""},   {2027, 3, 25, ""},  {2027, 3, 30, ""},  {2027, 5, 5, ""},  {2027, 5, 7, ""},
                           {2027, 6, 5, ""},   {2027, 8, 11, ""}};
  for (size_t i = 0; i < sizeof none / sizeof none[0]; i++)
    TEST_ASSERT_NULL(app_holiday_name(day_of(none[i].y, none[i].m, none[i].d)));
}

static void test_jullov_boundaries(void) {
  TEST_ASSERT_TRUE(app_is_school_day(day_of(2026, 12, 18)));    // Friday before
  TEST_ASSERT_FALSE(app_is_school_day(day_of(2026, 12, 19)));   // Saturday, first day of Jullov
  TEST_ASSERT_FALSE(app_is_school_day(day_of(2026, 12, 21)));   // Monday inside
  TEST_ASSERT_FALSE(app_is_school_day(day_of(2027, 1, 6)));     // Wednesday, last day
  TEST_ASSERT_TRUE(app_is_school_day(day_of(2027, 1, 7)));      // Thursday after
  TEST_ASSERT_EQUAL_INT(day_of(2027, 1, 7), app_next_school_day(day_of(2026, 12, 18)));
  TEST_ASSERT_EQUAL_INT(day_of(2027, 1, 7), app_next_school_day(day_of(2026, 12, 24)));
  TEST_ASSERT_EQUAL_INT(day_of(2027, 1, 7), app_next_school_day(day_of(2027, 1, 5)));
  TEST_ASSERT_EQUAL_INT(day_of(2027, 1, 8), app_next_school_day(day_of(2027, 1, 7)));
}

static void test_next_school_day_other_holidays(void) {
  TEST_ASSERT_EQUAL_INT(day_of(2027, 5, 7), app_next_school_day(day_of(2027, 5, 5)));    // Kristi himmelsfärd skipped
  TEST_ASSERT_EQUAL_INT(day_of(2027, 3, 30), app_next_school_day(day_of(2027, 3, 25)));  // Långfredag and Annandag påsk
  TEST_ASSERT_EQUAL_INT(day_of(2027, 3, 1), app_next_school_day(day_of(2027, 2, 19)));   // Sportlov
  TEST_ASSERT_EQUAL_INT(day_of(2026, 10, 19), app_next_school_day(day_of(2026, 10, 9)));  // Höstlov
  TEST_ASSERT_EQUAL_INT(day_of(2027, 8, 11), app_next_school_day(day_of(2027, 6, 4)));   // Sommarlov
  TEST_ASSERT_FALSE(app_is_school_day(day_of(2026, 12, 5)));                              // Saturday
  TEST_ASSERT_FALSE(app_is_school_day(day_of(2026, 12, 6)));                              // Sunday
}

static void test_begin_holidays_on_wilma_boxes_only(void) {
  SchoolDay d;
  app_school_begin(d, local(2026, 12, 22, 8, 0), "Alfa", "Beta", "Gamma");  // Tuesday inside Jullov
  TEST_ASSERT_TRUE(d.valid);
  TEST_ASSERT_EQUAL_STRING("Jullov", d.box[0].holiday);
  TEST_ASSERT_EQUAL_STRING("Jullov", d.box[1].holiday);
  TEST_ASSERT_NULL(d.box[2].holiday);  // the family-only box is unaffected
  TEST_ASSERT_EQUAL_INT(day_of(2027, 1, 7), d.next_day);
  app_school_begin(d, local(2026, 12, 1, 8, 0), "Alfa", "", "");  // names not configured: no boxes
  TEST_ASSERT_TRUE(d.box[0].present);
  TEST_ASSERT_FALSE(d.box[1].present);
  TEST_ASSERT_FALSE(d.box[2].present);
  TEST_ASSERT_NULL(d.box[0].holiday);
}

static SchoolDay make_day(void) {
  SchoolDay d;
  app_school_begin(d, local(2026, 12, 1, 4, 0), "Alfa", "Beta", "Gamma");  // Tuesday, shown day 2026-12-01
  for (int i = 0; i < 3; i++) d.box[i].ok = true;
  d.family_ok = true;
  return d;
}

static void test_family_routing(void) {
  SchoolDay d = make_day();
  const IcsOccurrence o[] = {
      occ(2026, 12, 1, 0, 0, "Alfa: Prov i matematik", true),
      occ(2026, 12, 1, 9 * 60, 10 * 60, "ALFA : Utflykt"),          // case-insensitive, space before the colon
      occ(2026, 12, 1, 0, 0, "beta:L\303\244xf\303\266rh\303\266r", true),  // no space after the colon
      occ(2026, 12, 1, 0, 0, "Gamma: Simhall", true),
      occ(2026, 12, 1, 0, 0, "Alfabet: Hej", true),                  // not a name followed by a colon: shared
      occ(2026, 12, 1, 8 * 60, 9 * 60, "Familjem\303\266te"),        // no prefix: shared
      occ(2026, 12, 5, 0, 0, "Alfa: Annan dag", true),               // neither the shown day nor the next school day
  };
  app_school_route_family(d, o, 7);
  TEST_ASSERT_EQUAL_INT(2, d.box[0].n_items);
  TEST_ASSERT_EQUAL_STRING("Prov i matematik", d.box[0].items[0].text);
  TEST_ASSERT_TRUE(d.box[0].items[0].all_day);
  TEST_ASSERT_EQUAL_STRING("Utflykt", d.box[0].items[1].text);
  TEST_ASSERT_FALSE(d.box[0].items[1].all_day);
  TEST_ASSERT_EQUAL_INT(1, d.box[1].n_items);
  TEST_ASSERT_EQUAL_STRING("L\303\244xf\303\266rh\303\266r", d.box[1].items[0].text);
  TEST_ASSERT_EQUAL_INT(1, d.box[2].n_items);
  TEST_ASSERT_EQUAL_STRING("Simhall", d.box[2].items[0].text);
  TEST_ASSERT_EQUAL_INT(2, d.n_all);
  TEST_ASSERT_EQUAL_STRING("Alfabet: Hej", d.all[0].text);
  TEST_ASSERT_EQUAL_STRING("Familjem\303\266te", d.all[1].text);
  char line[64];
  app_item_line(d.box[0].items[0], line, sizeof line);
  TEST_ASSERT_EQUAL_STRING("! Prov i matematik", line);
  app_item_line(d.box[0].items[1], line, sizeof line);
  TEST_ASSERT_EQUAL_STRING("! 9.00 Utflykt", line);
}

static void test_family_routing_latin1_names_and_overlap(void) {
  SchoolDay d;
  app_school_begin(d, local(2026, 12, 1, 4, 0), "Sam", "Alex", "\303\226si");
  const IcsOccurrence o[] = {occ(2026, 12, 1, 0, 0, "Alex: Ett", true), occ(2026, 12, 1, 0, 0, "Sam: Tv\303\245", true),
                             occ(2026, 12, 1, 0, 0, "\303\266si: Tre", true)};
  app_school_route_family(d, o, 3);
  TEST_ASSERT_EQUAL_INT(1, d.box[0].n_items);
  TEST_ASSERT_EQUAL_STRING("Tv\303\245", d.box[0].items[0].text);
  TEST_ASSERT_EQUAL_INT(1, d.box[1].n_items);
  TEST_ASSERT_EQUAL_STRING("Ett", d.box[1].items[0].text);
  TEST_ASSERT_EQUAL_INT(1, d.box[2].n_items);                    // \303\266 = o-umlaut matches \303\226 = O-umlaut
  TEST_ASSERT_EQUAL_STRING("Tre", d.box[2].items[0].text);
  TEST_ASSERT_EQUAL_INT(0, d.n_all);
}

static void test_family_item_cap(void) {
  SchoolDay d = make_day();
  IcsOccurrence o[6];
  for (int i = 0; i < 6; i++) o[i] = occ(2026, 12, 1, 0, 0, "Alfa: x", true);
  app_school_route_family(d, o, 6);
  TEST_ASSERT_EQUAL_INT(SCHOOL_MAX_ITEMS, d.box[0].n_items);
  TEST_ASSERT_EQUAL_INT(2, d.box[0].items_cut);
}

static void test_exam_eve_detection(void) {
  SchoolDay d = make_day();  // shown 2026-12-01, next school day 2026-12-02
  const IcsOccurrence o[] = {
      occ(2026, 12, 2, 0, 0, "Alfa: Prov i NO", true),     // child 1 exam tomorrow
      occ(2026, 12, 2, 0, 0, "Beta: Provsmakning", true),  // not an exam
      occ(2026, 12, 2, 0, 0, "Prov utan prefix", true),    // no prefix: nobody's exam
  };
  app_school_route_family(d, o, 3);
  TEST_ASSERT_TRUE(d.box[0].exam_next);
  TEST_ASSERT_FALSE(d.box[1].exam_next);
  TEST_ASSERT_EQUAL_INT(0, d.n_all);          // next-day items are not shown today
  TEST_ASSERT_EQUAL_INT(0, d.box[0].n_items);
  SchoolDay e = make_day();
  const IcsOccurrence p[] = {occ(2026, 12, 2, 0, 0, "beta: prov", true)};  // lower case, ends the text
  app_school_route_family(e, p, 1);
  TEST_ASSERT_TRUE(e.box[1].exam_next);
  const IcsOccurrence q[] = {occ(2026, 12, 2, 0, 0, "Beta: Prov: kemi", true)};  // "Prov" then punctuation
  SchoolDay f = make_day();
  app_school_route_family(f, q, 1);
  TEST_ASSERT_TRUE(f.box[1].exam_next);
  // Friday: the next school day is Monday.
  SchoolDay g;
  app_school_begin(g, local(2026, 11, 27, 4, 0), "Alfa", "Beta", "");
  const IcsOccurrence r[] = {occ(2026, 11, 28, 0, 0, "Alfa: Prov lordag", true), occ(2026, 11, 30, 0, 0, "Alfa: Prov mandag", true)};
  app_school_route_family(g, r, 2);
  TEST_ASSERT_TRUE(g.box[0].exam_next);       // Monday counts; Saturday does not matter
}

static void set_lessons(SchoolBox& b, int last_end) {
  b.n_lessons = 1;
  b.lessons[0].start_min = 8 * 60;
  b.lessons[0].end_min = (int16_t)last_end;
  snprintf(b.lessons[0].code, sizeof b.lessons[0].code, "MA");
  b.first_start = 8 * 60;
  b.last_end = (int16_t)last_end;
}

static void test_rule_c_earlier_end_and_tie(void) {
  SchoolDay d = make_day();
  set_lessons(d.box[0], 14 * 60 + 20);
  set_lessons(d.box[1], 13 * 60 + 15);
  TEST_ASSERT_EQUAL_INT(WALK_CHILD2, app_walk(d));  // child 2 ends earlier
  set_lessons(d.box[0], 12 * 60 + 30);
  TEST_ASSERT_EQUAL_INT(WALK_CHILD1, app_walk(d));
  // Tie: alternate by the parity of the day number.
  set_lessons(d.box[0], 14 * 60);
  set_lessons(d.box[1], 14 * 60);
  d.day = day_of(2026, 12, 1);
  const AppWalk a = app_walk(d);
  d.day = day_of(2026, 12, 2);
  const AppWalk b = app_walk(d);
  d.day = day_of(2026, 12, 3);
  const AppWalk c = app_walk(d);
  TEST_ASSERT_TRUE(a != WALK_NONE && b != WALK_NONE && a != b && c == a);
  d.day = day_of(2026, 12, 31);  // across a month end the alternation continues
  const AppWalk e = app_walk(d);
  d.day = day_of(2027, 1, 1);
  TEST_ASSERT_TRUE(e != app_walk(d));
  d.day = 100;  // even day number: child 1
  TEST_ASSERT_EQUAL_INT(WALK_CHILD1, app_walk(d));
  d.day = 101;
  TEST_ASSERT_EQUAL_INT(WALK_CHILD2, app_walk(d));
}

static void test_rule_c_exam_eve(void) {
  SchoolDay d = make_day();
  set_lessons(d.box[0], 13 * 60);
  set_lessons(d.box[1], 14 * 60);
  TEST_ASSERT_EQUAL_INT(WALK_CHILD1, app_walk(d));  // earlier end: child 1
  d.box[0].exam_next = true;                        // child 1 has an exam tomorrow: child 2 walks
  TEST_ASSERT_EQUAL_INT(WALK_CHILD2, app_walk(d));
  d.box[0].exam_next = false;
  d.box[1].exam_next = true;                        // child 2 has the exam: child 1 walks (also the earlier-end one)
  TEST_ASSERT_EQUAL_INT(WALK_CHILD1, app_walk(d));
  set_lessons(d.box[0], 15 * 60);                   // now child 2 ends earlier but has the exam: child 1 walks
  TEST_ASSERT_EQUAL_INT(WALK_CHILD1, app_walk(d));
  d.box[0].exam_next = true;                        // both: the earlier rule (child 2 ends earlier)
  TEST_ASSERT_EQUAL_INT(WALK_CHILD2, app_walk(d));
  d.box[0].exam_next = d.box[1].exam_next = false;  // neither: the earlier rule
  TEST_ASSERT_EQUAL_INT(WALK_CHILD2, app_walk(d));
  // Without family data the exam rule is not used.
  d.box[0].exam_next = true;
  d.family_ok = false;
  TEST_ASSERT_EQUAL_INT(WALK_CHILD2, app_walk(d));
}

static void test_rule_c_no_school(void) {
  SchoolDay d = make_day();
  set_lessons(d.box[1], 15 * 60);       // child 1 has no school
  TEST_ASSERT_EQUAL_INT(WALK_CHILD1, app_walk(d));
  d = make_day();
  set_lessons(d.box[0], 15 * 60);       // child 2 has no school
  TEST_ASSERT_EQUAL_INT(WALK_CHILD2, app_walk(d));
  d = make_day();                       // neither
  TEST_ASSERT_EQUAL_INT(WALK_NONE, app_walk(d));
  // Holiday counts as no school.
  d = make_day();
  set_lessons(d.box[0], 14 * 60);
  d.box[1].holiday = "Jullov";
  TEST_ASSERT_EQUAL_INT(WALK_CHILD2, app_walk(d));
  d.box[0].holiday = "Jullov";
  TEST_ASSERT_EQUAL_INT(WALK_NONE, app_walk(d));
  // Exam eve comes before the one-child-without-school rule (approved order).
  d = make_day();
  set_lessons(d.box[1], 14 * 60);       // child 1 has no school but an exam tomorrow
  d.box[0].exam_next = true;
  TEST_ASSERT_EQUAL_INT(WALK_CHILD2, app_walk(d));
}

static void test_rule_c_missing_data(void) {
  SchoolDay d = make_day();
  set_lessons(d.box[0], 13 * 60);
  set_lessons(d.box[1], 14 * 60);
  TEST_ASSERT_EQUAL_INT(WALK_CHILD1, app_walk(d));
  d.box[1].ok = false;                  // a failed source: no suggestion
  TEST_ASSERT_EQUAL_INT(WALK_NONE, app_walk(d));
  d.box[1].ok = true;
  d.box[1].present = false;             // a child that is not configured: no suggestion
  TEST_ASSERT_EQUAL_INT(WALK_NONE, app_walk(d));
  d = make_day();
  d.valid = false;
  TEST_ASSERT_EQUAL_INT(WALK_NONE, app_walk(d));
}

static void test_walk_text(void) {
  SchoolDay d = make_day();
  char t[96];
  app_walk_text(d, WALK_CHILD1, t, sizeof t);
  TEST_ASSERT_EQUAL_STRING("F\303\266rslag: Alfa g\303\245r ut med Bud efter skolan", t);
  TEST_ASSERT_TRUE(latin1_ok(t));
  app_walk_text(d, WALK_CHILD2, t, sizeof t);
  TEST_ASSERT_EQUAL_STRING("F\303\266rslag: Beta g\303\245r ut med Bud efter skolan", t);
  app_walk_text(d, WALK_NONE, t, sizeof t);
  TEST_ASSERT_EQUAL_STRING("", t);
}

static void test_empty_texts(void) {
  char buf[40];
  SchoolDay d = make_day();  // Tuesday, today
  TEST_ASSERT_EQUAL_STRING("Ingen skola", app_school_empty_text(d, 0, buf, sizeof buf));
  TEST_ASSERT_EQUAL_STRING("Inget idag", app_school_empty_text(d, 2, buf, sizeof buf));
  set_lessons(d.box[0], 14 * 60);
  TEST_ASSERT_NULL(app_school_empty_text(d, 0, buf, sizeof buf));
  d.box[1].holiday = "Jullov";                  // the holiday name is shown instead
  TEST_ASSERT_NULL(app_school_empty_text(d, 1, buf, sizeof buf));
  d.box[2].n_items = 1;
  TEST_ASSERT_NULL(app_school_empty_text(d, 2, buf, sizeof buf));
  d.box[2].n_items = 0;
  d.box[2].ok = false;                          // failed source: the screen says "Ingen data" itself
  TEST_ASSERT_NULL(app_school_empty_text(d, 2, buf, sizeof buf));
  // Other days.
  SchoolDay t;
  app_school_begin(t, local(2026, 12, 1, 15, 0), "Alfa", "Beta", "Gamma");
  t.box[2].ok = true;
  TEST_ASSERT_EQUAL_STRING("Inget imorgon", app_school_empty_text(t, 2, buf, sizeof buf));
  SchoolDay m;
  app_school_begin(m, local(2026, 11, 27, 15, 0), "Alfa", "Beta", "Gamma");  // Friday afternoon: Monday
  m.box[2].ok = true;
  TEST_ASSERT_EQUAL_STRING("Inget p\303\245 m\303\245ndag", app_school_empty_text(m, 2, buf, sizeof buf));
  TEST_ASSERT_TRUE(latin1_ok(buf));
}

void run_school_tests() {
  RUN_TEST(test_subject_codes_table);
  RUN_TEST(test_subject_codes_unknown_hidden_empty);
  RUN_TEST(test_reserved_codes_hidden);
  RUN_TEST(test_reserved_does_not_change_rule_c);
  RUN_TEST(test_merge_and_hours);
  RUN_TEST(test_lesson_cap);
  RUN_TEST(test_day_selection);
  RUN_TEST(test_headings);
  RUN_TEST(test_holiday_table);
  RUN_TEST(test_jullov_boundaries);
  RUN_TEST(test_next_school_day_other_holidays);
  RUN_TEST(test_begin_holidays_on_wilma_boxes_only);
  RUN_TEST(test_family_routing);
  RUN_TEST(test_family_routing_latin1_names_and_overlap);
  RUN_TEST(test_family_item_cap);
  RUN_TEST(test_exam_eve_detection);
  RUN_TEST(test_rule_c_earlier_end_and_tie);
  RUN_TEST(test_rule_c_exam_eve);
  RUN_TEST(test_rule_c_no_school);
  RUN_TEST(test_rule_c_missing_data);
  RUN_TEST(test_walk_text);
  RUN_TEST(test_empty_texts);
}
