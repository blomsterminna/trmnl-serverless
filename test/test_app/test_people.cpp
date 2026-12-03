// SPEC-0005 host tests: people key validation and the 15-day list. Synthetic names only.
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "app/app_people.h"
#include "app/app_text_sv.h"

static AppPeopleLine g_l[APP_PEOPLE_LINES];

static int upcoming(const char* people, int y, int m, int d) {
  memset(g_l, 0, sizeof g_l);
  return app_people_upcoming(people, y, m, d, g_l, APP_PEOPLE_LINES);
}

static void test_people_check_valid(void) {
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check("0321;Zane;1962;0517;0517"));
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check("0321;Zane;;;"));                // empty fields allowed
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check(";Robin;;0612;"));               // name day only
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check(";Robin;;;0613"));
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check("0229;Zed;2000;;"));             // 29 February
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check("0101;A;1962;;|0602;B;;;"));
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check("0101;\303\226si;2006;;"));      // Latin-1 name
}

static void test_people_check_invalid(void) {
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check(nullptr));
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check(""));
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0101;A;;;|"));          // trailing '|'
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0101;A;;;||0202;B;;;"));
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0101;A;;"));            // 4 fields
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0101;A;;;;;"));         // 7 fields
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0001;A;;;"));           // month 00
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("1301;A;;;"));           // month 13
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0100;A;;;"));           // day 00
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0132;A;;;"));           // day 32
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0230;A;;;"));           // 30 February
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0431;A;;;"));           // 31 April
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("101;A;;;"));            // short date
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("01a1;A;;;"));
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0101;A;1899;;"));       // year range
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0101;A;2100;;"));
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0101;A;99;;"));
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0101;;;;"));            // empty name
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0101;Aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa;;;"));  // 33
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check("0101;Aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa;;;"));            // 32
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0101;A\tB;;;"));        // control character
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check(";A;;;"));               // no date at all
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_CHARSET, app_people_check("0101;\342\202\254;;;"));  // euro sign
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_CHARSET, app_people_check("0101;\304\200;;;"));      // U+0100
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_CHARSET, app_people_check("0101;\303;;;"));          // truncated UTF-8
}

static void test_people_length_limit(void) {
  static char big[1600];
  size_t n = 0;
  for (int i = 0; i < 33; i++) n += (size_t)snprintf(big + n, sizeof big - n, "%s0101;Aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa;1953;;", i ? "|" : "");
  n += (size_t)snprintf(big + n, sizeof big - n, "|0101;bbbbbbb;;;");  // total exactly 1500 bytes
  TEST_ASSERT_EQUAL_UINT(1500, strlen(big));
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check(big));
  n = (size_t)snprintf(big, sizeof big, "%s", big);
  strcat(big, "x");
  TEST_ASSERT_EQUAL_INT(PEOPLE_TOO_LONG, app_people_check(big));
}

static const char* const kSample = "1004;Zane;1953;1009;1009|1009;Robin;;1009;1012";

