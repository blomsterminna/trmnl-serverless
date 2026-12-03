// SPEC-0005 host tests: FMI streaming parser (synthetic fixture, no real data), WeatherSymbol3 mapping,
// Halt! rule and the summary hours. Every number below is invented.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "app/app_fmi.h"
#include "app/app_symbol.h"
#include "app/app_weather.h"
#include "ics/ics_time.h"

static int64_t utc(int y, int m, int d, int hh, int mm) {
  return 946684800LL + (int64_t)ics_days_from_civil(y, m, d) * 86400 + hh * 3600 + mm * 60;
}
static float nanf_() { return __builtin_nanf(""); }

struct TRow {
  float temp, feels, wind, pop, prec;
  int sym;  // < 0 prints NaN
};

enum Mut { M_NONE, M_SWAP_FIELDS, M_DROP_FIELD, M_FEWER_TUPLES, M_STEP_2H, M_VALUES_FIRST, M_NO_CLOSE, M_BAD_TOKEN, M_LONG_TOKEN };

static void num(char* out, size_t cap, float v) {
  if (v != v) snprintf(out, cap, "NaN");
  else snprintf(out, cap, "%.1f", (double)v);
}

static char g_xml[20000];

// Builds a response shaped like the FMI multipointcoverage document (domainSet, rangeSet, rangeType).
static size_t build(const TRow* rows, int n, int64_t t0, Mut mut) {
  size_t k = 0;
  char a[24], b[16], c[16], d[16], e[16];
  const size_t cap = sizeof g_xml;
  k += (size_t)snprintf(g_xml + k, cap - k,
                        "<?xml version=\"1.0\"?>\n<wfs:FeatureCollection xmlns:wfs=\"x\" numberReturned=\"1\">"
                        "<wfs:member><omso:GridSeriesObservation><om:result><gmlcov:MultiPointCoverage>"
                        "<gml:domainSet>");
  char pos[9000], tup[9000];
  size_t pk = 0, tk = 0;
  const int nt = (mut == M_FEWER_TUPLES) ? n - 1 : n;
  for (int i = 0; i < n; i++) {
    const int64_t t = t0 + (int64_t)i * (mut == M_STEP_2H ? 7200 : 3600);
    pk += (size_t)snprintf(pos + pk, sizeof pos - pk, "60.4515 22.2670 %lld \n", (long long)t);  // example location
  }
  for (int i = 0; i < nt; i++) {
    num(a, sizeof a, rows[i].temp);
    num(b, sizeof b, rows[i].feels);
    num(c, sizeof c, rows[i].wind);
    num(d, sizeof d, rows[i].pop);
    num(e, sizeof e, rows[i].prec);
    char sym[16];
    if (rows[i].sym < 0) snprintf(sym, sizeof sym, "NaN");
    else snprintf(sym, sizeof sym, "%d", rows[i].sym);
    if (mut == M_BAD_TOKEN && i == 3) snprintf(a, sizeof a, "1.2.3");
    if (mut == M_LONG_TOKEN && i == 3) snprintf(a, sizeof a, "123456789012345678");
    tk += (size_t)snprintf(tup + tk, sizeof tup - tk, "%s %s %s %s %s %s\n", a, b, c, d, sym, e);
  }
  const char* fields =
      "<gmlcov:rangeType><swe:DataRecord>"
      "<swe:field name=\"Temperature\" xlink:title=\"t\"/><swe:field name=\"FeelsLike\" xlink:title=\"f\"/>"
      "<swe:field name=\"WindSpeedMS\" xlink:title=\"w\"/><swe:field name=\"PoP\" xlink:title=\"p\"/>"
      "<swe:field name=\"WeatherSymbol3\" xlink:title=\"s\"/><swe:field name=\"Precipitation1h\" xlink:title=\"r\"/>"
      "</swe:DataRecord></gmlcov:rangeType>";
  const char* swapped =
      "<gmlcov:rangeType><swe:DataRecord>"
      "<swe:field name=\"FeelsLike\" xlink:title=\"f\"/><swe:field name=\"Temperature\" xlink:title=\"t\"/>"
      "<swe:field name=\"WindSpeedMS\" xlink:title=\"w\"/><swe:field name=\"PoP\" xlink:title=\"p\"/>"
      "<swe:field name=\"WeatherSymbol3\" xlink:title=\"s\"/><swe:field name=\"Precipitation1h\" xlink:title=\"r\"/>"
      "</swe:DataRecord></gmlcov:rangeType>";
  const char* dropped =
      "<gmlcov:rangeType><swe:DataRecord>"
      "<swe:field name=\"Temperature\" xlink:title=\"t\"/><swe:field name=\"FeelsLike\" xlink:title=\"f\"/>"
      "<swe:field name=\"WindSpeedMS\" xlink:title=\"w\"/><swe:field name=\"PoP\" xlink:title=\"p\"/>"
      "<swe:field name=\"WeatherSymbol3\" xlink:title=\"s\"/>"
      "</swe:DataRecord></gmlcov:rangeType>";
  const char* ft = mut == M_SWAP_FIELDS ? swapped : mut == M_DROP_FIELD ? dropped : fields;
  if (mut == M_VALUES_FIRST) {
    k += (size_t)snprintf(g_xml + k, cap - k,
                          "</gml:domainSet><gml:rangeSet><gml:DataBlock><gml:doubleOrNilReasonTupleList>%s"
                          "</gml:doubleOrNilReasonTupleList></gml:DataBlock></gml:rangeSet>"
                          "<gml:positions>%s</gml:positions>%s</gmlcov:MultiPointCoverage></om:result>"
                          "</omso:GridSeriesObservation></wfs:member></wfs:FeatureCollection>",
                          tup, pos, ft);
    return k;
  }
  k += (size_t)snprintf(g_xml + k, cap - k,
                        "<gmlcov:SimpleMultiPoint srsDimension=\"3\"><gmlcov:positions>%s</gmlcov:positions>"
                        "</gmlcov:SimpleMultiPoint></gml:domainSet><gml:rangeSet><gml:DataBlock><gml:rangeParameters/>"
                        "<gml:doubleOrNilReasonTupleList>%s%s</gml:DataBlock></gml:rangeSet>%s"
                        "</gmlcov:MultiPointCoverage></om:result></omso:GridSeriesObservation></wfs:member>"
                        "</wfs:FeatureCollection>",
                        pos, tup, mut == M_NO_CLOSE ? "" : "</gml:doubleOrNilReasonTupleList>", ft);
  return k;
}

