#pragma once

#include <lvgl.h>

// begonia-irc palette. The colors are runtime-selectable (see the themes below),
// so the COL_* names resolve to the active palette's fields. Per-nick chat colors
// are separate (see ui.cpp) and are not part of the theme.

struct BegoniaPalette {
    lv_color_t bg;        // main chat background
    lv_color_t bar;       // header / footer / tab bars
    lv_color_t barLine;   // hairline between a bar and the chat
    lv_color_t text;      // primary text
    lv_color_t muted;     // secondary / chrome text
    lv_color_t accent;    // accent (clock, prompt, active tab)
    lv_color_t self;      // your own messages
    lv_color_t error;     // errors
    lv_color_t hilite;    // highlights / mentions / unread tabs
};

extern BegoniaPalette gPalette;

#define COL_BG        (gPalette.bg)
#define COL_BAR       (gPalette.bar)
#define COL_BAR_LINE  (gPalette.barLine)
#define COL_TEXT      (gPalette.text)
#define COL_MUTED     (gPalette.muted)
#define COL_ACCENT    (gPalette.accent)
#define COL_SELF      (gPalette.self)
#define COL_ERROR     (gPalette.error)
#define COL_HILITE    (gPalette.hilite)

namespace theme {
enum Id { DARK = 0, LIGHT = 1, BLACK = 2 };
// Load the palette for a theme id. Call before ui::begin() (and to change theme,
// on the next boot). Unknown ids fall back to DARK.
void apply(int id);
}  // namespace theme

// Layout geometry (landscape 320x240).
#define UI_SCREEN_W   320
#define UI_SCREEN_H   240
#define UI_HEADER_H   24
#define UI_TABBAR_H   20   // channel tabs, directly under the header
#define UI_FOOTER_H   24
