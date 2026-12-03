// SPEC-0004/0005: provisioning window, Wi-Fi, NTP, FMI weather, Swedish kitchen screen, retries, deep sleep.
// Serial output: short English status codes only. No stored value, URL, name, SSID or password is printed.
#include <Arduino.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <time.h>
#include "app/app_dev.h"
#include "app/app_moon.h"
#include "app/app_people.h"
#include "app/app_prov.h"
#include "app/app_time.h"

#ifndef GIT_HASH
#define GIT_HASH nogit
#endif
#define STR_(x) #x
#define STR(x) STR_(x)

static const uint32_t kPreSleepMs = 60000;       // re-flash window over USB before deep sleep
static const uint32_t kFallbackSleepS = 10800;   // no valid clock: try again in 3 h
static const uint32_t kRetrySleepS = 1800;       // after a failed update: try again in 30 min
static const uint8_t kMaxRetries = 3;            // then follow the 04:00 / 15:00 schedule

// Time of the last good update; survives deep sleep (not a power cycle). Not a secret.
RTC_DATA_ATTR static int16_t g_last_ok_min = -1;
// Retry wakes used since the last success or scheduled attempt; survives deep sleep.
RTC_DATA_ATTR static uint8_t g_retries = 0;

// User buttons D1, D2 and D4 (active LOW). XIAO ESP32-S3 pins_arduino.h: D1 = GPIO 2 (line 35),
// D2 = GPIO 3 (line 36), D4 = GPIO 5 (line 38); all are RTC-capable (RTC IO covers GPIO 0..21).
static const gpio_num_t kKeys[3] = {(gpio_num_t)D1, (gpio_num_t)D2, (gpio_num_t)D4};

