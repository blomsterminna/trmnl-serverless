// SPEC-0006 host tests: lenient mode (family feed), windows, BYDAY and unbounded weekly rules.
// Synthetic fixtures only; every name, title and time is invented.
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "fixtures.h"
#include "ics/ics_parser.h"
#include "ics/ics_time.h"

static IcsParser L;
static IcsOccurrence LO[400];
static char big[40000];

static IcsDate D(int y, int m, int d) {
  IcsDate x;
  x.y = (int16_t)y;
  x.m = (uint8_t)m;
  x.d = (uint8_t)d;
  return x;
}
static int ymd(const IcsOccurrence& o) { return o.date.y * 10000 + o.date.m * 100 + o.date.d; }

static IcsError lparse(const char* s, bool window = false, IcsDate wf = D(2026, 10, 1), IcsDate wt = D(2026, 10, 31)) {
  L.begin(ICS_LENIENT);
  if (window) L.set_window(wf, wt);
  IcsError e = L.feed(s, strlen(s));
  if (e != ICS_OK) return e;
  return L.finish();
}
static int lexpand(IcsDate from, IcsDate to) { return L.expand(from, to, nullptr, 0, LO, sizeof LO / sizeof LO[0]); }

#define GOOD EV("DTSTART;VALUE=DATE:20261006\nDTEND;VALUE=DATE:20261007\nSUMMARY:Good\n")

// Every unsupported construct is skipped and counted; the good event after it is still read.
static void test_lenient_skips_each_unsupported(void) {
  static const char* const extra[] = {
      "RRULE:FREQ=MONTHLY;UNTIL=20261231\n",
      "RRULE:FREQ=DAILY;UNTIL=20261231\n",
      "RRULE:FREQ=WEEKLY;BYDAY=MO,WE;UNTIL=20261231\n",
      "RRULE:FREQ=WEEKLY;BYDAY=1MO;UNTIL=20261231\n",
      "RRULE:FREQ=WEEKLY;COUNT=5\n",
      "RRULE:FREQ=WEEKLY;INTERVAL=2;UNTIL=20261231\n",
      "RRULE:FREQ=WEEKLY;WKST=MO;UNTIL=20261231\n",
      "RRULE:FREQ=WEEKLY;BYMONTHDAY=3;UNTIL=20261231\n",
      "RRULE:FREQ=WEEKLY\n",  // no UNTIL and no window
      "RDATE:20261012T081500\n",
      "RECURRENCE-ID;TZID=Europe/Helsinki:20261012T081500\n",
      "DURATION:PT45M\n",
      "STATUS:CANCELLED\n",
      "RRULE:FREQ=WEEKLY;UNTIL=20991231\nEXDATE;TZID=America/New_York:20261012T081500\n",
  };
  for (size_t i = 0; i < sizeof extra / sizeof extra[0]; i++) {
    snprintf(big, sizeof big, HDR "BEGIN:VEVENT\n" LESSON_START "SUMMARY:Bad\n%sEND:VEVENT\n" GOOD FTR, extra[i]);
    TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(big));
    TEST_ASSERT_EQUAL_UINT(1, L.event_count());
    TEST_ASSERT_EQUAL_UINT(1, L.skipped());
    const int n = lexpand(D(2026, 10, 1), D(2026, 12, 31));
    TEST_ASSERT_EQUAL_INT(1, n);
    TEST_ASSERT_EQUAL_STRING("Good", LO[0].title);
  }
  // The skip line may come before DTSTART, and other events are unaffected.
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(HDR "BEGIN:VEVENT\nRRULE:FREQ=MONTHLY;UNTIL=20261231\n" LESSON_START "END:VEVENT\n" GOOD FTR));
  TEST_ASSERT_EQUAL_UINT(1, L.skipped());
  TEST_ASSERT_EQUAL_UINT(1, L.event_count());
}

