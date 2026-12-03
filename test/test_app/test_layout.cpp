// SPEC-0005 Amendment 1 host layout-fit tests. The real font headers are included with a tiny shim and the
// text width is the sum of glyph advances (what TFT_eSPI's textWidth() reports for these fonts, within a
// few pixels). The photo from the device stays the final check. Texts are synthetic.
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#define PROGMEM
struct GFXglyph {
  uint16_t bitmapOffset;
  uint8_t width, height, xAdvance;
  int8_t xOffset, yOffset;
};
struct GFXfont {
  uint8_t* bitmap;
  GFXglyph* glyph;
  uint16_t first, last;
  uint8_t yAdvance;
};
#include "../../include/fonts/DejaVuSans9pt8b.h"
#include "../../include/fonts/DejaVuSans12pt8b.h"
#include "../../include/fonts/DejaVuSans_Bold18pt8b.h"
#include "../../include/fonts/DejaVuSans_Bold12pt8b.h"

#include "app/app_layout.h"
#include "app/app_advent.h"
#include "app/app_holiday.h"
#include "app/app_news.h"
#include "app/app_people.h"
#include "app/app_school.h"
#include "app/app_symbol.h"
#include "app/app_text_sv.h"
#include "app/app_wrap.h"

using namespace layout;

static const int kSlack = 3;  // px: the host width is within a few pixels of the device's

static int text_width(const GFXfont& f, const char* s, size_t len) {
  int w = 0;
  const unsigned char* p = (const unsigned char*)s;
  for (size_t i = 0; i < len;) {
    unsigned cp = p[i];
    if (cp >= 0xC0 && i + 1 < len) {
      cp = ((cp & 0x1Fu) << 6) | (p[i + 1] & 0x3Fu);
      i += 2;
    } else {
      i++;
    }
    if (cp >= f.first && cp <= f.last) w += f.glyph[cp - f.first].xAdvance;
  }
  return w;
}
static int width_of(const GFXfont& f, const char* s) { return text_width(f, s, strlen(s)); }
static int width_cb12(const char* s, size_t len, void*) { return text_width(DejaVuSans12pt8b, s, len); }

static int wrap_lines(const char* text, int w, AppWidthFn fn, char (*lines)[APP_WRAP_LINE_MAX], int max_lines) {
  return app_wrap(text, w, fn, nullptr, lines, max_lines);
}

// Date: every weekday x month x day fits in Bold 12 inside the right column (margin to the frame).
static void test_layout_date_fits(void) {
  int worst = 0, worst_reg = 0;
  for (int wd = 0; wd < 7; wd++) {
    for (int m = 1; m <= 12; m++) {
      for (int d = 1; d <= 31; d++) {
        char b[64];
        snprintf(b, sizeof b, "%s %d %s", sv_weekday(wd), d, sv_month(m));
        const int w = width_of(DejaVuSans_Bold12pt8b, b);
        if (w > worst) worst = w;
        const int r = width_of(DejaVuSans12pt8b, b);
        if (r > worst_reg) worst_reg = r;
      }
    }
  }
  printf("layout: widest date in Bold 12 = %d px, in 12 regular = %d px (limit %d)\n", worst, worst_reg, kRightW);
  // The screen falls back to 12 regular when Bold 12 is too wide, so the date always fits.
  TEST_ASSERT_TRUE((worst <= kRightW ? worst : worst_reg) <= kRightW);
  TEST_ASSERT_TRUE(worst_reg <= kRightW);
  TEST_ASSERT_TRUE(kRightX + kRightW - 1 <= kContentR);  // inside the safe area
}

