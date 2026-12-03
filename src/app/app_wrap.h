// SPEC-0004 word wrap for UTF-8 text with an injected width function (pure logic).
#pragma once
#include <stddef.h>

const int APP_WRAP_LINE_MAX = 64;  // bytes per output line including the terminator

// Width in pixels of s[0..len) (UTF-8, not necessarily NUL-terminated).
typedef int (*AppWidthFn)(const char* s, size_t len, void* ctx);

// Wraps text into at most max_lines lines no wider than max_w. Over-long words are broken between
// code points. If text does not fit, the last line ends with "..." (ASCII). Returns the line count.
int app_wrap(const char* text, int max_w, AppWidthFn width, void* ctx, char (*lines)[APP_WRAP_LINE_MAX],
             int max_lines);

// Cuts one line to at most max_w pixels: when it is too wide, trailing code points are removed and "..." is appended
// (never inside a UTF-8 sequence). cap is the size of s (at least 4). Short lines are left alone.
void app_fit_line(char* s, size_t cap, int max_w, AppWidthFn width, void* ctx);
