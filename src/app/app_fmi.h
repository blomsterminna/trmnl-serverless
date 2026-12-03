// SPEC-0005 / ADR-0006: bounded streaming reader for the FMI multipointcoverage response (pure logic).
// Fixed memory, no allocation, no recursion. Bytes are fed in any chunk size.
// It reads the position list (lat lon epoch per row), the value tuple list (6 values per row in the
// requested order) and verifies the swe:field names. Any malformed value fails the whole parse.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "app/app_weather.h"

const int FMI_MAX_ROWS = 48;
const size_t FMI_MAX_BYTES = 24576;  // callers stop reading beyond this

enum FmiErr {
  FMI_OK = 0,
  FMI_ERR_FORMAT,      // unexpected structure or order
  FMI_ERR_TOKEN,       // a number is malformed or too long
  FMI_ERR_RANGE,       // a value is outside its plausible range
  FMI_ERR_ROWS,        // too many rows, a non-hourly step or a row count mismatch
  FMI_ERR_FIELDS,      // swe:field names differ from the requested order
  FMI_ERR_INCOMPLETE,  // the body ended before both lists and all fields were seen
  FMI_ERR_TIME         // no usable current row
};

struct FmiRow {
  int64_t t;  // epoch seconds UTC
  float temp, feels, wind, pop, prec;  // NaN = missing
  int16_t sym;                         // WeatherSymbol3, -1 = missing
};

struct FmiParser {
  FmiRow rows[FMI_MAX_ROWS];
  int nrows;
  FmiErr err;
  // internal state
  int pos_idx, tup_idx, fields;
  uint8_t mode;  // 0 none, 1 positions, 2 tuples
  bool in_tag, tag_trunc, pos_done, tup_done;
  int tag_len, tok_len;
  char tag[160];
  char tok[16];
};

void fmi_init(FmiParser& p);
bool fmi_feed(FmiParser& p, const char* data, size_t n);  // false once the parse has failed
bool fmi_finish(FmiParser& p);                            // true when complete and consistent

// Builds the summary used by the screen. now_epoch is UTC seconds (valid NTP clock).
bool fmi_summarize(const FmiParser& p, int64_t now_epoch, AppWeather& out);