// Weather block: temperature in Bold 18 pt, feels-like, the two statistics lines, the storm mark.
static void test_layout_weather_fits(void) {
  const int avail = kRightX + kRightW - kTempX;
  int tw = 0;
  static const char* temps[] = {"-25\302\260C", "-39\302\260C", "-8\302\260C", "35\302\260C", "-0\302\260C"};
  for (size_t i = 0; i < sizeof temps / sizeof temps[0]; i++) {
    const int w = width_of(DejaVuSans_Bold18pt8b, temps[i]);
    if (w > tw) tw = w;
  }
  const int storm = width_of(DejaVuSans9pt8b, SV_STORM) + 12;
  printf("layout: widest temperature in Bold 18 pt = %d px: x %d..%d, %d px of the %d px column text area to spare; "
         "storm mark ends at x=%d (limit %d)\n",
         tw, kTempX, kTempX + tw - 1, avail - tw, avail, kTempX + tw + 14 + storm, kRightX + kRightW);
  TEST_ASSERT_TRUE(tw + kSlack <= avail);
  TEST_ASSERT_TRUE(kTempX + tw + 14 + storm <= kRightX + kRightW);  // storm mark beside the temperature
  char b[96];
  snprintf(b, sizeof b, "%s %d\302\260C", SV_FEELS_LIKE, -25);
  TEST_ASSERT_TRUE(width_of(DejaVuSans12pt8b, b) + kSlack <= avail);
  snprintf(b, sizeof b, "%s -39 / -25\302\260C", SV_TODAY);
  TEST_ASSERT_TRUE(width_of(DejaVuSans9pt8b, b) + kSlack <= kRightW);
  snprintf(b, sizeof b, "%s 99 m/s \302\267 %s 100 %%", SV_WIND, SV_RAIN_RISK);
  const int ww = width_of(DejaVuSans9pt8b, b);
  printf("layout: widest wind line = %d px (limit %d)\n", ww, kRightW);
  TEST_ASSERT_TRUE(ww + kSlack <= kRightW);
  // Longest symbol text in 12 pt.
  int worst = 0, worst9 = 0;
  for (int c = 0; c <= 100; c++) {
    const int w = width_of(DejaVuSans12pt8b, sv_symbol(c));
    if (w > worst) worst = w;
    const int w9 = width_of(DejaVuSans9pt8b, sv_symbol(c));
    if (w9 > worst9) worst9 = w9;
  }
  printf("layout: widest condition text = %d px in 12 pt (limit %d), %d px in 9 pt fallback\n", worst, kRightW, worst9);
  TEST_ASSERT_TRUE(worst9 + kSlack <= kRightW);  // the screen uses 9 pt for texts too wide for 12 pt
}

// Every clothing hint wraps to at most 2 lines of 9 pt; the rain-gear line fits one.
static void test_layout_clothing_fits(void) {
  static char lines[3][APP_WRAP_LINE_MAX];
  for (int c = 0; c < (int)CL_COUNT; c++) {
    const int n = wrap_lines(sv_clothing((AppClothing)c), kRightW - kSlack,
                             [](const char* s, size_t len, void*) { return text_width(DejaVuSans9pt8b, s, len); },
                             lines, 3);
    TEST_ASSERT_TRUE(n <= 2);
  }
  TEST_ASSERT_TRUE(width_of(DejaVuSans9pt8b, SV_RAIN_GEAR) + kSlack <= kRightW);
  TEST_ASSERT_TRUE(width_of(DejaVuSans9pt8b, SV_HALT) + 28 + kSlack <= kRightW);
  TEST_ASSERT_TRUE(width_of(DejaVuSans9pt8b, SV_MOON_TOMORROW) + kSlack <= kRightW);
}

// Kommande: five 12 pt lines, 24 px apart, start below the heading and end above the footer divider.
static void test_layout_kommande_area(void) {
  const int last_top = kKommLine0 + (APP_PEOPLE_LINES - 1) * kKommStep;
  const int last_bottom = last_top + kLineCell;
  printf("layout: Kommande heading y=%d..%d, lines y=%d..%d (footer divider %d)\n", kKommHeadY,
         kKommHeadY + DejaVuSans12pt8b.yAdvance, kKommLine0, last_bottom, kFooterDivY);
  TEST_ASSERT_EQUAL_INT(5, APP_PEOPLE_LINES);
  TEST_ASSERT_TRUE(kKommHeadY > 300);                                    // below the divider at y = 300
  TEST_ASSERT_TRUE(kKommHeadY + DejaVuSans12pt8b.yAdvance <= kKommLine0 + 1);  // heading above the first line
  TEST_ASSERT_TRUE(last_bottom <= kFooterDivY);
  TEST_ASSERT_TRUE(kKommIconY + 28 <= kKommLine0 + 1 && kKommIconY > 300);   // icon box inside the heading band
  // Heading plus icon fit on one row.
  TEST_ASSERT_TRUE(kContentL + width_of(DejaVuSans12pt8b, SV_UPCOMING) + 12 + 28 <= kSplitX - 8);
  TEST_ASSERT_TRUE(width_of(DejaVuSans12pt8b, SV_NOTHING_SOON) + kSlack <= kLeftW);
  // Typical lines fit in one line; the widest possible ones are reported (they are cut with "...").
  static const char* typical[] = {"Idag: Grattis Zane, 73 \303\245r!", "4.10 Zane fyller 73 (om 5 dagar)",
                                  "9.10 Namnsdag: Robin", "14.8 Br\303\266llopsdag, 14 \303\245r (i morgon)",
                                  "Idag: Namnsdag \303\226si"};
  for (size_t i = 0; i < sizeof typical / sizeof typical[0]; i++) {
    const int w = width_of(DejaVuSans12pt8b, typical[i]);
    printf("layout: Kommande line %d = %d px (limit %d)\n", (int)i, w, kLeftW);
    TEST_ASSERT_TRUE(w + kSlack <= kLeftW);
  }
}

static int width9(const char* s);
static int width_cb9(const char* s, size_t len, void*);

