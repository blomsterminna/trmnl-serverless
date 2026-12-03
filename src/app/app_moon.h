// SPEC-0005 moon phase computed on the device, no network (pure logic).
// Algorithm: Jean Meeus, "Astronomical Algorithms", 2nd ed., chapter 49 (phases of the Moon),
// full moon: mean phase, Table 49.A periodic terms and the planetary arguments A1..A14.
// JDE (dynamical time) is converted to UT with a constant DeltaT of 69 s.
#pragma once
#include <stdint.h>

// Full moon number n (n = 0: January 2000). Epoch seconds UTC.
int64_t app_full_moon_epoch(int n);
// Number of the full moon nearest to the given time.
int app_full_moon_near(int64_t epoch_s);

enum AppMoon : unsigned char { MOON_NONE, MOON_TONIGHT, MOON_TOMORROW };
// "Night of date D" is the 24 h from D 12:00 to D+1 12:00 local time, D = today (local).
// Full moon inside today's block: MOON_TONIGHT; inside the next block: MOON_TOMORROW.
AppMoon app_moon_message(int64_t now_epoch_s);
