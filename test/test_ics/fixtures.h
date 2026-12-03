// Synthetic ICS fixtures only. All titles, dates and times are invented.
// Calendar anchors: Mon 2026-10-05, Mon 2026-10-26 (day after DST end),
// Mon 2027-03-29 (day after DST start).
#pragma once

#define HDR "BEGIN:VCALENDAR\nVERSION:2.0\nPRODID:-//synthetic//EN\n"
#define FTR "END:VCALENDAR\n"
#define EV(...) "BEGIN:VEVENT\n" __VA_ARGS__ "END:VEVENT\n"
#define TZ ";TZID=Europe/Helsinki"

// Weekly Monday 08:15-09:00 from 2026-10-05.
#define LESSON_START "DTSTART" TZ ":20261005T081500\nDTEND" TZ ":20261005T090000\n"
#define TITLE_MATH "SUMMARY:Testlektion A\n"
