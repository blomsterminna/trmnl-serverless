#include "app/app_text_sv.h"

static const char* const kWeekdays[7] = {
    "S\303\266ndag", "M\303\245ndag", "Tisdag", "Onsdag", "Torsdag", "Fredag", "L\303\266rdag"};
static const char* const kMonths[12] = {"januari", "februari", "mars",      "april",   "maj",      "juni",
                                        "juli",    "augusti",  "september", "oktober", "november", "december"};

const char* sv_weekday(int wd) { return (wd >= 0 && wd < 7) ? kWeekdays[wd] : ""; }
const char* sv_month(int m) { return (m >= 1 && m <= 12) ? kMonths[m - 1] : ""; }

static const char* const kClothing[CL_COUNT] = {
    "Mycket kallt: tjock overall, m\303\266ssa, vantar",
    "Sn\303\266: varma st\303\266vlar och vantar",
    "Regn: regnkl\303\244der och st\303\266vlar",
    "Bl\303\245sigt: vindt\303\244t jacka",
    "Kallt: vinterjacka, m\303\266ssa, vantar",
    "Svalt: jacka och m\303\266ssa",
    "Milt: tunn jacka",
    "Varmt: l\303\244tta kl\303\244der"};

const char* sv_clothing(AppClothing c) { return (c < CL_COUNT) ? kClothing[c] : ""; }

const char* const SV_NOT_CONFIGURED = "Ej konfigurerad";
const char* const SV_NO_WIFI = "Ingen Wi-Fi";
const char* const SV_NO_CLOCK = "Ingen klocka";
const char* const SV_NO_WEATHER = "Inget v\303\244der";
const char* const SV_FEELS_LIKE = "K\303\244nns som";
const char* const SV_LAST_UPDATED = "Senast uppdaterad";
const char* const SV_ATTRIBUTION = "K\303\244lla: Meteorologiska institutet, CC BY 4.0";
const char* const SV_TODAY = "Idag";
const char* const SV_WIND = "Vind";
const char* const SV_RAIN_RISK = "Regnrisk";
const char* const SV_HALT = "Halt! Risk f\303\266r halka";
const char* const SV_MOON_TONIGHT = "Fullm\303\245ne i natt";
const char* const SV_MOON_TOMORROW = "Fullm\303\245ne i morgon";
const char* const SV_RAIN_GEAR = "Ta med regnkl\303\244der";
const char* const SV_UPCOMING = "Kommande";
const char* const SV_STORM = "Storm";
const char* const SV_NOTHING_SOON = "Inget de n\303\244rmaste 15 dagarna";
const char* const SV_NO_DATA = "Ingen data";
const char* const SV_ALL = "Alla:";
const char* const SV_FAMILY_NO_DATA = "Familjekalender: ingen data";
const char* const SV_NEWS = "Nyheter";
