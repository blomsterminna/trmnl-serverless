// SPEC-0008 phase 1: reads the news feeds (device only). The feeds are fixed and public, not secrets.
// Order Yle 2, HS 1, NYT 1. TS is skipped (HTTP 403). A feed that fails is skipped; serial shows numbers only.
#ifdef ARDUINO
#include <Arduino.h>
#include "app/app_dev.h"

void app_news_load(NewsList& out, bool online) {
  app_news_clear(out);
  if (!online) return;
  static RssParser p;  // about 0.7 KB
  struct Feed {
    const char* url;
    NewsSrc src;
    int want;
  };
  static const Feed feeds[3] = {
      {"https://yle.fi/rss/uutiset/paauutiset", NS_YLE, 2},
      {"https://www.hs.fi/rss/tuoreimmat.xml", NS_HS, 1},
      {"https://rss.nytimes.com/services/xml/rss/nyt/HomePage.xml", NS_NYT, 1},
  };
  for (int i = 0; i < 3; i++) {
    rss_init(p, feeds[i].want);
    app_news_fetch(i + 1, feeds[i].url, p);
    for (int t = 0; t < p.n; t++) app_news_add(out, feeds[i].src, p.titles[t]);
  }
  memset(&p, 0, sizeof p);
}
#endif  // ARDUINO
