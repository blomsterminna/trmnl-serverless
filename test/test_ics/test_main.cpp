// SPEC-0001 host tests. Synthetic fixtures only; no network, no files.
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "fixtures.h"
#include "ics/ics_parser.h"
#include "ics/ics_time.h"

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

static IcsParser P;  // ~40 KB: static, as the header requires
static IcsParser Q;
static IcsOccurrence OUT[600];

static IcsDate D(int y, int m, int d) {
  IcsDate x;
  x.y = (int16_t)y;
  x.m = (uint8_t)m;
  x.d = (uint8_t)d;
  return x;
}
static int day_of(const IcsOccurrence& o) { return ics_days_from_civil(o.date.y, o.date.m, o.date.d); }
static int ymd(const IcsOccurrence& o) { return o.date.y * 10000 + o.date.m * 100 + o.date.d; }

static IcsError parse(IcsParser& p, const char* s) {
  p.begin();
  IcsError e = p.feed(s, strlen(s));
  if (e != ICS_OK) return e;
  return p.finish();
}

static int run(const char* s, IcsDate from, IcsDate to, const IcsDate* hol = nullptr, size_t nh = 0) {
  TEST_ASSERT_EQUAL_INT(ICS_OK, parse(P, s));
  return P.expand(from, to, hol, nh, OUT, sizeof(OUT) / sizeof(OUT[0]));
}

static IcsError err_for(const char* extra, const char* start_lines = LESSON_START) {
  static char buf[4096];
  snprintf(buf, sizeof(buf), HDR "BEGIN:VEVENT\n%s%s" "END:VEVENT\n" FTR, start_lines, extra);
  return parse(P, buf);
}

