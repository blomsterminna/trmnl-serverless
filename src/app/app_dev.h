// SPEC-0004/0005 device-only interfaces (Wi-Fi, NTP, HTTPS, NVS, display). Not built on the host.
#pragma once
#ifdef ARDUINO
#include <stddef.h>
#include <stdint.h>
#include "app/app_moon.h"
#include "app/app_news.h"
#include "ics/ics_parser.h"
#include "app/app_people.h"
#include "app/app_school.h"
#include "app/app_time.h"
#include "app/app_weather.h"

enum AppStatus : uint8_t { AS_OK, AS_NOT_CONFIGURED, AS_NO_WIFI, AS_NO_CLOCK, AS_NO_WEATHER };

struct AppScreen {
  AppStatus status;
  bool have_time;
  AppLocal now;
  const AppWeather* weather;  // valid when status == AS_OK
  int last_ok_min;            // minutes after local midnight of the last good update, or -1
  const NewsList* news;       // headlines in the bottom-right (SPEC-0008 phase 1); nullptr or empty: none
  AppMoon moon;               // from the clock only (valid when have_time)
  const AppPeopleLine* people;  // upcoming birthdays and name days, people_n lines
  int people_n;
  AppCeleb celeb;             // icon next to the Kommande heading (valid when have_time)
  const SchoolDay* school;    // left upper area (SPEC-0006); nullptr draws nothing there
};

// NVS (namespace "cfg") and the provisioning window. Nothing here prints a stored value.
bool app_cfg_get(const char* key, char* out, size_t cap);  // false if the key is absent
bool app_cfg_has(const char* key);                          // presence only, no value is read
void app_provision_window(uint32_t idle_ms);

// Network.
bool app_wifi_connect(const char* ssid, const char* pass, uint32_t timeout_ms);
void app_wifi_off();
bool app_ntp_sync(uint32_t timeout_ms);
bool app_time_valid();
// FMI request (SPEC-0005). now_epoch is the NTP time. Prints status codes only.
bool app_fetch_weather(const char* lat, const char* lon, int64_t now_epoch, AppWeather& out);

// ICS feeds (SPEC-0006). which: 0 = Wilma roots, 1 = Google roots. 64 KB and 10 s limits, TLS verification on.
// window: nullptr, or two dates (from, to) for lenient family reading. The parsed result stays in
// app_ics_parser() until the next fetch. Prints numbers only (tag, HTTP status, bytes, event counts).
bool app_ics_fetch(int tag, const char* url, int which, IcsMode mode, const IcsDate* window);
IcsParser& app_ics_parser();
// Reads names and addresses from NVS, fetches the feeds (when online) and fills the school day.
void app_school_load(SchoolDay& d, bool have_time, const AppLocal& now, bool online);

// News (SPEC-0008 phase 1): fixed public feeds, headlines only. Prints numbers only. A failed feed is skipped.
bool app_news_fetch(int tag, const char* url, RssParser& p);
void app_news_load(NewsList& out, bool online);

// Display: draws the whole screen, refreshes it once and puts the panel to sleep.
void app_draw(const AppScreen& s);
#endif
