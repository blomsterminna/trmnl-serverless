// SPEC-0005 / Amendment 1 screen drawing (device only): kitchen layout 800 x 480 with 1 px dividers.
// Fonts are included here only, so each font array exists once in flash.
// All coordinates are proposals; the owner tunes them from the photo.
#ifdef ARDUINO
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <stdio.h>
#include <string.h>
#include "fonts/DejaVuSans_Bold12pt8b.h"
#include "fonts/DejaVuSans12pt8b.h"
#include "fonts/DejaVuSans_Bold18pt8b.h"
#include "fonts/DejaVuSans9pt8b.h"
#include "app/app_advent.h"
#include "app/app_dev.h"
#include "app/app_icons.h"
#include "app/app_layout.h"
#include "app/app_text_sv.h"
#include "app/app_wrap.h"

static EPaper epaper;

using namespace layout;
static const int kFooterY = kFooterDivY;

static int rnd(double v) { return (int)(v >= 0 ? v + 0.5 : v - 0.5); }

static int width_cb(const char* s, size_t len, void*) {
  char b[APP_WRAP_LINE_MAX + 4];
  if (len >= sizeof b) len = sizeof b - 1;
  memcpy(b, s, len);
  b[len] = '\0';
  return epaper.textWidth(b);
}

// Bottom right: "Nyheter" and the headlines (SPEC-0008 phase 1). Yle 2, HS 1, NYT 1; a headline is shown only if
// it fits whole in at most two lines. Nothing is drawn when no feed delivered a headline.
static void news_area(const AppScreen& s) {
  if (s.news == nullptr || s.news->n == 0) return;
  static NewsLayout lay;
  epaper.setFreeFont(&DejaVuSans9pt8b);
  app_news_layout(*s.news, kNewsY0, kNewsBottom, kNewsStep, kNewsGap, kNewsCell, kRightW, width_cb, nullptr, lay);
  if (lay.shown == 0) return;
  epaper.setFreeFont(&DejaVuSans_Bold12pt8b);
  epaper.drawString(SV_NEWS, kRightX, kNewsHeadY);
  epaper.setFreeFont(&DejaVuSans9pt8b);
  for (int i = 0; i < lay.n_lines; i++) epaper.drawString(lay.line[i].text, kRightX, lay.line[i].y);
}

// Bottom left: the "Kommande" heading is always drawn, with a celebration or season icon beside it.
// Lines are 12 pt, at most APP_PEOPLE_LINES, 24 px apart.
static void upcoming(const AppScreen& s) {
  epaper.setFreeFont(&DejaVuSans12pt8b);
  epaper.drawString(SV_UPCOMING, kContentL, kKommHeadY);
  if (s.have_time) app_draw_celebration(epaper, s.celeb, kContentL + epaper.textWidth(SV_UPCOMING) + 12, kKommIconY);
  const int n = (s.people != nullptr) ? s.people_n : 0;
  const char* none = app_upcoming_empty_text(n, s.have_time);
  if (none != nullptr) {
    epaper.drawString(none, kContentL, kKommLine0);
    return;
  }
  static char one[1][APP_WRAP_LINE_MAX];
  for (int i = 0; i < n && i < APP_PEOPLE_LINES; i++) {
    app_wrap(s.people[i].text, kLeftW, width_cb, nullptr, one, 1);  // one line, "..." if too long
    epaper.drawString(one[0], kContentL, kKommLine0 + i * kKommStep);
  }
}

// Wraps text to the right column and draws it; returns the new y.
static int right_text(const char* text, int y, int line_h, int max_lines) {
  static char lines[3][APP_WRAP_LINE_MAX];
  const int n = app_wrap(text, kRightW, width_cb, nullptr, lines, max_lines > 3 ? 3 : max_lines);
  for (int i = 0; i < n; i++, y += line_h) epaper.drawString(lines[i], kRightX, y);
  return y;
}

