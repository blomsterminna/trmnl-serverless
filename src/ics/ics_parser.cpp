#include "ics/ics_parser.h"

#include <string.h>

#include "ics/ics_time.h"

const char* ics_error_name(IcsError e) {
  switch (e) {
    case ICS_OK: return "OK";
    case ICS_ERR_FREQ: return "FREQ";
    case ICS_ERR_BYDAY: return "BYDAY";
    case ICS_ERR_BYMONTHDAY: return "BYMONTHDAY";
    case ICS_ERR_COUNT: return "COUNT";
    case ICS_ERR_INTERVAL: return "INTERVAL";
    case ICS_ERR_RDATE: return "RDATE";
    case ICS_ERR_RECURRENCE_ID: return "RECURRENCE_ID";
    case ICS_ERR_TZID: return "TZID";
    case ICS_ERR_DURATION: return "DURATION";
    case ICS_ERR_TOO_MANY_EVENTS: return "TOO_MANY_EVENTS";
    case ICS_ERR_TOO_MANY_EXDATES: return "TOO_MANY_EXDATES";
    case ICS_ERR_RRULE_UNSUPPORTED: return "RRULE_UNSUPPORTED";
    case ICS_ERR_MALFORMED: return "MALFORMED";
    case ICS_ERR_RANGE: return "RANGE";
  }
  return "?";
}

static char up(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }

static bool ci_eq(const char* a, const char* b) {
  while (*a && *b) {
    if (up(*a) != up(*b)) return false;
    a++;
    b++;
  }
  return *a == 0 && *b == 0;
}

static bool ci_prefix(const char* s, const char* prefix) {
  while (*prefix) {
    if (up(*s) != up(*prefix)) return false;
    s++;
    prefix++;
  }
  return true;
}

static bool digits(const char* s, int n, int& v) {
  v = 0;
  for (int i = 0; i < n; i++) {
    if (s[i] < '0' || s[i] > '9') return false;
    v = v * 10 + (s[i] - '0');
  }
  return true;
}

// Scan ";"-separated parameters. Fails with ICS_ERR_TZID for any TZID but Europe/Helsinki.
static IcsError scan_params(char* params, bool& tz_helsinki) {
  tz_helsinki = false;
  if (!params) return ICS_OK;
  char* p = params;
  while (*p) {
    char* e = p;
    while (*e && *e != ';') e++;
    const char save = *e;
    *e = 0;
    if (ci_prefix(p, "TZID=")) {
      const char* v = p + 5;
      if (*v == '"') v++;
      if (strncmp(v, "Europe/Helsinki", 15) != 0 || (v[15] != 0 && v[15] != '"')) return ICS_ERR_TZID;
      tz_helsinki = true;
    }
    if (!save) break;
    p = e + 1;
  }
  return ICS_OK;
}

enum TimeKind { KIND_DATE, KIND_LOCAL, KIND_UTC };

// YYYYMMDD | YYYYMMDDTHHMMSS | YYYYMMDDTHHMMSSZ. Result in local minutes since 2000-01-01
// (UTC values converted to Europe/Helsinki; seconds are dropped).
static IcsError parse_time_value(const char* v, int32_t& out, TimeKind& kind) {
  const size_t n = strlen(v);
  int y, mo, d, h = 0, mi = 0, s = 0;
  if (n != 8 && n != 15 && n != 16) return ICS_ERR_MALFORMED;
  if (!digits(v, 4, y) || !digits(v + 4, 2, mo) || !digits(v + 6, 2, d)) return ICS_ERR_MALFORMED;
  if (y < 2000 || y > 2099) return ICS_ERR_RANGE;
  if (!ics_valid_date(y, mo, d)) return ICS_ERR_MALFORMED;
  const int32_t day = ics_days_from_civil(y, mo, d);
  if (n == 8) {
    kind = KIND_DATE;
    out = day * 1440;
    return ICS_OK;
  }
  if (v[8] != 'T' || !digits(v + 9, 2, h) || !digits(v + 11, 2, mi) || !digits(v + 13, 2, s)) return ICS_ERR_MALFORMED;
  if (h > 23 || mi > 59 || s > 60) return ICS_ERR_MALFORMED;
  if (n == 16 && v[15] != 'Z') return ICS_ERR_MALFORMED;
  out = day * 1440 + h * 60 + mi;
  kind = (n == 16) ? KIND_UTC : KIND_LOCAL;
  if (kind == KIND_UTC) out = ics_utc_to_local_min(out);
  return ICS_OK;
}