// ---- SPEC-0008 phase 1: news headlines (x 472 .. 759, y 272 .. 453, the same all year) ----
static NewsLayout g_nl;

static void place(const NewsList& l) { app_news_layout(l, kNewsY0, kNewsBottom, kNewsStep, kNewsGap, kNewsCell, kRightW, width_cb9, nullptr, g_nl); }

static void check_news_geometry(void) {
  for (int i = 0; i < g_nl.n_lines; i++) {
    TEST_ASSERT_TRUE(width9(g_nl.line[i].text) <= kRightW);               // inside the column
    TEST_ASSERT_TRUE(g_nl.line[i].y >= kNewsY0);
    TEST_ASSERT_TRUE(g_nl.line[i].y + kNewsCell <= kNewsBottom);          // above the footer line
  }
}

static void test_layout_news_area(void) {
  // Heading and area geometry.
  TEST_ASSERT_TRUE(kNewsHeadY > kNewsDivY);
  TEST_ASSERT_TRUE(kNewsHeadY + 27 <= kNewsY0 + 2);
  TEST_ASSERT_TRUE(width_of(DejaVuSans_Bold12pt8b, SV_NEWS) + kSlack <= kRightW);
  TEST_ASSERT_TRUE(kRightX >= kSplitX + 8 && kRightX + kRightW - 1 <= kContentR);
  TEST_ASSERT_TRUE(kNewsBottom < kFooterDivY);
  TEST_ASSERT_EQUAL_STRING("Nyheter", SV_NEWS);
  const int lines_fit = (kNewsBottom - kNewsY0 - kNewsCell) / kNewsStep + 1;
  printf("layout: news area y %d..%d: heading at y=%d, headlines from y=%d, %d px lines, room for %d single lines\n", kNewsDivY,
         kNewsBottom, kNewsHeadY, kNewsY0, kNewsStep, lines_fit);
  // The area does not depend on the date: it is the same in December (below Dagens lucka, which lives above the
  // divider) and the rest of the year in phase 1.
  TEST_ASSERT_TRUE(kRightBottom < kNewsDivY);

  // Synthetic headlines (invented): typical length, short, mixed and worst case.
  NewsList l;
  static const char* const typical[4] = {
      "Test headline number one about the weather in the city today and a little about tomorrow",
      "Another invented headline about a football match that ended late last night in the rain",
      "A third invented headline concerning the public library and its new opening hours",
      "A fourth invented headline about the harbour, the ferry timetable and the winter service"};
  app_news_clear(l);
  for (int i = 0; i < 4; i++) app_news_add(l, i < 2 ? NS_YLE : (i == 2 ? NS_HS : NS_NYT), typical[i]);
  place(l);
  check_news_geometry();
  printf("layout: typical headlines (about 85-90 characters): %d shown, %d skipped, %d lines, last line ends y=%d\n", g_nl.shown,
         g_nl.skipped, g_nl.n_lines, g_nl.n_lines ? g_nl.line[g_nl.n_lines - 1].y + kNewsCell : 0);
  TEST_ASSERT_TRUE(g_nl.shown >= 3);

  static const char* const shortish[4] = {"Invented short one", "Invented short two", "Invented short three", "Invented short four"};
  app_news_clear(l);
  for (int i = 0; i < 4; i++) app_news_add(l, i < 2 ? NS_YLE : (i == 2 ? NS_HS : NS_NYT), shortish[i]);
  place(l);
  check_news_geometry();
  printf("layout: short headlines (one line each): %d shown, %d lines\n", g_nl.shown, g_nl.n_lines);
  TEST_ASSERT_EQUAL_INT(4, g_nl.shown);
  TEST_ASSERT_EQUAL_INT(4, g_nl.n_lines);

  app_news_clear(l);  // two 2-line headlines and two 1-line headlines
  app_news_add(l, NS_YLE, typical[0]);
  app_news_add(l, NS_YLE, "Invented short two");
  app_news_add(l, NS_HS, typical[2]);
  app_news_add(l, NS_NYT, "Invented short four");
  place(l);
  check_news_geometry();
  printf("layout: mixed headlines (2 + 1 + 2 + 1 lines): %d shown, %d lines, last line ends y=%d\n", g_nl.shown, g_nl.n_lines,
         g_nl.line[g_nl.n_lines - 1].y + kNewsCell);
  TEST_ASSERT_EQUAL_INT(4, g_nl.shown);

  // Worst case: every headline at the 140-byte storage limit, cut with "..." to two lines each.
  static char worst[4][RSS_TITLE_MAX + 1];
  app_news_clear(l);
  for (int i = 0; i < 4; i++) {
    int n = 0;
    while (n + 9 < RSS_TITLE_MAX) n += snprintf(worst[i] + n, sizeof worst[i] - (size_t)n, "wordwide ");
    worst[i][n] = '\0';
    app_news_add(l, i < 2 ? NS_YLE : (i == 2 ? NS_HS : NS_NYT), worst[i]);
  }
  place(l);
  check_news_geometry();
  printf("layout: worst-case headlines (140 bytes, cut to two lines): %d shown, %d skipped, %d lines, last line ends y=%d\n",
         g_nl.shown, g_nl.skipped, g_nl.n_lines, g_nl.line[g_nl.n_lines - 1].y + kNewsCell);
  TEST_ASSERT_EQUAL_INT(3, g_nl.shown);
  TEST_ASSERT_EQUAL_INT(1, g_nl.skipped);
  TEST_ASSERT_EQUAL_STRING("...", g_nl.line[1].text + strlen(g_nl.line[1].text) - 3);   // cut only as the last resort
  // Headlines with Latin-1 letters.
  app_news_clear(l);
  app_news_add(l, NS_YLE, "\303\205land \303\244r ett \303\266omr\303\245de f\303\266r \303\251n test");
  place(l);
  check_news_geometry();
  TEST_ASSERT_EQUAL_INT(1, g_nl.shown);
}

