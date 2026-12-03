#include "app/app_news.h"
#include <stdio.h>
#include <string.h>

void app_news_clear(NewsList& l) { memset(&l, 0, sizeof l); }

const char* app_news_prefix(NewsSrc src) {
  switch (src) {
    case NS_YLE: return "Yle:";
    case NS_HS: return "HS:";
    case NS_NYT: return "NYT:";
  }
  return "";
}

bool app_news_add(NewsList& l, NewsSrc src, const char* title) {
  if (l.n >= NEWS_MAX || title == nullptr || title[0] == '\0') return false;
  NewsItem& it = l.it[l.n++];
  it.src = (unsigned char)src;
  snprintf(it.text, sizeof it.text, "%s", title);
  return true;
}

void app_news_layout(const NewsList& l, int y0, int y_limit, int step, int gap, int cell, int w, AppWidthFn fn, void* ctx,
                     NewsLayout& out) {
  memset(&out, 0, sizeof out);
  int y = y0;
  static char lines[2][APP_WRAP_LINE_MAX];
  for (int i = 0; i < l.n; i++) {
    char full[RSS_TITLE_MAX + 8];
    snprintf(full, sizeof full, "%s %s", app_news_prefix((NewsSrc)l.it[i].src), l.it[i].text);
    const int n = app_wrap(full, w, fn, ctx, lines, 2);  // two lines at most; the last ends in "..." if cut
    if (n <= 0 || out.n_lines + n > NEWS_MAX_LINES || y + (n - 1) * step + cell > y_limit) {
      out.skipped++;  // does not fit whole: skipped, a later headline may fill the gap
      continue;
    }
    for (int k = 0; k < n; k++) {
      out.line[out.n_lines].y = y + k * step;
      snprintf(out.line[out.n_lines].text, APP_WRAP_LINE_MAX, "%s", lines[k]);
      out.n_lines++;
    }
    out.shown++;
    y += n * step + gap;
  }
}