void IcsParser::begin(IcsMode mode) {
  mode_ = mode;
  window_ = false;
  win_from_ = win_to_ = 0;
  skipped_ = outside_ = 0;
  err_ = ICS_OK;
  ended_ = false;
  overflow_ = false;
  len_ = 0;
  memset(line_, 0, sizeof(line_));
  in_event_ = false;
  nested_ = 0;
  n_events_ = 0;
  n_exdates_ = 0;
  reset_event();
}

void IcsParser::set_window(IcsDate from, IcsDate to) {
  window_ = true;
  win_from_ = ics_days_from_civil(from.y, from.m, from.d);
  win_to_ = ics_days_from_civil(to.y, to.m, to.d);
}

// Strict mode: the error. Lenient mode: mark the event as skipped and carry on.
IcsError IcsParser::unsupported(IcsError strict_error) {
  if (mode_ == ICS_LENIENT) {
    cur_skip_ = true;
    return ICS_OK;
  }
  return strict_error;
}

void IcsParser::reset_event() {
  cur_skip_ = false;
  byday_ = -1;
  have_start_ = have_end_ = have_rrule_ = have_until_ = saw_freq_ = false;
  cur_end_ = 0;
  cur_end_all_day_ = false;
  memset(&cur_, 0, sizeof(cur_));
  cur_.until_min = INT32_MAX;
  cur_.ex_off = (uint16_t)n_exdates_;
}

IcsError IcsParser::feed(const char* s, size_t n) {
  for (size_t i = 0; i < n && err_ == ICS_OK; i++) {
    const char c = s[i];
    if (c == '\r') continue;
    if (ended_) {
      ended_ = false;
      if (c == ' ' || c == '\t') continue;  // RFC 5545 folding: drop the break and the one whitespace
      flush();
      if (err_ != ICS_OK) break;
    }
    if (c == '\n') {
      ended_ = true;
      continue;
    }
    if (len_ < ICS_LINE_MAX - 1) {
      line_[len_++] = c;
    } else {
      overflow_ = true;
    }
  }
  return err_;
}

IcsError IcsParser::finish() {
  if (err_ != ICS_OK) return err_;
  ended_ = false;
  flush();
  if (err_ == ICS_OK && in_event_) err_ = ICS_ERR_MALFORMED;
  return err_;
}

void IcsParser::flush() {
  if (len_ > 0 || overflow_) {
    const IcsError e = process_line();
    if (err_ == ICS_OK) err_ = e;
  }
  memset(line_, 0, len_ + 1 < sizeof(line_) ? len_ + 1 : sizeof(line_));  // wipe content
  len_ = 0;
  overflow_ = false;
}

static bool tracked_name(const char* n) {
  return ci_eq(n, "DTSTART") || ci_eq(n, "DTEND") || ci_eq(n, "SUMMARY") || ci_eq(n, "RRULE") ||
         ci_eq(n, "EXDATE") || ci_eq(n, "RDATE") || ci_eq(n, "RECURRENCE-ID") || ci_eq(n, "DURATION");
}

IcsError IcsParser::process_line() {
  line_[len_] = 0;
  char* q = line_;
  while (*q && *q != ';' && *q != ':') q++;
  if (*q == 0) return ICS_OK;  // no value separator: nothing we keep
  char* params = nullptr;
  char* value;
  if (*q == ';') {
    params = q + 1;
    char* colon = strchr(params, ':');
    if (!colon) return ICS_OK;
    *colon = 0;
    value = colon + 1;
  } else {
    value = q + 1;
  }
  *q = 0;
  const char* name = line_;

  if (overflow_ && !ci_eq(name, "SUMMARY")) {
    // An over-long line is fine if we do not keep that property.
    return tracked_name(name) ? ICS_ERR_MALFORMED : ICS_OK;
  }
  return handle_property(name, params, value);
}

