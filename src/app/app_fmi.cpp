#include "app/app_fmi.h"
#include <string.h>
#include "app/app_time.h"

namespace {

const char* const kFields[6] = {"Temperature", "FeelsLike", "WindSpeedMS", "PoP", "WeatherSymbol3", "Precipitation1h"};

inline bool isnan_(float x) { return x != x; }
inline float nan_() { return __builtin_nanf(""); }

bool fail(FmiParser& p, FmiErr e) {
  if (p.err == FMI_OK) p.err = e;
  return false;
}

// Decimal -?digits(.digits)? or NaN; no exponent, no sign other than '-'.
bool parse_tok(const char* s, int n, double& v, bool& is_nan) {
  is_nan = false;
  if (n == 3 && (s[0] == 'N' || s[0] == 'n') && (s[1] == 'a' || s[1] == 'A') && (s[2] == 'N' || s[2] == 'n')) {
    is_nan = true;
    v = 0;
    return true;
  }
  int i = 0;
  bool neg = false;
  if (i < n && s[i] == '-') {
    neg = true;
    i++;
  }
  double acc = 0;
  int digits = 0;
  while (i < n && s[i] >= '0' && s[i] <= '9') {
    acc = acc * 10 + (s[i] - '0');
    i++;
    digits++;
  }
  if (digits == 0) return false;
  if (i < n && s[i] == '.') {
    i++;
    double sc = 0.1;
    int frac = 0;
    while (i < n && s[i] >= '0' && s[i] <= '9') {
      acc += (s[i] - '0') * sc;
      sc /= 10;
      i++;
      frac++;
    }
    if (frac == 0) return false;
  }
  if (i != n) return false;
  v = neg ? -acc : acc;
  return true;
}

bool in_range(double v, double lo, double hi) { return v >= lo && v <= hi; }

void on_token(FmiParser& p) {
  if (p.tok_len == 0) return;
  double v;
  bool nan;
  if (!parse_tok(p.tok, p.tok_len, v, nan)) {
    fail(p, FMI_ERR_TOKEN);
    return;
  }
  p.tok_len = 0;
  if (p.mode == 1) {
    const int col = p.pos_idx % 3, row = p.pos_idx / 3;
    if (col == 2) {  // epoch
      if (nan || v < 0 || v != (double)(int64_t)v) {
        fail(p, FMI_ERR_TOKEN);
        return;
      }
      if (row >= FMI_MAX_ROWS) {
        fail(p, FMI_ERR_ROWS);
        return;
      }
      const int64_t t = (int64_t)v;
      if (row > 0 && t - p.rows[row - 1].t != 3600) {
        fail(p, FMI_ERR_ROWS);
        return;
      }
      p.rows[row].t = t;
      p.rows[row].temp = p.rows[row].feels = p.rows[row].wind = p.rows[row].pop = p.rows[row].prec = nan_();
      p.rows[row].sym = -1;
      p.nrows = row + 1;
    } else if (nan) {
      fail(p, FMI_ERR_TOKEN);
      return;
    }
    p.pos_idx++;
  } else if (p.mode == 2) {
    const int col = p.tup_idx % 6, row = p.tup_idx / 6;
    if (row >= p.nrows) {
      fail(p, FMI_ERR_ROWS);
      return;
    }
    FmiRow& r = p.rows[row];
    if (!nan) {
      static const double lo[6] = {-80, -100, 0, 0, 0, 0}, hi[6] = {60, 70, 120, 100, 200, 500};
      if (!in_range(v, lo[col], hi[col])) {
        fail(p, FMI_ERR_RANGE);
        return;
      }
    }
    const float f = nan ? nan_() : (float)v;
    switch (col) {
      case 0: r.temp = f; break;
      case 1: r.feels = f; break;
      case 2: r.wind = f; break;
      case 3: r.pop = f; break;
      case 4:
        if (!nan && v != (double)(int)v) {
          fail(p, FMI_ERR_TOKEN);
          return;
        }
        r.sym = nan ? (int16_t)-1 : (int16_t)v;
        break;
      default: r.prec = f; break;
    }
    p.tup_idx++;
  }
}

// Handles one complete tag (text between '<' and '>'): tag name decides the mode.
void on_tag(FmiParser& p) {
  const char* t = p.tag;
  int n = p.tag_len;
  if (n == 0) return;
  const bool closing = t[0] == '/';
  if (closing) {
    t++;
    n--;
  }
  if (n > 0 && (t[0] == '?' || t[0] == '!')) return;
  int w = 0;  // word length: up to space, '/' or end
  while (w < n && t[w] != ' ' && t[w] != '/' && t[w] != '\t' && t[w] != '\n' && t[w] != '\r') w++;
  int ls = 0;  // local name start (after the last ':')
  for (int i = 0; i < w; i++) {
    if (t[i] == ':') ls = i + 1;
  }
  const char* local = t + ls;
  const int ll = w - ls;
  if (ll == 9 && memcmp(local, "positions", 9) == 0) {
    if (closing) {
      if (p.mode == 1) {
        p.mode = 0;
        p.pos_done = true;
      }
    } else {
      p.mode = 1;
    }
  } else if (ll == 26 && memcmp(local, "doubleOrNilReasonTupleList", 26) == 0) {
    if (closing) {
      if (p.mode == 2) {
        p.mode = 0;
        p.tup_done = true;
      }
    } else if (!p.pos_done) {
      fail(p, FMI_ERR_FORMAT);  // values before positions
    } else {
      p.mode = 2;
    }
  } else if (!closing && ll == 5 && memcmp(local, "field", 5) == 0) {
    const char* key = "name=\"";
    int at = -1;
    for (int i = w; i + 6 <= n; i++) {
      if (memcmp(t + i, key, 6) == 0) {
        at = i + 6;
        break;
      }
    }
    if (at < 0 || p.fields >= 6) {
      fail(p, FMI_ERR_FIELDS);
      return;
    }
    const char* want = kFields[p.fields];
    const int wl = (int)strlen(want);
    if (at + wl + 1 > n || memcmp(t + at, want, (size_t)wl) != 0 || t[at + wl] != '"') {
      fail(p, FMI_ERR_FIELDS);
      return;
    }
    p.fields++;
  }
}

void feed_byte(FmiParser& p, char c) {
  if (p.in_tag) {
    if (c == '>') {
      p.in_tag = false;
      on_tag(p);
    } else if (p.tag_len < (int)sizeof p.tag) {
      p.tag[p.tag_len++] = c;
    } else {
      p.tag_trunc = true;
    }
    return;
  }
  if (c == '<') {
    if (p.mode != 0) on_token(p);
    p.in_tag = true;
    p.tag_trunc = false;
    p.tag_len = 0;
    return;
  }
  if (p.mode == 0) return;
  if (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
    on_token(p);
    return;
  }
  if (p.tok_len >= (int)sizeof p.tok - 1) {
    fail(p, FMI_ERR_TOKEN);
    return;
  }
  p.tok[p.tok_len++] = c;
}

}  // namespace

