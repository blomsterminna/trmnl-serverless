// SPEC-0004/0005 provisioning line protocol (pure logic). Values are never echoed, printed or logged:
// the only output of this module is a ProvResult code.
#pragma once
#include <stddef.h>

enum ProvResult {
  PROV_OK = 0,
  PROV_ERR_FORMAT,   // no '=' or an empty key or value
  PROV_ERR_KEY,      // key not on the whitelist
  PROV_ERR_LEN,      // value too long (or the line was)
  PROV_ERR_CHARSET,  // text key holds a code point outside Latin-1, or malformed UTF-8
  PROV_ERR_NVS       // the store refused the value
};

enum ProvLine { PL_BEGIN, PL_END, PL_ERASE_ALL, PL_KEY_VALUE };

const size_t PROV_LINE_MAX = 1536;  // "people=" plus up to 1500 bytes

// Serial window after boot: 120 s when no Wi-Fi name is stored or the setup button is held, else 5 s.
const unsigned PROV_WINDOW_LONG_MS = 120000;
const unsigned PROV_WINDOW_SHORT_MS = 5000;
unsigned prov_window_ms(bool has_ssid, bool key_held);

const char* prov_result_name(ProvResult r);  // "OK", "ERR_FORMAT", ...
ProvLine prov_classify(const char* line);    // anything that is not a command is PL_KEY_VALUE

typedef bool (*ProvPutFn)(void* ctx, const char* key, const char* value);

// Validates one "key=value" line (value may itself contain '='), then stores it through put().
ProvResult prov_apply(const char* line, ProvPutFn put, void* ctx);

// Key whitelist (also used by the device to read values back).
extern const char* const PROV_KEYS[12];
