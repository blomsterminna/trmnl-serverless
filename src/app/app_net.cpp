// SPEC-0004/0005 Wi-Fi, NTP and the FMI open-data request (device only).
// TLS: the root CAs committed in include/certs/fmi_root.pem are embedded by PlatformIO
// (board_build.embed_txtfiles) and passed to setCACert(): certificate verification is always on.
// Serial output: status codes and numbers only (Wi-Fi reason, HTTP status, parser error, heap).
#ifdef ARDUINO
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_sntp.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "app/app_dev.h"
#include "app/app_fmi.h"
#include "app/app_rss.h"
#include "ics/ics_parser.h"

extern const char kRootPem[] asm("_binary_include_certs_fmi_root_pem_start");
extern const char kWilmaPem[] asm("_binary_include_certs_wilma_roots_pem_start");
extern const char kGooglePem[] asm("_binary_include_certs_google_roots_pem_start");
extern const char kNewsPem[] asm("_binary_include_certs_news_roots_pem_start");

static volatile bool g_synced = false;
static volatile uint8_t g_wifi_reason = 0;  // last STA disconnect reason (0 = no event seen)
static void on_wifi_event(arduino_event_id_t, arduino_event_info_t info) {
  g_wifi_reason = (uint8_t)info.wifi_sta_disconnected.reason;
}
static void on_sync(struct timeval*) { g_synced = true; }

bool app_wifi_connect(const char* ssid, const char* pass, uint32_t timeout_ms) {
  WiFi.persistent(false);  // do not let the Wi-Fi stack write credentials to flash
  WiFi.mode(WIFI_STA);
  g_wifi_reason = 0;
  WiFi.onEvent(on_wifi_event, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.begin(ssid, pass);
  const uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeout_ms) delay(100);
  if (WiFi.status() == WL_CONNECTED) return true;
  Serial.print("wifi: reason ");
  Serial.println((int)g_wifi_reason);
  return false;
}

void app_wifi_off() {
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
}

bool app_time_valid() { return time(nullptr) > 1700000000; }

bool app_ntp_sync(uint32_t timeout_ms) {
  g_synced = false;
  sntp_set_time_sync_notification_cb(on_sync);
  configTzTime("EET-2EEST,M3.5.0/3,M10.5.0/4", "pool.ntp.org", "time.google.com");
  const uint32_t t0 = millis();
  while (!g_synced && millis() - t0 < timeout_ms) delay(100);
  return g_synced;
}

static FmiParser g_fmi;       // 48 rows, about 1.6 KB
static char g_chunk[256];

static void iso_hour(char* out, size_t cap, int64_t t) {  // "YYYY-MM-DDTHH:00:00Z" for a UTC hour
  time_t tt = (time_t)t;
  struct tm g;
  gmtime_r(&tt, &g);
  snprintf(out, cap, "%04d-%02d-%02dT%02d:00:00Z", g.tm_year + 1900, g.tm_mon + 1, g.tm_mday, g.tm_hour);
}

bool app_fetch_weather(const char* lat, const char* lon, int64_t now_epoch, AppWeather& out) {
  char url[560], t0s[24], t1s[24];
  const int64_t hour = now_epoch - now_epoch % 3600;
  iso_hour(t0s, sizeof t0s, hour);
  iso_hour(t1s, sizeof t1s, hour + 36 * 3600);
  // Coordinates are rounded to 2 decimals (about 1 km) before they leave the device.
  snprintf(url, sizeof url,
           "https://opendata.fmi.fi/wfs?service=WFS&version=2.0.0&request=getFeature"
           "&storedquery_id=fmi::forecast::edited::weather::scandinavia::point::multipointcoverage"
           "&latlon=%.2f,%.2f&starttime=%s&endtime=%s&timestep=60"
           "&parameters=Temperature,FeelsLike,WindSpeedMS,PoP,WeatherSymbol3,Precipitation1h",
           strtod(lat, nullptr), strtod(lon, nullptr), t0s, t1s);
  fmi_init(g_fmi);
  bool ok = false;
  {
    WiFiClientSecure client;
    client.setCACert(kRootPem);
    HTTPClient http;
    http.useHTTP10(true);  // no chunked encoding: a close-delimited body
    http.setTimeout(10000);
    if (http.begin(client, url)) {
      const int code = http.GET();
      Serial.print("fmi: http ");
      Serial.println(code);
      if (code == 200) {
        WiFiClient* s = http.getStreamPtr();
        size_t total = 0;
        const uint32_t t0 = millis();
        while (g_fmi.err == FMI_OK && total < FMI_MAX_BYTES && millis() - t0 < 10000 &&
               (http.connected() || s->available() > 0)) {
          const int a = s->available();
          if (a > 0) {
            size_t take = (size_t)a < sizeof g_chunk ? (size_t)a : sizeof g_chunk;
            if (take > FMI_MAX_BYTES - total) take = FMI_MAX_BYTES - total;
            const size_t got = s->readBytes(g_chunk, take);
            total += got;
            fmi_feed(g_fmi, g_chunk, got);
          } else {
            delay(10);
          }
        }
        ok = fmi_finish(g_fmi) && fmi_summarize(g_fmi, now_epoch, out);
        if (!ok) {
          Serial.print("fmi: parse ");
          Serial.println((int)(g_fmi.err != FMI_OK ? g_fmi.err : FMI_ERR_TIME));
        }
      }
      http.end();
    }
  }
  Serial.print("heap: free ");
  Serial.print(ESP.getFreeHeap());
  Serial.print(" min ");
  Serial.println(ESP.getMinFreeHeap());
  memset(&g_fmi, 0, sizeof g_fmi);
  memset(url, 0, sizeof url);
  return ok;
}
// ---- ICS feeds (SPEC-0006) ----
static IcsParser g_ics;  // about 18 KB, reused for every feed one after another
static char g_ics_chunk[256];
static const size_t kIcsMaxBytes = 65536;  // hard cap per feed
static const uint32_t kIcsMaxMs = 10000;   // hard time limit per feed

