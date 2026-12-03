// SPEC-0008 phase 1: news headlines on the right (pure logic, host-tested).
// Order Yle, Yle, HS, NYT. A headline is shown only if it fits whole in at most two lines (cut with "..." only when
// the text itself needs more than two lines); a headline that does not fit is skipped, and a later one may fill the gap.
#pragma once
#include <stddef.h>
#include "app/app_rss.h"
#include "app/app_wrap.h"

enum NewsSrc : unsigned char { NS_YLE, NS_HS, NS_NYT };
const int NEWS_MAX = 4;  // Yle 2, HS 1, NYT 1
const int NEWS_MAX_LINES = 8;

struct NewsItem {
  unsigned char src;  // NewsSrc
  char text[RSS_TITLE_MAX + 1];
};
struct NewsList {
  int n;
  NewsItem it[NEWS_MAX];
};

void app_news_clear(NewsList& l);
bool app_news_add(NewsList& l, NewsSrc src, const char* title);  // false when full or the title is empty
const char* app_news_prefix(NewsSrc src);                        // "Yle:", "HS:", "NYT:"

struct NewsLine {
  int y;
  char text[APP_WRAP_LINE_MAX];
};
struct NewsLayout {
  int n_lines;
  NewsLine line[NEWS_MAX_LINES];
  int shown, skipped;  // headlines placed and headlines that did not fit
};

// Places the headlines from y0 downwards: lines `step` px apart, `gap` px between headlines, every line cell is
// `cell` px high and must end at or above y_limit. w is the text width in px.
void app_news_layout(const NewsList& l, int y0, int y_limit, int step, int gap, int cell, int w, AppWidthFn fn, void* ctx,
                     NewsLayout& out);
