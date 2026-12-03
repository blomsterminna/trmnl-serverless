// SPEC-0006 school holidays: a static table in firmware (pure logic, host-tested).
// Turku basic education 2026-2027:
// https://turku.fi/paivahoito-ja-koulutus/perusopetus/peruskoulut-ja-palvelut/tyo-ja-loma-ajat
// The end of Sommarlov (2027-08-10) is to be confirmed by the maintainer.
#pragma once
#include <stdint.h>

// Day numbers count from 2000-01-01 (ics_days_from_civil). Returns the Swedish holiday name or nullptr.
const char* app_holiday_name(int32_t day);
// Monday to Friday and not a holiday.
bool app_is_school_day(int32_t day);
// First school day strictly after `day` (weekends and holidays skipped; bounded search of 400 days).
int32_t app_next_school_day(int32_t day);
