// SPEC-0006 children's school days, family items and the pet-walk suggestion (pure logic, host-tested).
// Teachers, groups and rooms are never stored. Nothing here prints or logs.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "app/app_time.h"
#include "ics/ics_types.h"

const int SCHOOL_BOXES = 3;  // wilma1, wilma2, child3 (family calendar only)
const int SCHOOL_MAX_LESSONS = 12;
const int SCHOOL_MAX_ITEMS = 4;
const size_t PERSON_NAME_MAX = 33;

struct SchoolLesson {
  int16_t start_min, end_min;
  char code[14];  // display code, at most 6 characters
};

struct SchoolItem {
  int16_t start_min;
  bool all_day;
  char text[ICS_TITLE_MAX + 1];
};

struct SchoolBox {
  bool present;           // a name is configured
  bool ok;                // data was read from the source
  char name[PERSON_NAME_MAX];
  const char* holiday;    // Wilma boxes: holiday name on the shown day, else nullptr
  int n_lessons, lessons_cut;
  SchoolLesson lessons[SCHOOL_MAX_LESSONS];
  int16_t first_start, last_end;  // first lesson start, last lesson end; -1 when none
  int n_items, items_cut;
  SchoolItem items[SCHOOL_MAX_ITEMS];
  bool exam_next;         // a "Prov..." family item on the next school day
};

struct SchoolDay {
  bool valid;             // a day was chosen (the clock is valid)
  int32_t day, next_day;  // shown day and the next school day after it (day numbers since 2000-01-01)
  int offset;             // shown day minus today, in days
  bool family_cfg;        // a family feed address is configured
  bool family_ok;         // the family feed was read
  SchoolBox box[SCHOOL_BOXES];
  int n_all, all_cut;     // shared "Alla" items
  SchoolItem all[SCHOOL_MAX_ITEMS];
};

// Display code of a SUMMARY: leading letters up to '.', space, '(' or a digit, upper case, mapped by the fixed
// table; unknown codes are the code itself (at most 6 characters); an empty code gives "?".
// *hidden is true for "Varattu" (any case).
void app_subject_code(const char* summary, char* out, size_t cap, bool* hidden);

// Wakes before 12:00 show today; later wakes show the next school day (weekends and holidays skipped).
int32_t app_school_shown_day(const AppLocal& now, int& offset);

void app_school_clear(SchoolDay& d);
// No valid clock: only the configured names, no day. Boxes then say "Ingen data".
void app_names_only(SchoolDay& d, const char* name1, const char* name2, const char* name3);
// Chooses the day and prepares the holiday names. Names are the three configured names ("" = not configured).
void app_school_begin(SchoolDay& d, const AppLocal& now, const char* name1, const char* name2, const char* name3);

// Adds the lessons of the shown day from a Wilma feed's occurrences (box 0 or 1). Hidden lessons are dropped,
// consecutive lessons with the same display code merge at the first start time.
void app_school_add_lessons(SchoolBox& b, const IcsOccurrence* occ, int n, int32_t day);

// Routes family occurrences: "<name>:" prefix (case-insensitive) to that box without the prefix, others to the
// shared list. Items are kept for the shown day; "Prov..." items on the next school day set exam_next.
void app_school_route_family(SchoolDay& d, const IcsOccurrence* occ, int n);

enum AppWalk : unsigned char { WALK_NONE, WALK_CHILD1, WALK_CHILD2 };
// Rule C (afternoon pet walk, children 1 and 2): see SPEC-0006 for the order.
AppWalk app_walk(const SchoolDay& d);
void app_walk_text(const SchoolDay& d, AppWalk w, char* out, size_t cap);  // "Forslag: <name> gar ut med Bud efter skolan"

// Texts for the screen.
void app_fmt_hm(char* out, size_t cap, int minutes);                        // "8.20"
void app_fmt_hours(char* out, size_t cap, int first, int last);             // "8.20-14.20"
void app_school_heading(const SchoolDay& d, char* out, size_t cap);         // "Idag", "Imorgon", "Mandag", ...
// Text for an empty box ("Ingen skola", "Inget idag", ...) or nullptr when the box has content.
const char* app_school_empty_text(const SchoolDay& d, int box, char* buf, size_t cap);
// "! 9.00 title" or "! title" (all-day).
void app_item_line(const SchoolItem& it, char* out, size_t cap);
