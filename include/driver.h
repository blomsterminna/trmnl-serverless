// Seeed_GFX display configuration for the TRMNL 7.5" (OG) DIY kit (SPEC-0002, ADR-0004).
// Source: Seeed_GFX commit 0b13b21f284c9bce3351b394bbd871b688d6aec7 (tag V3.1.0),
//   index.html:662 (the library's own configurator): selecting "TRMNL 7.5" (OG) DIY Kit"
//   (option value 700, index.html:533) emits exactly the two defines below.
//   BOARD_SCREEN_COMBO 502 is handled in User_Setups/Dynamic_Setup.h:280-282 and loads
//   User_Setups/Setup502_Seeed_XIAO_EPaper_7inch5.h (UC8179, 800x480);
//   the EE04 pin map (CS 44, DC 10, BUSY 4, RST 38, ENABLE 43) is in
//   User_Setups/EPaper_Board_Pins_Setups.h.
// Found through User_Setup_Select.h: __has_include("driver.h").
#pragma once
#define BOARD_SCREEN_COMBO 502 // 7.5 inch monochrome ePaper Screen (UC8179)
#define USE_XIAO_EPAPER_DISPLAY_BOARD_EE04
