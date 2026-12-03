// SPEC-0005 birthdays and name days: the "people" key, validation and the 15-day list (pure logic).
// Format: entries joined with '|', each "MMDD;name;year;fiMMDD;svMMDD[;kind]"; the date and year fields may be
// empty. kind: empty or B = birthday (default), A = anniversary (needs MMDD, fi and sv empty, year optional).
// Names are personal data: this module never prints or logs anything.
#pragma once
#include <stddef.h>

const size_t APP_PEOPLE_MAX = 1500;
const int APP_PEOPLE_LINES = 5;  // 12 pt lines in the Kommande area (Amendment 1)

enum PeopleCheck { PEOPLE_OK = 0, PEOPLE_BAD_FORMAT, PEOPLE_BAD_CHARSET, PEOPLE_TOO_LONG };

PeopleCheck app_people_check(const char* people);

enum AppPeopleKind : unsigned char { PK_BIRTHDAY, PK_ANNIVERSARY, PK_NAMEDAY };

struct AppPeopleLine {
  int offset;      // days from today, 0..15
  unsigned char kind;  // AppPeopleKind
  char text[88];   // Swedish, UTF-8 within Latin-1
};

// Every birthday, anniversary and name day from today to today + 15 days, sorted by date (birthdays and
// anniversaries before name days on the same date), at most `max` lines. An invalid string gives 0 lines.
int app_people_upcoming(const char* people, int y, int m, int d, AppPeopleLine* out, int max);

// Celebration or season icon next to the "Kommande" heading. Priority:
// birthday today -> cake; anniversary today -> two hearts; birthday in 1-3 days -> balloons;
// anniversary in 1-3 days -> two hearts; 1-26 December -> Christmas tree; otherwise none.
// Scans the entries itself, so the line cap of app_people_upcoming cannot hide a celebration.
// A missing or invalid list still gives the tree in December.
enum AppCeleb : unsigned char { CE_NONE, CE_CAKE, CE_HEARTS, CE_BALLOONS, CE_TREE };
AppCeleb app_people_icon(const char* people, int y, int m, int d);

// Text for an empty "Kommande" area: "Inget de narmaste 15 dagarna" when the clock is valid and there are
// no lines (missing key, empty key, invalid key or nothing in the window); nullptr otherwise.
const char* app_upcoming_empty_text(int lines, bool have_time);
