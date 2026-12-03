// SPEC-0005 Amendment 2 host tests: advent table, date selection and the priority planner.
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "app/app_advent.h"

static bool latin1_ok(const char* s) {
  const unsigned char* p = (const unsigned char*)s;
  while (*p) {
    if (*p < 0x80) p++;
    else if ((*p & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80 && (((*p & 0x1F) << 6) | (p[1] & 0x3F)) <= 0xFF) p += 2;
    else return false;
  }
  return true;
}

static void test_advent_table_complete(void) {
  // Expected icons by day, as in the amendment.
  static const unsigned char icons[ADVENT_DAYS] = {
      AI_STAR,     AI_TOMTE,   AI_SNOWFLAKE, AI_MITTEN, AI_STAR,   AI_CANDLE, AI_SNOWFLAKE, AI_TOMTE,
      AI_HEART,    AI_GINGERBREAD, AI_MITTEN, AI_MITTEN, AI_CANDLE, AI_STAR,   AI_TOMTE,    AI_SNOWFLAKE,
      AI_HEART,    AI_STAR,    AI_MITTEN,    AI_TOMTE,  AI_CANDLE, AI_TREE,   AI_TOMTE,    AI_JULGUBBE};
  for (int d = 1; d <= ADVENT_DAYS; d++) {
    const AdventEntry& e = app_advent_day(d);
    TEST_ASSERT_NOT_NULL(e.text);
    TEST_ASSERT_TRUE(strlen(e.text) > 10 && strlen(e.text) < 60);
    TEST_ASSERT_TRUE(latin1_ok(e.text));                         // Latin-1 only
    TEST_ASSERT_NULL(strstr(e.text, "\342\200\223"));            // no en dash
    TEST_ASSERT_NULL(strstr(e.text, "\342\200\224"));            // no em dash
    TEST_ASSERT_EQUAL_INT(icons[d - 1], e.icon);
    for (int k = 1; k < d; k++) TEST_ASSERT_TRUE(strcmp(e.text, app_advent_day(k).text) != 0);  // all different
  }
  TEST_ASSERT_EQUAL_STRING("Hoppa j\303\244mfota 24 g\303\245nger - alla fem!", app_advent_day(1).text);
  TEST_ASSERT_EQUAL_STRING("Julgubben kommer! Dansa runt granen.", app_advent_day(24).text);
  // The tomte story days and Julgubben.
  static const int tomte[] = {2, 8, 15, 20, 23};
  for (size_t i = 0; i < sizeof tomte / sizeof tomte[0]; i++) TEST_ASSERT_EQUAL_INT(AI_TOMTE, app_advent_day(tomte[i]).icon);
  TEST_ASSERT_EQUAL_INT(AI_JULGUBBE, app_advent_day(24).icon);
  TEST_ASSERT_EQUAL_INT(AI_TREE, app_advent_day(22).icon);
  // No digit-only or empty text, no ellipsis.
  for (int d = 1; d <= ADVENT_DAYS; d++) TEST_ASSERT_NULL(strstr(app_advent_day(d).text, "..."));
}

static void test_advent_date_selection(void) {
  TEST_ASSERT_NULL(app_advent_entry(11, 30));  // 30 November: none
  TEST_ASSERT_NULL(app_advent_entry(11, 1));
  TEST_ASSERT_NOT_NULL(app_advent_entry(12, 1));
  TEST_ASSERT_EQUAL_STRING(app_advent_day(1).text, app_advent_entry(12, 1)->text);
  TEST_ASSERT_EQUAL_STRING(app_advent_day(13).text, app_advent_entry(12, 13)->text);
  TEST_ASSERT_NOT_NULL(app_advent_entry(12, 24));
  TEST_ASSERT_EQUAL_INT(AI_JULGUBBE, app_advent_entry(12, 24)->icon);
  TEST_ASSERT_NULL(app_advent_entry(12, 25));  // 25 December: none
  TEST_ASSERT_NULL(app_advent_entry(12, 31));
  TEST_ASSERT_NULL(app_advent_entry(12, 0));
  TEST_ASSERT_NULL(app_advent_entry(1, 5));
  TEST_ASSERT_NULL(app_advent_entry(0, 12));
  TEST_ASSERT_NULL(app_advent_entry(6, 24));
}

static int fixed_width(const char* s, size_t len, void*) { (void)s; return (int)len; }  // 1 px per byte

static void test_advent_wrap_two_widths(void) {
  static char lines[2][APP_WRAP_LINE_MAX];
  // Fits on one line.
  TEST_ASSERT_EQUAL_INT(1, app_advent_wrap("alpha beta", 20, 30, fixed_width, nullptr, lines));
  TEST_ASSERT_EQUAL_STRING("alpha beta", lines[0]);
  // Two lines: the first is narrower (the icon), the second is wider.
  TEST_ASSERT_EQUAL_INT(2, app_advent_wrap("alpha beta gamma delta", 11, 14, fixed_width, nullptr, lines));
  TEST_ASSERT_EQUAL_STRING("alpha beta", lines[0]);
  TEST_ASSERT_EQUAL_STRING("gamma delta", lines[1]);
  // The second line is too narrow: never cut, returns 0.
  TEST_ASSERT_EQUAL_INT(0, app_advent_wrap("alpha beta gamma delta", 11, 8, fixed_width, nullptr, lines));
  // A first word wider than the first line: returns 0.
  TEST_ASSERT_EQUAL_INT(0, app_advent_wrap("abcdefghijkl mno", 5, 40, fixed_width, nullptr, lines));
  // Hyphens with spaces stay words.
  TEST_ASSERT_EQUAL_INT(2, app_advent_wrap("Hoppa 24 - alla fem!", 10, 10, fixed_width, nullptr, lines));
  TEST_ASSERT_EQUAL_STRING("Hoppa 24 -", lines[0]);
  TEST_ASSERT_EQUAL_STRING("alla fem!", lines[1]);
}

static void test_fit_line(void) {
  char s[APP_WRAP_LINE_MAX];
  snprintf(s, sizeof s, "short");
  app_fit_line(s, sizeof s, 20, fixed_width, nullptr);
  TEST_ASSERT_EQUAL_STRING("short", s);                      // fits: unchanged
  snprintf(s, sizeof s, "10.15 WWWWWWWWWW");
  app_fit_line(s, sizeof s, 12, fixed_width, nullptr);
  TEST_ASSERT_EQUAL_STRING("10.15 WWW...", s);               // cut, then "..."
  snprintf(s, sizeof s, "abcdefgh");
  app_fit_line(s, sizeof s, 3, fixed_width, nullptr);
  TEST_ASSERT_EQUAL_STRING("...", s);
  snprintf(s, sizeof s, "ab\303\245\303\244\303\266cd");  // Latin-1 letters are never cut in the middle
  app_fit_line(s, sizeof s, 8, fixed_width, nullptr);
  const unsigned char* p = (const unsigned char*)s;
  for (; *p; p++) if (*p >= 0x80) TEST_ASSERT_TRUE(((*p & 0xC0) == 0xC0) || ((*p & 0xC0) == 0x80));
  TEST_ASSERT_TRUE(strlen(s) <= 8);
  TEST_ASSERT_TRUE(strcmp(s + strlen(s) - 3, "...") == 0);
  int cont = 0;  // no dangling lead byte right before the dots
  const unsigned char* q = (const unsigned char*)s;
  for (size_t i = 0; i + 3 < strlen(s); i++) cont = (q[i] >= 0xC0 && (q[i + 1] & 0xC0) != 0x80) ? 1 : cont;
  TEST_ASSERT_EQUAL_INT(0, cont);
}

static void test_advent_shapes(void) {
  TEST_ASSERT_EQUAL_INT(46, app_advent_shape(ADV_DOOR).total());
  TEST_ASSERT_EQUAL_INT(52, app_advent_shape(ADV_BOW).total());
  TEST_ASSERT_EQUAL_INT(54, app_advent_shape(ADV_LIGHTS).total());
  TEST_ASSERT_EQUAL_INT(62, app_advent_shape(ADV_FULL).total());
  // Each level is at least as tall as the one before it.
  TEST_ASSERT_TRUE(app_advent_shape(ADV_DOOR).total() <= app_advent_shape(ADV_BOW).total());
  TEST_ASSERT_TRUE(app_advent_shape(ADV_BOW).total() <= app_advent_shape(ADV_LIGHTS).total());
  TEST_ASSERT_TRUE(app_advent_shape(ADV_LIGHTS).total() <= app_advent_shape(ADV_FULL).total());
  // Text and the number tag always fit inside the door.
  for (int l = ADV_DOOR; l <= ADV_FULL; l++) {
    const AdventShape s = app_advent_shape((AdventLevel)l);
    TEST_ASSERT_TRUE(s.pad_top + ADV_TEXT_H <= s.height());
    TEST_ASSERT_TRUE(6 + 36 <= s.height());  // tag: 6 px string and a 36 px circle
  }
}

// 72 px are left below a two-line clothing hint (y 198 to 270). The five cases of the owner's question:
static void test_advent_plan_levels_at_72(void) {
  const int R = 72;
  AdventPlan p;
  p = app_advent_plan(R, false, true, false, false);  // no warning
  TEST_ASSERT_TRUE(p.advent && !p.halt && !p.rain && !p.moon);
  TEST_ASSERT_EQUAL_INT(ADV_FULL, p.level);
  p = app_advent_plan(R, true, true, false, false);   // Halt! only
  TEST_ASSERT_TRUE(p.halt && p.advent && !p.moon);
  TEST_ASSERT_EQUAL_INT(ADV_BOW, p.level);
  p = app_advent_plan(R, false, true, false, true);   // Fullmåne only
  TEST_ASSERT_TRUE(!p.halt && p.advent && p.moon);
  TEST_ASSERT_EQUAL_INT(ADV_BOW, p.level);
  p = app_advent_plan(R, true, true, false, true);    // Halt! + Fullmåne: Fullmåne is dropped
  TEST_ASSERT_TRUE(p.halt && p.advent && !p.moon);
  TEST_ASSERT_EQUAL_INT(ADV_BOW, p.level);
  p = app_advent_plan(R, true, true, true, false);    // Halt! + rain gear: rain gear is dropped
  TEST_ASSERT_TRUE(p.halt && p.advent && !p.rain);
  TEST_ASSERT_EQUAL_INT(ADV_BOW, p.level);
  p = app_advent_plan(R, false, true, true, false);   // rain gear only: both fit
  TEST_ASSERT_TRUE(p.advent && p.rain);
  TEST_ASSERT_EQUAL_INT(ADV_BOW, p.level);
  p = app_advent_plan(R, false, true, true, true);    // rain gear + Fullmåne: Fullmåne is dropped first
  TEST_ASSERT_TRUE(p.advent && p.rain && !p.moon);
  // Without Dagens lucka (not December): everything that fits is shown.
  p = app_advent_plan(R, true, false, true, true);
  TEST_ASSERT_TRUE(p.halt && p.rain && p.moon && !p.advent);
  TEST_ASSERT_EQUAL_INT(ADV_NONE, p.level);
}

static void test_advent_plan_invariants(void) {
  for (int room = 0; room <= 130; room++) {
    for (int mask = 0; mask < 16; mask++) {
      const bool wh = mask & 1, wa = mask & 2, wr = mask & 4, wm = mask & 8;
      const AdventPlan p = app_advent_plan(room, wh, wa, wr, wm);
      // Reference: rooms are given out in priority order Halt! > Dagens lucka > rain gear > Fullmaane.
      int left = room;
      const bool eh = wh && left >= ADV_ROW_HALT;
      if (eh) left -= ADV_ROW_HALT;
      const int door_min = app_advent_shape(ADV_DOOR).total();
      const bool ea = wa && left >= door_min;
      if (ea) left -= door_min;
      const bool er = wr && left >= ADV_ROW_RAIN;
      if (er) left -= ADV_ROW_RAIN;
      const bool em = wm && left >= ADV_ROW_MOON;
      TEST_ASSERT_EQUAL_INT(eh, p.halt);
      TEST_ASSERT_EQUAL_INT(ea, p.advent);
      TEST_ASSERT_EQUAL_INT(er, p.rain);
      TEST_ASSERT_EQUAL_INT(em, p.moon);
      int used = 0;
      if (p.halt) used += ADV_ROW_HALT;
      if (p.rain) used += ADV_ROW_RAIN;
      if (p.moon) used += ADV_ROW_MOON;
      if (p.advent) used += app_advent_shape(p.level).total();
      TEST_ASSERT_TRUE(used <= room);                 // nothing is drawn outside the room
      if (!p.advent) TEST_ASSERT_TRUE(p.level == ADV_NONE);
      // Halt! is never given up for a lower item: if a lower item is shown and Halt! was wanted, Halt! is shown.
      if ((p.advent || p.rain || p.moon) && wh && room >= ADV_ROW_HALT) TEST_ASSERT_TRUE(p.halt);
      // Fullmaane is only shown when nothing wanted above it was dropped for lack of room it could have used:
      // with Halt! and Dagens lucka both wanted and room for both, it never takes their room.
      if (wh && wa && room >= ADV_ROW_HALT + door_min) TEST_ASSERT_TRUE(p.halt && p.advent);
      // More room never shrinks the decoration when the same rows are shown.
      if (p.advent && room < 130) {
        const AdventPlan q = app_advent_plan(room + 1, wh, wa, wr, wm);
        if (q.halt == p.halt && q.rain == p.rain && q.moon == p.moon) TEST_ASSERT_TRUE(q.level >= p.level);
      }
    }
  }
  // Halt! alone needs only its own row.
  TEST_ASSERT_TRUE(app_advent_plan(20, true, true, false, false).halt);
  TEST_ASSERT_FALSE(app_advent_plan(20, true, true, false, false).advent);
  TEST_ASSERT_FALSE(app_advent_plan(19, true, false, false, false).halt);
  // The smallest door is 46 px: below that the entry is dropped as a whole.
  TEST_ASSERT_TRUE(app_advent_plan(46, false, true, false, false).advent);
  TEST_ASSERT_EQUAL_INT(ADV_DOOR, app_advent_plan(46, false, true, false, false).level);
  TEST_ASSERT_FALSE(app_advent_plan(45, false, true, false, false).advent);
}

void run_advent_tests() {
  RUN_TEST(test_advent_table_complete);
  RUN_TEST(test_advent_date_selection);
  RUN_TEST(test_advent_wrap_two_widths);
  RUN_TEST(test_fit_line);
  RUN_TEST(test_advent_shapes);
  RUN_TEST(test_advent_plan_levels_at_72);
  RUN_TEST(test_advent_plan_invariants);
}