static FmiParser g_p;

static bool parse_all(size_t len, size_t chunk) {
  fmi_init(g_p);
  for (size_t i = 0; i < len; i += chunk) {
    const size_t n = (len - i < chunk) ? len - i : chunk;
    if (!fmi_feed(g_p, g_xml + i, n)) return false;
  }
  return fmi_finish(g_p);
}

// 37 hourly rows starting 2026-12-01 10:00 UTC (12:00 local): -4 .. +14 deg, dry, cloudy.
static TRow g_rows[37];
static int64_t t0() { return utc(2026, 12, 1, 10, 0); }
static void base_rows() {
  for (int i = 0; i < 37; i++) {
    g_rows[i].temp = -4.0f + 0.5f * (float)i;
    g_rows[i].feels = g_rows[i].temp - 4.0f;
    g_rows[i].wind = 3.0f;
    g_rows[i].pop = 10;
    g_rows[i].prec = 0;
    g_rows[i].sym = 3;
  }
}

static void test_fmi_good_and_summary(void) {
  base_rows();
  g_rows[5].temp = -6.5f;   // today's minimum (local day ends after row 11)
  g_rows[3].pop = 70;
  g_rows[14].pop = 100;     // outside the 12 h window
  g_rows[2].prec = 0.4f;
  g_rows[2].temp = -5.0f;   // below the Halt! band, so this rain does not trigger it
  g_rows[12].prec = 0.3f;
  g_rows[12].temp = 5.0f;   // above the Halt! band
  g_rows[13].prec = 0.9f;   // outside the window
  const size_t len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_TRUE(len < sizeof g_xml);
  TEST_ASSERT_TRUE(len < FMI_MAX_BYTES);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  TEST_ASSERT_EQUAL_INT(37, g_p.nrows);
  AppWeather w;
  TEST_ASSERT_TRUE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 20), w));
  TEST_ASSERT_TRUE(fabs(w.temp - (-4.0)) < 1e-6);
  TEST_ASSERT_TRUE(fabs(w.feels - (-8.0)) < 1e-6);
  TEST_ASSERT_TRUE(fabs(w.wind - 3.0) < 1e-6);
  TEST_ASSERT_EQUAL_INT(3, w.symbol);
  TEST_ASSERT_TRUE(fabs(w.tmin - (-6.5)) < 1e-6);
  TEST_ASSERT_TRUE(fabs(w.tmax - 1.5) < 1e-6);   // row 11 = -4 + 5.5 is the last row of the local day
  TEST_ASSERT_EQUAL_INT(70, w.pop);
  TEST_ASSERT_TRUE(fabs(w.precip12 - 0.7) < 1e-5);
  TEST_ASSERT_FALSE(w.halt);  // dry and cloudy: no precipitation, no sleet
  // later hour: the current row moves with the clock
  TEST_ASSERT_TRUE(fmi_summarize(g_p, utc(2026, 12, 1, 12, 59), w));
  TEST_ASSERT_TRUE(fabs(w.temp - (-5.0)) < 1e-6);  // row 2 (12:00 UTC)
}