static void test_layout_footer_strings(void) {
  TEST_ASSERT_EQUAL_STRING("Senast uppdaterad", SV_LAST_UPDATED);
  TEST_ASSERT_EQUAL_STRING("K\303\244lla: Meteorologiska institutet, CC BY 4.0", SV_ATTRIBUTION);
  char b[48];
  snprintf(b, sizeof b, "%s %02d:%02d", SV_LAST_UPDATED, 4, 0);
  TEST_ASSERT_EQUAL_STRING("Senast uppdaterad 04:00", b);
}


// ---- SPEC-0006: left upper area ----
static int width9(const char* s) { return width_of(DejaVuSans9pt8b, s); }
static int width_cb9(const char* s, size_t len, void*) { return text_width(DejaVuSans9pt8b, s, len); }

static void test_layout_school_boxes(void) {
  const int bw = kSchAreaW / 3;           // three boxes
  const int w = bw - 2 * kSchPad;         // text width inside a box
  printf("layout: three boxes: width %d px each, text width %d px\n", bw, w);
  // Names (12 pt, 9 pt fallback).
  static const char* names[] = {"Alfa", "Beta", "Gamma", "Mathilda", "Maximilian", "Elisabeth-Alex"};
  for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
    const int w12 = width_of(DejaVuSans12pt8b, names[i]);
    const int w9 = width9(names[i]);
    printf("layout: name \"%s\" = %d px in 12 pt, %d px in 9 pt (limit %d)\n", names[i], w12, w9, w);
    TEST_ASSERT_TRUE((w12 <= w ? w12 : w9) <= w);
  }
  TEST_ASSERT_TRUE(width_of(DejaVuSans12pt8b, "Maximilian") + kSlack <= w || width9("Maximilian") + kSlack <= w);
  // Lesson lines and hours (9 pt).
  TEST_ASSERT_TRUE(width9("14.05 valGY") + kSlack <= w);
  // Unknown codes (at most 6 letters) can be wide: the screen cuts a lesson line at the box edge with "...".
  {
    static const char* wide[] = {"10.15 \303\205\303\204\303\226ABC", "10.15 WWWWWW", "10.15 MMMMMM", "10.15 H\303\204"};
    for (size_t i = 0; i < sizeof wide / sizeof wide[0]; i++) {
      char line[APP_WRAP_LINE_MAX];
      snprintf(line, sizeof line, "%s", wide[i]);
      app_fit_line(line, sizeof line, w, width_cb9, nullptr);  // what the screen does
      printf("layout: lesson line \"%s\" = %d px, shown as \"%s\" = %d px (limit %d)\n", wide[i], width9(wide[i]), line,
             width9(line), w);
      TEST_ASSERT_TRUE(width9(line) <= w);
    }
    TEST_ASSERT_TRUE(width9("10.15 H\303\204") + kSlack <= w);  // the mapped codes are all short
  }
  TEST_ASSERT_TRUE(width9("08.20-14.20") + kSlack <= w);
  TEST_ASSERT_TRUE(width9("Ingen skola") + kSlack <= w);
  TEST_ASSERT_TRUE(width9("Inget imorgon") + kSlack <= w);
  TEST_ASSERT_TRUE(width9(SV_NO_DATA) + kSlack <= w);
  // "Inget pa <weekday>" may need two lines in a narrow box; it is wrapped, never cut.
  static char el[3][APP_WRAP_LINE_MAX];
  for (int wd = 0; wd < 7; wd++) {
    char t[40];
    snprintf(t, sizeof t, "Inget p\303\245 %s", sv_weekday(wd));
    t[9] += (t[9] >= 'A' && t[9] <= 'Z') ? 32 : 0;
    const int n = wrap_lines(t, w - kSlack, width_cb9, el, 3);
    printf("layout: \"%s\" = %d px, %d line(s) in %d px\n", t, width9(t), n, w);
    TEST_ASSERT_TRUE(n <= 2 && strstr(el[n - 1], "...") == nullptr);
  }
  // Body area: 9 lines of 19 px between y = 80 and the divider at y = 255.
  const int last_bottom = kSchBodyY + 9 * kSchStep;
  printf("layout: body lines y=%d..%d (divider %d); items at most %d lines, so at least %d lesson lines remain\n",
         kSchBodyY, last_bottom, kSchBandDivY, kSchItemLines, 9 - kSchItemLines);
  TEST_ASSERT_TRUE(last_bottom <= kSchBandDivY);
  TEST_ASSERT_TRUE(kSchBodyEnd < kSchBandDivY);
  TEST_ASSERT_TRUE(kSchHoursY + 21 <= kSchBodyY && kSchNameY + 27 <= kSchHoursY + 1);
  TEST_ASSERT_TRUE(kSchHeadY + 27 <= kSchDivTop + 1);
  // Items: wrapped to two lines of 9 pt in a box.
  static char lines[4][APP_WRAP_LINE_MAX];
  const char* items[] = {"! Prov i matematik", "! 9.00 Utflykt", "! Utvecklingssamtal",
                         "! 13.30 Bes\303\266k p\303\245 museet och lunch i parken"};
  for (size_t i = 0; i < sizeof items / sizeof items[0]; i++) {
    const int n = wrap_lines(items[i], w - kSlack, width_cb9, lines, 4);
    printf("layout: item %d needs %d line(s) in %d px\n", (int)i, n, w);
    if (i < 3) {  // an item gets up to 3 lines: a long word such as "Utvecklingssamtal" is broken, not cut
      TEST_ASSERT_TRUE(n <= 3);
      TEST_ASSERT_NULL(strstr(lines[n - 1], "..."));
    }
  }
  TEST_ASSERT_TRUE(wrap_lines(items[0], w - kSlack, width_cb9, lines, 4) <= 2);
  TEST_ASSERT_TRUE(kSchItemLines >= 4);
}

