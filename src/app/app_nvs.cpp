// SPEC-0004 NVS access and the USB-serial provisioning window (device only).
// Protocol: PROVISION_BEGIN -> READY; ERASE_ALL -> OK|ERR_ERASE; key=value -> OK|ERR_<reason>;
// PROVISION_END -> DONE. Replies are fixed status codes: no value is ever echoed, printed or logged.
#ifdef ARDUINO
#include <Arduino.h>
#include <Preferences.h>
#include <nvs_flash.h>
#include <string.h>
#include "app/app_dev.h"
#include "app/app_prov.h"

static const char* const kNamespace = "cfg";
static const uint32_t kProvisionMaxMs = 120000;

bool app_cfg_get(const char* key, char* out, size_t cap) {
  if (cap == 0) return false;
  out[0] = '\0';
  Preferences p;
  if (!p.begin(kNamespace, true)) return false;
  size_t n = p.getString(key, out, cap);
  p.end();
  if (n == 0) out[0] = '\0';
  return n > 0;
}

bool app_cfg_has(const char* key) {
  Preferences p;
  if (!p.begin(kNamespace, true)) return false;
  const bool has = p.isKey(key);
  p.end();
  return has;
}

static bool put_cb(void*, const char* key, const char* value) {
  Preferences p;
  if (!p.begin(kNamespace, false)) return false;
  size_t n = p.putString(key, value);
  p.end();
  return n == strlen(value);
}

// Erases the whole default NVS partition (previous firmware's Wi-Fi credentials and API key included),
// then proves it is empty. Reports a status only.
static bool erase_all() {
  nvs_flash_deinit();
  if (nvs_flash_erase() != ESP_OK) {
    nvs_flash_init();
    return false;
  }
  if (nvs_flash_init() != ESP_OK) return false;
  nvs_stats_t st;
  if (nvs_get_stats(NULL, &st) != ESP_OK) return false;
  return st.used_entries == 0;
}

namespace {
char g_line[PROV_LINE_MAX + 1];
size_t g_len = 0;
bool g_overflow = false;

void wipe_line() {
  memset(g_line, 0, sizeof g_line);
  g_len = 0;
  g_overflow = false;
}

// Non-blocking: true once a full line is in g_line (without the line break).
bool poll_line() {
  while (Serial.available() > 0) {
    int c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') return true;
    if (g_len < PROV_LINE_MAX) g_line[g_len++] = (char)c;
    else g_overflow = true;
  }
  return false;
}
}  // namespace

void app_provision_window(uint32_t idle_ms) {
  wipe_line();
  bool begun = false;
  uint32_t begin_ms = 0;
  uint32_t deadline = millis() + idle_ms;
  uint32_t next_note = millis();
  for (;;) {
    const uint32_t now = millis();
    if (!begun && (int32_t)(now - next_note) >= 0) {  // once per second while the window is open
      Serial.println("prov: window open");
      next_note = now + 1000;
    }
    if (!begun && (int32_t)(now - deadline) >= 0) break;
    if (begun && now - begin_ms > kProvisionMaxMs) {
      Serial.println("ERR_TIMEOUT");
      break;
    }
    if (!poll_line()) {
      delay(5);
      continue;
    }
    bool done = false;
    if (g_overflow) {
      if (begun) Serial.println("ERR_LEN");
    } else {
      switch (prov_classify(g_line)) {
        case PL_BEGIN:
          begun = true;
          begin_ms = millis();
          Serial.println("READY");
          break;
        case PL_ERASE_ALL:
          Serial.println(erase_all() ? "OK" : "ERR_ERASE");
          deadline = millis() + idle_ms;
          break;
        case PL_END:
          if (begun) {
            Serial.println("DONE");
            done = true;
          } else {
            Serial.println("ERR_FORMAT");
          }
          break;
        case PL_KEY_VALUE:
          if (begun) Serial.println(prov_result_name(prov_apply(g_line, put_cb, nullptr)));
          break;  // before PROVISION_BEGIN stray lines are ignored without any reply
      }
    }
    wipe_line();
    if (done) break;
  }
  wipe_line();
}
#endif  // ARDUINO
