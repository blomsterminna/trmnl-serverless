// SPEC-0008 phase 1 host tests: RSS headline extraction and the news list. Synthetic feeds only; no real headlines.
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "app/app_news.h"
#include "app/app_rss.h"

static RssParser P;

static void feed_all(const char* s, size_t chunk) {
  const size_t len = strlen(s);
  for (size_t i = 0; i < len; i += chunk) {
    const size_t n = (len - i < chunk) ? len - i : chunk;
    rss_feed(P, s + i, n);
  }
}

static const char* const kFeed =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<rss version=\"2.0\" xmlns:dc=\"http://example.invalid/dc\"><channel>\n"
    "<title>Channel title</title><link>https://example.invalid/</link>\n"
    "<image><title>Image title</title><url>https://example.invalid/i.png</url></image>\n"
    "<!-- <item><title>Comment title</title></item> -->\n"
    "<item><title>First headline</title><link>https://example.invalid/1</link>"
    "<description><![CDATA[<title>not a title</title> text]]></description><dc:title>Prefixed</dc:title></item>\n"
    "<item rdf:about=\"x\"><link>https://example.invalid/2</link><title type=\"text\">Second headline</title>"
    "<title>Second title again</title></item>\n"
    "<item><title><![CDATA[Third &amp; headline]]></title></item>\n"
    "<item><title>Fourth headline</title></item>\n"
    "</channel></rss>\n";

static void test_rss_basic_extraction(void) {
  rss_init(P, 4);
  feed_all(kFeed, 100000);
  TEST_ASSERT_EQUAL_INT(4, P.n);
  TEST_ASSERT_EQUAL_STRING("First headline", P.titles[0]);   // channel and image titles are ignored
  TEST_ASSERT_EQUAL_STRING("Second headline", P.titles[1]);  // attributes allowed; the second title in an item is ignored
  TEST_ASSERT_EQUAL_STRING("Third &amp; headline", P.titles[2]);  // CDATA is literal: no entity decoding
  TEST_ASSERT_EQUAL_STRING("Fourth headline", P.titles[3]);
  TEST_ASSERT_TRUE(rss_done(P));
}

static void test_rss_item_count_and_early_stop(void) {
  rss_init(P, 2);
  TEST_ASSERT_TRUE(rss_feed(P, kFeed, 120));  // not enough yet: more input wanted
  TEST_ASSERT_FALSE(rss_done(P));
  feed_all(kFeed + 120, 100000);
  TEST_ASSERT_EQUAL_INT(2, P.n);
  TEST_ASSERT_TRUE(rss_done(P));
  TEST_ASSERT_FALSE(rss_feed(P, kFeed, strlen(kFeed)));  // done: further input is ignored
  TEST_ASSERT_EQUAL_INT(2, P.n);
  rss_init(P, 1);
  feed_all(kFeed, 100000);
  TEST_ASSERT_EQUAL_INT(1, P.n);
  TEST_ASSERT_EQUAL_STRING("First headline", P.titles[0]);
  rss_init(P, 4);  // fewer items than wanted
  feed_all("<rss><channel><item><title>Only</title></item></channel></rss>", 100000);
  TEST_ASSERT_EQUAL_INT(1, P.n);
  TEST_ASSERT_FALSE(rss_done(P));
  rss_init(P, 99);  // want is limited to the table size
  TEST_ASSERT_EQUAL_INT(RSS_MAX_TITLES, P.want);
  rss_init(P, 0);
  TEST_ASSERT_EQUAL_INT(1, P.want);
}

static void test_rss_chunk_sizes_agree(void) {
  static const size_t sizes[] = {1, 2, 3, 7, 64, 100000};
  for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
    rss_init(P, 4);
    feed_all(kFeed, sizes[i]);
    TEST_ASSERT_EQUAL_INT(4, P.n);
    TEST_ASSERT_EQUAL_STRING("First headline", P.titles[0]);
    TEST_ASSERT_EQUAL_STRING("Second headline", P.titles[1]);
    TEST_ASSERT_EQUAL_STRING("Third &amp; headline", P.titles[2]);
    TEST_ASSERT_EQUAL_STRING("Fourth headline", P.titles[3]);
  }
}