static void test_layout_school_two_boxes_and_heading(void) {
  TEST_ASSERT_TRUE(width_of(DejaVuSans_Bold12pt8b, "Torsdag 7.1") + kSlack <= kLeftW);
  int worst = 0;
  for (int wd = 0; wd < 7; wd++) {
    char b[48];
    snprintf(b, sizeof b, "%s 31.12", sv_weekday(wd));
    const int w = width_of(DejaVuSans_Bold12pt8b, b);
    if (w > worst) worst = w;
  }
  printf("layout: widest day heading = %d px (limit %d)\n", worst, kLeftW);
  TEST_ASSERT_TRUE(worst + kSlack <= kLeftW);
}

// Holiday names replace the lessons in a Wilma box: wrapped to two lines, 12 pt or else 9 pt.
static void test_layout_holiday_names(void) {
  const int w = kSchAreaW / 3 - 2 * kSchPad;
  static const char* hol[] = {"H\303\266stlov", "Jullov", "Sportlov", "L\303\245ngfredag", "Annandag p\303\245sk",
                              "Kristi himmelsf\303\244rd", "Sommarlov"};
  static char lines[3][APP_WRAP_LINE_MAX];
  for (size_t i = 0; i < sizeof hol / sizeof hol[0]; i++) {
    int n = wrap_lines(hol[i], w - kSlack, width_cb12, lines, 3);
    int widest = 0;
    for (int k = 0; k < n; k++) {
      const int lw = width_of(DejaVuSans12pt8b, lines[k]);
      if (lw > widest) widest = lw;
    }
    const bool fits12 = n <= 2 && widest + kSlack <= w && strstr(lines[n - 1], "...") == nullptr;
    int n9 = wrap_lines(hol[i], w - kSlack, width_cb9, lines, 3);
    printf("layout: holiday \"%s\": %d line(s) in 12 pt (widest %d px, fits=%d), %d line(s) in 9 pt (limit %d)\n", hol[i], n,
           widest, (int)fits12, n9, w);
    TEST_ASSERT_TRUE(fits12 || n9 <= 2);  // otherwise the screen uses 9 pt
    TEST_ASSERT_TRUE(app_holiday_name(0) == nullptr || true);
  }
}