void fmi_init(FmiParser& p) {
  memset(&p, 0, sizeof p);
  p.err = FMI_OK;
}

bool fmi_feed(FmiParser& p, const char* data, size_t n) {
  for (size_t i = 0; i < n && p.err == FMI_OK; i++) feed_byte(p, data[i]);
  return p.err == FMI_OK;
}

bool fmi_finish(FmiParser& p) {
  if (p.err != FMI_OK) return false;
  if (!p.pos_done || !p.tup_done || p.nrows < 1) return fail(p, FMI_ERR_INCOMPLETE);
  if (p.fields != 6) return fail(p, FMI_ERR_FIELDS);
  if (p.pos_idx != 3 * p.nrows || p.tup_idx != 6 * p.nrows) return fail(p, FMI_ERR_ROWS);
  return true;
}

bool fmi_summarize(const FmiParser& p, int64_t now, AppWeather& out) {
  if (p.err != FMI_OK || p.nrows < 1) return false;
  int cur = -1;
  for (int i = 0; i < p.nrows; i++) {
    if (p.rows[i].t <= now) cur = i;
  }
  if (cur < 0 || now - p.rows[cur].t > 5400) return false;
  const FmiRow& c = p.rows[cur];
  if (isnan_(c.temp) || isnan_(c.feels) || isnan_(c.wind) || c.sym < 0) return false;

  AppWeather w;
  w.temp = c.temp;
  w.feels = c.feels;
  w.wind = c.wind;
  w.precip = isnan_(c.prec) ? 0.0 : c.prec;
  w.symbol = c.sym;

  const AppLocal today = app_local_from_epoch(now);
  double tmin = c.temp, tmax = c.temp;
  for (int i = cur + 1; i < p.nrows; i++) {
    const AppLocal l = app_local_from_epoch(p.rows[i].t);
    if (l.y != today.y || l.m != today.m || l.d != today.d) break;
    if (isnan_(p.rows[i].temp)) continue;
    if (p.rows[i].temp < tmin) tmin = p.rows[i].temp;
    if (p.rows[i].temp > tmax) tmax = p.rows[i].temp;
  }
  w.tmin = tmin;
  w.tmax = tmax;

  double pop = 0, sum = 0;
  bool halt = false;
  for (int i = cur + 1; i <= cur + 12 && i < p.nrows; i++) {
    const FmiRow& r = p.rows[i];
    if (!isnan_(r.pop) && r.pop > pop) pop = r.pop;
    if (!isnan_(r.prec)) sum += r.prec;
    if (app_halt_hour(r.temp, r.prec, r.sym)) halt = true;
  }
  w.pop = (int)(pop + 0.5);
  w.precip12 = sum;
  w.halt = halt;
  out = w;
  return true;
}