static void footer(const AppScreen& s) {
  epaper.setFreeFont(&DejaVuSans9pt8b);
  char b[48];
  if (s.status == AS_OK && s.have_time) {
    snprintf(b, sizeof b, "%s %02d:%02d", SV_LAST_UPDATED, s.now.hh, s.now.mm);
    epaper.drawString(b, kContentL, kFooterTextY);
  } else if (s.last_ok_min >= 0) {
    snprintf(b, sizeof b, "%s %02d:%02d", SV_LAST_UPDATED, s.last_ok_min / 60, s.last_ok_min % 60);
    epaper.drawString(b, kContentL, kFooterTextY);
  }
  if (s.status == AS_OK) {
    const int w = epaper.textWidth(SV_ATTRIBUTION);
    epaper.drawString(SV_ATTRIBUTION, kContentR + 1 - w, kFooterTextY);  // ends at x = 759
  }
}

// ---- left upper area (SPEC-0006): day heading, boxes, shared band ----

// Wraps `text` into `out` (up to max_lines lines of at most w px in the current font); returns the line count.
static int wrap_into(const char* text, int w, char (*out)[APP_WRAP_LINE_MAX], int max_lines) {
  return app_wrap(text, w, width_cb, nullptr, out, max_lines);
}

static void draw_box(const SchoolDay& d, int idx, int x0, int w) {
  const SchoolBox& b = d.box[idx];
  static char tmp[3][APP_WRAP_LINE_MAX];
  // Name: 12 pt, 9 pt when too wide, "..." as the last resort.
  epaper.setFreeFont(&DejaVuSans12pt8b);
  if (epaper.textWidth(b.name) > w) epaper.setFreeFont(&DejaVuSans9pt8b);
  wrap_into(b.name, w, tmp, 1);
  epaper.drawString(tmp[0], x0, kSchNameY);

  epaper.setFreeFont(&DejaVuSans9pt8b);
  int y = kSchBodyY;
  if (!d.valid || !b.ok) {
    epaper.drawString(SV_NO_DATA, x0, y);
    return;
  }
  if (b.first_start >= 0 && b.holiday == nullptr) {
    char hours[24];
    app_fmt_hours(hours, sizeof hours, b.first_start, b.last_end);
    epaper.drawString(hours, x0, kSchHoursY);
  }

  // "!" items first (they get their lines), at most kSchItemLines lines in total.
  static char item_lines[kSchItemLines][APP_WRAP_LINE_MAX];
  int ni = 0, hidden = b.items_cut;
  for (int i = 0; i < b.n_items; i++) {
    char line[ICS_TITLE_MAX + 24];
    app_item_line(b.items[i], line, sizeof line);
    const int room = kSchItemLines - ni;
    if (room <= 0) {
      hidden++;
      continue;
    }
    const int n = wrap_into(line, w, tmp, room < 3 ? room : 3);  // up to 3 lines per item (long Swedish words)
    for (int k = 0; k < n; k++) memcpy(item_lines[ni++], tmp[k], APP_WRAP_LINE_MAX);
  }
  if (hidden > 0) {
    if (ni >= kSchItemLines) ni = kSchItemLines - 1;
    snprintf(item_lines[ni++], APP_WRAP_LINE_MAX, "+%d", hidden);
  }
  const int items_h = ni * kSchStep;

  // Main part: holiday name, lessons or the empty text.
  char empty[40];
  const char* none = app_school_empty_text(d, idx, empty, sizeof empty);
  if (b.holiday != nullptr) {
    // Holiday name instead of lessons: 12 pt on up to two lines; 9 pt when a word is too wide for the box.
    epaper.setFreeFont(&DejaVuSans12pt8b);
    int n = wrap_into(b.holiday, w, tmp, 2);
    bool fits = true;
    for (int k = 0; k < n; k++) {
      if (epaper.textWidth(tmp[k]) > w || strstr(tmp[k], "...") != nullptr) fits = false;
    }
    int line_h = kHolidayLine;
    if (!fits) {
      epaper.setFreeFont(&DejaVuSans9pt8b);
      n = wrap_into(b.holiday, w, tmp, 2);
      line_h = kSchStep;
    }
    for (int k = 0; k < n; k++, y += line_h) epaper.drawString(tmp[k], x0, y);
    epaper.setFreeFont(&DejaVuSans9pt8b);
  } else if (b.n_lessons > 0) {
    // Lines left for lessons after the items; when not everything fits the last line becomes "+N".
    const int avail = (kSchBodyEnd + 1 - y - items_h) / kSchStep;
    const int extra = b.lessons_cut > 0 ? 1 : 0;
    const int to_draw = (b.n_lessons + extra <= avail) ? b.n_lessons : (avail > 0 ? avail - 1 : 0);
    for (int i = 0; i < to_draw; i++) {
      char hm[12], line[32];
      app_fmt_hm(hm, sizeof hm, b.lessons[i].start_min);
      snprintf(line, sizeof line, "%s %s", hm, b.lessons[i].code);
      app_fit_line(line, sizeof line, w, width_cb, nullptr);  // an exotic code of six wide capitals ends in "..."
      epaper.drawString(line, x0, y);
      y += kSchStep;
    }
    const int cut = (b.n_lessons - to_draw) + b.lessons_cut;
    if (cut > 0 && avail > 0) {
      char line[12];
      snprintf(line, sizeof line, "+%d", cut);
      epaper.drawString(line, x0, y);
      y += kSchStep;
    }
  } else if (none != nullptr) {
    const int n = wrap_into(none, w, tmp, 2);  // e.g. "Inget pa / torsdag" in a narrow box
    for (int k = 0; k < n; k++, y += kSchStep) epaper.drawString(tmp[k], x0, y);
  }
  for (int i = 0; i < ni && y + kSchStep <= kSchBodyEnd + 1; i++, y += kSchStep) epaper.drawString(item_lines[i], x0, y);
}