static void test_lenient_skips_time_constructs(void) {
  // TZID other than Europe/Helsinki, floating time, year out of range.
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(HDR EV("DTSTART;TZID=Europe/Stockholm:20261005T081500\nDTEND;TZID=Europe/Stockholm:20261005T090000\nSUMMARY:Bad\n") GOOD FTR));
  TEST_ASSERT_EQUAL_UINT(1, L.skipped());
  TEST_ASSERT_EQUAL_UINT(1, L.event_count());
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(HDR EV("DTSTART:20261005T081500\nDTEND:20261005T090000\nSUMMARY:Bad\n") GOOD FTR));
  TEST_ASSERT_EQUAL_UINT(1, L.skipped());
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(HDR EV("DTSTART;VALUE=DATE:19991231\nSUMMARY:Bad\n") GOOD FTR));
  TEST_ASSERT_EQUAL_UINT(1, L.skipped());
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(HDR EV("DTSTART;VALUE=DATE:21000101\nSUMMARY:Bad\n") GOOD FTR));
  TEST_ASSERT_EQUAL_UINT(1, L.skipped());
  TEST_ASSERT_EQUAL_UINT(1, L.event_count());
  // begin() resets the counters.
  L.begin(ICS_LENIENT);
  TEST_ASSERT_EQUAL_UINT(0, L.skipped());
  TEST_ASSERT_EQUAL_UINT(0, L.outside());
}

// The exdates of a skipped event are given back to the pool.
static void test_lenient_exdates_rolled_back(void) {
  size_t n = (size_t)snprintf(big, sizeof big, "%s", HDR);
  for (int e = 0; e < 3; e++) {
    n += (size_t)snprintf(big + n, sizeof big - n, "BEGIN:VEVENT\n" LESSON_START);
    for (int line = 0; line < 50; line++) {  // 600 exdates in lines of 12 (a line is limited to 256 bytes)
      n += (size_t)snprintf(big + n, sizeof big - n, "EXDATE" TZ ":20261012T081500");
      for (int k = 1; k < 12; k++) n += (size_t)snprintf(big + n, sizeof big - n, ",20261012T081500");
      n += (size_t)snprintf(big + n, sizeof big - n, "\n");
    }
    n += (size_t)snprintf(big + n, sizeof big - n, "RRULE:FREQ=MONTHLY;UNTIL=20261231\nEND:VEVENT\n");
  }
  snprintf(big + n, sizeof big - n, "%s", FTR);
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(big));  // 1800 exdates read, none kept
  TEST_ASSERT_EQUAL_UINT(3, L.skipped());
  TEST_ASSERT_EQUAL_UINT(0, L.event_count());
  // The same input in strict mode is a hard error.
  L.begin(ICS_STRICT);
  IcsError e = L.feed(big, strlen(big));
  if (e == ICS_OK) e = L.finish();
  TEST_ASSERT_EQUAL_INT(ICS_ERR_FREQ, e);
}

static void test_lenient_byday_equal_to_start_weekday(void) {
  // Monday start, BYDAY=MO: accepted, in either property order.
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(HDR EV(LESSON_START "SUMMARY:Weekly\nRRULE:FREQ=WEEKLY;BYDAY=MO;UNTIL=20261026\n") FTR));
  TEST_ASSERT_EQUAL_UINT(0, L.skipped());
  int n = lexpand(D(2026, 10, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(4, n);
  TEST_ASSERT_EQUAL_INT(20261005, ymd(LO[0]));
  TEST_ASSERT_EQUAL_INT(20261026, ymd(LO[3]));
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(HDR EV("RRULE:FREQ=WEEKLY;BYDAY=mo;UNTIL=20261026\nSUMMARY:Weekly\n" LESSON_START) FTR));
  TEST_ASSERT_EQUAL_UINT(0, L.skipped());
  TEST_ASSERT_EQUAL_INT(4, lexpand(D(2026, 10, 1), D(2026, 11, 30)));
  // All-day weekly on a Wednesday (2026-10-07).
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(HDR EV("DTSTART;VALUE=DATE:20261007\nDTEND;VALUE=DATE:20261008\nSUMMARY:Wed\nRRULE:FREQ=WEEKLY;BYDAY=WE;UNTIL=20261021\n") FTR));
  TEST_ASSERT_EQUAL_UINT(0, L.skipped());
  n = lexpand(D(2026, 10, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(3, n);
  TEST_ASSERT_TRUE(LO[0].all_day);
  // A different weekday than DTSTART, or several days: skipped and counted.
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(HDR EV(LESSON_START "SUMMARY:Bad\nRRULE:FREQ=WEEKLY;BYDAY=TU;UNTIL=20261026\n") FTR));
  TEST_ASSERT_EQUAL_UINT(1, L.skipped());
  TEST_ASSERT_EQUAL_UINT(0, L.event_count());
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(HDR EV(LESSON_START "SUMMARY:Bad\nRRULE:FREQ=WEEKLY;BYDAY=MO,TU;UNTIL=20261026\n") FTR));
  TEST_ASSERT_EQUAL_UINT(1, L.skipped());
  // Strict mode still rejects BYDAY.
  L.begin(ICS_STRICT);
  const char* s = HDR EV(LESSON_START "RRULE:FREQ=WEEKLY;BYDAY=MO;UNTIL=20261026\n") FTR;
  IcsError e = L.feed(s, strlen(s));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_BYDAY, e);
}

