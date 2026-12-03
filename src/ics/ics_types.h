// SPEC-0001 ICS parser: public types, limits and error codes.
// No exceptions, no RTTI, no heap.
#pragma once
#include <stddef.h>
#include <stdint.h>

enum IcsError : uint8_t {
  ICS_OK = 0,
  ICS_ERR_FREQ,              // FREQ other than WEEKLY
  ICS_ERR_BYDAY,
  ICS_ERR_BYMONTHDAY,
  ICS_ERR_COUNT,
  ICS_ERR_INTERVAL,          // INTERVAL other than 1
  ICS_ERR_RDATE,
  ICS_ERR_RECURRENCE_ID,
  ICS_ERR_TZID,              // TZID other than Europe/Helsinki
  ICS_ERR_DURATION,          // DURATION property (not supported)
  ICS_ERR_TOO_MANY_EVENTS,   // more than ICS_MAX_EVENTS VEVENTs
  ICS_ERR_TOO_MANY_EXDATES,  // more than ICS_MAX_EXDATES EXDATE values in total
  ICS_ERR_RRULE_UNSUPPORTED, // any other RRULE part, or a recurring event without UNTIL
  ICS_ERR_MALFORMED,         // bad value, bad UNTIL form, over-long tracked line, open VEVENT
  ICS_ERR_RANGE              // year outside 2000..2099
};

const size_t ICS_MAX_EVENTS = 200;
const size_t ICS_MAX_EXDATES = 1024;
const size_t ICS_TITLE_MAX = 48;   // bytes, UTF-8 safe truncation
const size_t ICS_LINE_MAX = 256;   // one unfolded logical line buffer

struct IcsDate {
  int16_t y;
  uint8_t m;
  uint8_t d;
};

// One occurrence of an event on one local date. For events spanning several
// dates there is one occurrence per date: start_min is 0 on continuation days,
// end_min is 1440 on all days except the last. All-day: all_day=true, minutes 0.
struct IcsOccurrence {
  IcsDate date;
  int16_t start_min;  // minutes after local midnight
  int16_t end_min;
  bool all_day;
  char title[ICS_TITLE_MAX + 1];
};

const char* ics_error_name(IcsError e);
