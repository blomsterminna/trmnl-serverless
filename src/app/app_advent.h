// SPEC-0005 Amendment 2: advent movement calendar ("Dagens lucka"), 1-24 December. Pure logic, host-tested.
// A fixed table in firmware: no network, no personal names, Latin-1 only (plain hyphen).
#pragma once
#include "app/app_wrap.h"

enum AdventIcon : unsigned char {
  AI_STAR, AI_SNOWFLAKE, AI_CANDLE, AI_HEART, AI_MITTEN, AI_GINGERBREAD, AI_TOMTE, AI_JULGUBBE, AI_TREE
};

struct AdventEntry {
  unsigned char icon;  // AdventIcon
  const char* text;    // Swedish, UTF-8 within Latin-1
};

const int ADVENT_DAYS = 24;
const AdventEntry& app_advent_day(int day);                    // day 1..24
const AdventEntry* app_advent_entry(int month, int day);       // nullptr unless 1-24 December

// Two-line wrap with a narrower first line (the icon sits at its start). Returns 1 or 2 lines, or 0 when the text
// does not fit (never cut).
int app_advent_wrap(const char* text, int w1, int w2, AppWidthFn fn, void* ctx, char (*lines)[APP_WRAP_LINE_MAX]);

// Door decoration levels. The door frame and the day number are always drawn; space decides the rest.
// Dropped in this order when space is short: holly, light dots, bow.
enum AdventLevel : signed char { ADV_NONE = -1, ADV_DOOR = 0, ADV_BOW = 1, ADV_LIGHTS = 2, ADV_FULL = 3 };

const int ADV_TEXT_H = 40;  // two 9 pt lines, 19 px step
struct AdventShape {
  int over;        // bow height above the top edge
  int pad_top;     // top edge to the first text line
  int pad_bottom;  // last text line to the bottom edge (holly zone at the full level)
  int height() const { return pad_top + ADV_TEXT_H + pad_bottom; }
  int total() const { return over + height(); }  // vertical space used in the column
};
AdventShape app_advent_shape(AdventLevel level);

// Rows of the top-right column below the clothing hint, in priority order:
// Halt! > Dagens lucka (door, at least the smallest level) > rain-gear line > Fullmåne. Leftover room goes to the
// door decoration. Nothing is cut: an item that does not fit is dropped as a whole.
const int ADV_ROW_HALT = 20, ADV_ROW_RAIN = 19, ADV_ROW_MOON = 20;
struct AdventPlan {
  bool halt, advent, rain, moon;
  AdventLevel level;  // valid when advent
};
AdventPlan app_advent_plan(int room, bool want_halt, bool want_advent, bool want_rain, bool want_moon);