static void school_area(const AppScreen& s) {
  const SchoolDay* d = s.school;
  if (d == nullptr) return;
  int n = 0, idx[SCHOOL_BOXES];
  for (int i = 0; i < SCHOOL_BOXES; i++) {
    if (d->box[i].present) idx[n++] = i;
  }
  if (n == 0) return;  // no names configured: nothing here
  const int bw = kSchAreaW / n;
  epaper.drawFastHLine(kFrameL + 1, kSchDivTop, kSchAreaW - 1, TFT_BLACK);
  epaper.drawFastHLine(kFrameL + 1, kSchBandDivY, kSchAreaW - 1, TFT_BLACK);
  for (int k = 1; k < n; k++) epaper.drawFastVLine(kSchAreaX + bw * k, kSchDivTop, kSchBandDivY - kSchDivTop, TFT_BLACK);
  if (d->valid) {
    char h[40];
    app_school_heading(*d, h, sizeof h);
    epaper.setFreeFont(&DejaVuSans_Bold12pt8b);
    epaper.drawString(h, kSchHeadX, kSchHeadY);
  }
  for (int k = 0; k < n; k++) draw_box(*d, idx[k], kSchAreaX + bw * k + kSchPad, bw - 2 * kSchPad);

  // Shared band: pet-walk line first, then one "Alla" line (cut with "..." when too long).
  epaper.setFreeFont(&DejaVuSans9pt8b);
  static char one[1][APP_WRAP_LINE_MAX];
  char text[96];
  const AppWalk walk = app_walk(*d);
  if (walk != WALK_NONE) {
    app_walk_text(*d, walk, text, sizeof text);
    wrap_into(text, kSchBandW, one, 1);
    epaper.drawString(one[0], kContentL, kSchBandWalk);
  }
  if (d->family_cfg && !d->family_ok && d->valid) {
    epaper.drawString(SV_FAMILY_NO_DATA, kContentL, kSchBandAlla);
  } else if (d->n_all > 0) {
    int len = snprintf(text, sizeof text, "%s ", SV_ALL);
    for (int i = 0; i < d->n_all && len < (int)sizeof text - 1; i++) {
      char item[ICS_TITLE_MAX + 16];
      if (d->all[i].all_day) {
        snprintf(item, sizeof item, "%s", d->all[i].text);
      } else {
        char hm[12];
        app_fmt_hm(hm, sizeof hm, d->all[i].start_min);
        snprintf(item, sizeof item, "%s %s", hm, d->all[i].text);
      }
      len += snprintf(text + len, sizeof text - (size_t)len, "%s%s", i ? "; " : "", item);
    }
    wrap_into(text, kSchBandW, one, 1);
    epaper.drawString(one[0], kContentL, kSchBandAlla);
  }
}