static void test_fmi_chunk_sizes_agree(void) {
  base_rows();
  g_rows[4].prec = 0.2f;
  g_rows[4].temp = 1.0f;
  const size_t len = build(g_rows, 37, t0(), M_NONE);
  static const size_t sizes[] = {1, 2, 7, 63, 256, 100000};
  for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
    TEST_ASSERT_TRUE(parse_all(len, sizes[i]));
    AppWeather w;
    TEST_ASSERT_TRUE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 0), w));
    TEST_ASSERT_TRUE(w.halt);
    TEST_ASSERT_EQUAL_INT(37, g_p.nrows);
  }
}

static void test_fmi_halt_from_window(void) {
  base_rows();
  g_rows[4].temp = 1.0f;
  g_rows[4].prec = 0.2f;
  size_t len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  AppWeather w;
  TEST_ASSERT_TRUE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 0), w));
  TEST_ASSERT_TRUE(w.halt);
  g_rows[4].prec = 0;  // dry: no halt
  len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  TEST_ASSERT_TRUE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 0), w));
  TEST_ASSERT_FALSE(w.halt);
  g_rows[4].sym = 82;  // sleet symbol, dry, in range: halt
  len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  TEST_ASSERT_TRUE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 0), w));
  TEST_ASSERT_TRUE(w.halt);
  g_rows[4].sym = 3;
  g_rows[13].temp = 1.0f;  // 13th hour after the current row: outside the 12 h window
  g_rows[13].prec = 1.0f;
  len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  TEST_ASSERT_TRUE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 0), w));
  TEST_ASSERT_FALSE(w.halt);
  g_rows[12].temp = 1.0f;  // exactly the 12th hour: inside
  g_rows[12].prec = 1.0f;
  len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  TEST_ASSERT_TRUE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 0), w));
  TEST_ASSERT_TRUE(w.halt);
}

static void test_fmi_nan_policy(void) {
  base_rows();
  g_rows[0].prec = nanf_();       // current precipitation NaN: counted as 0
  g_rows[2].pop = nanf_();        // skipped in the max
  g_rows[3].prec = nanf_();       // skipped in the sum
  g_rows[4].temp = nanf_();       // skipped in tmin/tmax and never halts
  g_rows[4].prec = 1.0f;
  g_rows[5].pop = 40;
  g_rows[6].prec = 0.5f;
  g_rows[6].temp = 5.0f;          // above the Halt! band
  size_t len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  AppWeather w;
  TEST_ASSERT_TRUE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 0), w));
  TEST_ASSERT_TRUE(fabs(w.precip) < 1e-9);
  TEST_ASSERT_EQUAL_INT(40, w.pop);
  TEST_ASSERT_TRUE(fabs(w.precip12 - 1.5) < 1e-5);
  TEST_ASSERT_FALSE(w.halt);  // the only wet hours have NaN or warm temperatures
  // Missing current-row values fail the summary (no guessing).
  base_rows();
  g_rows[0].sym = -1;
  len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  TEST_ASSERT_FALSE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 0), w));
  base_rows();
  g_rows[0].wind = nanf_();
  len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  TEST_ASSERT_FALSE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 0), w));
  base_rows();
  g_rows[0].feels = nanf_();
  len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  TEST_ASSERT_FALSE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 0), w));
  base_rows();
  g_rows[0].temp = nanf_();
  len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  TEST_ASSERT_FALSE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 0), w));
}