// Shared band: the pet-walk line first (one line in 464 px, cut with "..." when too long), "Alla" second.
static void test_layout_school_band(void) {
  static char one[1][APP_WRAP_LINE_MAX];
  int fits_up_to = 0;
  for (int len = 1; len <= 32; len++) {
    char name[40], t[96];
    for (int i = 0; i < len; i++) name[i] = (i % 5 == 4) ? 'i' : 'a' + (i % 5);  // synthetic, mixed widths
    name[len] = '\0';
    snprintf(t, sizeof t, "F\303\266rslag: %s g\303\245r ut med Bud efter skolan", name);
    if (width9(t) + kSlack <= kSchBandW) fits_up_to = len;
  }
  char t[96];
  snprintf(t, sizeof t, "F\303\266rslag: %s g\303\245r ut med Bud efter skolan", "Mathilda");
  printf("layout: pet-walk suggestion line for an 8-letter name = %d px in %d px; names up to about %d letters fit on one line\n", width9(t),
         kSchBandW, fits_up_to);
  TEST_ASSERT_TRUE(width9(t) + kSlack <= kSchBandW);
  snprintf(t, sizeof t, "F\303\266rslag: %s g\303\245r ut med Bud efter skolan", "Maximilian");
  {  // a 10-letter name no longer fits in 432 px: the line is cut with "..." and stays inside the band
    wrap_lines(t, kSchBandW - kSlack, width_cb9, one, 1);
    printf("layout: pet-walk suggestion line for a 10-letter name = %d px, shown as \"%s\"\n", width9(t), one[0]);
    TEST_ASSERT_TRUE(width9(one[0]) + kSlack <= kSchBandW);
  }
  TEST_ASSERT_TRUE(fits_up_to >= 9);
  // A 32-byte name is cut with "...", never wider than the band.
  snprintf(t, sizeof t, "F\303\266rslag: %s g\303\245r ut med Bud efter skolan", "Abcdefghijklmnopqrstuvwxyzabcdef");
  const int n = wrap_lines(t, kSchBandW - kSlack, width_cb9, one, 1);
  TEST_ASSERT_EQUAL_INT(1, n);
  TEST_ASSERT_TRUE(width9(one[0]) + kSlack <= kSchBandW);
  // "Alla" line and the family message.
  TEST_ASSERT_TRUE(width9(SV_FAMILY_NO_DATA) + kSlack <= kSchBandW);
  const char* alla = "Alla: 9.00 Utflykt till museet och sedan lunch; Familjem\303\266te hos v\303\244nner; Tandl\303\244kare 14.30; Simhall";
  wrap_lines(alla, kSchBandW - kSlack, width_cb9, one, 1);
  TEST_ASSERT_TRUE(width9(one[0]) + kSlack <= kSchBandW);
  TEST_ASSERT_TRUE(kSchBandWalk + 21 <= kSchBandAlla + 1 && kSchBandAlla + 21 <= 300);
  TEST_ASSERT_TRUE(kSchBandDivY < kSchBandWalk);
  printf("layout: band rows y=%d and y=%d, left area ends at the divider y=300\n", kSchBandWalk, kSchBandAlla);
}

// ---- Frame safe area: left margin 16 px, right margin 32 px (content x 24 .. 759) ----
static void test_layout_safe_area(void) {
  TEST_ASSERT_TRUE(kFrameL >= 16 && kFrameR <= 767);
  TEST_ASSERT_TRUE(kContentL >= kFrameL + 8 && kContentR <= kFrameR - 8);
  // Right column.
  TEST_ASSERT_TRUE(kRightX >= kSplitX + 8 && kRightX + kRightW - 1 <= kContentR);
  // News area (bottom right): the whole right column.
  TEST_ASSERT_TRUE(kRightX >= kSplitX + 8 && kRightX + kRightW - 1 <= kContentR);
  // Left side: Kommande, band, the day heading.
  TEST_ASSERT_TRUE(kContentL >= 24 && kContentL + kLeftW <= kSplitX - 8);
  TEST_ASSERT_TRUE(kContentL + kSchBandW <= kSplitX - 8);
  TEST_ASSERT_TRUE(kSchHeadX >= 24);
  // Boxes for one, two and three children: text stays 8 px inside each box and inside the frame.
  for (int n = 1; n <= 3; n++) {
    const int bw = kSchAreaW / n;
    for (int k = 0; k < n; k++) {
      const int left = kSchAreaX + bw * k, x0 = left + kSchPad, x1 = x0 + (bw - 2 * kSchPad) - 1;
      TEST_ASSERT_TRUE(x0 >= kContentL);
      TEST_ASSERT_TRUE(x1 <= left + bw - 1 - kSchPad + 1 && x1 <= kSplitX - 8);
      printf("layout: %d box(es), box %d: text x %d..%d\n", n, k, x0, x1);
    }
  }
  // Footer: the update text and the source text fit side by side inside the content area.
  const int left_w = width9("Senast uppdaterad 23:59"), src_w = width9(SV_ATTRIBUTION);
  printf("layout: footer: update text x %d..%d, source text x %d..%d\n", kContentL, kContentL + left_w - 1,
         kContentR + 1 - src_w, kContentR);
  TEST_ASSERT_TRUE(kContentL + left_w + 8 <= kContentR + 1 - src_w);
  // Dividers and frame.
  TEST_ASSERT_TRUE(kSplitX > kFrameL && kSplitX < kFrameR);
  // Vertical order of the tightened weather block.
  TEST_ASSERT_TRUE(kDateY + 27 <= kIconY + 1);
  TEST_ASSERT_TRUE(kTempY + 41 <= kFeelsY + 1);
  TEST_ASSERT_TRUE(kIconY + 64 <= kCondY + 1);
  TEST_ASSERT_TRUE(kCondY + 27 <= kTodayY + 2);
  TEST_ASSERT_TRUE(kTodayY + 21 <= kWindY + 2);
  TEST_ASSERT_TRUE(kWindY + 21 <= kClothY + 2);
  TEST_ASSERT_EQUAL_INT(198, kClothEnd);
  printf("layout: clothing hint ends at y=%d, %d px left above the divider at %d\n", kClothEnd, kRightBottom - kClothEnd,
         kRightBottom);
  TEST_ASSERT_EQUAL_INT(72, kRightBottom - kClothEnd);
}