IcsError IcsParser::handle_property(const char* name, char* params, char* value) {
  if (ci_eq(name, "BEGIN")) {
    if (ci_eq(value, "VEVENT")) {
      if (in_event_) return ICS_ERR_MALFORMED;
      in_event_ = true;
      nested_ = 0;
      reset_event();
    } else if (in_event_) {
      nested_++;
    }
    return ICS_OK;
  }
  if (ci_eq(name, "END")) {
    if (!in_event_) return ICS_OK;
    if (nested_ > 0) {
      nested_--;
      return ICS_OK;
    }
    if (ci_eq(value, "VEVENT")) {
      in_event_ = false;
      return finalize_event();
    }
    return ICS_OK;
  }
  if (!in_event_ || nested_ > 0) return ICS_OK;
  if (cur_skip_) return ICS_OK;  // lenient: an unsupported event is ignored up to its END:VEVENT

  if (ci_eq(name, "RDATE")) return unsupported(ICS_ERR_RDATE);
  if (ci_eq(name, "RECURRENCE-ID")) return unsupported(ICS_ERR_RECURRENCE_ID);
  if (ci_eq(name, "DURATION")) return unsupported(ICS_ERR_DURATION);
  if (mode_ == ICS_LENIENT && ci_eq(name, "STATUS")) {
    if (ci_eq(value, "CANCELLED")) cur_skip_ = true;
    return ICS_OK;
  }

  if (ci_eq(name, "DTSTART") || ci_eq(name, "DTEND")) {
    bool tz;
    IcsError e = scan_params(params, tz);
    if (e != ICS_OK) return unsupported(e);
    int32_t m;
    TimeKind kind;
    e = parse_time_value(value, m, kind);
    if (e != ICS_OK) return e == ICS_ERR_RANGE ? unsupported(e) : e;
    // UTC (Z) values were already converted to Helsinki local time; floating without TZID is rejected.
    if (kind == KIND_LOCAL && !tz) return unsupported(ICS_ERR_MALFORMED);
    const bool all_day = (kind == KIND_DATE);
    if (ci_eq(name, "DTSTART")) {
      cur_.start_min = m;
      cur_.all_day = all_day;
      have_start_ = true;
    } else {
      cur_end_ = m;
      cur_end_all_day_ = all_day;
      have_end_ = true;
    }
    return ICS_OK;
  }
  if (ci_eq(name, "SUMMARY")) {
    // Unescape (\, \; \\ \n) into a temporary, then truncate on a UTF-8 boundary.
    char tmp[ICS_LINE_MAX];
    size_t n = 0;
    for (const char* s = value; *s && n < sizeof(tmp) - 1; s++) {
      if (*s == '\\' && s[1]) {
        s++;
        tmp[n++] = (*s == 'n' || *s == 'N') ? ' ' : *s;
      } else {
        tmp[n++] = *s;
      }
    }
    tmp[n] = 0;
    size_t cut = n;
    if (cut > ICS_TITLE_MAX) {
      cut = ICS_TITLE_MAX;
      while (cut > 0 && (((unsigned char)tmp[cut]) & 0xC0) == 0x80) cut--;
    }
    memcpy(cur_.title, tmp, cut);
    cur_.title[cut] = 0;
    memset(tmp, 0, sizeof(tmp));
    return ICS_OK;
  }
  if (ci_eq(name, "RRULE")) return parse_rrule(value);
  if (ci_eq(name, "EXDATE")) return add_exdates(params, value);
  return ICS_OK;  // every other property is discarded unread
}

