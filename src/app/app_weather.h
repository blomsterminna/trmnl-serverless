// SPEC-0005 weather summary, clothing hint and the slippery-road rule (pure logic).
#pragma once
#include "app/app_symbol.h"
#include "app/app_text_sv.h"

struct AppWeather {
  double temp, feels, wind, precip;  // current hour: deg C, deg C, m/s, mm (precip 0 when FMI sends NaN)
  double tmin, tmax;                 // rest of the local day, deg C
  double precip12;                   // sum of Precipitation1h over the next 12 h, mm
  int symbol;                        // WeatherSymbol3 of the current hour
  int pop;                           // max PoP over the next 12 h, percent
  bool halt;                         // slippery-road rule met in the next 12 h
};

// First matching fixed rule: very cold, snow, rain, wind, then temperature bands.
// Sleet, showers and thunder count as rain.
AppClothing app_clothing(const AppWeather& w);

// Extra "bring rain gear" line: max PoP next 12 h >= 60 % and the class is neither rain nor snow.
bool app_rain_gear(const AppWeather& w);

// One hour: -3 <= temp <= +2 and (prec > 0 or a sleet symbol). NaN prec or temp never triggers by itself.
bool app_halt_hour(float temp, float prec, int symbol);
