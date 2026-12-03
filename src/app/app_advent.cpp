#include "app/app_advent.h"
#include <string.h>

namespace {
const AdventEntry kTable[ADVENT_DAYS] = {
    {AI_STAR, "Hoppa j\303\244mfota 24 g\303\245nger - alla fem!"},
    {AI_TOMTE, "Tomten har flyttat in! Smyg som en tomte."},
    {AI_SNOWFLAKE, "G\303\266r sn\303\266\303\244nglar - eller golv\303\244nglar inne!"},
    {AI_MITTEN, "Kasta sn\303\266boll p\303\245 ett m\303\245l - 10 tr\303\244ffar!"},
    {AI_STAR, "St\303\245 p\303\245 ett ben och r\303\244kna till 20!"},
    {AI_CANDLE, "Sj\303\244lvst\303\244ndighetsdagen - marschera i takt!"},
    {AI_SNOWFLAKE, "Djurpromenad: bj\303\266rn, kanin och krabba!"},
    {AI_TOMTE, "Tomten sm\303\266g ut - f\303\266lj sp\303\245ren i sn\303\266n!"},
    {AI_HEART, "Dansa till en juls\303\245ng - alla med!"},
    {AI_GINGERBREAD, "Grodhopp medan pepparkakorna gr\303\244ddas!"},
    {AI_MITTEN, "Kurrag\303\266mma ute med reflexer!"},
    {AI_MITTEN, "Inget d\303\245ligt v\303\244der - 15 min ute \303\244nd\303\245!"},
    {AI_CANDLE, "Glad Lucia! G\303\245 lucit\303\245g i l\303\245ngsam takt."},
    {AI_STAR, "Hoppa hage - rita rutor i sn\303\266n!"},
    {AI_TOMTE, "Tomtens lapp: G\303\266r 10 stj\303\244rnhopp ihop!"},
    {AI_SNOWFLAKE, "Kv\303\244llspromenad - hitta tre stj\303\244rnor!"},
    {AI_HEART, "Str\303\244ck dig mot taket, sen ner till t\303\245rna!"},
    {AI_STAR, "Sista skoldagen - segerdans i k\303\266ket!"},
    {AI_MITTEN, "Jullovet b\303\266rjar - pulka eller skridskor!"},
    {AI_TOMTE, "Tomten tr\303\244nar: hinderbana i vardagsrummet!"},
    {AI_CANDLE, "L\303\244ngsta natten - ficklampsjakt ute!"},
    {AI_TREE, "Kl\303\244 granen p\303\245 t\303\245 - str\303\244ck dig h\303\266gt!"},
    {AI_TOMTE, "Tomten packar sl\303\244den - b\303\244r paket i stafett!"},
    {AI_JULGUBBE, "Julgubben kommer! Dansa runt granen."},
};

void copy(char* dst, const char* s, size_t n) {
  if (n >= APP_WRAP_LINE_MAX) n = APP_WRAP_LINE_MAX - 1;
  memcpy(dst, s, n);
  dst[n] = '\0';
}
}  // namespace

const AdventEntry& app_advent_day(int day) { return kTable[(day >= 1 && day <= ADVENT_DAYS) ? day - 1 : 0]; }

const AdventEntry* app_advent_entry(int month, int day) {
  if (month != 12 || day < 1 || day > ADVENT_DAYS) return nullptr;
  return &kTable[day - 1];
}

int app_advent_wrap(const char* text, int w1, int w2, AppWidthFn fn, void* ctx, char (*lines)[APP_WRAP_LINE_MAX]) {
  const size_t n = strlen(text);
  if (fn(text, n, ctx) <= w1) {
    copy(lines[0], text, n);
    return 1;
  }
  size_t best = 0;  // longest prefix ending before a space that fits the first line
  for (size_t i = 0; i < n; i++) {
    if (text[i] != ' ') continue;
    if (fn(text, i, ctx) <= w1) best = i;
    else break;
  }
  if (best == 0) return 0;
  const char* rest = text + best;
  while (*rest == ' ') rest++;
  const size_t rn = strlen(rest);
  if (rn == 0 || fn(rest, rn, ctx) > w2) return 0;
  copy(lines[0], text, best);
  copy(lines[1], rest, rn);
  return 2;
}

AdventShape app_advent_shape(AdventLevel level) {
  AdventShape s;
  switch (level) {
    case ADV_FULL: s.over = 6; s.pad_top = 5; s.pad_bottom = 11; break;  // bow, lights, holly
    case ADV_LIGHTS: s.over = 6; s.pad_top = 5; s.pad_bottom = 3; break; // bow and lights
    case ADV_BOW: s.over = 6; s.pad_top = 3; s.pad_bottom = 3; break;    // bow
    default: s.over = 0; s.pad_top = 3; s.pad_bottom = 3; break;         // door and number only
  }
  return s;
}

AdventPlan app_advent_plan(int room, bool want_halt, bool want_advent, bool want_rain, bool want_moon) {
  AdventPlan p;
  p.halt = p.advent = p.rain = p.moon = false;
  p.level = ADV_NONE;
  int r = room;
  if (want_halt && r >= ADV_ROW_HALT) {
    p.halt = true;
    r -= ADV_ROW_HALT;
  }
  const int door_min = app_advent_shape(ADV_DOOR).total();
  if (want_advent && r >= door_min) {
    p.advent = true;
    r -= door_min;
  }
  if (want_rain && r >= ADV_ROW_RAIN) {
    p.rain = true;
    r -= ADV_ROW_RAIN;
  }
  if (want_moon && r >= ADV_ROW_MOON) {
    p.moon = true;
    r -= ADV_ROW_MOON;
  }
  if (p.advent) {
    const int budget = door_min + r;
    p.level = ADV_DOOR;
    static const AdventLevel up[3] = {ADV_BOW, ADV_LIGHTS, ADV_FULL};
    for (int i = 0; i < 3; i++) {
      if (app_advent_shape(up[i]).total() <= budget) p.level = up[i];
    }
  }
  return p;
}