// 1
void test_weekly_until_date(void) {
  int n = run(HDR EV(LESSON_START TITLE_MATH "RRULE:FREQ=WEEKLY;UNTIL=20261026\n") FTR, D(2026, 10, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(4, n);
  TEST_ASSERT_EQUAL_INT(20261005, ymd(OUT[0]));
  TEST_ASSERT_EQUAL_INT(20261026, ymd(OUT[3]));  // UNTIL day included, nothing later
  TEST_ASSERT_EQUAL_INT(8 * 60 + 15, OUT[0].start_min);
  TEST_ASSERT_EQUAL_INT(9 * 60, OUT[0].end_min);
  TEST_ASSERT_EQUAL_STRING("Testlektion A", OUT[0].title);
}

// 2: UTC UNTIL compared as an instant. 06:00Z on 19 Oct = 09:00 local (UTC+3).
void test_weekly_until_utc(void) {
  int n = run(HDR EV(LESSON_START "RRULE:FREQ=WEEKLY;UNTIL=20261019T060000Z\n") FTR, D(2026, 10, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(3, n);
  TEST_ASSERT_EQUAL_INT(20261019, ymd(OUT[2]));
  // 05:00Z = 08:00 local, before the 08:15 lesson: 19 Oct is excluded.
  n = run(HDR EV(LESSON_START "RRULE:FREQ=WEEKLY;UNTIL=20261019T050000Z\n") FTR, D(2026, 10, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(2, n);
  TEST_ASSERT_EQUAL_INT(20261012, ymd(OUT[1]));
}

// until_floating_local
void test_until_floating_local(void) {
  int n = run(HDR EV(LESSON_START "RRULE:FREQ=WEEKLY;UNTIL=20261026T081500\n") FTR, D(2026, 10, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(4, n);
  TEST_ASSERT_EQUAL_INT(20261026, ymd(OUT[3]));
  n = run(HDR EV(LESSON_START "RRULE:FREQ=WEEKLY;UNTIL=20261026T081400\n") FTR, D(2026, 10, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(3, n);
}

// 3
void test_exdate_single_and_comma_two_lines(void) {
  int n = run(HDR EV(LESSON_START "RRULE:FREQ=WEEKLY;UNTIL=20261109\n"
                     "EXDATE" TZ ":20261012T081500\n"
                     "EXDATE" TZ ":20261019T081500,20261026T081500\n") FTR,
              D(2026, 10, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(3, n);  // 5 Oct, 2 Nov, 9 Nov
  TEST_ASSERT_EQUAL_INT(20261005, ymd(OUT[0]));
  TEST_ASSERT_EQUAL_INT(20261102, ymd(OUT[1]));
  TEST_ASSERT_EQUAL_INT(20261109, ymd(OUT[2]));
}

// exdate_floating_list: real-feed form, no TZID and no Z
void test_exdate_floating_list(void) {
  int n = run(HDR EV(LESSON_START "RRULE:FREQ=WEEKLY;UNTIL=20261026T235959\n"
                     "EXDATE:20261012T081500,20261019T081500\n") FTR,
              D(2026, 10, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(2, n);
  TEST_ASSERT_EQUAL_INT(20261005, ymd(OUT[0]));
  TEST_ASSERT_EQUAL_INT(20261026, ymd(OUT[1]));
  // A floating value at a different time of day removes nothing.
  n = run(HDR EV(LESSON_START "RRULE:FREQ=WEEKLY;UNTIL=20261026T235959\nEXDATE:20261012T091500\n") FTR, D(2026, 10, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(4, n);
}

void test_exdate_date_and_utc(void) {
  int n = run(HDR EV(LESSON_START "RRULE:FREQ=WEEKLY;UNTIL=20261026\n"
                     "EXDATE;VALUE=DATE:20261012\n"
                     "EXDATE:20261019T051500Z\n") FTR,  // 05:15Z = 08:15 local (UTC+3)
              D(2026, 10, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(2, n);
  TEST_ASSERT_EQUAL_INT(20261005, ymd(OUT[0]));
  TEST_ASSERT_EQUAL_INT(20261026, ymd(OUT[1]));
}

// 4
void test_two_periods_no_overlap(void) {
  int n = run(HDR EV("DTSTART" TZ ":20260817T081500\nDTEND" TZ ":20260817T090000\nRRULE:FREQ=WEEKLY;UNTIL=20261016T000000\n")
                  EV("DTSTART" TZ ":20261019T081500\nDTEND" TZ ":20261019T090000\nRRULE:FREQ=WEEKLY;UNTIL=20261221T235959\n") FTR,
              D(2026, 8, 1), D(2026, 12, 31));
  TEST_ASSERT_EQUAL_INT(19, n);  // 9 + 10
  for (int i = 1; i < n; i++) TEST_ASSERT_TRUE(day_of(OUT[i]) > day_of(OUT[i - 1]));  // sorted, no day twice
  TEST_ASSERT_EQUAL_INT(20261012, ymd(OUT[8]));
  TEST_ASSERT_EQUAL_INT(20261019, ymd(OUT[9]));
}

// 5
void test_oneoff_timed_and_allday(void) {
  int n = run(HDR EV("DTSTART" TZ ":20261112T100000\nDTEND" TZ ":20261112T113000\nSUMMARY:Test exam\n")
                  EV("DTSTART;VALUE=DATE:20261120\nDTEND;VALUE=DATE:20261121\nSUMMARY:Test trip\n") FTR,
              D(2026, 11, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(2, n);
  TEST_ASSERT_EQUAL_INT(20261112, ymd(OUT[0]));
  TEST_ASSERT_FALSE(OUT[0].all_day);
  TEST_ASSERT_EQUAL_INT(600, OUT[0].start_min);
  TEST_ASSERT_EQUAL_INT(690, OUT[0].end_min);
  TEST_ASSERT_EQUAL_INT(20261120, ymd(OUT[1]));
  TEST_ASSERT_TRUE(OUT[1].all_day);
  TEST_ASSERT_EQUAL_STRING("Test trip", OUT[1].title);
}

void test_multiday_allday_trip(void) {
  const char* ics = HDR EV("DTSTART;VALUE=DATE:20261120\nDTEND;VALUE=DATE:20261122\nSUMMARY:Two day trip\n") FTR;
  int n = run(ics, D(2026, 11, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(2, n);  // DTEND exclusive: 20 and 21 only
  TEST_ASSERT_EQUAL_INT(20261120, ymd(OUT[0]));
  TEST_ASSERT_EQUAL_INT(20261121, ymd(OUT[1]));
  n = run(ics, D(2026, 11, 21), D(2026, 11, 21));  // range clipping
  TEST_ASSERT_EQUAL_INT(1, n);
  TEST_ASSERT_EQUAL_INT(20261121, ymd(OUT[0]));
}

// 6
void test_holiday_mask(void) {
  IcsDate hol[1] = {D(2026, 10, 19)};
  int n = run(HDR EV(LESSON_START "RRULE:FREQ=WEEKLY;UNTIL=20261109\n")
                  EV("DTSTART" TZ ":20261019T100000\nDTEND" TZ ":20261019T110000\nSUMMARY:Test exam\n") FTR,
              D(2026, 10, 1), D(2026, 11, 30), hol, 1);
  TEST_ASSERT_EQUAL_INT(6, n);  // 5 lessons + the exam
  int on19 = 0;
  for (int i = 0; i < n; i++)
    if (ymd(OUT[i]) == 20261019) {
      on19++;
      TEST_ASSERT_EQUAL_STRING("Test exam", OUT[i].title);
    }
  TEST_ASSERT_EQUAL_INT(1, on19);
}

// 7
void test_dst_october_2026(void) {
  int n = run(HDR EV(LESSON_START "RRULE:FREQ=WEEKLY;UNTIL=20261102\n") FTR, D(2026, 10, 19), D(2026, 11, 2));
  TEST_ASSERT_EQUAL_INT(3, n);
  TEST_ASSERT_EQUAL_INT(20261026, ymd(OUT[1]));
  TEST_ASSERT_EQUAL_INT(8 * 60 + 15, OUT[1].start_min);  // wall clock unchanged after the 25 Oct switch
  TEST_ASSERT_EQUAL_INT(9 * 60, OUT[1].end_min);
}

void test_dst_march_2027(void) {
  int n = run(HDR EV("DTSTART" TZ ":20270322T081500\nDTEND" TZ ":20270322T090000\nRRULE:FREQ=WEEKLY;UNTIL=20270405\n") FTR,
              D(2027, 3, 20), D(2027, 4, 5));
  TEST_ASSERT_EQUAL_INT(3, n);
  TEST_ASSERT_EQUAL_INT(20270329, ymd(OUT[1]));
  TEST_ASSERT_EQUAL_INT(8 * 60 + 15, OUT[1].start_min);
  // Offsets at the switch instants: 2027-03-28 00:59Z is 02:59 local, 01:00Z is 04:00 local.
  int32_t sw = ics_days_from_civil(2027, 3, 28) * 1440;
  TEST_ASSERT_EQUAL_INT(sw + 179, ics_utc_to_local_min(sw + 59));
  TEST_ASSERT_EQUAL_INT(sw + 240, ics_utc_to_local_min(sw + 60));
  sw = ics_days_from_civil(2026, 10, 25) * 1440;  // 00:59Z is 03:59 local, 01:00Z is 03:00 local
  TEST_ASSERT_EQUAL_INT(sw + 239, ics_utc_to_local_min(sw + 59));
  TEST_ASSERT_EQUAL_INT(sw + 180, ics_utc_to_local_min(sw + 60));
}

// 8
void test_folded_and_crlf(void) {
  const char* lf = HDR "BEGIN:VEVENT\n" LESSON_START "SUMMARY:Matema\n tiikka och\n\t fysik\nRRULE:FREQ=WEEKLY;UNTIL=20261012\nEND:VEVENT\n" FTR;
  const char* crlf = "BEGIN:VCALENDAR\r\nBEGIN:VEVENT\r\n"
                     "DTSTART;TZID=Europe/Helsinki:20261005T081500\r\nDTEND;TZID=Europe/Helsinki:20261005T090000\r\n"
                     "SUMMARY:Matema\r\n tiikka och\r\n\t fysik\r\nRRULE:FREQ=WEEKLY;\r\n UNTIL=20261012\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n";
  int n = run(lf, D(2026, 10, 1), D(2026, 10, 31));
  TEST_ASSERT_EQUAL_INT(2, n);
  TEST_ASSERT_EQUAL_STRING("Matematiikka och fysik", OUT[0].title);
  n = run(crlf, D(2026, 10, 1), D(2026, 10, 31));
  TEST_ASSERT_EQUAL_INT(2, n);
  TEST_ASSERT_EQUAL_STRING("Matematiikka och fysik", OUT[1].title);
}

// RFC 5545 3.1: remove the line break and exactly ONE leading space/tab of the continuation line.
void test_fold_two_leading_spaces(void) {
  int n = run(HDR EV(LESSON_START "SUMMARY:Alpha\n  beta\n\t\tgamma\n") FTR, D(2026, 10, 5), D(2026, 10, 5));
  TEST_ASSERT_EQUAL_INT(1, n);
  // "  beta": one space is the fold marker, the other is content. "\t\tgamma": one tab content.
  TEST_ASSERT_EQUAL_STRING("Alpha beta\tgamma", OUT[0].title);
}

// UTC DTSTART/DTEND are converted to Europe/Helsinki local time.
void test_utc_dtstart_oneoff(void) {
  int n = run(HDR EV("DTSTART:20261024T070000Z\nDTEND:20261024T080000Z\nSUMMARY:Before autumn switch\n")   // UTC+3
                  EV("DTSTART:20261026T070000Z\nDTEND:20261026T080000Z\nSUMMARY:After autumn switch\n")    // UTC+2
                  EV("DTSTART:20270327T070000Z\nDTEND:20270327T080000Z\nSUMMARY:Before spring switch\n")   // UTC+2
                  EV("DTSTART:20270329T070000Z\nDTEND:20270329T080000Z\nSUMMARY:After spring switch\n") FTR, // UTC+3
              D(2026, 10, 1), D(2027, 4, 30));
  TEST_ASSERT_EQUAL_INT(4, n);
  TEST_ASSERT_EQUAL_INT(20261024, ymd(OUT[0]));
  TEST_ASSERT_EQUAL_INT(10 * 60, OUT[0].start_min);
  TEST_ASSERT_EQUAL_INT(11 * 60, OUT[0].end_min);
  TEST_ASSERT_EQUAL_INT(20261026, ymd(OUT[1]));
  TEST_ASSERT_EQUAL_INT(9 * 60, OUT[1].start_min);
  TEST_ASSERT_EQUAL_INT(10 * 60, OUT[1].end_min);
  TEST_ASSERT_EQUAL_INT(20270327, ymd(OUT[2]));
  TEST_ASSERT_EQUAL_INT(9 * 60, OUT[2].start_min);
  TEST_ASSERT_EQUAL_INT(20270329, ymd(OUT[3]));
  TEST_ASSERT_EQUAL_INT(10 * 60, OUT[3].start_min);
  // UTC late evening rolls over to the next local date.
  n = run(HDR EV("DTSTART:20261110T223000Z\nDTEND:20261110T233000Z\n") FTR, D(2026, 11, 1), D(2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(1, n);
  TEST_ASSERT_EQUAL_INT(20261111, ymd(OUT[0]));
  TEST_ASSERT_EQUAL_INT(30, OUT[0].start_min);  // 22:30Z + 2h = 00:30 local
}

void test_chunked_feed(void) {
  const char* s = "BEGIN:VCALENDAR\r\nBEGIN:VEVENT\r\n"
                  "DTSTART;TZID=Europe/Helsinki:20261005T081500\r\nDTEND;TZID=Europe/Helsinki:20261005T090000\r\n"
                  "SUMMARY:Fold\r\n ed title\r\nRRULE:FREQ=WEEKLY;UNTIL=20261026T235959\r\n"
                  "EXDATE:20261012T081500,20261019T081500\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n";
  TEST_ASSERT_EQUAL_INT(ICS_OK, parse(P, s));
  Q.begin();
  for (size_t i = 0; s[i]; i++) TEST_ASSERT_EQUAL_INT(ICS_OK, Q.feed(s + i, 1));
  TEST_ASSERT_EQUAL_INT(ICS_OK, Q.finish());
  static IcsOccurrence A[16], B[16];
  int na = P.expand(D(2026, 10, 1), D(2026, 11, 30), nullptr, 0, A, 16);
  int nb = Q.expand(D(2026, 10, 1), D(2026, 11, 30), nullptr, 0, B, 16);
  TEST_ASSERT_EQUAL_INT(2, na);
  TEST_ASSERT_EQUAL_INT(na, nb);
  for (int i = 0; i < na; i++) {
    TEST_ASSERT_EQUAL_INT(ymd(A[i]), ymd(B[i]));
    TEST_ASSERT_EQUAL_INT(A[i].start_min, B[i].start_min);
    TEST_ASSERT_EQUAL_STRING(A[i].title, B[i].title);
  }
  TEST_ASSERT_EQUAL_STRING("Folded title", A[0].title);
}

static bool contains(const void* hay, size_t hn, const char* needle) {
  const unsigned char* h = (const unsigned char*)hay;
  const size_t nn = strlen(needle);
  for (size_t i = 0; i + nn <= hn; i++)
    if (memcmp(h + i, needle, nn) == 0) return true;
  return false;
}

// 9
void test_no_leak_description_location(void) {
  const char* ics = HDR EV(LESSON_START "SUMMARY:Visible title\n"
                           "DESCRIPTION:SENTINEL_DESC_91c2 secret body\n continued SENTINEL_FOLD_5d7e\n"
                           "LOCATION:SENTINEL_LOC_4b18\n"
                           "ORGANIZER;CN=SENTINEL_ORG_22aa:mailto:x@example.invalid\n"
                           "ATTENDEE;CN=SENTINEL_ATT_77f0:mailto:y@example.invalid\n"
                           "BEGIN:VALARM\nDESCRIPTION:SENTINEL_ALARM_3e9d\nEND:VALARM\n"
                           "RRULE:FREQ=WEEKLY;UNTIL=20261012\n") FTR;
  int n = run(ics, D(2026, 10, 1), D(2026, 10, 31));
  TEST_ASSERT_EQUAL_INT(2, n);
  const char* sentinels[] = {"SENTINEL_DESC", "SENTINEL_FOLD", "SENTINEL_LOC", "SENTINEL_ORG",
                             "SENTINEL_ATT",  "SENTINEL_ALARM", "example.invalid", "secret body"};
  for (size_t i = 0; i < sizeof(sentinels) / sizeof(sentinels[0]); i++) {
    TEST_ASSERT_FALSE(contains(OUT, n * sizeof(IcsOccurrence), sentinels[i]));
    TEST_ASSERT_FALSE(contains(&P, sizeof(P), sentinels[i]));  // not retained anywhere in the parser
  }
}

static bool valid_utf8(const char* s) {
  const unsigned char* p = (const unsigned char*)s;
  while (*p) {
    int extra = (*p < 0x80) ? 0 : ((*p & 0xE0) == 0xC0) ? 1 : ((*p & 0xF0) == 0xE0) ? 2 : ((*p & 0xF8) == 0xF0) ? 3 : -1;
    if (extra < 0) return false;
    p++;
    while (extra--) {
      if ((*p & 0xC0) != 0x80) return false;
      p++;
    }
  }
  return true;
}

static void title_case(const char* prefix_char, int prefix_n, const char* glyph, int glyph_n, size_t want_len) {
  static char ics[1024];
  char t[300];
  size_t n = 0;
  for (int i = 0; i < prefix_n; i++) t[n++] = prefix_char[0];
  for (int i = 0; i < glyph_n; i++) {
    for (const char* g = glyph; *g; g++) t[n++] = *g;
  }
  t[n] = 0;
  snprintf(ics, sizeof(ics), HDR "BEGIN:VEVENT\n" LESSON_START "SUMMARY:%s\nEND:VEVENT\n" FTR, t);
  TEST_ASSERT_EQUAL_INT(1, run(ics, D(2026, 10, 5), D(2026, 10, 5)));
  TEST_ASSERT_TRUE(valid_utf8(OUT[0].title));
  TEST_ASSERT_EQUAL_INT((int)want_len, (int)strlen(OUT[0].title));
}

// 10
void test_title_truncation_utf8(void) {
  const char a_uml[] = {(char)0xC3, (char)0xA4, 0};  // a with diaeresis, 2 bytes
  const char o_uml[] = {(char)0xC3, (char)0xB6, 0};
  const char a_ring[] = {(char)0xC3, (char)0xA5, 0};
  title_case("x", 47, a_uml, 1, 47);   // cut falls inside the 2-byte letter: back off to 47
  title_case("x", 46, a_uml, 2, 48);   // fits exactly
  title_case("x", 0, o_uml, 30, 48);   // 24 letters fit, the rest dropped
  title_case("x", 0, a_ring, 30, 48);
  title_case("x", 80, a_uml, 0, 48);   // plain ASCII
  title_case("x", 5, a_uml, 2, 9);     // short title untouched
}

// 11
void test_error_codes(void) {
  const char* DT = "DTSTART" TZ ":20261005T081500\n";
  TEST_ASSERT_EQUAL_INT(ICS_ERR_FREQ, err_for("RRULE:FREQ=DAILY;UNTIL=20261101\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_FREQ, err_for("RRULE:FREQ=MONTHLY;UNTIL=20261101\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_BYDAY, err_for("RRULE:FREQ=WEEKLY;BYDAY=MO;UNTIL=20261101\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_BYMONTHDAY, err_for("RRULE:FREQ=WEEKLY;BYMONTHDAY=5;UNTIL=20261101\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_COUNT, err_for("RRULE:FREQ=WEEKLY;COUNT=3\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_INTERVAL, err_for("RRULE:FREQ=WEEKLY;INTERVAL=2;UNTIL=20261101\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_RDATE, err_for("RDATE" TZ ":20261012T081500\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_RECURRENCE_ID, err_for("RECURRENCE-ID" TZ ":20261012T081500\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_TZID, err_for("", "DTSTART;TZID=Europe/Stockholm:20261005T081500\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_TZID, err_for("EXDATE;TZID=America/New_York:20261012T081500\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_DURATION, err_for("DURATION:PT45M\n", DT));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_RRULE_UNSUPPORTED, err_for("RRULE:FREQ=WEEKLY;WKST=MO;UNTIL=20261101\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_RRULE_UNSUPPORTED, err_for("RRULE:FREQ=WEEKLY\n"));  // no UNTIL
  TEST_ASSERT_EQUAL_INT(ICS_ERR_MALFORMED, err_for("RRULE:FREQ=WEEKLY;UNTIL=2026-11-01\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_MALFORMED, err_for("RRULE:FREQ=WEEKLY;UNTIL=20261101T0000\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_MALFORMED, err_for("", "DTSTART:20261005T081500\n"));  // floating DTSTART
  TEST_ASSERT_EQUAL_INT(ICS_ERR_MALFORMED, err_for("", "DTSTART" TZ ":20261305T081500\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_RANGE, err_for("", "DTSTART" TZ ":21001005T081500\n"));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_MALFORMED, err_for("", "SUMMARY:no start\n"));
  TEST_ASSERT_EQUAL_INT(ICS_OK, err_for(""));
  // sticky: feeding more after an error changes nothing
  err_for("RDATE" TZ ":20261012T081500\n");
  TEST_ASSERT_EQUAL_INT(ICS_ERR_RDATE, P.feed("BEGIN:VEVENT\n", 13));
  TEST_ASSERT_EQUAL_INT(ICS_ERR_RDATE, P.finish());
  TEST_ASSERT_EQUAL_INT(0, P.expand(D(2026, 1, 1), D(2026, 12, 31), nullptr, 0, OUT, 10));
}

void test_duration_rejected(void) {
  TEST_ASSERT_EQUAL_INT(ICS_ERR_DURATION, err_for("DURATION:PT1H\n", "DTSTART" TZ ":20261005T081500\n"));
}

// 12
void test_too_many_events(void) {
  const char* ev = "BEGIN:VEVENT\nDTSTART;TZID=Europe/Helsinki:20261012T081500\nEND:VEVENT\n";
  P.begin();
  TEST_ASSERT_EQUAL_INT(ICS_OK, P.feed("BEGIN:VCALENDAR\n", 16));
  for (size_t i = 0; i < ICS_MAX_EVENTS; i++) TEST_ASSERT_EQUAL_INT(ICS_OK, P.feed(ev, strlen(ev)));
  TEST_ASSERT_EQUAL_INT(ICS_OK, P.finish());
  TEST_ASSERT_EQUAL_UINT(ICS_MAX_EVENTS, P.event_count());
  P.begin();
  P.feed("BEGIN:VCALENDAR\n", 16);
  for (size_t i = 0; i < ICS_MAX_EVENTS; i++) P.feed(ev, strlen(ev));
  P.feed(ev, strlen(ev));  // the 201st event is finalised when its END line is flushed
  TEST_ASSERT_EQUAL_INT(ICS_ERR_TOO_MANY_EVENTS, P.finish());
}

void test_too_many_exdates(void) {
  const char* line = "EXDATE:20261012T081500,20261012T081500,20261012T081500\n";
  P.begin();
  const char* head = "BEGIN:VEVENT\nDTSTART;TZID=Europe/Helsinki:20261005T081500\n";
  P.feed(head, strlen(head));
  IcsError e = ICS_OK;
  for (int i = 0; i < 342 && e == ICS_OK; i++) e = P.feed(line, strlen(line));  // 1026 values > 1024
  if (e == ICS_OK) e = P.finish();  // the last line is processed when flushed
  TEST_ASSERT_EQUAL_INT(ICS_ERR_TOO_MANY_EXDATES, e);
}

void test_leap_and_year_boundary(void) {
  TEST_ASSERT_EQUAL_INT(0, ics_days_from_civil(2000, 1, 1));
  TEST_ASSERT_EQUAL_INT(6, ics_weekday(0));  // Saturday
  TEST_ASSERT_EQUAL_INT(1, ics_weekday(ics_days_from_civil(2026, 10, 26)));  // Monday
  int y, m, d;
  ics_civil_from_days(ics_days_from_civil(2028, 2, 28) + 1, y, m, d);
  TEST_ASSERT_TRUE(y == 2028 && m == 2 && d == 29);
  ics_civil_from_days(ics_days_from_civil(2028, 2, 28) + 2, y, m, d);
  TEST_ASSERT_TRUE(y == 2028 && m == 3 && d == 1);
  TEST_ASSERT_FALSE(ics_valid_date(2027, 2, 29));
  TEST_ASSERT_TRUE(ics_valid_date(2028, 2, 29));
  for (int32_t i = 0; i < 36525; i += 7) {  // round trip over the whole supported range
    ics_civil_from_days(i, y, m, d);
    TEST_ASSERT_EQUAL_INT(i, ics_days_from_civil(y, m, d));
  }
  int n = run(HDR EV("DTSTART" TZ ":20261228T081500\nDTEND" TZ ":20261228T090000\nRRULE:FREQ=WEEKLY;UNTIL=20270111\n") FTR,
              D(2026, 12, 20), D(2027, 1, 31));
  TEST_ASSERT_EQUAL_INT(3, n);
  TEST_ASSERT_EQUAL_INT(20261228, ymd(OUT[0]));
  TEST_ASSERT_EQUAL_INT(20270104, ymd(OUT[1]));
  TEST_ASSERT_EQUAL_INT(20270111, ymd(OUT[2]));
}

void run_lenient_tests();

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_weekly_until_date);                    // spec 1
  RUN_TEST(test_weekly_until_utc);                     // spec 2
  RUN_TEST(test_until_floating_local);                 // owner addition
  RUN_TEST(test_exdate_single_and_comma_two_lines);    // spec 3
  RUN_TEST(test_exdate_floating_list);                 // owner addition
  RUN_TEST(test_exdate_date_and_utc);                  // extra
  RUN_TEST(test_two_periods_no_overlap);               // spec 4
  RUN_TEST(test_oneoff_timed_and_allday);              // spec 5
  RUN_TEST(test_multiday_allday_trip);                 // owner addition
  RUN_TEST(test_holiday_mask);                         // spec 6
  RUN_TEST(test_dst_october_2026);                     // spec 7
  RUN_TEST(test_dst_march_2027);                       // spec 7
  RUN_TEST(test_folded_and_crlf);                      // spec 8
  RUN_TEST(test_fold_two_leading_spaces);              // owner addition
  RUN_TEST(test_utc_dtstart_oneoff);                   // owner addition
  RUN_TEST(test_chunked_feed);                         // approved extra
  RUN_TEST(test_no_leak_description_location);         // spec 9
  RUN_TEST(test_title_truncation_utf8);                // spec 10
  RUN_TEST(test_error_codes);                          // spec 11
  RUN_TEST(test_duration_rejected);                    // owner addition
  RUN_TEST(test_too_many_events);                      // spec 12
  RUN_TEST(test_too_many_exdates);                     // owner addition (new code)
  RUN_TEST(test_leap_and_year_boundary);               // approved extra
  run_lenient_tests();                                 // SPEC-0006
  return UNITY_END();
}