// Dagens lucka (SPEC-0005 Amendment 2): a door with the day number on a hanging tag, the day icon at the start of
// line 1 and two lines of 9 pt text. Returns false (nothing drawn) if the text cannot be set in two lines.
static bool draw_advent(const AdventEntry& e, int day, int top, AdventLevel level) {
  const AdventShape sh = app_advent_shape(level);
  const int ft = top + sh.over;  // top edge of the door
  epaper.setFreeFont(&DejaVuSans9pt8b);
  static char lines[2][APP_WRAP_LINE_MAX];
  const int w2 = kDoorTextR + 1 - kDoorTextX;
  bool with_icon = true;
  int n = app_advent_wrap(e.text, w2 - kDoorIconW, w2, width_cb, nullptr, lines);
  if (n == 0) {  // no room beside the icon: drop the icon rather than cut the text
    with_icon = false;
    n = app_advent_wrap(e.text, w2, w2, width_cb, nullptr, lines);
  }
  if (n == 0) return false;
  int cx = 0, cy = 0;
  app_draw_advent_door(epaper, kDoorX, ft, kDoorW, sh.height(), level, &cx, &cy);
  char num[4];
  snprintf(num, sizeof num, "%d", day);
  epaper.setFreeFont(&DejaVuSans_Bold12pt8b);
  epaper.drawString(num, cx - epaper.textWidth(num) / 2, cy - 13);
  epaper.setFreeFont(&DejaVuSans9pt8b);
  const int y1 = ft + sh.pad_top;
  if (with_icon) app_draw_advent_icon(epaper, (AdventIcon)e.icon, kDoorTextX, y1 + 1);
  epaper.drawString(lines[0], kDoorTextX + (with_icon ? kDoorIconW : 0), y1);
  if (n == 2) epaper.drawString(lines[1], kDoorTextX, y1 + kDoorLineStep);
  return true;
}

