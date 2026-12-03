// SPEC-0005 weather icons drawn from simple shapes (device only). No artwork, no icon font.
#pragma once
#ifdef ARDUINO
#include <TFT_eSPI.h>
#include "app/app_advent.h"
#include "app/app_people.h"
#include "app/app_symbol.h"

const int APP_ICON_SIZE = 64;
void app_draw_icon(EPaper& e, AppIcon icon, int x, int y);  // 64 x 64 box with top-left corner (x, y)
void app_draw_warning(EPaper& e, int x, int y);              // 20 x 20 warning triangle with "!"
const int APP_CELEB_SIZE = 28;
// Celebration and season icons on a 28 x 28 box (SPEC-0005 Amendment 1); CE_NONE draws nothing.
void app_draw_celebration(EPaper& e, AppCeleb c, int x, int y);
const int APP_ADVENT_ICON = 20;
// Advent day icons on a 20 x 20 box (simple shapes, no artwork).
void app_draw_advent_icon(EPaper& e, AdventIcon icon, int x, int y);
// Dagens lucka door shape at (x, y) = top-left of the frame, width w, height h, for a decoration level.
// Draws the arched door, the string and the empty tag circle, plus bow, light dots and holly as the level allows.
// Returns the tag centre through (cx, cy) so the caller can print the day number inside.
void app_draw_advent_door(EPaper& e, int x, int y, int w, int h, AdventLevel level, int* cx, int* cy);
#endif
