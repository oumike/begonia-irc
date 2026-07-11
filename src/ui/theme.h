#pragma once

#include <lvgl.h>

// begonia-irc palette: a dark-navy base with soft, low-glare accents
// (One Dark-ish) chosen to be easy on the eyes for long sessions.

#define COL_BG        lv_color_hex(0x0D1B2A)  // main chat background (dark blue)
#define COL_BAR       lv_color_hex(0x132F4C)  // header / footer bars
#define COL_BAR_LINE  lv_color_hex(0x1E3A5F)  // hairline between bar and chat

#define COL_TEXT      lv_color_hex(0xC8D6E5)  // primary text (soft off-white)
#define COL_MUTED     lv_color_hex(0x7A8BA0)  // secondary / chrome text
#define COL_ACCENT    lv_color_hex(0x4EA1D3)  // cyan-blue accent (clock, prompt)
#define COL_SELF      lv_color_hex(0x8FBF7F)  // your own messages (soft green)
#define COL_ERROR     lv_color_hex(0xE0777D)  // errors (soft red)
#define COL_HILITE    lv_color_hex(0xE5B567)  // highlights / mentions (soft amber)

// Layout geometry (landscape 320x240).
#define UI_SCREEN_W   320
#define UI_SCREEN_H   240
#define UI_HEADER_H   24
#define UI_FOOTER_H   24