void app_draw(const AppScreen& s) {
  epaper.begin();
  epaper.fillScreen(TFT_WHITE);  // one full refresh happens in update() below
  epaper.setTextColor(TFT_BLACK, TFT_WHITE);
  epaper.drawRect(kFrameL, 0, kFrameR - kFrameL + 1, epaper.height(), TFT_BLACK);       // frame inside the safe area
  epaper.drawFastVLine(kSplitX, 0, kFooterY, TFT_BLACK);                                // left | right
  epaper.drawFastHLine(kFrameL, 300, kSplitX - kFrameL, TFT_BLACK);                     // left upper | Kommande
  epaper.drawFastHLine(kSplitX, kNewsDivY, kFrameR - kSplitX + 1, TFT_BLACK);           // weather | news
  epaper.drawFastHLine(kFrameL, kFooterY, kFrameR - kFrameL + 1, TFT_BLACK);            // footer

  char b[96];
  if (s.have_time) {  // the date never reaches the right margin: Bold 12, else 12 regular, else 9 pt
    snprintf(b, sizeof b, "%s %d %s", sv_weekday(s.now.wd), s.now.d, sv_month(s.now.m));
    epaper.setFreeFont(&DejaVuSans_Bold12pt8b);
    if (epaper.textWidth(b) > kRightW) epaper.setFreeFont(&DejaVuSans12pt8b);
    if (epaper.textWidth(b) > kRightW) epaper.setFreeFont(&DejaVuSans9pt8b);
    epaper.drawString(b, kRightX, kDateY);
  }

  int y;  // next free y in the top-right area
  const bool weather_ok = s.status == AS_OK && s.weather != nullptr;
  const bool moon = s.have_time && s.moon != MOON_NONE;
  const bool halt = weather_ok && s.weather->halt;
  const AdventEntry* advent = s.have_time ? app_advent_entry(s.now.m, s.now.d) : nullptr;
  bool rain = false;

  if (weather_ok) {
    const AppWeather& w = *s.weather;
    app_draw_icon(epaper, app_symbol_icon(w.symbol), kRightX, kIconY);
    epaper.setFreeFont(&DejaVuSans_Bold18pt8b);  // current temperature in Bold 18 pt
    snprintf(b, sizeof b, "%d\302\260C", rnd(w.temp));
    epaper.drawString(b, kTempX, kTempY);
    const int temp_w = epaper.textWidth(b);
    epaper.setFreeFont(&DejaVuSans12pt8b);
    snprintf(b, sizeof b, "%s %d\302\260C", SV_FEELS_LIKE, rnd(w.feels));
    epaper.drawString(b, kTempX, kFeelsY);
    if (w.wind >= 15) {  // storm mark, right of the temperature
      epaper.setFreeFont(&DejaVuSans9pt8b);
      const int sw = epaper.textWidth(SV_STORM);
      const int sx = kTempX + temp_w + 14;
      if (sx + sw + 12 <= kRightX + kRightW) {
        epaper.fillRect(sx, kTempY + 10, sw + 12, 22, TFT_BLACK);
        epaper.setTextColor(TFT_WHITE, TFT_BLACK);
        epaper.drawString(SV_STORM, sx + 6, kTempY + 12);
        epaper.setTextColor(TFT_BLACK, TFT_WHITE);
      }
    }
    epaper.setFreeFont(&DejaVuSans12pt8b);
    if (epaper.textWidth(sv_symbol(w.symbol)) <= kRightW) {
      epaper.drawString(sv_symbol(w.symbol), kRightX, kCondY);
    } else {  // the longest condition texts do not fit in 12 pt: 9 pt on one line
      epaper.setFreeFont(&DejaVuSans9pt8b);
      epaper.drawString(sv_symbol(w.symbol), kRightX, kCondY + 4);
    }
    epaper.setFreeFont(&DejaVuSans9pt8b);
    snprintf(b, sizeof b, "%s %d / %d\302\260C", SV_TODAY, rnd(w.tmin), rnd(w.tmax));  // two lines, nothing cut
    epaper.drawString(b, kRightX, kTodayY);
    snprintf(b, sizeof b, "%s %d m/s \302\267 %s %d %%", SV_WIND, rnd(w.wind), SV_RAIN_RISK, w.pop);
    epaper.drawString(b, kRightX, kWindY);
    y = right_text(sv_clothing(app_clothing(w)), kClothY, kSmallStep, kClothLines);
    y += 2;  // bottom of the last line's cell
    rain = app_rain_gear(w);
  } else {
    const char* msg = SV_NO_WEATHER;
    if (s.status == AS_NOT_CONFIGURED) msg = SV_NOT_CONFIGURED;
    else if (s.status == AS_NO_WIFI) msg = SV_NO_WIFI;
    else if (s.status == AS_NO_CLOCK) msg = SV_NO_CLOCK;
    epaper.setFreeFont(&DejaVuSans_Bold12pt8b);
    epaper.drawString(msg, kRightX, 60);
    y = 100;
  }

  // Rows below the clothing hint, by priority: Halt! > Dagens lucka > rain-gear line > Fullmaane.
  // Leftover room becomes door decoration; an item that does not fit is dropped as a whole, never cut.
  const AdventPlan plan = app_advent_plan(kRightBottom - y, halt, advent != nullptr, rain, moon);
  epaper.setFreeFont(&DejaVuSans9pt8b);
  if (plan.rain) y = right_text(SV_RAIN_GEAR, y, kSmallStep, 1);
  if (plan.halt) {
    app_draw_warning(epaper, kRightX, y + 1);
    epaper.drawString(SV_HALT, kRightX + 28, y + 1);
    y += ADV_ROW_HALT;
  }
  if (plan.advent) {
    const int total = app_advent_shape(plan.level).total();
    if (draw_advent(*advent, s.now.d, y, plan.level)) y += total;
    epaper.setFreeFont(&DejaVuSans9pt8b);
  }
  if (plan.moon) epaper.drawString(s.moon == MOON_TONIGHT ? SV_MOON_TONIGHT : SV_MOON_TOMORROW, kRightX, y);

  school_area(s);
  upcoming(s);
  news_area(s);
  footer(s);
  epaper.update();  // full refresh
  epaper.sleep();   // panel to its low-power state; the image stays
}
#endif  // ARDUINO