static void test_lenient_weekly_without_until(void) {
  const char* ev = HDR EV(LESSON_START "SUMMARY:Open\nRRULE:FREQ=WEEKLY\nEXDATE" TZ ":20261012T081500\n") FTR;
  // Without a window: skipped and counted.
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(ev));
  TEST_ASSERT_EQUAL_UINT(1, L.skipped());
  TEST_ASSERT_EQUAL_UINT(0, L.event_count());
  // With a window: accepted; expansion is bounded by the dates asked for; EXDATE still applies.
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(ev, true));
  TEST_ASSERT_EQUAL_UINT(0, L.skipped());
  TEST_ASSERT_EQUAL_UINT(1, L.event_count());
  int n = lexpand(D(2026, 10, 1), D(2026, 10, 31));
  TEST_ASSERT_EQUAL_INT(3, n);  // 5, 19, 26 October (12 October excluded)
  TEST_ASSERT_EQUAL_INT(20261005, ymd(LO[0]));
  TEST_ASSERT_EQUAL_INT(20261019, ymd(LO[1]));
  TEST_ASSERT_EQUAL_INT(20261026, ymd(LO[2]));
  n = lexpand(D(2027, 3, 1), D(2027, 3, 7));  // a later bounded range works too
  TEST_ASSERT_EQUAL_INT(1, n);
  TEST_ASSERT_EQUAL_INT(20270301, ymd(LO[0]));
  // Starting after the window: dropped as outside.
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(HDR EV("DTSTART" TZ ":20261201T081500\nDTEND" TZ ":20261201T090000\nRRULE:FREQ=WEEKLY\n") FTR, true));
  TEST_ASSERT_EQUAL_UINT(1, L.outside());
  TEST_ASSERT_EQUAL_UINT(0, L.event_count());
  // Strict mode still needs UNTIL.
  L.begin(ICS_STRICT);
  IcsError e = L.feed(ev, strlen(ev));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_RRULE_UNSUPPORTED, e);
}

static void test_window_drops_and_keeps(void) {
  const char* doc =
      HDR
      EV("DTSTART;VALUE=DATE:20260901\nSUMMARY:Before\n")                                         // before
      EV("DTSTART;VALUE=DATE:20261006\nSUMMARY:Inside\n")                                         // inside
      EV("DTSTART;VALUE=DATE:20261130\nSUMMARY:After\n")                                          // after
      EV("DTSTART;VALUE=DATE:20260930\nDTEND;VALUE=DATE:20261003\nSUMMARY:Trip\n")                // spans the start
      EV(LESSON_START "RRULE:FREQ=WEEKLY;UNTIL=20260930\n")                                       // ended before
      EV(LESSON_START "RRULE:FREQ=WEEKLY;UNTIL=20261231\n")                                       // runs through
      EV("DTSTART" TZ ":20261201T081500\nDTEND" TZ ":20261201T090000\nRRULE:FREQ=WEEKLY;UNTIL=20261231\n")  // starts after
      FTR;
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(doc, true));
  TEST_ASSERT_EQUAL_UINT(3, L.event_count());  // Inside, Trip, the running weekly
  TEST_ASSERT_EQUAL_UINT(4, L.outside());
  TEST_ASSERT_EQUAL_UINT(0, L.skipped());
  // Without a window all seven are kept.
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(doc, false));
  TEST_ASSERT_EQUAL_UINT(7, L.event_count());
}