IcsError IcsParser::parse_rrule(char* value) {
  have_rrule_ = true;
  char* p = value;
  while (*p) {
    char* e = p;
    while (*e && *e != ';') e++;
    const char save = *e;
    *e = 0;
    char* eq = strchr(p, '=');
    if (!eq) return ICS_ERR_MALFORMED;
    *eq = 0;
    const char* key = p;
    const char* val = eq + 1;
    if (ci_eq(key, "FREQ")) {
      if (!ci_eq(val, "WEEKLY")) return unsupported(ICS_ERR_FREQ);
      saw_freq_ = true;
    } else if (ci_eq(key, "BYDAY")) {
      // Lenient: exactly one weekday code (checked against DTSTART when the event ends).
      static const char* const kDays[7] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
      int wd = -1;
      for (int i = 0; i < 7; i++)
        if (ci_eq(val, kDays[i])) wd = i;
      if (mode_ != ICS_LENIENT || wd < 0) return unsupported(ICS_ERR_BYDAY);
      byday_ = (int8_t)wd;
    } else if (ci_eq(key, "BYMONTHDAY")) {
      return unsupported(ICS_ERR_BYMONTHDAY);
    } else if (ci_eq(key, "COUNT")) {
      return unsupported(ICS_ERR_COUNT);
    } else if (ci_eq(key, "INTERVAL")) {
      if (!(val[0] == '1' && val[1] == 0)) return unsupported(ICS_ERR_INTERVAL);
    } else if (ci_eq(key, "UNTIL")) {
      int32_t m;
      TimeKind kind;
      IcsError r = parse_time_value(val, m, kind);
      if (r == ICS_ERR_RANGE) return unsupported(r);
      if (r != ICS_OK) return ICS_ERR_MALFORMED;
      cur_.until_min = (kind == KIND_DATE) ? m + 1439 : m;  // date: whole day included
      have_until_ = true;
    } else {
      return unsupported(ICS_ERR_RRULE_UNSUPPORTED);
    }
    if (cur_skip_) return ICS_OK;
    if (!save) break;
    p = e + 1;
  }
  if (cur_skip_) return ICS_OK;
  if (!saw_freq_) return ICS_ERR_MALFORMED;
  if (!have_until_) {
    if (mode_ == ICS_LENIENT && window_) return ICS_OK;  // unbounded weekly: expansion is bounded by expand()
    return unsupported(ICS_ERR_RRULE_UNSUPPORTED);
  }
  return ICS_OK;
}

IcsError IcsParser::add_exdates(char* params, char* value) {
  bool tz;
  IcsError e = scan_params(params, tz);
  if (e != ICS_OK) return unsupported(e);
  char* p = value;
  while (*p) {
    char* c = p;
    while (*c && *c != ',') c++;
    const char save = *c;
    *c = 0;
    int32_t m;
    TimeKind kind;
    e = parse_time_value(p, m, kind);
    if (e != ICS_OK) return e == ICS_ERR_RANGE ? unsupported(e) : e;
    if (cur_skip_) return ICS_OK;
    if (n_exdates_ >= ICS_MAX_EXDATES) return ICS_ERR_TOO_MANY_EXDATES;
    exdates_[n_exdates_++] = (kind == KIND_DATE) ? -(ics_fdiv(m, 1440) + 1) : m;
    if (!save) break;
    p = c + 1;
  }
  return ICS_OK;
}

IcsError IcsParser::finalize_event() {
  if (cur_skip_) {  // lenient: drop the unsupported event and its exdates
    n_exdates_ = cur_.ex_off;
    skipped_++;
    return ICS_OK;
  }
  if (!have_start_) return ICS_ERR_MALFORMED;
  if (have_end_) {
    if (cur_end_all_day_ != cur_.all_day) return ICS_ERR_MALFORMED;
    cur_.end_min = cur_end_;
  } else {
    cur_.end_min = cur_.start_min;  // missing DTEND: zero length
  }
  const int32_t s_day = ics_fdiv(cur_.start_min, 1440);
  if (byday_ >= 0 && ics_weekday(s_day) != byday_) {  // BYDAY must name the DTSTART weekday
    n_exdates_ = cur_.ex_off;
    skipped_++;
    return ICS_OK;
  }
  if (window_) {
    const int32_t last_min = cur_.end_min > cur_.start_min ? cur_.end_min - 1 : cur_.start_min;
    const int32_t last_day = ics_fdiv(last_min, 1440);
    const bool before = have_rrule_ ? (cur_.until_min < win_from_ * 1440) : (last_day < win_from_);
    if (before || s_day > win_to_) {
      n_exdates_ = cur_.ex_off;
      outside_++;
      return ICS_OK;
    }
  }
  if (n_events_ >= ICS_MAX_EVENTS) return ICS_ERR_TOO_MANY_EVENTS;
  cur_.weekly = have_rrule_;
  cur_.ex_cnt = (uint16_t)(n_exdates_ - cur_.ex_off);
  events_[n_events_++] = cur_;
  return ICS_OK;
}
