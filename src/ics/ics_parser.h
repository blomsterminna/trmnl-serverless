// SPEC-0001 streaming ICS parser (subset). See docs/specs/0001-ics-parser.md.
//
// The object is about 40 KB (200 events + 1024 exdates + line buffer):
// keep it global/static or heap-allocated, never on a task stack.
//
// Error codes: first error is sticky; feed() after an error is a no-op.
// DURATION is rejected with ICS_ERR_DURATION (documented choice).
// Privacy: only DTSTART, DTEND, SUMMARY and recurrence data are kept; the line
// buffer is wiped after every line; nothing is ever logged.
#pragma once
#include "ics/ics_types.h"

struct IcsEvent {
  int32_t start_min;  // local minutes since 2000-01-01 00:00 (all-day: midnight)
  int32_t end_min;    // all-day: exclusive midnight; if <= start_min the event covers its start date only
  int32_t until_min;  // weekly only: last allowed start, local minutes (inclusive)
  uint16_t ex_off;    // index into the shared exdate pool
  uint16_t ex_cnt;
  bool all_day;
  bool weekly;
  char title[ICS_TITLE_MAX + 1];
};

// ICS_STRICT (default, SPEC-0001): every unsupported construct is a sticky error.
// ICS_LENIENT (SPEC-0006, family feed only): an unsupported event is skipped and counted, parsing goes on.
// Skipped: FREQ other than WEEKLY, BYDAY other than one day equal to the DTSTART weekday, COUNT,
// INTERVAL other than 1, BYMONTHDAY, other RRULE parts, RDATE, RECURRENCE-ID, DURATION, any TZID other
// than Europe/Helsinki, floating times, STATUS:CANCELLED, years outside 2000..2099, and a weekly rule
// without UNTIL unless a window is set. Malformed data, a line over the limit, an open VEVENT,
// exdate overflow and too many events stay fatal.
enum IcsMode : uint8_t { ICS_STRICT = 0, ICS_LENIENT = 1 };

class IcsParser {
 public:
  IcsParser() { begin(); }
  void begin(IcsMode mode = ICS_STRICT);
  // Optional (call after begin): events that cannot occur on local dates from..to are dropped while
  // reading and counted by outside(). In lenient mode it also allows weekly rules without UNTIL
  // (expansion is bounded by the dates passed to expand()).
  void set_window(IcsDate from, IcsDate to);
  size_t skipped() const { return skipped_; }  // unsupported events (lenient mode)
  size_t outside() const { return outside_; }  // events dropped by the window
  IcsError feed(const char* chunk, size_t len);  // any chunk size, incl. 1 byte
  IcsError finish();
  IcsError error() const { return err_; }
  size_t event_count() const { return n_events_; }
  const IcsEvent& event(size_t i) const { return events_[i]; }

  // Occurrences on local dates from..to inclusive, sorted by date then start.
  // Weekly (recurring) occurrences on a holiday date are hidden; one-off events are not.
  // Returns the number written (at most cap). Returns 0 if the parser is in error.
  int expand(IcsDate from, IcsDate to, const IcsDate* holidays, size_t n_holidays,
             IcsOccurrence* out, size_t cap) const;

 private:
  void flush();
  IcsError process_line();
  IcsError handle_property(const char* name, char* params, char* value);
  IcsError parse_rrule(char* value);
  IcsError add_exdates(char* params, char* value);
  IcsError finalize_event();
  void reset_event();

  IcsMode mode_;
  bool cur_skip_;     // the current VEVENT is unsupported (lenient): ignored until END:VEVENT
  int8_t byday_;      // single BYDAY weekday (0 = Sunday) of the current event, or -1
  bool window_;
  int32_t win_from_, win_to_;  // day numbers
  size_t skipped_, outside_;
  IcsError unsupported(IcsError strict_error);

  IcsError err_;
  bool ended_;     // a line break was seen, the pending line is complete unless folded
  bool overflow_;  // pending line exceeded ICS_LINE_MAX
  size_t len_;
  char line_[ICS_LINE_MAX];

  bool in_event_;
  int nested_;  // depth of nested components (e.g. VALARM) inside the VEVENT
  bool have_start_, have_end_, have_rrule_, have_until_, saw_freq_;
  IcsEvent cur_;
  int32_t cur_end_;
  bool cur_end_all_day_;

  size_t n_events_;
  size_t n_exdates_;
  IcsEvent events_[ICS_MAX_EVENTS];
  // Exdates: >= 0 is a local start in minutes; < 0 is a date-only value, -(day+1).
  int32_t exdates_[ICS_MAX_EXDATES];
};