IcsParser& app_ics_parser() { return g_ics; }

bool app_ics_fetch(int tag, const char* url, int which, IcsMode mode, const IcsDate* window) {
  g_ics.begin(mode);
  if (window != nullptr) g_ics.set_window(window[0], window[1]);
  int code = 0;
  size_t total = 0;
  bool done = false;
  {
    WiFiClientSecure client;
    client.setCACert(which == 0 ? kWilmaPem : kGooglePem);
    HTTPClient http;
    http.useHTTP10(true);  // no chunked encoding: a close-delimited body
    http.setTimeout(10000);
    if (http.begin(client, url)) {
      code = http.GET();
      if (code == 200) {
        WiFiClient* s = http.getStreamPtr();
        const uint32_t t0 = millis();
        while (g_ics.error() == ICS_OK && total <= kIcsMaxBytes && millis() - t0 < kIcsMaxMs &&
               (http.connected() || s->available() > 0)) {
          const int a = s->available();
          if (a > 0) {
            size_t take = (size_t)a < sizeof g_ics_chunk ? (size_t)a : sizeof g_ics_chunk;
            if (take > kIcsMaxBytes + 1 - total) take = kIcsMaxBytes + 1 - total;
            const size_t got = s->readBytes(g_ics_chunk, take);
            total += got;
            g_ics.feed(g_ics_chunk, got);
          } else {
            delay(10);
          }
        }
        done = !http.connected() && s->available() == 0;  // read to the end, not stopped by a limit
      }
      http.end();
    }
  }
  memset(g_ics_chunk, 0, sizeof g_ics_chunk);
  const bool capped = total > kIcsMaxBytes;
  IcsError e = g_ics.error();
  if (code == 200 && !capped && done && e == ICS_OK) e = g_ics.finish();
  const bool ok = code == 200 && !capped && done && e == ICS_OK;
  Serial.print("ics");
  Serial.print(tag);
  Serial.print(": http ");
  Serial.print(code);
  Serial.print(" bytes ");
  Serial.print((unsigned)total);
  Serial.print(" events ");
  Serial.print((unsigned)g_ics.event_count());
  Serial.print(" skipped ");
  Serial.print((unsigned)g_ics.skipped());
  Serial.print(" outside ");
  Serial.print((unsigned)g_ics.outside());
  Serial.print(ok ? " ok" : (capped ? " CAP" : (!done && code == 200 ? " TIMEOUT" : " FAIL")));
  if (code == 200 && e != ICS_OK) {
    Serial.print(" err ");
    Serial.print(ics_error_name(e));
  }
  Serial.println();
  Serial.print("heap: free ");
  Serial.print(ESP.getFreeHeap());
  Serial.print(" min ");
  Serial.println(ESP.getMinFreeHeap());
  return ok;
}
// ---- News feeds (SPEC-0008 phase 1) ----
static char g_news_chunk[256];

bool app_news_fetch(int tag, const char* url, RssParser& p) {
  int code = 0;
  size_t total = 0;
  {
    WiFiClientSecure client;
    client.setCACert(kNewsPem);
    HTTPClient http;
    http.useHTTP10(true);  // no chunked encoding: a close-delimited body
    http.setTimeout(10000);
    http.setUserAgent("trmnl-serverless/1.0");
    if (http.begin(client, url)) {
      code = http.GET();
      if (code == 200) {
        WiFiClient* s = http.getStreamPtr();
        const uint32_t t0 = millis();
        while (!rss_done(p) && total <= RSS_MAX_BYTES && millis() - t0 < 10000 && (http.connected() || s->available() > 0)) {
          const int a = s->available();
          if (a > 0) {
            size_t take = (size_t)a < sizeof g_news_chunk ? (size_t)a : sizeof g_news_chunk;
            if (take > RSS_MAX_BYTES + 1 - total) take = RSS_MAX_BYTES + 1 - total;
            const size_t got = s->readBytes(g_news_chunk, take);
            total += got;
            rss_feed(p, g_news_chunk, got);  // stops reading once the wanted titles are complete
          } else {
            delay(10);
          }
        }
      }
      http.end();
    }
  }
  memset(g_news_chunk, 0, sizeof g_news_chunk);
  Serial.print("news");
  Serial.print(tag);
  Serial.print(": http ");
  Serial.print(code);
  Serial.print(" bytes ");
  Serial.print((unsigned)total);
  Serial.print(" titles ");
  Serial.println(p.n);
  Serial.print("heap: free ");
  Serial.print(ESP.getFreeHeap());
  Serial.print(" min ");
  Serial.println(ESP.getMinFreeHeap());
  return p.n > 0;
}
#endif  // ARDUINO
