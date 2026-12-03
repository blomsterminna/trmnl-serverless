#include "app/app_prov.h"
#include <string.h>
#include "app/app_people.h"

const char* const PROV_KEYS[12] = {"wifi_ssid",  "wifi_pass",  "lat",        "lon",        "wilma1_url",   "wilma1_name",
                                   "wilma2_url", "wilma2_name", "family_url", "pet_text", "people",
                                   "child3_name"};

namespace {

struct KeySpec {
  const char* key;
  size_t max_len;
  bool latin1;   // value is display text: must be valid UTF-8 within Latin-1
  int number;    // 0 none, 1 latitude, 2 longitude, 3 people list
};

const KeySpec kSpecs[12] = {
    {"wifi_ssid", 32, false, 0},   {"wifi_pass", 63, false, 0}, {"lat", 16, false, 1},
    {"lon", 16, false, 2},         {"wilma1_url", 255, false, 0}, {"wilma1_name", 32, true, 0},
    {"wilma2_url", 255, false, 0}, {"wilma2_name", 32, true, 0},  {"family_url", 255, false, 0},
    {"pet_text", 120, true, 0},    {"people", APP_PEOPLE_MAX, false, 3},
    {"child3_name", 32, true, 0}};

bool latin1_utf8(const char* s) {
  const unsigned char* p = (const unsigned char*)s;
  while (*p) {
    if (*p < 0x80) {
      p++;
    } else if ((*p & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
      const unsigned cp = ((*p & 0x1Fu) << 6) | (p[1] & 0x3Fu);
      if (cp < 0x80 || cp > 0xFF) return false;  // overlong or beyond Latin-1
      p += 2;
    } else {
      return false;
    }
  }
  return true;
}

// Plain decimal -?d+(.d+)? within +-limit.
bool coordinate(const char* s, double limit) {
  const char* p = s;
  if (*p == '-') p++;
  double v = 0;
  int digits = 0;
  while (*p >= '0' && *p <= '9') {
    v = v * 10 + (*p++ - '0');
    digits++;
  }
  if (digits == 0) return false;
  if (*p == '.') {
    p++;
    double sc = 0.1;
    int frac = 0;
    while (*p >= '0' && *p <= '9') {
      v += (*p++ - '0') * sc;
      sc /= 10;
      frac++;
    }
    if (frac == 0) return false;
  }
  if (*p != '\0') return false;
  return v <= limit;
}

}  // namespace

const char* prov_result_name(ProvResult r) {
  switch (r) {
    case PROV_OK: return "OK";
    case PROV_ERR_FORMAT: return "ERR_FORMAT";
    case PROV_ERR_KEY: return "ERR_KEY";
    case PROV_ERR_LEN: return "ERR_LEN";
    case PROV_ERR_CHARSET: return "ERR_CHARSET";
    case PROV_ERR_NVS: return "ERR_NVS";
  }
  return "ERR_FORMAT";
}

unsigned prov_window_ms(bool has_ssid, bool key_held) {
  return (!has_ssid || key_held) ? PROV_WINDOW_LONG_MS : PROV_WINDOW_SHORT_MS;
}

ProvLine prov_classify(const char* line) {
  if (strcmp(line, "PROVISION_BEGIN") == 0) return PL_BEGIN;
  if (strcmp(line, "PROVISION_END") == 0) return PL_END;
  if (strcmp(line, "ERASE_ALL") == 0) return PL_ERASE_ALL;
  return PL_KEY_VALUE;
}

ProvResult prov_apply(const char* line, ProvPutFn put, void* ctx) {
  const char* eq = strchr(line, '=');  // FIRST '=' splits key and value: the value may contain '='
  if (eq == nullptr || eq == line || eq[1] == '\0') return PROV_ERR_FORMAT;
  const size_t kl = (size_t)(eq - line);
  const char* value = eq + 1;
  const KeySpec* spec = nullptr;
  for (size_t i = 0; i < sizeof kSpecs / sizeof kSpecs[0]; i++) {
    if (strlen(kSpecs[i].key) == kl && memcmp(kSpecs[i].key, line, kl) == 0) spec = &kSpecs[i];
  }
  if (spec == nullptr) return PROV_ERR_KEY;
  if (strlen(value) > spec->max_len) return PROV_ERR_LEN;
  if (spec->latin1 && !latin1_utf8(value)) return PROV_ERR_CHARSET;
  if (spec->number == 1 && !coordinate(value, 90.0)) return PROV_ERR_FORMAT;
  if (spec->number == 2 && !coordinate(value, 180.0)) return PROV_ERR_FORMAT;
  if (spec->number == 3) {
    const PeopleCheck pc = app_people_check(value);
    if (pc == PEOPLE_TOO_LONG) return PROV_ERR_LEN;
    if (pc == PEOPLE_BAD_CHARSET) return PROV_ERR_CHARSET;
    if (pc != PEOPLE_OK) return PROV_ERR_FORMAT;
  }
  return put(ctx, spec->key, value) ? PROV_OK : PROV_ERR_NVS;
}
