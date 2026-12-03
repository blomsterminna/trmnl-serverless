#include "app/app_wrap.h"
#include <string.h>

namespace {

size_t cp_len(unsigned char c) {
  if (c < 0x80) return 1;
  if ((c & 0xE0) == 0xC0) return 2;
  if ((c & 0xF0) == 0xE0) return 3;
  if ((c & 0xF8) == 0xF0) return 4;
  return 1;
}

struct Wrapper {
  const char* p;
  int max_w;
  AppWidthFn width;
  void* ctx;
  char (*lines)[APP_WRAP_LINE_MAX];
  int max_lines;
  int n;
  char cur[APP_WRAP_LINE_MAX];
  size_t len;
  bool truncated;

  bool fits(const char* s, size_t l) const { return l < (size_t)APP_WRAP_LINE_MAX && width(s, l, ctx) <= max_w; }

  // Commits the current line; false when no room is left (text is truncated then).
  bool commit() {
    if (n >= max_lines) {
      truncated = true;
      return false;
    }
    memcpy(lines[n], cur, len);
    lines[n][len] = '\0';
    n++;
    len = 0;
    return true;
  }
};

}  // namespace

int app_wrap(const char* text, int max_w, AppWidthFn width, void* ctx, char (*lines)[APP_WRAP_LINE_MAX],
             int max_lines) {
  if (text == nullptr || max_lines <= 0) return 0;
  Wrapper w = {text, max_w, width, ctx, lines, max_lines, 0, {0}, 0, false};
  while (!w.truncated) {
    while (*w.p == ' ') w.p++;
    if (*w.p == '\0') break;
    size_t wl = 0;
    while (w.p[wl] != '\0' && w.p[wl] != ' ') wl++;
    // Try the whole word on the current line.
    char cand[APP_WRAP_LINE_MAX];
    size_t cl = 0;
    if (w.len > 0) {
      memcpy(cand, w.cur, w.len);
      cl = w.len;
      cand[cl++] = ' ';
    }
    if (cl + wl < (size_t)APP_WRAP_LINE_MAX) {
      memcpy(cand + cl, w.p, wl);
      if (w.fits(cand, cl + wl)) {
        memcpy(w.cur, cand, cl + wl);
        w.len = cl + wl;
        w.p += wl;
        continue;
      }
    }
    if (w.len > 0) {  // start a new line and retry the same word
      if (!w.commit()) break;
      continue;
    }
    // Word alone is too wide: take as many code points as fit (at least one).
    size_t take = 0;
    while (take < wl) {
      size_t step = cp_len((unsigned char)w.p[take]);
      if (take + step > wl) step = wl - take;
      if (take > 0 && !w.fits(w.p, take + step)) break;
      take += step;
    }
    memcpy(w.cur, w.p, take);
    w.len = take;
    w.p += take;
    if (*w.p != '\0' && *w.p != ' ') {
      if (!w.commit()) break;
    }
  }
  if (!w.truncated && w.len > 0) w.commit();
  if (w.truncated && w.n > 0) {  // ellipsise the last committed line
    char* last = lines[w.n - 1];
    size_t l = strlen(last);
    for (;;) {
      char t[APP_WRAP_LINE_MAX + 4];
      if (l + 3 < sizeof t) {
        memcpy(t, last, l);
        memcpy(t + l, "...", 4);
        if (l + 3 < (size_t)APP_WRAP_LINE_MAX && width(t, l + 3, ctx) <= max_w) {
          memcpy(last, t, l + 4);
          break;
        }
      }
      if (l == 0) break;
      do {
        l--;
      } while (l > 0 && ((unsigned char)last[l] & 0xC0) == 0x80);  // drop a whole code point
      last[l] = '\0';
    }
  }
  return w.n;
}

void app_fit_line(char* s, size_t cap, int max_w, AppWidthFn width, void* ctx) {
  if (cap < 4) return;
  size_t n = strlen(s);
  if (width(s, n, ctx) <= max_w) return;
  char t[APP_WRAP_LINE_MAX + 4];
  while (n > 0) {
    n--;
    while (n > 0 && (((unsigned char)s[n]) & 0xC0) == 0x80) n--;  // back to the start of a code point
    if (n + 4 > sizeof t || n + 4 > cap) continue;
    memcpy(t, s, n);
    memcpy(t + n, "...", 4);
    if (width(t, n + 3, ctx) <= max_w) {
      memcpy(s, t, n + 4);
      return;
    }
  }
  memcpy(s, "...", 4);
}
