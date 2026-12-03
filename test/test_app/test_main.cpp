// SPEC-0004 host tests for the pure app logic. Synthetic data only; no network, no files.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "app/app_prov.h"
#include "app/app_text_sv.h"
#include "app/app_time.h"
#include "app/app_weather.h"
#include "app/app_symbol.h"
#include "app/app_wrap.h"
#include "ics/ics_time.h"

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

// ---------- helpers ----------
static int64_t utc(int y, int m, int d, int hh, int mm) {
  return 946684800LL + (int64_t)ics_days_from_civil(y, m, d) * 86400 + hh * 3600 + mm * 60;
}

// True if s is valid UTF-8 and every code point is within Latin-1 (U+0000..U+00FF).
static bool latin1_ok(const char* s) {
  const unsigned char* p = (const unsigned char*)s;
  while (*p) {
    if (*p < 0x80) p++;
    else if ((*p & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80 && (((*p & 0x1F) << 6) | (p[1] & 0x3F)) <= 0xFF) p += 2;
    else return false;
  }
  return true;
}

// ---------- wake schedule ----------
static void test_wake_winter_afternoon(void) {
  // 12:00 local (UTC+2) -> next is 15:00 local = 13:00 UTC the same day.
  const int64_t now = utc(2026, 12, 1, 10, 0);
  TEST_ASSERT_EQUAL_INT64(utc(2026, 12, 1, 13, 0), app_next_wake_epoch(now));
}
static void test_wake_winter_evening(void) {
  // 16:00 local -> 04:00 local next day = 02:00 UTC.
  TEST_ASSERT_EQUAL_INT64(utc(2026, 12, 2, 2, 0), app_next_wake_epoch(utc(2026, 12, 1, 14, 0)));
}
static void test_wake_spring_forward(void) {
  // 2027-03-27 16:00 EET -> 2027-03-28 04:00 EEST = 01:00 UTC: only 11 h away.
  const int64_t now = utc(2027, 3, 27, 14, 0);
  const int64_t w = app_next_wake_epoch(now);
  TEST_ASSERT_EQUAL_INT64(utc(2027, 3, 28, 1, 0), w);
  TEST_ASSERT_EQUAL_INT64(11 * 3600, w - now);
}
static void test_wake_spring_same_day_afternoon(void) {
  // 05:00 EEST on the change day -> 15:00 EEST = 12:00 UTC.
  TEST_ASSERT_EQUAL_INT64(utc(2027, 3, 28, 12, 0), app_next_wake_epoch(utc(2027, 3, 28, 2, 0)));
}
static void test_wake_autumn_back(void) {
  // 2027-10-30 17:00 EEST -> 2027-10-31 04:00 EET = 02:00 UTC: 12 h away.
  const int64_t now = utc(2027, 10, 30, 14, 0);
  const int64_t w = app_next_wake_epoch(now);
  TEST_ASSERT_EQUAL_INT64(utc(2027, 10, 31, 2, 0), w);
  TEST_ASSERT_EQUAL_INT64(12 * 3600, w - now);
}
static void test_wake_autumn_afternoon_after_change(void) {
  // 06:00 EET on the change day -> 15:00 EET = 13:00 UTC.
  TEST_ASSERT_EQUAL_INT64(utc(2027, 10, 31, 13, 0), app_next_wake_epoch(utc(2027, 10, 31, 4, 0)));
}
static void test_wake_at_least_60_seconds_ahead(void) {
  // Woken at 04:00:00 local: the next wake is 15:00, not 04:00 again.
  TEST_ASSERT_EQUAL_INT64(utc(2026, 12, 1, 13, 0), app_next_wake_epoch(utc(2026, 12, 1, 2, 0)));
  // 30 s before 04:00 is too close: skip to 15:00.
  TEST_ASSERT_EQUAL_INT64(utc(2026, 12, 1, 13, 0), app_next_wake_epoch(utc(2026, 12, 1, 2, 0) - 30));
  // 90 s before 04:00 is fine.
  TEST_ASSERT_EQUAL_INT64(utc(2026, 12, 1, 2, 0), app_next_wake_epoch(utc(2026, 12, 1, 2, 0) - 90));
}
static void test_wake_year_end(void) {
  // 2026-12-31 16:00 local -> 2027-01-01 04:00 local.
  TEST_ASSERT_EQUAL_INT64(utc(2027, 1, 1, 2, 0), app_next_wake_epoch(utc(2026, 12, 31, 14, 0)));
}
static void test_local_time(void) {
  AppLocal l = app_local_from_epoch(utc(2026, 12, 3, 7, 5));  // 09:05 EET, Thursday
  TEST_ASSERT_EQUAL_INT(2026, l.y);
  TEST_ASSERT_EQUAL_INT(12, l.m);
  TEST_ASSERT_EQUAL_INT(3, l.d);
  TEST_ASSERT_EQUAL_INT(9, l.hh);
  TEST_ASSERT_EQUAL_INT(5, l.mm);
  TEST_ASSERT_EQUAL_INT(4, l.wd);
  l = app_local_from_epoch(utc(2026, 7, 1, 21, 30));  // 00:30 EEST next day
  TEST_ASSERT_EQUAL_INT(2, l.d);
  TEST_ASSERT_EQUAL_INT(0, l.hh);
  TEST_ASSERT_EQUAL_INT(30, l.mm);
}

// ---------- Swedish tables ----------
static void test_all_strings_latin1(void) {
  for (int i = 0; i < 7; i++) TEST_ASSERT_TRUE(latin1_ok(sv_weekday(i)));
  for (int i = 1; i <= 12; i++) TEST_ASSERT_TRUE(latin1_ok(sv_month(i)));
  for (int c = -1; c <= 100; c++) TEST_ASSERT_TRUE(latin1_ok(sv_symbol(c)));
  for (int c = 0; c < (int)CL_COUNT; c++) TEST_ASSERT_TRUE(latin1_ok(sv_clothing((AppClothing)c)));
  const char* const fixed[] = {SV_NOT_CONFIGURED, SV_NO_WIFI,      SV_NO_CLOCK, SV_NO_WEATHER, SV_FEELS_LIKE,
                               SV_LAST_UPDATED,   SV_ATTRIBUTION, SV_TODAY,    SV_WIND,       SV_RAIN_RISK,
                               SV_HALT,           SV_MOON_TONIGHT, SV_MOON_TOMORROW, SV_RAIN_GEAR, SV_UPCOMING, SV_STORM,
                               SV_NOTHING_SOON};
  for (size_t i = 0; i < sizeof fixed / sizeof fixed[0]; i++) TEST_ASSERT_TRUE(latin1_ok(fixed[i]));
  TEST_ASSERT_EQUAL_STRING("K\303\244nns som", SV_FEELS_LIKE);
  TEST_ASSERT_EQUAL_STRING("K\303\244lla: Meteorologiska institutet, CC BY 4.0", SV_ATTRIBUTION);
  TEST_ASSERT_EQUAL_STRING("Halt! Risk f\303\266r halka", SV_HALT);
  TEST_ASSERT_EQUAL_STRING("Ingen Wi-Fi", SV_NO_WIFI);
  TEST_ASSERT_EQUAL_STRING("S\303\266ndag", sv_weekday(0));
  TEST_ASSERT_EQUAL_STRING("L\303\266rdag", sv_weekday(6));
  TEST_ASSERT_EQUAL_STRING("december", sv_month(12));
  TEST_ASSERT_EQUAL_STRING("", sv_weekday(7));
  TEST_ASSERT_EQUAL_STRING("", sv_month(0));
}

// ---------- clothing rules ----------
static AppWeather wx(double temp, double feels, double wind, double precip, int symbol) {
  AppWeather w;
  w.temp = temp;
  w.feels = feels;
  w.wind = wind;
  w.precip = precip;
  w.tmin = temp - 2;
  w.tmax = temp + 2;
  w.precip12 = 0;
  w.symbol = symbol;
  w.pop = 0;
  w.halt = false;
  return w;
}
static void test_clothing_rules(void) {
  TEST_ASSERT_EQUAL_INT(CL_VERY_COLD, app_clothing(wx(-8, -10, 2, 0, 3)));   // boundary: <= -10
  TEST_ASSERT_EQUAL_INT(CL_COLD, app_clothing(wx(-8, -9.9, 2, 0, 3)));
  TEST_ASSERT_EQUAL_INT(CL_VERY_COLD, app_clothing(wx(-15, -22, 12, 1, 52)));  // very cold beats snow and wind
  TEST_ASSERT_EQUAL_INT(CL_SNOW, app_clothing(wx(-2, -5, 2, 0, 52)));
  TEST_ASSERT_EQUAL_INT(CL_SNOW, app_clothing(wx(-1, -4, 2, 0.4, 3)));         // precipitation below freezing
  TEST_ASSERT_EQUAL_INT(CL_RAIN, app_clothing(wx(6, 3, 2, 0, 32)));
  TEST_ASSERT_EQUAL_INT(CL_RAIN, app_clothing(wx(6, 3, 2, 0.2, 3)));           // boundary: >= 0.2 mm
  TEST_ASSERT_EQUAL_INT(CL_COOL, app_clothing(wx(6, 3, 2, 0.1, 3)));
  TEST_ASSERT_EQUAL_INT(CL_RAIN, app_clothing(wx(6, 3, 12, 0, 22)));           // showers beat wind
  TEST_ASSERT_EQUAL_INT(CL_RAIN, app_clothing(wx(1, 0, 2, 0, 72)));            // sleet counts as rain
  TEST_ASSERT_EQUAL_INT(CL_RAIN, app_clothing(wx(14, 14, 2, 0, 63)));          // thunder counts as rain
  TEST_ASSERT_EQUAL_INT(CL_WINDY, app_clothing(wx(6, 3, 10, 0, 3)));           // boundary: >= 10 m/s
  TEST_ASSERT_EQUAL_INT(CL_COOL, app_clothing(wx(6, 3, 9.9, 0, 3)));
  TEST_ASSERT_EQUAL_INT(CL_COLD, app_clothing(wx(1, 0, 2, 0, 3)));             // boundary: <= 0
  TEST_ASSERT_EQUAL_INT(CL_COOL, app_clothing(wx(1, 0.1, 2, 0, 3)));
  TEST_ASSERT_EQUAL_INT(CL_COOL, app_clothing(wx(11, 10, 2, 0, 3)));           // boundary: <= 10
  TEST_ASSERT_EQUAL_INT(CL_MILD, app_clothing(wx(12, 10.1, 2, 0, 3)));
  TEST_ASSERT_EQUAL_INT(CL_MILD, app_clothing(wx(20, 18, 2, 0, 3)));           // boundary: <= 18
  TEST_ASSERT_EQUAL_INT(CL_WARM, app_clothing(wx(21, 18.1, 2, 0, 1)));
  TEST_ASSERT_EQUAL_INT(CL_COOL, app_clothing(wx(6, 3, 2, 0, 999)));           // unknown symbol: cloudy, dry
}
static void test_rain_gear(void) {
  AppWeather w = wx(6, 3, 2, 0, 3);
  w.pop = 59;
  TEST_ASSERT_FALSE(app_rain_gear(w));
  w.pop = 60;  // boundary: >= 60 %
  TEST_ASSERT_TRUE(app_rain_gear(w));
  w.symbol = 32;  // already the rain hint: no extra line
  TEST_ASSERT_FALSE(app_rain_gear(w));
  w = wx(-2, -5, 2, 0, 52);
  w.pop = 90;  // snow hint: no extra line
  TEST_ASSERT_FALSE(app_rain_gear(w));
}

// ---------- word wrap ----------
static int w10(const char* s, size_t len, void*) {  // 10 px per code point
  int n = 0;
  for (size_t i = 0; i < len; i++)
    if (((unsigned char)s[i] & 0xC0) != 0x80) n++;
  return n * 10;
}
static char L[8][APP_WRAP_LINE_MAX];

static void test_wrap_basic(void) {
  int n = app_wrap("one two three four", 90, w10, nullptr, L, 8);  // 9 chars per line
  TEST_ASSERT_EQUAL_INT(3, n);
  TEST_ASSERT_EQUAL_STRING("one two", L[0]);
  TEST_ASSERT_EQUAL_STRING("three", L[1]);
  TEST_ASSERT_EQUAL_STRING("four", L[2]);
}
static void test_wrap_exact_fit_and_spaces(void) {
  int n = app_wrap("  abc   def  ", 70, w10, nullptr, L, 8);  // "abc def" is exactly 70 px
  TEST_ASSERT_EQUAL_INT(1, n);
  TEST_ASSERT_EQUAL_STRING("abc def", L[0]);
  TEST_ASSERT_EQUAL_INT(0, app_wrap("   ", 70, w10, nullptr, L, 8));
  TEST_ASSERT_EQUAL_INT(0, app_wrap("", 70, w10, nullptr, L, 8));
}
static void test_wrap_hard_break_long_word(void) {
  int n = app_wrap("abcdefghij", 40, w10, nullptr, L, 8);  // 4 chars per line
  TEST_ASSERT_EQUAL_INT(3, n);
  TEST_ASSERT_EQUAL_STRING("abcd", L[0]);
  TEST_ASSERT_EQUAL_STRING("efgh", L[1]);
  TEST_ASSERT_EQUAL_STRING("ij", L[2]);
}
static void test_wrap_latin1_not_split(void) {
  // 5 x a-umlaut (2 bytes each) at 3 per line: never cut inside a code point.
  int n = app_wrap("\303\244\303\244\303\244\303\244\303\244", 30, w10, nullptr, L, 8);
  TEST_ASSERT_EQUAL_INT(2, n);
  TEST_ASSERT_EQUAL_STRING("\303\244\303\244\303\244", L[0]);
  TEST_ASSERT_EQUAL_STRING("\303\244\303\244", L[1]);
  n = app_wrap("Bud \303\244r hemma \303\266ver natten", 120, w10, nullptr, L, 8);
  for (int i = 0; i < n; i++) TEST_ASSERT_TRUE(latin1_ok(L[i]));
}
static void test_wrap_line_cap_ellipsis(void) {
  int n = app_wrap("alpha beta gamma delta epsilon zeta", 60, w10, nullptr, L, 2);  // 6 chars per line
  TEST_ASSERT_EQUAL_INT(2, n);
  TEST_ASSERT_EQUAL_STRING("alpha", L[0]);
  TEST_ASSERT_EQUAL_STRING("bet...", L[1]);  // "beta" cut back until "..." fits in 60 px
  TEST_ASSERT_TRUE(w10(L[1], strlen(L[1]), nullptr) <= 60);
}
static void test_wrap_never_exceeds_width(void) {
  const char* text = "Bud g\303\245r ut kl. 15 och 17, tack f\303\266r hj\303\244lpen med promenaderna";
  int n = app_wrap(text, 140, w10, nullptr, L, 8);
  TEST_ASSERT_TRUE(n > 1);
  for (int i = 0; i < n; i++) TEST_ASSERT_TRUE(w10(L[i], strlen(L[i]), nullptr) <= 140);
}

// ---------- provisioning ----------
struct Store {
  int calls;
  char key[32];
  char value[300];
  bool ok;
};
static bool put_fn(void* ctx, const char* key, const char* value) {
  Store* s = (Store*)ctx;
  s->calls++;
  snprintf(s->key, sizeof s->key, "%s", key);
  snprintf(s->value, sizeof s->value, "%s", value);
  return s->ok;
}
static ProvResult apply(const char* line, Store& s) {
  memset(&s, 0, sizeof s);
  s.ok = true;
  return prov_apply(line, put_fn, &s);
}

static void test_prov_classify(void) {
  TEST_ASSERT_EQUAL_INT(PL_BEGIN, prov_classify("PROVISION_BEGIN"));
  TEST_ASSERT_EQUAL_INT(PL_END, prov_classify("PROVISION_END"));
  TEST_ASSERT_EQUAL_INT(PL_ERASE_ALL, prov_classify("ERASE_ALL"));
  TEST_ASSERT_EQUAL_INT(PL_KEY_VALUE, prov_classify("lat=60.4515"));  // example location
  TEST_ASSERT_EQUAL_INT(PL_KEY_VALUE, prov_classify("PROVISION_BEGIN "));
  TEST_ASSERT_EQUAL_INT(PL_KEY_VALUE, prov_classify(""));
}
static void test_prov_accepts_every_key(void) {
  static const char* const good[12] = {
      "wifi_ssid=Kitchen", "wifi_pass=pa=ss", "lat=60.4515", "lon=22.2670", "wilma1_url=https://example.invalid/a", // lat/lon: example location
      "wilma1_name=Alpha", "wilma2_url=https://example.invalid/b", "wilma2_name=Beta",
      "family_url=https://example.invalid/c", "pet_text=Bud \303\244r hemma",
      "people=1004;Zane;1953;;|0229;Casey;;0511;0511", "child3_name=Gamma"};
  Store s;
  for (int i = 0; i < 12; i++) {
    TEST_ASSERT_EQUAL_INT(PROV_OK, apply(good[i], s));
    TEST_ASSERT_EQUAL_INT(1, s.calls);
    TEST_ASSERT_EQUAL_STRING(PROV_KEYS[i], s.key);
  }
  apply("wifi_pass=pa=ss", s);
  TEST_ASSERT_EQUAL_STRING("pa=ss", s.value);  // value may contain '='
}
static void test_prov_format_and_key_errors(void) {
  Store s;
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("nokeyvalue", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("=value", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("lat=", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_KEY, apply("api_key=abc", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_KEY, apply("lat2=60", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_KEY, apply("LAT=60", s));
  TEST_ASSERT_EQUAL_INT(0, s.calls);  // nothing stored on any error
}
static void test_prov_length_limits(void) {
  Store s;
  char line[400];
  snprintf(line, sizeof line, "wifi_ssid=%s", "12345678901234567890123456789012");  // 32: allowed
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply(line, s));
  snprintf(line, sizeof line, "wifi_ssid=%s", "123456789012345678901234567890123");  // 33
  TEST_ASSERT_EQUAL_INT(PROV_ERR_LEN, apply(line, s));
  char v[130];
  memset(v, 'a', 120);
  v[120] = '\0';
  snprintf(line, sizeof line, "pet_text=%s", v);
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply(line, s));
  snprintf(line, sizeof line, "child3_name=%s", "12345678901234567890123456789012");   // 32: allowed
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply(line, s));
  snprintf(line, sizeof line, "child3_name=%s", "123456789012345678901234567890123");  // 33
  TEST_ASSERT_EQUAL_INT(PROV_ERR_LEN, apply(line, s));
  v[120] = 'a';
  v[121] = '\0';
  snprintf(line, sizeof line, "pet_text=%s", v);
  TEST_ASSERT_EQUAL_INT(PROV_ERR_LEN, apply(line, s));
  TEST_ASSERT_EQUAL_INT(0, s.calls);
}
static void test_prov_charset(void) {
  Store s;
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply("pet_text=\303\205bo \303\244 \303\266", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_CHARSET, apply("pet_text=pris \342\202\254", s));   // euro sign
  TEST_ASSERT_EQUAL_INT(PROV_ERR_CHARSET, apply("pet_text=\304\200", s));            // U+0100
  TEST_ASSERT_EQUAL_INT(PROV_ERR_CHARSET, apply("pet_text=\244", s));                // lone continuation byte
  TEST_ASSERT_EQUAL_INT(PROV_ERR_CHARSET, apply("pet_text=\303", s));                // truncated sequence
  TEST_ASSERT_EQUAL_INT(PROV_ERR_CHARSET, apply("wilma1_name=\360\237\220\266", s));  // 4-byte sequence
  TEST_ASSERT_EQUAL_INT(PROV_ERR_CHARSET, apply("child3_name=pris \342\202\254", s));   // euro sign
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply("child3_name=\303\226si", s));
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply("wilma2_name=\303\226si", s));
  TEST_ASSERT_EQUAL_INT(1, s.calls);
}
static void test_prov_coordinates(void) {
  Store s;
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply("lat=-60.5", s));
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply("lat=90", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("lat=90.1", s));
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply("lon=180", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("lon=181", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("lat=abc", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("lat=60.", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("lat=6e1", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("lat=60,4", s));
}
static void test_prov_splits_at_first_equals(void) {
  Store s;
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply("wilma1_url=https://example.invalid/feed?a=b&c=d", s));
  TEST_ASSERT_EQUAL_INT(1, s.calls);
  TEST_ASSERT_EQUAL_STRING("wilma1_url", s.key);
  TEST_ASSERT_EQUAL_STRING("https://example.invalid/feed?a=b&c=d", s.value);
  // A second '=' directly after the first belongs to the value too.
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply("family_url===x", s));
  TEST_ASSERT_EQUAL_STRING("family_url", s.key);
  TEST_ASSERT_EQUAL_STRING("==x", s.value);
}
static void test_prov_window_rule(void) {
  TEST_ASSERT_EQUAL_UINT(5000, prov_window_ms(true, false));
  TEST_ASSERT_EQUAL_UINT(120000, prov_window_ms(false, false));  // nothing stored yet
  TEST_ASSERT_EQUAL_UINT(120000, prov_window_ms(true, true));    // button held at boot
  TEST_ASSERT_EQUAL_UINT(120000, prov_window_ms(false, true));
}
static void test_prov_store_failure_and_names(void) {
  Store s;
  memset(&s, 0, sizeof s);
  s.ok = false;
  TEST_ASSERT_EQUAL_INT(PROV_ERR_NVS, prov_apply("lat=60.4515", put_fn, &s));  // example location
  TEST_ASSERT_EQUAL_STRING("OK", prov_result_name(PROV_OK));
  TEST_ASSERT_EQUAL_STRING("ERR_FORMAT", prov_result_name(PROV_ERR_FORMAT));
  TEST_ASSERT_EQUAL_STRING("ERR_KEY", prov_result_name(PROV_ERR_KEY));
  TEST_ASSERT_EQUAL_STRING("ERR_LEN", prov_result_name(PROV_ERR_LEN));
  TEST_ASSERT_EQUAL_STRING("ERR_CHARSET", prov_result_name(PROV_ERR_CHARSET));
  TEST_ASSERT_EQUAL_STRING("ERR_NVS", prov_result_name(PROV_ERR_NVS));
}

// 33 entries of 44 bytes joined by '|' (1484 bytes) plus '|' and a last entry with a name of `last` bytes.
static void build_people(char* out, size_t cap, int last) {
  size_t n = (size_t)snprintf(out, cap, "people=");
  for (int i = 0; i < 33; i++)
    n += (size_t)snprintf(out + n, cap - n, "%s0101;Aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa;1953;;", i ? "|" : "");
  n += (size_t)snprintf(out + n, cap - n, "|0101;");
  for (int i = 0; i < last; i++) out[n++] = 'b';
  snprintf(out + n, cap - n, ";;;");
}
static void test_prov_people_key(void) {
  Store s;
  static char line[1600];
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply("people=0101;A;;;", s));
  TEST_ASSERT_EQUAL_INT(1, s.calls);
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("people=1305;A;;;", s));            // month 13
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("people=0101;A;1953;1;", s));       // short date
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("people=0101;A;1953", s));          // too few fields
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply("people=1108;Veronica;2016;;;A", s));       // six fields, anniversary
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply("people=0321;Zane;1962;;;B|1108;Jay;;;;A", s));
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("people=0814;Veronica;2013;;;X", s));  // invalid kind
  TEST_ASSERT_EQUAL_INT(PROV_ERR_FORMAT, apply("people=0814;Veronica;2013;0719;;A", s));  // A with a name day
  TEST_ASSERT_EQUAL_INT(PROV_ERR_CHARSET, apply("people=0101;\342\202\254;;;", s));  // euro sign
  TEST_ASSERT_EQUAL_INT(0, s.calls);  // nothing stored on the last error
  build_people(line, sizeof line, 7);  // value is exactly 1500 bytes
  TEST_ASSERT_EQUAL_UINT(7 + 1500, strlen(line));
  TEST_ASSERT_EQUAL_INT(PROV_OK, apply(line, s));
  build_people(line, sizeof line, 8);  // 1501 bytes
  TEST_ASSERT_EQUAL_INT(PROV_ERR_LEN, apply(line, s));
  TEST_ASSERT_TRUE(strlen(line) <= PROV_LINE_MAX);
}