static void test_lenient_fatal_errors_stay_fatal(void) {
  TEST_ASSERT_EQUAL_INT(ICS_ERR_MALFORMED, lparse(HDR EV("DTSTART" TZ ":2026ABCD\n") FTR));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_MALFORMED, lparse(HDR "BEGIN:VEVENT\nDTSTART;VALUE=DATE:20261006\n"));  // open VEVENT
  TEST_ASSERT_EQUAL_INT(ICS_ERR_MALFORMED, lparse(HDR EV("SUMMARY:No start\n") FTR));
  // 201 events inside the window: too many. 250 with 125 outside the window: fine.
  size_t n = (size_t)snprintf(big, sizeof big, "%s", HDR);
  for (int i = 0; i < 201; i++) n += (size_t)snprintf(big + n, sizeof big - n, EV("DTSTART;VALUE=DATE:20261006\n"));
  snprintf(big + n, sizeof big - n, "%s", FTR);
  TEST_ASSERT_EQUAL_INT(ICS_ERR_TOO_MANY_EVENTS, lparse(big, true));
  n = (size_t)snprintf(big, sizeof big, "%s", HDR);
  for (int i = 0; i < 250; i++)
    n += (size_t)snprintf(big + n, sizeof big - n, (i % 2) ? EV("DTSTART;VALUE=DATE:20261006\n") : EV("DTSTART;VALUE=DATE:20251006\n"));
  snprintf(big + n, sizeof big - n, "%s", FTR);
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(big, true));
  TEST_ASSERT_EQUAL_UINT(125, L.event_count());
  TEST_ASSERT_EQUAL_UINT(125, L.outside());
}

// Google-style family feed: all-day (VALUE=DATE), UTC (Z) and TZID events plus ignored properties.
static void test_family_all_day_utc_tzid(void) {
  const char* doc =
      HDR "X-WR-CALNAME:synthetic\nX-WR-TIMEZONE:Europe/Helsinki\n"
      EV("DTSTART;VALUE=DATE:20261203\nDTEND;VALUE=DATE:20261204\nDTSTAMP:20261101T100000Z\nUID:a1@example.invalid\n"
         "CREATED:20261101T100000Z\nDESCRIPTION:secret text must not leak\nLAST-MODIFIED:20261101T100000Z\n"
         "LOCATION:secret place\nSEQUENCE:0\nSTATUS:CONFIRMED\nSUMMARY:Alfa: Prov i matematik\nTRANSP:TRANSPARENT\n")
      EV("DTSTART:20261203T070000Z\nDTEND:20261203T080000Z\nUID:b2@example.invalid\nSTATUS:CONFIRMED\nSUMMARY:Utflykt\n"
         "ATTENDEE;CN=Nobody:mailto:nobody@example.invalid\nORGANIZER:mailto:nobody@example.invalid\n")
      EV("DTSTART" TZ ":20261203T101500\nDTEND" TZ ":20261203T111500\nUID:c3@example.invalid\nSUMMARY:Beta: Utvecklingssamtal\n"
         "BEGIN:VALARM\nACTION:DISPLAY\nDESCRIPTION:alarm secret\nTRIGGER:-PT15M\nEND:VALARM\n")
      EV("DTSTART;VALUE=DATE:20261207\nDTEND;VALUE=DATE:20261209\nSUMMARY:Gamma: Lov\n")  // two days
      FTR;
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(doc, true, D(2026, 12, 1), D(2026, 12, 20)));
  TEST_ASSERT_EQUAL_UINT(4, L.event_count());
  TEST_ASSERT_EQUAL_UINT(0, L.skipped());
  const int n = lexpand(D(2026, 12, 3), D(2026, 12, 8));
  TEST_ASSERT_EQUAL_INT(5, n);
  TEST_ASSERT_TRUE(LO[0].all_day);
  TEST_ASSERT_EQUAL_STRING("Alfa: Prov i matematik", LO[0].title);
  TEST_ASSERT_FALSE(LO[1].all_day);
  TEST_ASSERT_EQUAL_INT(9 * 60, LO[1].start_min);        // 07:00Z in winter = 09:00 local
  TEST_ASSERT_EQUAL_INT(10 * 60, LO[1].end_min);
  TEST_ASSERT_EQUAL_STRING("Utflykt", LO[1].title);
  TEST_ASSERT_EQUAL_INT(10 * 60 + 15, LO[2].start_min);  // TZID local
  TEST_ASSERT_EQUAL_INT(20261207, ymd(LO[3]));           // two all-day dates
  TEST_ASSERT_EQUAL_INT(20261208, ymd(LO[4]));
  // Nothing from DESCRIPTION, LOCATION, ATTENDEE or alarms is kept.
  for (int i = 0; i < n; i++) {
    TEST_ASSERT_NULL(strstr(LO[i].title, "secret"));
    TEST_ASSERT_NULL(strstr(LO[i].title, "nobody"));
  }
  // Summer time: 07:00Z in July is 10:00 local.
  TEST_ASSERT_EQUAL_INT(ICS_OK, lparse(HDR EV("DTSTART:20270707T070000Z\nDTEND:20270707T080000Z\nSUMMARY:Sommar\n") FTR));
  TEST_ASSERT_EQUAL_INT(1, lexpand(D(2027, 7, 1), D(2027, 7, 31)));
  TEST_ASSERT_EQUAL_INT(10 * 60, LO[0].start_min);
}

