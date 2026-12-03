// SPEC-0005 host tests: moon phase (Meeus ch. 49) against three published full-moon times.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <unity.h>

#include "app/app_moon.h"
#include "ics/ics_time.h"

static int64_t utc(int y, int m, int d, int hh, int mm) {
  return 946684800LL + (int64_t)ics_days_from_civil(y, m, d) * 86400 + hh * 3600 + mm * 60;
}

static void fmt(int64_t e, char* out, size_t cap) {
  int64_t s = e - 946684800LL;
  int32_t days = (int32_t)(s / 86400);
  int rem = (int)(s - (int64_t)days * 86400);
  int y, m, d;
  ics_civil_from_days(days, y, m, d);
  snprintf(out, cap, "%04d-%02d-%02d %02d:%02d:%02d UTC", y, m, d, rem / 3600, (rem / 60) % 60, rem % 60);
}

static void check_ref(int64_t ref) {
  const int n = app_full_moon_near(ref);
  const int64_t got = app_full_moon_epoch(n);
  char b[40], r[40];
  fmt(got, b, sizeof b);
  fmt(ref, r, sizeof r);
  const long delta = (long)(got - ref);
  printf("moon: reference %s computed %s delta %+ld s (%+.1f min)\n", r, b, delta, delta / 60.0);
  TEST_ASSERT_TRUE(labs(delta) <= 600);  // owner-approved tolerance: 10 minutes
}

static void test_moon_three_references(void) {
  check_ref(utc(2025, 3, 14, 6, 55));   // total lunar eclipse full moon
  check_ref(utc(2025, 9, 7, 18, 9));
  check_ref(utc(2026, 3, 3, 11, 38));
}

static void test_moon_period(void) {
  for (int n = 300; n < 330; n++) {
    const long d = (long)(app_full_moon_epoch(n + 1) - app_full_moon_epoch(n));
    TEST_ASSERT_TRUE(d > 29 * 86400L && d < 30 * 86400L);  // synodic month 29.27 .. 29.83 days
  }
}

static void test_moon_message_summer(void) {
  // Full moon 2025-09-07 about 21:09 local (EEST, UTC+3).
  TEST_ASSERT_EQUAL_INT(MOON_TONIGHT, app_moon_message(utc(2025, 9, 7, 1, 0)));    // 04:00 local the same day
  TEST_ASSERT_EQUAL_INT(MOON_TONIGHT, app_moon_message(utc(2025, 9, 7, 12, 0)));   // 15:00 local
  TEST_ASSERT_EQUAL_INT(MOON_TOMORROW, app_moon_message(utc(2025, 9, 6, 1, 0)));   // day before, 04:00
  TEST_ASSERT_EQUAL_INT(MOON_TOMORROW, app_moon_message(utc(2025, 9, 6, 12, 0)));  // day before, 15:00
  TEST_ASSERT_EQUAL_INT(MOON_NONE, app_moon_message(utc(2025, 9, 5, 12, 0)));      // two days before
  TEST_ASSERT_EQUAL_INT(MOON_NONE, app_moon_message(utc(2025, 9, 8, 1, 0)));       // morning after
  TEST_ASSERT_EQUAL_INT(MOON_NONE, app_moon_message(utc(2025, 9, 20, 12, 0)));
}

static void test_moon_message_winter(void) {
  // Full moon 2026-03-03 about 13:38 local (EET, UTC+2): inside the block of 3 March (12:00 to 12:00).
  TEST_ASSERT_EQUAL_INT(MOON_TONIGHT, app_moon_message(utc(2026, 3, 3, 2, 0)));    // 04:00 local
  TEST_ASSERT_EQUAL_INT(MOON_TONIGHT, app_moon_message(utc(2026, 3, 3, 13, 0)));   // 15:00 local
  TEST_ASSERT_EQUAL_INT(MOON_TOMORROW, app_moon_message(utc(2026, 3, 2, 2, 0)));
  TEST_ASSERT_EQUAL_INT(MOON_NONE, app_moon_message(utc(2026, 3, 1, 2, 0)));
  TEST_ASSERT_EQUAL_INT(MOON_NONE, app_moon_message(utc(2026, 3, 4, 2, 0)));
}

void run_moon_tests() {
  RUN_TEST(test_moon_three_references);
  RUN_TEST(test_moon_period);
  RUN_TEST(test_moon_message_summer);
  RUN_TEST(test_moon_message_winter);
}
