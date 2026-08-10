#include "theme.h"

BegoniaPalette gPalette;

namespace theme {

void apply(int id) {
    switch (id) {
        case LIGHT:  // Begonia Default Light — soft paper background, dark ink
            gPalette.bg      = lv_color_hex(0xF4F6FB);
            gPalette.bar     = lv_color_hex(0xE3E9F2);
            gPalette.barLine = lv_color_hex(0xC9D4E3);
            gPalette.text    = lv_color_hex(0x1B2A3A);
            gPalette.muted   = lv_color_hex(0x6B7A8D);
            gPalette.accent  = lv_color_hex(0x2E7DB2);
            gPalette.self    = lv_color_hex(0x2E7D4F);
            gPalette.error   = lv_color_hex(0xC0392B);
            gPalette.hilite  = lv_color_hex(0xB8860B);
            break;

        case BLACK:  // Begonia Black — true black, white text, colored accents
            gPalette.bg      = lv_color_hex(0x000000);
            gPalette.bar     = lv_color_hex(0x0A0A0A);
            gPalette.barLine = lv_color_hex(0x2A2A2A);
            gPalette.text    = lv_color_hex(0xFFFFFF);
            gPalette.muted   = lv_color_hex(0x888888);
            gPalette.accent  = lv_color_hex(0x4EA1D3);
            gPalette.self    = lv_color_hex(0x8FBF7F);
            gPalette.error   = lv_color_hex(0xE0777D);
            gPalette.hilite  = lv_color_hex(0xE5B567);
            break;

        case DARK:   // Begonia Default Dark — dark-navy base (original)
        default:
            gPalette.bg      = lv_color_hex(0x0D1B2A);
            gPalette.bar     = lv_color_hex(0x132F4C);
            gPalette.barLine = lv_color_hex(0x1E3A5F);
            gPalette.text    = lv_color_hex(0xC8D6E5);
            gPalette.muted   = lv_color_hex(0x7A8BA0);
            gPalette.accent  = lv_color_hex(0x4EA1D3);
            gPalette.self    = lv_color_hex(0x8FBF7F);
            gPalette.error   = lv_color_hex(0xE0777D);
            gPalette.hilite  = lv_color_hex(0xE5B567);
            break;
    }
}

}  // namespace theme
