// SPEC-0004/0005 Swedish UI strings. UTF-8 source text, every code point within Latin-1 (ADR-0005).
// Octal escapes are used for non-ASCII bytes (a hex escape would swallow a following hex letter).
#pragma once

const char* sv_weekday(int wd);  // 0 = Sunday, capitalised ("Söndag")
const char* sv_month(int m);     // 1..12, lower case ("januari")

enum AppClothing : unsigned char {
  CL_VERY_COLD, CL_SNOW, CL_RAIN, CL_WINDY, CL_COLD, CL_COOL, CL_MILD, CL_WARM, CL_COUNT
};
const char* sv_clothing(AppClothing c);

extern const char* const SV_NOT_CONFIGURED;
extern const char* const SV_NO_WIFI;
extern const char* const SV_NO_CLOCK;
extern const char* const SV_NO_WEATHER;
extern const char* const SV_FEELS_LIKE;
extern const char* const SV_LAST_UPDATED;
extern const char* const SV_ATTRIBUTION;
extern const char* const SV_TODAY;
extern const char* const SV_WIND;
extern const char* const SV_RAIN_RISK;
extern const char* const SV_HALT;
extern const char* const SV_MOON_TONIGHT;
extern const char* const SV_MOON_TOMORROW;
extern const char* const SV_RAIN_GEAR;
extern const char* const SV_UPCOMING;
extern const char* const SV_STORM;
extern const char* const SV_NOTHING_SOON;
extern const char* const SV_NEWS;             // "Nyheter"
extern const char* const SV_NO_DATA;          // "Ingen data"
extern const char* const SV_ALL;              // "Alla:"
extern const char* const SV_FAMILY_NO_DATA;   // "Familjekalender: ingen data"