static const char* title_of(const char* title_xml) {
  static char doc[1024];
  snprintf(doc, sizeof doc, "<rss><channel><item><title>%s</title></item></channel></rss>", title_xml);
  rss_init(P, 1);
  feed_all(doc, 100000);
  return P.n == 1 ? P.titles[0] : "(none)";
}

static void test_rss_entities(void) {
  TEST_ASSERT_EQUAL_STRING("A & B < C > D \" E ' F", title_of("A &amp; B &lt; C &gt; D &quot; E &apos; F"));
  TEST_ASSERT_EQUAL_STRING("It's", title_of("It&#39;s"));
  TEST_ASSERT_EQUAL_STRING("It's", title_of("It&#8217;s"));          // numeric: typographic apostrophe
  TEST_ASSERT_EQUAL_STRING("It's", title_of("It&#x2019;s"));         // hex
  TEST_ASSERT_EQUAL_STRING("a b", title_of("a&nbsp;b"));
  TEST_ASSERT_EQUAL_STRING("\303\245l", title_of("&#229;l"));         // a-ring (Latin-1) is kept
  TEST_ASSERT_EQUAL_STRING("ab", title_of("a&auml;b"));              // unknown named entity: dropped
  TEST_ASSERT_EQUAL_STRING("ab", title_of("a&#xZZ;b"));              // invalid numeric entity: dropped
  TEST_ASSERT_EQUAL_STRING("ab", title_of("a&#99999999;b"));         // out of range: dropped
  TEST_ASSERT_EQUAL_STRING("AT&T rocks", title_of("AT&T rocks"));    // a lone ampersand stays
  TEST_ASSERT_EQUAL_STRING("a & b", title_of("a &amp; b"));
  TEST_ASSERT_EQUAL_STRING("x", title_of("x&amp"));                  // unfinished entity at the end is dropped
}

static void test_rss_character_mapping(void) {
  TEST_ASSERT_EQUAL_STRING("\"quoted\" and 'single'", title_of("\342\200\234quoted\342\200\235 and \342\200\230single\342\200\231"));
  TEST_ASSERT_EQUAL_STRING("\"low\"", title_of("\342\200\236low\342\200\234"));
  TEST_ASSERT_EQUAL_STRING("a-b-c-d", title_of("a\342\200\223b\342\200\224c\342\200\220d"));   // en dash, em dash, hyphen
  TEST_ASSERT_EQUAL_STRING("wait... what", title_of("wait\342\200\246 what"));                // ellipsis
  TEST_ASSERT_EQUAL_STRING("a b", title_of("a\302\240b"));                                       // no-break space
  // Latin-1 letters are kept.
  TEST_ASSERT_EQUAL_STRING("\303\205land \303\244 \303\266 \303\251 \303\274", title_of("\303\205land \303\244 \303\266 \303\251 \303\274"));
  // Everything else above Latin-1 is dropped: euro, emoji (4 bytes), Chinese, bullet, soft hyphen, zero-width space.
  TEST_ASSERT_EQUAL_STRING("price 5", title_of("price \342\202\2545"));
  TEST_ASSERT_EQUAL_STRING("ab", title_of("a\360\237\230\200b"));
  TEST_ASSERT_EQUAL_STRING("ab", title_of("a\344\270\255b"));
  TEST_ASSERT_EQUAL_STRING("ab", title_of("a\342\200\242b"));
  TEST_ASSERT_EQUAL_STRING("ab", title_of("a\302\255b"));
  TEST_ASSERT_EQUAL_STRING("ab", title_of("a\342\200\213b"));
  TEST_ASSERT_EQUAL_STRING("ab", title_of("a\200b"));                // stray continuation byte
  TEST_ASSERT_EQUAL_STRING("ab", title_of("a\303b"));                // truncated sequence before ASCII
  // Whitespace: collapsed and trimmed.
  TEST_ASSERT_EQUAL_STRING("one two three", title_of("  one \n\t two\r\n three  "));
  TEST_ASSERT_EQUAL_STRING("(none)", title_of("   \n  "));         // blank: no title
}

