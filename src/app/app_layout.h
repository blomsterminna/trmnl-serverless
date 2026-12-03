// SPEC-0005 / Amendments / SPEC-0006 layout numbers shared by the screen code and the host layout-fit tests.
// 800 x 480 panel. Frame safe area: left margin 16 px, right margin 32 px, so content lives in x 24 .. 759
// (8 px inside the 1 px outer frame at x = 16 and x = 767). All values are proposals the owner tunes from the photo.
#pragma once

namespace layout {
// Safe area and frame.
const int kFrameL = 16, kFrameR = 767;     // 1 px outer frame lines
const int kContentL = 24, kContentR = 759; // content (last text pixel)
const int kSplitX = 464;                   // vertical divider left | right

// Top-right column (weather), x 472 .. 759.
const int kRightX = 472;
const int kRightW = 287;
const int kNewsDivY = 272;      // divider weather | news
const int kRightBottom = 270;   // last usable y of the top-right area
const int kDateY = 2;
const int kIconY = 30;                          // weather icon (64 px box)
const int kTempX = 544, kTempY = 28;            // current temperature, Bold 18 pt
const int kFeelsY = 68, kCondY = 94, kTodayY = 120, kWindY = 139, kClothY = 158;
const int kSmallStep = 19;                      // 9 pt line step
const int kClothLines = 2;
const int kClothEnd = kClothY + (kClothLines - 1) * kSmallStep + 21;  // 198: bottom of a two-line hint
// Bottom-left (Kommande), 12 pt.
const int kLeftW = 432;          // line width x 24 .. 456
const int kKommHeadY = 303;      // heading top (divider at y = 300)
const int kKommIconY = 302;      // celebration icon box (28 px) next to the heading
const int kKommLine0 = 330;      // first list line top
const int kKommStep = 24;        // line step
const int kLineCell = 27;        // yAdvance of the 12 pt font: the last line occupies top .. top + 27
// Bottom-right (SPEC-0008 phase 1): "Nyheter" and headlines, x 472 .. 759, the same all year.
const int kNewsHeadY = 275;                       // heading (Bold 12), 3 px under the divider
const int kNewsY0 = 304, kNewsStep = 19, kNewsGap = 3, kNewsCell = 21;  // headlines in 9 pt
const int kNewsBottom = 453;                      // a line cell must end above the footer line (455)
const int kFooterDivY = 455;
const int kFooterTextY = 458;
// Left upper area (SPEC-0006): day heading, up to three boxes side by side, and the shared band.
const int kSchHeadX = 24, kSchHeadY = 2;          // day heading (Bold 12)
const int kSchDivTop = 30;                        // vertical dividers start here
const int kSchNameY = 32, kSchHoursY = 58;        // box name (12 pt) and school hours (9 pt)
const int kSchBodyY = 80, kSchStep = 19;          // body lines (9 pt)
const int kSchBodyEnd = 254;                      // body ends here; horizontal divider at y = 255
const int kSchBandDivY = 255;
const int kSchBandWalk = 258, kSchBandAlla = 279; // shared band rows (9 pt): pet-walk line first, "Alla" second
const int kSchBandW = 432;                        // band text width (x 24 .. 456)
const int kSchAreaX = kFrameL, kSchAreaW = kSplitX - kFrameL;  // boxes share x 16 .. 464
const int kSchPad = 8;
const int kSchItemLines = 4;                      // at most 4 lines of "!" items per box
const int kHolidayLine = 27;                      // holiday name in 12 pt takes this much height
// Dagens lucka door (SPEC-0005 Amendment 2): x 472 .. 759, shapes in app_icons.cpp.
const int kDoorX = 472, kDoorW = 288;
const int kDoorRadiusTop = 14, kDoorRadiusBottom = 6;
const int kTagR = 17, kTagStringX = 21, kTagStringLen = 6;  // number tag: circle r=17 hangs 6 px under the arch
const int kDoorTextX = 512;                       // text block start (right of the tag)
const int kDoorIconW = 24;                        // 20 px icon plus gap at the start of line 1
const int kDoorTextR = 757;                       // last text pixel inside the door (door edge at 759)
const int kDoorLineStep = 19;
}  // namespace layout
