// SPEC-0006 loading of the school days (device only): names and addresses come from NVS, are never printed
// and the address buffer is wiped after use. Serial shows only numbers (see app_ics_fetch).
#ifdef ARDUINO
#include <Arduino.h>
#include <string.h>
#include "app/app_dev.h"
#include "ics/ics_time.h"

static IcsOccurrence g_occ[32];  // about 1.9 KB

static IcsDate date_of(int32_t day) {
  int y, m, d;
  ics_civil_from_days(day, y, m, d);
  IcsDate x;
  x.y = (int16_t)y;
  x.m = (uint8_t)m;
  x.d = (uint8_t)d;
  return x;
}

static int expand_day(int32_t day) {
  const IcsDate x = date_of(day);
  return app_ics_parser().expand(x, x, nullptr, 0, g_occ, sizeof g_occ / sizeof g_occ[0]);
}

void app_school_load(SchoolDay& d, bool have_time, const AppLocal& now, bool online) {
  static char name[3][PERSON_NAME_MAX];
  static char url[260];
  const char* const keys[3] = {"wilma1_name", "wilma2_name", "child3_name"};
  for (int i = 0; i < 3; i++) {
    name[i][0] = '\0';
    app_cfg_get(keys[i], name[i], sizeof name[i]);
  }
  if (!have_time) {
    app_names_only(d, name[0], name[1], name[2]);
    d.family_cfg = app_cfg_has("family_url");
    return;
  }
  app_school_begin(d, now, name[0], name[1], name[2]);
  d.family_cfg = app_cfg_has("family_url");
  if (!online) return;

  // Wilma feeds (strict). On a holiday the lessons are not needed, so the feed is not fetched.
  const char* const url_keys[2] = {"wilma1_url", "wilma2_url"};
  for (int i = 0; i < 2; i++) {
    SchoolBox& b = d.box[i];
    if (!b.present) continue;
    if (b.holiday != nullptr) {
      b.ok = true;
      continue;
    }
    if (!app_cfg_get(url_keys[i], url, sizeof url)) continue;  // no address: stays "Ingen data"
    if (app_ics_fetch(i + 1, url, 0, ICS_STRICT, nullptr)) {
      const int n = expand_day(d.day);
      app_school_add_lessons(b, g_occ, n, d.day);
      b.ok = true;
    }
  }

  // Family calendar (lenient, windowed to the shown day and the next school day).
  if (app_cfg_get("family_url", url, sizeof url)) {
    IcsDate win[2] = {date_of(d.day), date_of(d.next_day)};
    if (app_ics_fetch(3, url, 1, ICS_LENIENT, win)) {
      d.family_ok = true;
      app_school_route_family(d, g_occ, expand_day(d.day));
      app_school_route_family(d, g_occ, expand_day(d.next_day));
    }
  }
  if (d.box[2].present) d.box[2].ok = d.family_ok;
  memset(url, 0, sizeof url);
  memset(g_occ, 0, sizeof g_occ);
  app_ics_parser().begin();  // drop the feed contents
}
#endif  // ARDUINO