static void test_rss_long_title_and_bounds(void) {
  static char big[600];
  size_t n = 0;
  for (int i = 0; i < 25; i++) n += (size_t)snprintf(big + n, sizeof big - n, "word%02d is here ", i);   // 16 chars each
  const char* t = title_of(big);
  TEST_ASSERT_TRUE(strlen(t) <= RSS_TITLE_MAX);
  TEST_ASSERT_EQUAL_STRING("...", t + strlen(t) - 3);
  // A long title of two-byte characters is cut on a character boundary.
  n = 0;
  for (int i = 0; i < 120; i++) n += (size_t)snprintf(big + n, sizeof big - n, "\303\244");
  t = title_of(big);
  TEST_ASSERT_TRUE(strlen(t) <= RSS_TITLE_MAX);
  TEST_ASSERT_EQUAL_STRING("...", t + strlen(t) - 3);
  const unsigned char* p = (const unsigned char*)t;
  for (size_t i = 0; i + 3 < strlen(t);) {
    TEST_ASSERT_EQUAL_UINT(0xC3, p[i]);        // every character is a whole a-diaeresis
    TEST_ASSERT_EQUAL_UINT(0xA4, p[i + 1]);
    i += 2;
  }
  // A title of exactly the limit is kept whole.
  n = 0;
  for (int i = 0; i < RSS_TITLE_MAX; i++) big[n++] = 'x';
  big[n] = '\0';
  TEST_ASSERT_EQUAL_UINT(RSS_TITLE_MAX, strlen(title_of(big)));
  TEST_ASSERT_EQUAL_UINT(65536, RSS_MAX_BYTES);
}

static void test_rss_malformed_input(void) {
  rss_init(P, 2);
  feed_all("<rss><channel><item><title>Cut off in the mid", 100000);  // ends inside a title
  TEST_ASSERT_EQUAL_INT(0, P.n);
  rss_init(P, 2);
  feed_all("", 1);
  TEST_ASSERT_EQUAL_INT(0, P.n);
  rss_init(P, 2);
  feed_all("<html><body>Forbidden</body></html>", 100000);            // an error page
  TEST_ASSERT_EQUAL_INT(0, P.n);
  rss_init(P, 2);
  feed_all("<rss><item><title></title></item><item><link>x</link></item><item><title>Real</title></item></rss>", 100000);
  TEST_ASSERT_EQUAL_INT(1, P.n);                                       // empty title and a title-less item are skipped
  TEST_ASSERT_EQUAL_STRING("Real", P.titles[0]);
  rss_init(P, 1);
  feed_all("<rss><item><title/><title>After empty</title></item></rss>", 100000);  // a self-closing title is not a title
  TEST_ASSERT_EQUAL_STRING("After empty", P.titles[0]);
  rss_init(P, 1);
  feed_all("<rss><title>Outside</title><item><link>x</link></item></rss>", 100000);  // titles outside items never count
  TEST_ASSERT_EQUAL_INT(0, P.n);
  // Junk of any size never writes outside the buffers.
  rss_init(P, 4);
  static char junk[2000];
  memset(junk, '<', sizeof junk - 1);
  junk[sizeof junk - 1] = '\0';
  feed_all(junk, 7);
  memset(junk, '&', sizeof junk - 1);
  feed_all("<item><title>", 100000);
  feed_all(junk, 13);
  TEST_ASSERT_TRUE(P.n >= 0 && P.n <= RSS_MAX_TITLES);
}

static void test_news_list(void) {
  NewsList l;
  app_news_clear(l);
  TEST_ASSERT_EQUAL_STRING("Yle:", app_news_prefix(NS_YLE));
  TEST_ASSERT_EQUAL_STRING("HS:", app_news_prefix(NS_HS));
  TEST_ASSERT_EQUAL_STRING("NYT:", app_news_prefix(NS_NYT));
  TEST_ASSERT_FALSE(app_news_add(l, NS_YLE, ""));
  TEST_ASSERT_FALSE(app_news_add(l, NS_YLE, nullptr));
  for (int i = 0; i < NEWS_MAX; i++) TEST_ASSERT_TRUE(app_news_add(l, NS_YLE, "x"));
  TEST_ASSERT_FALSE(app_news_add(l, NS_NYT, "full"));
  TEST_ASSERT_EQUAL_INT(NEWS_MAX, l.n);
}

