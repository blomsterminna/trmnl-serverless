#include "app/app_rss.h"
#include <string.h>

namespace {

// Appends one Latin-1 byte value (as UTF-8) to the title being read, with space collapsing and the byte cap.
void put_byte_raw(RssParser& p, unsigned v) {
  char* t = p.titles[p.n];
  const int need = v < 0x80 ? 1 : 2;
  if (p.len + need > RSS_TITLE_MAX) {
    p.truncated = true;
    return;
  }
  if (v < 0x80) {
    t[p.len++] = (char)v;
  } else {
    t[p.len++] = (char)(0xC0 | (v >> 6));
    t[p.len++] = (char)(0x80 | (v & 0x3F));
  }
}

void put_space(RssParser& p) {
  if (p.len > 0) p.space_pending = true;  // collapsed, and never leading
}

void put_ascii(RssParser& p, char c) {
  if (p.space_pending) {
    p.space_pending = false;
    put_byte_raw(p, ' ');
  }
  put_byte_raw(p, (unsigned char)c);
}

// One code point of title text: mapping to Latin-1 / ASCII, everything else dropped.
void put_cp(RssParser& p, unsigned cp) {
  switch (cp) {
    case 0x09: case 0x0A: case 0x0D: case 0x20: case 0xA0:
    case 0x2002: case 0x2003: case 0x2009: case 0x200A: case 0x202F:
      put_space(p);
      return;
    case 0x2018: case 0x2019: case 0x201A: case 0x201B: case 0x2032:
      put_ascii(p, '\'');
      return;
    case 0x201C: case 0x201D: case 0x201E: case 0x201F: case 0x2033:
      put_ascii(p, '"');
      return;
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015:
      put_ascii(p, '-');
      return;
    case 0x2026:
      put_ascii(p, '.');
      put_byte_raw(p, '.');
      put_byte_raw(p, '.');
      return;
    default: break;
  }
  if (cp < 0x20 || (cp >= 0x7F && cp <= 0x9F) || cp == 0xAD || cp > 0xFF) return;  // controls, soft hyphen, others
  if (p.space_pending) {
    p.space_pending = false;
    put_byte_raw(p, ' ');
  }
  put_byte_raw(p, cp);
}

// UTF-8 byte stream -> code points.
void put_utf8(RssParser& p, unsigned char c) {
  if (p.utf_left > 0) {
    if ((c & 0xC0) != 0x80) {  // broken sequence: drop it and reread this byte
      p.utf_left = 0;
    } else {
      p.cp = (p.cp << 6) | (c & 0x3Fu);
      if (--p.utf_left == 0) put_cp(p, p.cp);
      return;
    }
  }
  if (c < 0x80) {
    put_cp(p, c);
  } else if ((c & 0xE0) == 0xC0) {
    p.cp = c & 0x1Fu;
    p.utf_left = 1;
  } else if ((c & 0xF0) == 0xE0) {
    p.cp = c & 0x0Fu;
    p.utf_left = 2;
  } else if ((c & 0xF8) == 0xF0) {
    p.cp = c & 0x07u;
    p.utf_left = 3;
  }  // a stray continuation byte is dropped
}

void entity_done(RssParser& p) {
  const char* e = p.ent;
  const int n = p.ent_len;
  p.ent_len = -1;
  if (n >= 2 && e[0] == '#') {
    unsigned v = 0;
    int i = 1;
    bool hex = false;
    if (e[1] == 'x' || e[1] == 'X') {
      hex = true;
      i = 2;
    }
    if (i >= n) return;
    for (; i < n; i++) {
      const char c = e[i];
      unsigned d;
      if (c >= '0' && c <= '9') d = (unsigned)(c - '0');
      else if (hex && c >= 'a' && c <= 'f') d = (unsigned)(c - 'a' + 10);
      else if (hex && c >= 'A' && c <= 'F') d = (unsigned)(c - 'A' + 10);
      else return;
      v = v * (hex ? 16u : 10u) + d;
      if (v > 0x10FFFF) return;
    }
    put_cp(p, v);
    return;
  }
  if (n == 3 && memcmp(e, "amp", 3) == 0) put_cp(p, '&');
  else if (n == 2 && memcmp(e, "lt", 2) == 0) put_cp(p, '<');
  else if (n == 2 && memcmp(e, "gt", 2) == 0) put_cp(p, '>');
  else if (n == 4 && memcmp(e, "quot", 4) == 0) put_cp(p, '"');
  else if (n == 4 && memcmp(e, "apos", 4) == 0) put_cp(p, '\'');
  else if (n == 4 && memcmp(e, "nbsp", 4) == 0) put_cp(p, 0xA0);
  // any other named entity is dropped
}

// A byte of title text (outside CDATA: entities are decoded).
void title_text(RssParser& p, unsigned char c) {
  if (p.ent_len >= 0) {
    if (c == ';') {
      entity_done(p);
    } else if (p.ent_len < (int)sizeof p.ent && c != '&' && c != '<' && c > ' ') {
      p.ent[p.ent_len++] = (char)c;
    } else {  // not an entity after all: the '&' is literal, the collected bytes follow it
      const int n = p.ent_len;
      char keep[sizeof p.ent];
      memcpy(keep, p.ent, (size_t)n);
      p.ent_len = -1;
      put_cp(p, '&');
      for (int i = 0; i < n; i++) put_utf8(p, (unsigned char)keep[i]);
      put_utf8(p, c);
    }
    return;
  }
  if (c == '&') {
    p.ent_len = 0;
    return;
  }
  put_utf8(p, c);
}

void start_title(RssParser& p) {
  p.in_title = true;
  p.len = 0;
  p.truncated = false;
  p.space_pending = false;
  p.ent_len = -1;
  p.utf_left = 0;
}

void end_title(RssParser& p) {
  p.in_title = false;
  p.title_seen = true;
  char* t = p.titles[p.n];
  if (p.truncated) {  // ends in "..." (never inside a UTF-8 sequence)
    int cut = p.len;
    if (cut > RSS_TITLE_MAX - 3) cut = RSS_TITLE_MAX - 3;
    while (cut > 0 && (((unsigned char)t[cut]) & 0xC0) == 0x80) cut--;
    memcpy(t + cut, "...", 3);
    p.len = cut + 3;
  }
  t[p.len] = '\0';
  if (p.len > 0) p.n++;
}

void on_tag(RssParser& p) {
  char* t = p.tag;
  int n = p.tag_len;
  bool closing = false;
  if (n > 0 && t[0] == '/') {
    closing = true;
    t++;
    n--;
  }
  int w = 0;  // element name: up to a space or '/'
  while (w < n && t[w] != ' ' && t[w] != '/' && t[w] != '\t' && t[w] != '\n' && t[w] != '\r') w++;
  const bool self_closing = p.tag_len > 0 && p.tag[p.tag_len - 1] == '/';
  if (w == 4 && memcmp(t, "item", 4) == 0) {
    if (closing) {
      if (p.in_title) end_title(p);
      p.in_item = false;
    } else if (!self_closing) {
      p.in_item = true;
      p.title_seen = false;
    }
  } else if (w == 5 && memcmp(t, "title", 5) == 0 && p.in_item) {
    if (closing) {
      if (p.in_title) end_title(p);
    } else if (!self_closing && !p.title_seen) {
      start_title(p);
    }
  }
}

void feed_byte(RssParser& p, unsigned char c) {
  switch (p.mode) {
    case 1:  // inside a tag
      if (c == '>') {
        p.mode = 0;
        on_tag(p);
      } else if (p.tag_len < (int)sizeof p.tag) {
        p.tag[p.tag_len++] = (char)c;
        if (p.tag_len == 8 && memcmp(p.tag, "![CDATA[", 8) == 0) {
          p.mode = 2;
          p.rb = 0;
        } else if (p.tag_len == 3 && memcmp(p.tag, "!--", 3) == 0) {
          p.mode = 3;
          p.rb = 0;
        }
      }
      return;
    case 2:  // CDATA: literal text up to "]]>"
      if (c == ']') {
        p.rb++;
      } else if (c == '>' && p.rb >= 2) {
        if (p.in_title) {
          for (int i = 0; i < p.rb - 2; i++) put_utf8(p, ']');
        }
        p.rb = 0;
        p.mode = 0;
      } else {
        if (p.in_title) {
          for (int i = 0; i < p.rb; i++) put_utf8(p, ']');
          put_utf8(p, c);
        }
        p.rb = 0;
      }
      return;
    case 3:  // comment: up to "-->"
      if (c == '-') {
        p.rb++;
      } else {
        if (c == '>' && p.rb >= 2) p.mode = 0;
        p.rb = 0;
      }
      return;
    default: break;
  }
  if (c == '<') {
    if (p.in_title && p.ent_len >= 0) p.ent_len = -1;  // an unfinished entity is dropped
    p.mode = 1;
    p.tag_len = 0;
    return;
  }
  if (p.in_title) title_text(p, c);
}

}  // namespace

void rss_init(RssParser& p, int want) {
  memset(&p, 0, sizeof p);
  p.want = want < 1 ? 1 : (want > RSS_MAX_TITLES ? RSS_MAX_TITLES : want);
  p.ent_len = -1;
}

bool rss_feed(RssParser& p, const char* data, size_t n) {
  for (size_t i = 0; i < n && !rss_done(p); i++) feed_byte(p, (unsigned char)data[i]);
  return !rss_done(p);
}