static void test_fmi_rejects_bad_input(void) {
  base_rows();
  size_t len = build(g_rows, 37, t0(), M_SWAP_FIELDS);
  TEST_ASSERT_FALSE(parse_all(len, 256));
  TEST_ASSERT_EQUAL_INT(FMI_ERR_FIELDS, g_p.err);
  len = build(g_rows, 37, t0(), M_DROP_FIELD);
  TEST_ASSERT_FALSE(parse_all(len, 256));
  TEST_ASSERT_EQUAL_INT(FMI_ERR_FIELDS, g_p.err);
  len = build(g_rows, 37, t0(), M_FEWER_TUPLES);
  TEST_ASSERT_FALSE(parse_all(len, 256));
  TEST_ASSERT_EQUAL_INT(FMI_ERR_ROWS, g_p.err);
  len = build(g_rows, 37, t0(), M_STEP_2H);
  TEST_ASSERT_FALSE(parse_all(len, 256));
  TEST_ASSERT_EQUAL_INT(FMI_ERR_ROWS, g_p.err);
  len = build(g_rows, 37, t0(), M_VALUES_FIRST);
  TEST_ASSERT_FALSE(parse_all(len, 256));
  TEST_ASSERT_EQUAL_INT(FMI_ERR_FORMAT, g_p.err);
  len = build(g_rows, 37, t0(), M_NO_CLOSE);
  TEST_ASSERT_FALSE(parse_all(len, 256));
  TEST_ASSERT_EQUAL_INT(FMI_ERR_INCOMPLETE, g_p.err);
  len = build(g_rows, 37, t0(), M_BAD_TOKEN);
  TEST_ASSERT_FALSE(parse_all(len, 256));
  TEST_ASSERT_EQUAL_INT(FMI_ERR_TOKEN, g_p.err);
  len = build(g_rows, 37, t0(), M_LONG_TOKEN);
  TEST_ASSERT_FALSE(parse_all(len, 256));
  TEST_ASSERT_EQUAL_INT(FMI_ERR_TOKEN, g_p.err);
  // Out-of-range values: temperature 99, probability 101, negative wind.
  base_rows();
  g_rows[7].temp = 99.0f;
  len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_FALSE(parse_all(len, 256));
  TEST_ASSERT_EQUAL_INT(FMI_ERR_RANGE, g_p.err);
  base_rows();
  g_rows[7].pop = 101.0f;
  len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_FALSE(parse_all(len, 256));
  base_rows();
  g_rows[7].wind = -1.0f;
  len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_FALSE(parse_all(len, 256));
  // Empty and unrelated bodies.
  fmi_init(g_p);
  TEST_ASSERT_FALSE(fmi_finish(g_p));
  fmi_init(g_p);
  TEST_ASSERT_TRUE(fmi_feed(g_p, "<html><body>503</body></html>", 29));
  TEST_ASSERT_FALSE(fmi_finish(g_p));
}

static void test_fmi_row_bound(void) {
  static TRow many[FMI_MAX_ROWS + 1];
  for (int i = 0; i < FMI_MAX_ROWS + 1; i++) many[i] = {1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 3};
  size_t len = build(many, FMI_MAX_ROWS, t0(), M_NONE);  // 48 rows: allowed
  TEST_ASSERT_TRUE(parse_all(len, 256));
  len = build(many, FMI_MAX_ROWS + 1, t0(), M_NONE);     // 49 rows: refused
  TEST_ASSERT_FALSE(parse_all(len, 256));
  TEST_ASSERT_EQUAL_INT(FMI_ERR_ROWS, g_p.err);
}

