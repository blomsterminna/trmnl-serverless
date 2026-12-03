// SPEC-0008 phase 1: streaming RSS reader for headlines (pure logic, host-tested). Reads <item><title> only.
// Fixed memory, no allocation. Bytes are fed in any chunk size; reading stops once `want` titles are complete.
// Text handling: CDATA, XML and numeric entities; typographic quotes, dashes and the ellipsis are mapped to ASCII,
// other characters above Latin-1 are dropped; the result is Latin-1 as UTF-8 with single spaces.
#pragma once
#include <stddef.h>
#include <stdint.h>

const int RSS_TITLE_MAX = 140;  // bytes per headline; a longer one ends in "..."
const int RSS_MAX_TITLES = 4;
const size_t RSS_MAX_BYTES = 65536;  // hard cap per feed, applied by the caller

struct RssParser {
  char titles[RSS_MAX_TITLES][RSS_TITLE_MAX + 1];
  int n;     // complete titles
  int want;  // stop after this many (1..RSS_MAX_TITLES)
  // internal state
  uint8_t mode;  // 0 text, 1 tag, 2 CDATA, 3 comment
  bool in_item, in_title, title_seen, truncated, space_pending;
  int tag_len, len, rb, ent_len, utf_left;
  unsigned cp;
  char tag[16];
  char ent[12];
};

void rss_init(RssParser& p, int want);
// Feeds bytes. Returns true while more input is wanted, false once `want` titles are complete.
bool rss_feed(RssParser& p, const char* data, size_t n);
inline bool rss_done(const RssParser& p) { return p.n >= p.want; }