static void arm_wakeups(uint64_t sleep_s) {
  esp_sleep_enable_timer_wakeup(sleep_s * 1000000ULL);
  uint64_t mask = 0;
  for (int i = 0; i < 3; i++) {
    rtc_gpio_init(kKeys[i]);
    rtc_gpio_set_direction(kKeys[i], RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pulldown_dis(kKeys[i]);
    rtc_gpio_pullup_en(kKeys[i]);  // internal pull-up, kept powered in deep sleep (RTC_PERIPH on)
    mask |= 1ULL << (int)kKeys[i];
  }
  esp_sleep_enable_ext1_wakeup(mask, ESP_EXT1_WAKEUP_ANY_LOW);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
}

void setup() {
  // A people line of up to 1.5 KB arrives in one burst during provisioning (SPEC-0005): enlarge the
  // USB-CDC receive buffer before begin().
  const size_t rxbuf = Serial.setRxBufferSize(2048);
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 2000) delay(10);
  Serial.println("app: start " STR(GIT_HASH));
  if (rxbuf == 0) Serial.println("serial: rxbuf FAIL");
  switch (esp_sleep_get_wakeup_cause()) {
    case ESP_SLEEP_WAKEUP_TIMER: Serial.println("wake: timer"); break;
    case ESP_SLEEP_WAKEUP_EXT1: Serial.println("wake: key"); break;
    default: Serial.println("wake: power"); break;
  }

  // Long window (120 s) when no Wi-Fi name is stored or D1 is held at boot (GPIO 2, active LOW).
  // A D1 press that woke the device from deep sleep (manual refresh) does not count as "held".
  pinMode(D1, INPUT_PULLUP);
  delay(5);
  const bool d1_held = digitalRead(D1) == LOW && esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT1;
  app_provision_window(prov_window_ms(app_cfg_has("wifi_ssid"), d1_held));

  // A timer wake while retries are pending is a retry wake; any other wake starts a fresh attempt.
  const bool retry_wake = g_retries > 0 && esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER;
  if (!retry_wake) g_retries = 0;

  static char ssid[40], pass[72], lat[20], lon[20];
  static char people[APP_PEOPLE_MAX + 2];
  static AppPeopleLine plines[APP_PEOPLE_LINES];
  people[0] = '\0';
  const bool people_present = app_cfg_get("people", people, sizeof people);
  const bool people_valid = people_present && app_people_check(people) == PEOPLE_OK;
  if (!people_valid) people[0] = '\0';  // invalid or absent: the screen shows "Inget de narmaste 15 dagarna"
  const bool configured = app_cfg_get("wifi_ssid", ssid, sizeof ssid) && app_cfg_get("lat", lat, sizeof lat) &&
                          app_cfg_get("lon", lon, sizeof lon);
  if (!app_cfg_get("wifi_pass", pass, sizeof pass)) pass[0] = '\0';  // open network

  static SchoolDay school;  // about 1.7 KB
  static NewsList news;     // about 0.6 KB
  AppWeather w;
  AppScreen s;
  memset(&s, 0, sizeof s);
  s.last_ok_min = g_last_ok_min;
  s.news = &news;

  if (!configured) {
    s.status = AS_NOT_CONFIGURED;
  } else if (!app_wifi_connect(ssid, pass, 20000)) {
    s.status = AS_NO_WIFI;
  } else if (!app_ntp_sync(10000)) {
    s.status = AS_NO_CLOCK;
  } else if (!app_fetch_weather(lat, lon, (int64_t)time(nullptr), w)) {
    s.status = AS_NO_WEATHER;
  } else {
    s.status = AS_OK;
    s.weather = &w;
  }
  // Children's school days (SPEC-0006): needs a valid clock; the feeds are read only while Wi-Fi is up and the
  // clock was just synchronised. A failed feed never triggers a retry wake by itself.
  {
    const bool have_clock = app_time_valid();
    const bool online = s.status == AS_OK || s.status == AS_NO_WEATHER;
    app_school_load(school, have_clock, have_clock ? app_local_from_epoch((int64_t)time(nullptr)) : AppLocal(), online);
    s.school = &school;
    app_news_load(news, online);  // headlines; a failed feed is skipped and never triggers a retry
  }
  app_wifi_off();
  memset(ssid, 0, sizeof ssid);
  memset(pass, 0, sizeof pass);

  Serial.print("status: ");
  Serial.println((int)s.status);  // 0 ok, 1 not configured, 2 no wifi, 3 no clock, 4 no weather

  // Failure handling: wake again in 30 min, at most 3 times, then follow the schedule.
  const bool failed = s.status == AS_NO_WIFI || s.status == AS_NO_CLOCK || s.status == AS_NO_WEATHER;
  const bool retry_now = failed && g_retries < kMaxRetries;
  uint64_t sleep_s = retry_now ? kRetrySleepS : kFallbackSleepS;
  if (app_time_valid()) {
    const int64_t now = (int64_t)time(nullptr);
    s.have_time = true;
    s.now = app_local_from_epoch(now);
    s.moon = app_moon_message(now);
    s.people_n = app_people_upcoming(people, s.now.y, s.now.m, s.now.d, plines, APP_PEOPLE_LINES);
    s.people = plines;
    s.celeb = app_people_icon(people, s.now.y, s.now.m, s.now.d);
    Serial.print("people: ");  // status code only, never a name
    if (!people_present) Serial.println("absent");
    else if (!people_valid) Serial.println("invalid");
    else Serial.println(s.people_n);
    if (s.status == AS_OK) g_last_ok_min = (int16_t)(s.now.hh * 60 + s.now.mm);
    if (!retry_now) sleep_s = (uint64_t)(app_next_wake_epoch(now) - now);
  }
  if (retry_now) {
    g_retries++;
    Serial.print("retry: ");
    Serial.print((int)g_retries);
    Serial.println("/3");
  } else {
    g_retries = 0;
  }

  if (failed && retry_wake) {
    Serial.println("app: retry failed, screen unchanged");  // redraw only on success (first failure drew it)
  } else {
    app_draw(s);
    Serial.println("app: drawn");
  }

  Serial.println("app: waiting 60 s before deep sleep");
  delay(kPreSleepMs);
  arm_wakeups(sleep_s);
  Serial.println("app: deep sleep");
  Serial.flush();
  esp_deep_sleep_start();
}

void loop() {}