static int ten_px(const char* s, size_t len, void*) {  // 10 px per code point, for the layout rules
  int w = 0;
  for (size_t i = 0; i < len; i++) {
    if ((((unsigned char)s[i]) & 0xC0) != 0x80) w += 10;
  }
  return w;
}

static void test_news_layout_rules(void) {
  NewsList l;
  NewsLayout lay;
  // Width 200 px = 20 characters per line; lines are 19 px apart, 3 px between headlines, cells 21 px.
  app_news_clear(l);
  app_news_add(l, NS_YLE, "short one");                                  // "Yle: short one": 1 line
  app_news_add(l, NS_YLE, "a medium length headline that wraps");       // 2 lines
  app_news_add(l, NS_HS, "this headline is far too long to fit in two lines of twenty characters each, so it is cut");
  app_news_add(l, NS_NYT, "last");
  app_news_layout(l, 100, 1000, 19, 3, 21, 200, ten_px, nullptr, lay);
  TEST_ASSERT_EQUAL_INT(4, lay.shown);
  TEST_ASSERT_EQUAL_INT(0, lay.skipped);
  TEST_ASSERT_EQUAL_INT(6, lay.n_lines);
  TEST_ASSERT_EQUAL_STRING("Yle: short one", lay.line[0].text);
  TEST_ASSERT_EQUAL_INT(100, lay.line[0].y);
  TEST_ASSERT_EQUAL_INT(100 + 19 + 3, lay.line[1].y);     // next headline: one line step plus the gap
  TEST_ASSERT_EQUAL_INT(100 + 19 + 3 + 19, lay.line[2].y);
  TEST_ASSERT_EQUAL_STRING("...", lay.line[4].text + strlen(lay.line[4].text) - 3);  // cut only as the last resort
  TEST_ASSERT_EQUAL_STRING("NYT: last", lay.line[5].text);
  for (int i = 0; i < lay.n_lines; i++) TEST_ASSERT_TRUE(ten_px(lay.line[i].text, strlen(lay.line[i].text), nullptr) <= 200);
  // Not enough room for a whole headline: it is skipped; a later one may fill the gap.
  // Room until y=170: headline 1 (2 lines) at y 100 and 119, headline 2 would need y 141 and 160 (cell ends 181 > 170);
  // the short third headline at y=141 ends at 162.
  app_news_clear(l);
  app_news_add(l, NS_YLE, "first headline that needs two lines");
  app_news_add(l, NS_YLE, "second headline that needs two lines");
  app_news_add(l, NS_HS, "x");
  app_news_layout(l, 100, 170, 19, 3, 21, 200, ten_px, nullptr, lay);
  TEST_ASSERT_EQUAL_INT(2, lay.shown);                    // headline 1 and the short HS one
  TEST_ASSERT_EQUAL_INT(1, lay.skipped);
  TEST_ASSERT_EQUAL_STRING("HS: x", lay.line[lay.n_lines - 1].text);
  TEST_ASSERT_TRUE(lay.line[lay.n_lines - 1].y + 21 <= 170);
  // Never cut to one line: with room for one line only, a two-line headline is skipped.
  app_news_clear(l);
  app_news_add(l, NS_YLE, "a headline that needs two lines here");
  app_news_layout(l, 100, 121, 19, 3, 21, 200, ten_px, nullptr, lay);
  TEST_ASSERT_EQUAL_INT(0, lay.shown);
  TEST_ASSERT_EQUAL_INT(0, lay.n_lines);
  // An empty list places nothing.
  app_news_clear(l);
  app_news_layout(l, 100, 1000, 19, 3, 21, 200, ten_px, nullptr, lay);
  TEST_ASSERT_EQUAL_INT(0, lay.n_lines);
}

void run_rss_tests() {
  RUN_TEST(test_rss_basic_extraction);
  RUN_TEST(test_rss_item_count_and_early_stop);
  RUN_TEST(test_rss_chunk_sizes_agree);
  RUN_TEST(test_rss_entities);
  RUN_TEST(test_rss_character_mapping);
  RUN_TEST(test_rss_long_title_and_bounds);
  RUN_TEST(test_rss_malformed_input);
  RUN_TEST(test_news_list);
  RUN_TEST(test_news_layout_rules);
}