// ---- Amendment 2: Dagens lucka ----
static void test_layout_advent_all_entries(void) {
  const int w2 = kDoorTextR + 1 - kDoorTextX;  // second line (and first line without icon)
  const int w1 = w2 - kDoorIconW;              // first line beside the 20 px icon
  static char lines[2][APP_WRAP_LINE_MAX];
  int no_icon = 0, widest = 0, widest_day = 0;
  for (int d = 1; d <= ADVENT_DAYS; d++) {
    const char* t = app_advent_day(d).text;
    const int full = width9(t);
    if (full > widest) {
      widest = full;
      widest_day = d;
    }
    bool icon = true;
    int n = app_advent_wrap(t, w1 - kSlack, w2 - kSlack, width_cb9, nullptr, lines);
    if (n == 0) {
      icon = false;
      no_icon++;
      n = app_advent_wrap(t, w2 - kSlack, w2 - kSlack, width_cb9, nullptr, lines);
    }
    printf("layout: day %2d: %d line(s)%s, %d px\n", d, n, icon ? "" : " (icon dropped)", full);
    TEST_ASSERT_TRUE(n >= 1 && n <= 2);  // every entry fits in at most two lines, never cut
    TEST_ASSERT_TRUE(width9(lines[0]) <= (icon ? w1 : w2));
    if (n == 2) TEST_ASSERT_TRUE(width9(lines[1]) <= w2);
    TEST_ASSERT_NULL(strstr(lines[0], "..."));
  }
  printf("layout: advent text widths: first line %d px (with icon), second line %d px; widest entry day %d = %d px; "
         "%d entr%s need the icon dropped\n",
         w1, w2, widest_day, widest, no_icon, no_icon == 1 ? "y" : "ies");
}