static void test_people_list_sample(void) {
  const int n = upcoming(kSample, 2026, 10, 4);
  TEST_ASSERT_EQUAL_INT(5, n);
  TEST_ASSERT_EQUAL_STRING("Idag: Grattis Zane, 73 \303\245r!", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(0, g_l[0].offset);
  TEST_ASSERT_EQUAL_STRING("9.10 Robin fyller \303\245r (om 5 dagar)", g_l[1].text);  // birthday first
  TEST_ASSERT_EQUAL_STRING("9.10 Namnsdag: Zane", g_l[2].text);                       // fi == sv: once
  TEST_ASSERT_EQUAL_STRING("9.10 Namnsdag: Robin", g_l[3].text);
  TEST_ASSERT_EQUAL_STRING("12.10 Namnsdag: Robin", g_l[4].text);                       // sv date differs
  TEST_ASSERT_EQUAL_INT(8, g_l[4].offset);
}

static void test_people_offsets_and_wording(void) {
  TEST_ASSERT_EQUAL_INT(1, upcoming("1004;Zane;1953;;", 2026, 9, 29));
  TEST_ASSERT_EQUAL_STRING("4.10 Zane fyller 73 (om 5 dagar)", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(1, upcoming("1004;Zane;1953;;", 2026, 10, 3));
  TEST_ASSERT_EQUAL_STRING("4.10 Zane fyller 73 (i morgon)", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(1, upcoming("1004;Zane;1953;;", 2026, 10, 2));
  TEST_ASSERT_EQUAL_STRING("4.10 Zane fyller 73 (om 2 dagar)", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(1, upcoming("1004;Zane;;;", 2026, 10, 2));
  TEST_ASSERT_EQUAL_STRING("4.10 Zane fyller \303\245r (om 2 dagar)", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(1, upcoming("1004;Zane;;;", 2026, 10, 4));
  TEST_ASSERT_EQUAL_STRING("Idag: Grattis Zane!", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(1, upcoming(";\303\226si;;1004;", 2026, 10, 4));
  TEST_ASSERT_EQUAL_STRING("Idag: Namnsdag \303\226si", g_l[0].text);
}

static void test_people_window_edges(void) {
  TEST_ASSERT_EQUAL_INT(1, upcoming("1216;X;;;", 2026, 12, 1));   // today + 15: included
  TEST_ASSERT_EQUAL_STRING("16.12 X fyller \303\245r (om 15 dagar)", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(0, upcoming("1217;X;;;", 2026, 12, 1));   // today + 16: excluded
  TEST_ASSERT_EQUAL_INT(0, upcoming("1130;X;;;", 2026, 12, 1));   // yesterday: excluded
}

static void test_people_year_change(void) {
  TEST_ASSERT_EQUAL_INT(2, upcoming("0103;Noor;2000;;|1231;Pat;1990;;", 2026, 12, 28));
  TEST_ASSERT_EQUAL_STRING("31.12 Pat fyller 36 (om 3 dagar)", g_l[0].text);
  TEST_ASSERT_EQUAL_STRING("3.1 Noor fyller 27 (om 6 dagar)", g_l[1].text);   // age uses the January year
  TEST_ASSERT_EQUAL_INT(1, upcoming(";Eli;;0104;", 2026, 12, 22));            // 13 days across the new year
  TEST_ASSERT_EQUAL_STRING("4.1 Namnsdag: Eli", g_l[0].text);
}

static void test_people_leap_day(void) {
  // Non-leap year: shown on 28 February.
  TEST_ASSERT_EQUAL_INT(1, upcoming("0229;Zed;2000;;", 2027, 2, 20));
  TEST_ASSERT_EQUAL_STRING("28.2 Zed fyller 27 (om 8 dagar)", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(1, upcoming("0229;Zed;2000;;", 2027, 2, 28));
  TEST_ASSERT_EQUAL_STRING("Idag: Grattis Zed, 27 \303\245r!", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(0, upcoming("0229;Zed;2000;;", 2027, 3, 1));          // not again on 1 March
  // Leap year: shown on 29 February, not on the 28th.
  TEST_ASSERT_EQUAL_INT(1, upcoming("0229;Zed;2000;;", 2028, 2, 20));
  TEST_ASSERT_EQUAL_STRING("29.2 Zed fyller 28 (om 9 dagar)", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(0, upcoming("0229;Zed;2000;;", 2028, 2, 3));  // 3 February: window ends 18 Feb
  TEST_ASSERT_EQUAL_INT(1, upcoming("0229;Zed;2000;;", 2028, 2, 28));
  TEST_ASSERT_EQUAL_STRING("29.2 Zed fyller 28 (i morgon)", g_l[0].text);
  // Name day on 29 February follows the same rule.
  TEST_ASSERT_EQUAL_INT(1, upcoming(";Zed;;0229;", 2027, 2, 27));
  TEST_ASSERT_EQUAL_STRING("28.2 Namnsdag: Zed", g_l[0].text);
  // fi on 28 and sv on 29 February in a non-leap year: the same day, one line.
  TEST_ASSERT_EQUAL_INT(1, upcoming(";Zed;;0228;0229", 2027, 2, 27));
}

static void test_people_sorted_and_capped(void) {
  // Given out of order, shown sorted by date.
  TEST_ASSERT_EQUAL_INT(3, upcoming("1210;C;;;|1203;A;;;|1206;B;;;", 2026, 12, 1));
  TEST_ASSERT_EQUAL_STRING("3.12 A fyller \303\245r (om 2 dagar)", g_l[0].text);
  TEST_ASSERT_EQUAL_STRING("6.12 B fyller \303\245r (om 5 dagar)", g_l[1].text);
  TEST_ASSERT_EQUAL_STRING("10.12 C fyller \303\245r (om 9 dagar)", g_l[2].text);
  // More than five lines: the earliest five (A..D today, E tomorrow; F, G and H cut).
  TEST_ASSERT_EQUAL_INT(5, upcoming("1201;A;;;|1201;B;;;|1201;C;;;|1201;D;;;|1202;E;;;|1202;F;;;|1203;G;;;|1204;H;;;", 2026, 12, 1));
  TEST_ASSERT_EQUAL_STRING("Idag: Grattis A!", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(1, g_l[4].offset);
}

static void test_people_invalid_gives_nothing(void) {
  TEST_ASSERT_EQUAL_INT(0, upcoming("not a list", 2026, 12, 1));
  TEST_ASSERT_EQUAL_INT(0, upcoming("", 2026, 12, 1));
  TEST_ASSERT_EQUAL_INT(0, upcoming(nullptr, 2026, 12, 1));
  TEST_ASSERT_EQUAL_INT(0, app_people_upcoming(kSample, 2026, 12, 5, g_l, 0));
}

// ---------- Amendment 1: six fields ----------
static void test_people_six_fields(void) {
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check("0321;Zane;1962;0517;0517;"));   // empty kind
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check("0321;Zane;1962;0517;0517;B"));
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check("1108;Br\303\266llopsdag;2016;;;A"));
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check("1108;Veronica;;;;A"));            // year optional
  TEST_ASSERT_EQUAL_INT(PEOPLE_OK, app_people_check("0321;Zane;1962;;|1108;X;2016;;;A|0101;Y;;0210;"));  // mixed
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0814;X;2013;;;a"));       // lower case
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0814;X;2013;;;X"));
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0814;X;2013;;;BA"));
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0814;X;2013;;;AB"));
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0814;X;2013;;;A;"));      // seventh field
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0814;X;2013;0719;;A"));   // A with fi date
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0814;X;2013;;0719;A"));   // A with sv date
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check(";X;2013;;;A"));           // A without a date
  TEST_ASSERT_EQUAL_INT(PEOPLE_BAD_FORMAT, app_people_check("0814;X;2013;;;A|0101"));
}

static void test_people_anniversary_text(void) {
  const char* a = "0814;Br\303\266llopsdag;2013;;;A";
  TEST_ASSERT_EQUAL_INT(1, upcoming(a, 2027, 8, 10));
  TEST_ASSERT_EQUAL_STRING("14.8 Br\303\266llopsdag, 14 \303\245r (om 4 dagar)", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(PK_ANNIVERSARY, g_l[0].kind);
  TEST_ASSERT_EQUAL_INT(1, upcoming(a, 2027, 8, 13));
  TEST_ASSERT_EQUAL_STRING("14.8 Br\303\266llopsdag, 14 \303\245r (i morgon)", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(1, upcoming(a, 2027, 8, 14));
  TEST_ASSERT_EQUAL_STRING("Idag: Br\303\266llopsdag, 14 \303\245r! Grattis!", g_l[0].text);
  const char* ny = "0814;Br\303\266llopsdag;;;;A";  // no year: no count of years
  TEST_ASSERT_EQUAL_INT(1, upcoming(ny, 2027, 8, 10));
  TEST_ASSERT_EQUAL_STRING("14.8 Br\303\266llopsdag (om 4 dagar)", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(1, upcoming(ny, 2027, 8, 14));
  TEST_ASSERT_EQUAL_STRING("Idag: Br\303\266llopsdag! Grattis!", g_l[0].text);
  // The default kind (empty or B) stays a birthday.
  TEST_ASSERT_EQUAL_INT(1, upcoming("0814;Zane;1949;;;B", 2027, 8, 14));
  TEST_ASSERT_EQUAL_STRING("Idag: Grattis Zane, 78 \303\245r!", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(PK_BIRTHDAY, g_l[0].kind);
}

static void test_people_anniversary_year_change_and_leap(void) {
  // 28 December to 3 January: years use the January year.
  TEST_ASSERT_EQUAL_INT(1, upcoming("0103;Veronica;2000;;;A", 2026, 12, 28));
  TEST_ASSERT_EQUAL_STRING("3.1 Veronica, 27 \303\245r (om 6 dagar)", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(1, upcoming("1231;Veronica;2000;;;A", 2026, 12, 28));
  TEST_ASSERT_EQUAL_STRING("31.12 Veronica, 26 \303\245r (om 3 dagar)", g_l[0].text);
  // 29 February: 28 February in a non-leap year.
  TEST_ASSERT_EQUAL_INT(1, upcoming("0229;Veronica;2000;;;A", 2027, 2, 20));
  TEST_ASSERT_EQUAL_STRING("28.2 Veronica, 27 \303\245r (om 8 dagar)", g_l[0].text);
  TEST_ASSERT_EQUAL_INT(1, upcoming("0229;Veronica;2000;;;A", 2028, 2, 20));
  TEST_ASSERT_EQUAL_STRING("29.2 Veronica, 28 \303\245r (om 9 dagar)", g_l[0].text);
  // Anniversaries sort with birthdays, before name days on the same date.
  TEST_ASSERT_EQUAL_INT(3, upcoming(";Eli;;0814;|0814;Veronica;2013;;;A|0814;Zane;1949;;", 2027, 8, 14));
  TEST_ASSERT_EQUAL_INT(PK_ANNIVERSARY, g_l[0].kind);
  TEST_ASSERT_EQUAL_INT(PK_BIRTHDAY, g_l[1].kind);
  TEST_ASSERT_EQUAL_INT(PK_NAMEDAY, g_l[2].kind);
  // An anniversary never produces a name-day line.
  TEST_ASSERT_EQUAL_INT(1, upcoming("0814;Veronica;2013;;;A", 2027, 8, 14));
}

// ---------- Amendment 1: empty Kommande ----------
static void test_upcoming_empty_cases(void) {
  // Missing key: the device passes an empty buffer (or nothing at all).
  TEST_ASSERT_EQUAL_INT(0, upcoming(nullptr, 2026, 12, 1));
  TEST_ASSERT_EQUAL_INT(0, upcoming("", 2026, 12, 1));
  TEST_ASSERT_EQUAL_STRING("Inget de n\303\244rmaste 15 dagarna", app_upcoming_empty_text(0, true));
  // Valid key, nothing inside the 15 days.
  TEST_ASSERT_EQUAL_INT(0, upcoming("0101;A;;;|0301;B;;;", 2026, 12, 1));
  TEST_ASSERT_NOT_NULL(app_upcoming_empty_text(0, true));
  // Entries present: no empty text.
  TEST_ASSERT_EQUAL_INT(1, upcoming("1205;A;;;", 2026, 12, 1));
  TEST_ASSERT_NULL(app_upcoming_empty_text(1, true));
  TEST_ASSERT_NULL(app_upcoming_empty_text(5, true));
  // No valid clock: heading only, never the "nothing" claim.
  TEST_ASSERT_NULL(app_upcoming_empty_text(0, false));
  TEST_ASSERT_EQUAL_STRING("Kommande", SV_UPCOMING);
}

// ---------- Amendment 1: icon priority ----------
static AppCeleb icon(const char* p, int y, int m, int d) { return app_people_icon(p, y, m, d); }
static void test_icon_priority(void) {
  const char* bd = "0610;A;1980;;";     // birthday
  const char* an = "0610;J;2000;;;A";   // anniversary
  // today
  TEST_ASSERT_EQUAL_INT(CE_CAKE, icon(bd, 2027, 6, 10));
  TEST_ASSERT_EQUAL_INT(CE_HEARTS, icon(an, 2027, 6, 10));
  TEST_ASSERT_EQUAL_INT(CE_CAKE, icon("0610;J;2000;;;A|0610;A;1980;;", 2027, 6, 10));   // cake beats hearts
  // 1 to 3 days ahead
  TEST_ASSERT_EQUAL_INT(CE_BALLOONS, icon(bd, 2027, 6, 9));
  TEST_ASSERT_EQUAL_INT(CE_BALLOONS, icon(bd, 2027, 6, 8));
  TEST_ASSERT_EQUAL_INT(CE_BALLOONS, icon(bd, 2027, 6, 7));
  TEST_ASSERT_EQUAL_INT(CE_NONE, icon(bd, 2027, 6, 6));                                  // 4 days: none
  TEST_ASSERT_EQUAL_INT(CE_HEARTS, icon(an, 2027, 6, 9));                                // anniversary ahead: hearts
  TEST_ASSERT_EQUAL_INT(CE_HEARTS, icon(an, 2027, 6, 7));
  TEST_ASSERT_EQUAL_INT(CE_NONE, icon(an, 2027, 6, 6));
  TEST_ASSERT_EQUAL_INT(CE_BALLOONS, icon("0610;J;2000;;;A|0610;A;1980;;", 2027, 6, 8));  // balloons beat hearts-ahead
  TEST_ASSERT_EQUAL_INT(CE_HEARTS, icon("0610;J;2000;;;A|0612;A;1980;;", 2027, 6, 10));   // hearts today beat balloons
  TEST_ASSERT_EQUAL_INT(CE_NONE, icon(bd, 2027, 6, 11));                                  // day after: none
  // name days never give an icon
  TEST_ASSERT_EQUAL_INT(CE_NONE, icon(";Eli;;0611;", 2027, 6, 11));
  TEST_ASSERT_EQUAL_INT(CE_NONE, icon(";Eli;;0611;", 2027, 6, 9));
  // Christmas tree: 1 to 26 December
  TEST_ASSERT_EQUAL_INT(CE_TREE, icon("", 2026, 12, 1));
  TEST_ASSERT_EQUAL_INT(CE_TREE, icon(nullptr, 2026, 12, 10));
  TEST_ASSERT_EQUAL_INT(CE_TREE, icon("0101;A;;;", 2026, 12, 26));
  TEST_ASSERT_EQUAL_INT(CE_NONE, icon("0101;A;;;", 2026, 12, 27));
  TEST_ASSERT_EQUAL_INT(CE_NONE, icon("", 2026, 11, 30));
  TEST_ASSERT_EQUAL_INT(CE_TREE, icon("not a list", 2026, 12, 5));   // invalid list: tree still shown
  // celebrations beat the tree
  TEST_ASSERT_EQUAL_INT(CE_CAKE, icon("1210;A;1980;;", 2026, 12, 10));
  TEST_ASSERT_EQUAL_INT(CE_HEARTS, icon("1210;J;2000;;;A", 2026, 12, 10));
  TEST_ASSERT_EQUAL_INT(CE_BALLOONS, icon("1212;A;1980;;", 2026, 12, 10));
  TEST_ASSERT_EQUAL_INT(CE_HEARTS, icon("1212;J;2000;;;A", 2026, 12, 10));    // anniversary ahead beats the tree
  TEST_ASSERT_EQUAL_INT(CE_TREE, icon("1215;A;1980;;", 2026, 12, 10));        // 5 days away: tree
  // across the year change and 29 February
  TEST_ASSERT_EQUAL_INT(CE_BALLOONS, icon("0102;A;1980;;", 2026, 12, 30));
  TEST_ASSERT_EQUAL_INT(CE_CAKE, icon("0229;A;2000;;", 2027, 2, 28));
  TEST_ASSERT_EQUAL_INT(CE_BALLOONS, icon("0229;A;2000;;", 2027, 2, 26));
}

static void test_icon_not_hidden_by_line_cap(void) {
  // Six name-day lines fill the 5-line cap at offsets 0 and 1; the birthday at offset 2 is cut from the list
  // but must still give balloons.
  const char* p = ";N1;;0714;|;N2;;0714;|;N3;;0714;|;N4;;0715;|;N5;;0715;|;N6;;0715;|0716;Zane;1948;;";
  TEST_ASSERT_EQUAL_INT(5, upcoming(p, 2026, 7, 14));
  for (int i = 0; i < 5; i++) TEST_ASSERT_EQUAL_INT(PK_NAMEDAY, g_l[i].kind);
  TEST_ASSERT_EQUAL_INT(CE_BALLOONS, icon(p, 2026, 7, 14));
  // Same for an anniversary at offset 3.
  const char* q = ";N1;;0714;|;N2;;0714;|;N3;;0714;|;N4;;0715;|;N5;;0715;|;N6;;0715;|0717;Jay;2003;;;A";
  TEST_ASSERT_EQUAL_INT(CE_HEARTS, icon(q, 2026, 7, 14));
}

void run_people_tests() {
  RUN_TEST(test_people_six_fields);
  RUN_TEST(test_people_anniversary_text);
  RUN_TEST(test_people_anniversary_year_change_and_leap);
  RUN_TEST(test_upcoming_empty_cases);
  RUN_TEST(test_icon_priority);
  RUN_TEST(test_icon_not_hidden_by_line_cap);
  RUN_TEST(test_people_check_valid);
  RUN_TEST(test_people_check_invalid);
  RUN_TEST(test_people_length_limit);
  RUN_TEST(test_people_list_sample);
  RUN_TEST(test_people_offsets_and_wording);
  RUN_TEST(test_people_window_edges);
  RUN_TEST(test_people_year_change);
  RUN_TEST(test_people_leap_day);
  RUN_TEST(test_people_sorted_and_capped);
  RUN_TEST(test_people_invalid_gives_nothing);
}
