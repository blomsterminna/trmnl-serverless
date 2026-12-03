// SPEC-0005 FMI WeatherSymbol3: icon class, Swedish text and the sleet predicate (pure logic).
// Code table: FMI download service quick guide, section "WeatherSymbol3":
// https://www.ilmatieteenlaitos.fi/latauspalvelun-pikaohje
#pragma once

enum AppIcon : unsigned char {
  IC_CLEAR, IC_PARTLY, IC_CLOUDY, IC_RAIN, IC_SHOWERS, IC_THUNDER, IC_SNOW, IC_SLEET, IC_FOG, IC_COUNT
};

bool app_symbol_known(int code);
AppIcon app_symbol_icon(int code);  // unknown code: IC_CLOUDY
const char* sv_symbol(int code);    // Swedish condition text, "Okant vader" for unknown codes
bool app_symbol_sleet(int code);    // 71-73 and 81-83 (WeatherSymbol3 has no freezing-rain code)