void run_fmi_tests();
void run_moon_tests();
void run_people_tests();
void run_layout_tests();
void run_school_tests();
void run_advent_tests();
void run_rss_tests();

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_wake_winter_afternoon);
  RUN_TEST(test_wake_winter_evening);
  RUN_TEST(test_wake_spring_forward);
  RUN_TEST(test_wake_spring_same_day_afternoon);
  RUN_TEST(test_wake_autumn_back);
  RUN_TEST(test_wake_autumn_afternoon_after_change);
  RUN_TEST(test_wake_at_least_60_seconds_ahead);
  RUN_TEST(test_wake_year_end);
  RUN_TEST(test_local_time);
  RUN_TEST(test_all_strings_latin1);
  RUN_TEST(test_clothing_rules);
  RUN_TEST(test_rain_gear);
  RUN_TEST(test_wrap_basic);
  RUN_TEST(test_wrap_exact_fit_and_spaces);
  RUN_TEST(test_wrap_hard_break_long_word);
  RUN_TEST(test_wrap_latin1_not_split);
  RUN_TEST(test_wrap_line_cap_ellipsis);
  RUN_TEST(test_wrap_never_exceeds_width);
  RUN_TEST(test_prov_classify);
  RUN_TEST(test_prov_accepts_every_key);
  RUN_TEST(test_prov_format_and_key_errors);
  RUN_TEST(test_prov_length_limits);
  RUN_TEST(test_prov_charset);
  RUN_TEST(test_prov_coordinates);
  RUN_TEST(test_prov_splits_at_first_equals);
  RUN_TEST(test_prov_window_rule);
  RUN_TEST(test_prov_store_failure_and_names);
  RUN_TEST(test_prov_people_key);
  run_fmi_tests();
  run_moon_tests();
  run_people_tests();
  run_layout_tests();
  run_school_tests();
  run_advent_tests();
  run_rss_tests();
  return UNITY_END();
}
