#include "app/app_weather.h"

namespace {
bool rain_icon(AppIcon i) { return i == IC_RAIN || i == IC_SHOWERS || i == IC_THUNDER || i == IC_SLEET; }
}  // namespace

AppClothing app_clothing(const AppWeather& w) {
  const AppIcon ic = app_symbol_icon(w.symbol);
  const bool wet = rain_icon(ic);
  const bool snow = ic == IC_SNOW || (w.precip >= 0.2 && w.temp <= 0.5 && !wet);
  const bool rain = wet || w.precip >= 0.2;
  if (w.feels <= -10) return CL_VERY_COLD;
  if (snow) return CL_SNOW;
  if (rain) return CL_RAIN;
  if (w.wind >= 10) return CL_WINDY;
  if (w.feels <= 0) return CL_COLD;
  if (w.feels <= 10) return CL_COOL;
  if (w.feels <= 18) return CL_MILD;
  return CL_WARM;
}

bool app_rain_gear(const AppWeather& w) {
  const AppClothing c = app_clothing(w);
  return w.pop >= 60 && c != CL_RAIN && c != CL_SNOW;
}

bool app_halt_hour(float temp, float prec, int symbol) {
  if (temp != temp) return false;  // NaN
  if (temp < -3.0f || temp > 2.0f) return false;
  const bool wet = (prec == prec && prec > 0.0f);
  return wet || app_symbol_sleet(symbol);
}