static void test_fmi_current_row_selection(void) {
  base_rows();
  size_t len = build(g_rows, 37, t0(), M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  AppWeather w;
  TEST_ASSERT_FALSE(fmi_summarize(g_p, utc(2026, 12, 1, 9, 59), w));  // before the first row
  TEST_ASSERT_TRUE(fmi_summarize(g_p, utc(2026, 12, 1, 10, 0), w));
  // A single-row forecast is stale after 90 minutes.
  len = build(g_rows, 1, t0(), M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  TEST_ASSERT_TRUE(fmi_summarize(g_p, utc(2026, 12, 1, 11, 30), w));
  TEST_ASSERT_FALSE(fmi_summarize(g_p, utc(2026, 12, 1, 11, 31), w));
}

static void test_fmi_local_day_limit(void) {
  // 20:00 local: today's range holds only the rows until local midnight (22:00 UTC).
  base_rows();
  for (int i = 0; i < 37; i++) g_rows[i].temp = (float)i;  // rising 0..36
  const int64_t start = utc(2026, 12, 1, 18, 0);           // 20:00 local
  size_t len = build(g_rows, 37, start, M_NONE);
  TEST_ASSERT_TRUE(parse_all(len, 256));
  AppWeather w;
  TEST_ASSERT_TRUE(fmi_summarize(g_p, start, w));
  TEST_ASSERT_TRUE(fabs(w.tmin - 0.0) < 1e-6);
  TEST_ASSERT_TRUE(fabs(w.tmax - 3.0) < 1e-6);  // rows 0..3 = 20:00..23:00 local
}

// ---------- WeatherSymbol3 ----------
static void test_symbol_mapping(void) {
  struct M {
    int code;
    AppIcon icon;
  };
  static const M map[] = {
      {1, IC_CLEAR},   {2, IC_PARTLY},  {3, IC_CLOUDY},  {21, IC_SHOWERS}, {22, IC_SHOWERS}, {23, IC_SHOWERS},
      {31, IC_RAIN},   {32, IC_RAIN},   {33, IC_RAIN},   {41, IC_SNOW},    {42, IC_SNOW},    {43, IC_SNOW},
      {51, IC_SNOW},   {52, IC_SNOW},   {53, IC_SNOW},   {61, IC_THUNDER}, {62, IC_THUNDER}, {63, IC_THUNDER},
      {64, IC_THUNDER}, {71, IC_SLEET}, {72, IC_SLEET},  {73, IC_SLEET},   {81, IC_SLEET},   {82, IC_SLEET},
      {83, IC_SLEET},  {91, IC_FOG},    {92, IC_FOG}};
  for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) {
    TEST_ASSERT_TRUE(app_symbol_known(map[i].code));
    TEST_ASSERT_EQUAL_INT(map[i].icon, app_symbol_icon(map[i].code));
    TEST_ASSERT_TRUE(strcmp(sv_symbol(map[i].code), sv_symbol(0)) != 0);  // 0 is unknown
  }
  TEST_ASSERT_EQUAL_STRING("Klart", sv_symbol(1));
  TEST_ASSERT_EQUAL_STRING("Dis", sv_symbol(91));
  TEST_ASSERT_EQUAL_STRING("Dimma", sv_symbol(92));
  TEST_ASSERT_EQUAL_STRING("\303\205ska", sv_symbol(63));
  // Unknown codes: cloudy icon and "Okant vader".
  static const int unknown[] = {0, 4, 20, 24, 65, 99, -1, 1000};
  for (size_t i = 0; i < sizeof unknown / sizeof unknown[0]; i++) {
    TEST_ASSERT_FALSE(app_symbol_known(unknown[i]));
    TEST_ASSERT_EQUAL_INT(IC_CLOUDY, app_symbol_icon(unknown[i]));
    TEST_ASSERT_EQUAL_STRING("Ok\303\244nt v\303\244der", sv_symbol(unknown[i]));
  }
}

static void test_halt_hour_rule(void) {
  TEST_ASSERT_TRUE(app_halt_hour(-3.0f, 0.1f, 3));     // lower boundary
  TEST_ASSERT_FALSE(app_halt_hour(-3.1f, 0.1f, 3));
  TEST_ASSERT_TRUE(app_halt_hour(2.0f, 0.1f, 3));      // upper boundary
  TEST_ASSERT_FALSE(app_halt_hour(2.1f, 0.1f, 3));
  TEST_ASSERT_FALSE(app_halt_hour(0.0f, 0.0f, 3));     // dry, no sleet symbol
  TEST_ASSERT_FALSE(app_halt_hour(0.0f, 0.0f, 32));    // rain symbol alone does not count
  for (int c = 71; c <= 73; c++) TEST_ASSERT_TRUE(app_halt_hour(0.0f, 0.0f, c));
  for (int c = 81; c <= 83; c++) TEST_ASSERT_TRUE(app_halt_hour(0.0f, 0.0f, c));
  TEST_ASSERT_FALSE(app_halt_hour(5.0f, 1.0f, 72));    // out of the temperature band
  TEST_ASSERT_FALSE(app_halt_hour(0.0f, nanf_(), 3));  // NaN precipitation, no sleet
  TEST_ASSERT_TRUE(app_halt_hour(0.0f, nanf_(), 72));  // NaN precipitation, sleet symbol
  TEST_ASSERT_FALSE(app_halt_hour(nanf_(), 1.0f, 72)); // NaN temperature never triggers
}

void run_fmi_tests() {
  RUN_TEST(test_fmi_good_and_summary);
  RUN_TEST(test_fmi_chunk_sizes_agree);
  RUN_TEST(test_fmi_halt_from_window);
  RUN_TEST(test_fmi_nan_policy);
  RUN_TEST(test_fmi_rejects_bad_input);
  RUN_TEST(test_fmi_row_bound);
  RUN_TEST(test_fmi_current_row_selection);
  RUN_TEST(test_fmi_local_day_limit);
  RUN_TEST(test_symbol_mapping);
  RUN_TEST(test_halt_hour_rule);
}