static void test_strict_mode_unchanged(void) {
  struct C {
    const char* lines;
    IcsError want;
  };
  static const C cases[] = {
      {LESSON_START "RRULE:FREQ=WEEKLY;BYDAY=MO;UNTIL=20261026\n", ICS_ERR_BYDAY},
      {LESSON_START "RRULE:FREQ=WEEKLY\n", ICS_ERR_RRULE_UNSUPPORTED},
      {LESSON_START "RRULE:FREQ=MONTHLY;UNTIL=20261231\n", ICS_ERR_FREQ},
      {LESSON_START "RDATE:20261012T081500\n", ICS_ERR_RDATE},
      {LESSON_START "DURATION:PT1H\n", ICS_ERR_DURATION},
      {"DTSTART;TZID=Europe/Stockholm:20261005T081500\n", ICS_ERR_TZID},
      {"DTSTART:20261005T081500\n", ICS_ERR_MALFORMED},
      {"DTSTART;VALUE=DATE:19991231\n", ICS_ERR_RANGE},
  };
  for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    snprintf(big, sizeof big, HDR "BEGIN:VEVENT\n%sEND:VEVENT\n" FTR, cases[i].lines);
    L.begin();  // default mode is strict
    IcsError e = L.feed(big, strlen(big));
    if (e == ICS_OK) e = L.finish();
    TEST_ASSERT_EQUAL_INT(cases[i].want, e);
  }
  // STATUS is only looked at in lenient mode.
  L.begin();
  const char* s = HDR EV(LESSON_START "STATUS:CANCELLED\n") FTR;
  TEST_ASSERT_EQUAL_INT(ICS_OK, L.feed(s, strlen(s)));
  TEST_ASSERT_EQUAL_INT(ICS_OK, L.finish());
  TEST_ASSERT_EQUAL_UINT(1, L.event_count());
}

void run_lenient_tests() {
  RUN_TEST(test_lenient_skips_each_unsupported);
  RUN_TEST(test_lenient_skips_time_constructs);
  RUN_TEST(test_lenient_exdates_rolled_back);
  RUN_TEST(test_lenient_byday_equal_to_start_weekday);
  RUN_TEST(test_lenient_weekly_without_until);
  RUN_TEST(test_window_drops_and_keeps);
  RUN_TEST(test_lenient_fatal_errors_stay_fatal);
  RUN_TEST(test_family_all_day_utc_tzid);
  RUN_TEST(test_strict_mode_unchanged);
}