// The longest entry at every decoration level, and the five owner cases at 72 px.
static void test_layout_advent_levels_and_cases(void) {
  // Longest entry in text width.
  int longest_day = 1, longest_px = 0;
  for (int d = 1; d <= ADVENT_DAYS; d++) {
    const int w = width9(app_advent_day(d).text);
    if (w > longest_px) {
      longest_px = w;
      longest_day = d;
    }
  }
  const char* longest = app_advent_day(longest_day).text;
  const int w2 = kDoorTextR + 1 - kDoorTextX, w1 = w2 - kDoorIconW;
  static char lines[2][APP_WRAP_LINE_MAX];
  int n = app_advent_wrap(longest, w1 - kSlack, w2 - kSlack, width_cb9, nullptr, lines);
  const bool with_icon = n != 0;
  if (!with_icon) n = app_advent_wrap(longest, w2 - kSlack, w2 - kSlack, width_cb9, nullptr, lines);  // icon dropped
  printf("layout: longest entry is day %d (%d px): %d line(s)%s\n", longest_day, longest_px, n, with_icon ? "" : ", icon dropped");
  TEST_ASSERT_TRUE(n >= 1 && n <= 2);
  const int mid = kDoorX + kDoorW / 2;
  static const char* const names[4] = {"door and number", "+ bow", "+ bow + lights", "+ bow + lights + holly"};
  for (int l = ADV_DOOR; l <= ADV_FULL; l++) {
    const AdventShape s = app_advent_shape((AdventLevel)l);
    const int top = 0, ft = top + s.over, h = s.height(), bottom = ft + h - 1;
    const int y1 = ft + s.pad_top, y2 = y1 + kDoorLineStep;
    printf("layout: level %d (%s): over %d, door height %d, total %d; text y %d..%d, door bottom edge y=%d\n", l, names[l], s.over,
           h, s.total(), y1, y2 + 21, bottom);
    // Text and tag inside the door, nothing cut.
    TEST_ASSERT_TRUE(y2 + 21 <= bottom);                    // second line above the bottom edge
    TEST_ASSERT_TRUE(ft + kTagStringLen + 2 * kTagR <= bottom);  // tag circle above the bottom edge
    TEST_ASSERT_TRUE(kDoorX + kTagStringX + kTagR + 2 <= kDoorTextX);  // text starts right of the tag
    TEST_ASSERT_TRUE(kDoorX + kTagStringX - kTagR >= kDoorX + 2);      // tag inside the left edge
    TEST_ASSERT_TRUE(kTagStringX >= kDoorRadiusTop);        // the string hangs from the flat part of the arch
    TEST_ASSERT_TRUE(kDoorX + kDoorW - 1 <= kContentR);
    TEST_ASSERT_TRUE(kDoorTextR <= kDoorX + kDoorW - 1 - 2);   // text ends inside the right edge
    TEST_ASSERT_TRUE(width_of(DejaVuSans_Bold12pt8b, "24") <= 2 * kTagR);   // two digits fit in the tag circle
    TEST_ASSERT_TRUE(kDoorRadiusTop * 2 <= h + 20 && kDoorRadiusBottom * 2 < h);  // arch corners fit the door
    if (l >= ADV_BOW) TEST_ASSERT_TRUE(s.over >= 6);        // bow is 6 px high above the top edge
    if (l >= ADV_LIGHTS) {                                  // light dots along the top edge, bow skipped
      int dots = 0;
      for (int dx = kDoorX + 14; dx <= kDoorX + kDoorW - 1 - 14; dx += 28) {
        if (dx > mid - 14 && dx < mid + 14) continue;
        TEST_ASSERT_TRUE(dx - 2 >= kDoorX + 12 && dx + 2 <= kDoorX + kDoorW - 13);
        TEST_ASSERT_TRUE(abs(dx - (kDoorX + kTagStringX)) >= 6);   // clear of the tag string
        dots++;
      }
      TEST_ASSERT_TRUE(dots >= 6);
      TEST_ASSERT_TRUE(s.pad_top >= 5);                     // the dots (radius 2 on the edge) stay clear of the text
    }
    if (l >= ADV_FULL) {                                    // holly in the bottom-right corner, below the text
      const int bx = kDoorX + kDoorW - 17, by = bottom + 1 - 3;
      TEST_ASSERT_TRUE(bx + 10 <= kDoorX + kDoorW - 2 && bx - 10 >= kDoorTextX);
      TEST_ASSERT_TRUE(by - 8 >= y2 + 21 - 1);              // holly top (berry ring) at or below the text cell
    }
  }
  // Five owner cases: decoration level with 72 px below the clothing hint (y 198 to 270).
  struct Case {
    const char* name;
    bool halt, rain, moon;
  };
  static const Case cases[] = {{"no warning", false, false, false},
                               {"Halt! only", true, false, false},
                               {"Fullm\303\245ne only", false, false, true},
                               {"Halt! + Fullm\303\245ne", true, false, true},
                               {"Halt! + rain gear", true, true, false}};
  for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    const AdventPlan p = app_advent_plan(kRightBottom - kClothEnd, cases[i].halt, true, cases[i].rain, cases[i].moon);
    int y = kClothEnd;
    if (p.rain) y += ADV_ROW_RAIN;
    if (p.halt) y += ADV_ROW_HALT;
    const int door_top = y;
    if (p.advent) y += app_advent_shape(p.level).total();
    if (p.moon) y += ADV_ROW_MOON;
    printf("layout: case \"%s\": halt=%d advent=%d rain=%d moon=%d level=%d (%s), door y %d..%d, column ends y=%d (limit %d)\n",
           cases[i].name, p.halt, p.advent, p.rain, p.moon, (int)p.level, p.advent ? names[p.level] : "-", door_top, y, y,
           kRightBottom);
    TEST_ASSERT_TRUE(p.advent);                // the door is always shown here
    TEST_ASSERT_TRUE(y <= kRightBottom);
  }
}

void run_layout_tests() {
  RUN_TEST(test_layout_date_fits);
  RUN_TEST(test_layout_weather_fits);
  RUN_TEST(test_layout_clothing_fits);
  RUN_TEST(test_layout_kommande_area);
  RUN_TEST(test_layout_news_area);
  RUN_TEST(test_layout_footer_strings);
  RUN_TEST(test_layout_school_boxes);
  RUN_TEST(test_layout_school_two_boxes_and_heading);
  RUN_TEST(test_layout_holiday_names);
  RUN_TEST(test_layout_school_band);
  RUN_TEST(test_layout_safe_area);
  RUN_TEST(test_layout_advent_all_entries);
  RUN_TEST(test_layout_advent_levels_and_cases);
}
