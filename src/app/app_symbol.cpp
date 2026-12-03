#include "app/app_symbol.h"

namespace {
struct Sym {
  int code;
  AppIcon icon;
  const char* text;  // UTF-8 within Latin-1, octal escapes for non-ASCII bytes
};

const Sym kSyms[] = {
    {1, IC_CLEAR, "Klart"},
    {2, IC_PARTLY, "Halvklart"},
    {3, IC_CLOUDY, "Mulet"},
    {21, IC_SHOWERS, "L\303\244tta regnskurar"},
    {22, IC_SHOWERS, "Regnskurar"},
    {23, IC_SHOWERS, "Kraftiga regnskurar"},
    {31, IC_RAIN, "L\303\244tt regn"},
    {32, IC_RAIN, "Regn"},
    {33, IC_RAIN, "Kraftigt regn"},
    {41, IC_SNOW, "L\303\244tta sn\303\266byar"},
    {42, IC_SNOW, "Sn\303\266byar"},
    {43, IC_SNOW, "Kraftiga sn\303\266byar"},
    {51, IC_SNOW, "L\303\244tt sn\303\266fall"},
    {52, IC_SNOW, "Sn\303\266fall"},
    {53, IC_SNOW, "Kraftigt sn\303\266fall"},
    {61, IC_THUNDER, "\303\205skskurar"},
    {62, IC_THUNDER, "Kraftiga \303\245skskurar"},
    {63, IC_THUNDER, "\303\205ska"},
    {64, IC_THUNDER, "Kraftig \303\245ska"},
    {71, IC_SLEET, "L\303\244tta sn\303\266blandade skurar"},
    {72, IC_SLEET, "Sn\303\266blandade skurar"},
    {73, IC_SLEET, "Kraftiga sn\303\266blandade skurar"},
    {81, IC_SLEET, "L\303\244tt sn\303\266blandat regn"},
    {82, IC_SLEET, "Sn\303\266blandat regn"},
    {83, IC_SLEET, "Kraftigt sn\303\266blandat regn"},
    {91, IC_FOG, "Dis"},
    {92, IC_FOG, "Dimma"},
};

const Sym* find(int code) {
  for (unsigned i = 0; i < sizeof kSyms / sizeof kSyms[0]; i++) {
    if (kSyms[i].code == code) return &kSyms[i];
  }
  return nullptr;
}
}  // namespace

bool app_symbol_known(int code) { return find(code) != nullptr; }

AppIcon app_symbol_icon(int code) {
  const Sym* s = find(code);
  return s ? s->icon : IC_CLOUDY;
}

const char* sv_symbol(int code) {
  const Sym* s = find(code);
  return s ? s->text : "Ok\303\244nt v\303\244der";
}

bool app_symbol_sleet(int code) { return (code >= 71 && code <= 73) || (code >= 81 && code <= 83); }
