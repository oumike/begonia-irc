#include "ui.h"

#include <Arduino.h>
#include <lvgl.h>
#include <time.h>

#include "theme.h"

namespace {

lv_obj_t* header      = nullptr;
lv_obj_t* clockLabel  = nullptr;
lv_obj_t* leftLabel   = nullptr;
lv_obj_t* rightLabel  = nullptr;

lv_obj_t* chat        = nullptr;

lv_obj_t* footer      = nullptr;
lv_obj_t* footerLeft  = nullptr;
lv_obj_t* footerRight = nullptr;

lv_obj_t* prompt      = nullptr;  // bar overlaying the footer while composing
lv_obj_t* promptInput = nullptr;  // one-line textarea

// Footer left segment is composed from these two pieces.
String footerServer  = "Not Connected";
String footerChannel = "";

// --- Modal list state ---
lv_obj_t*    menuBox  = nullptr;   // full-screen overlay; nullptr when closed
lv_obj_t*    menuList = nullptr;   // scrollable list of item buttons
int              menuCount = 0;
int              menuSel   = 0;
ui::MenuSelectCb menuCb    = nullptr;

constexpr uint32_t MAX_LINES = 150;  // ring cap to bound memory

// Active chat body font (user-selectable). Default matches the historical look.
const lv_font_t* chatFont = &lv_font_montserrat_14;

const lv_font_t* fontForLevel(int level) {
    switch (level) {
        case 0:  return &lv_font_montserrat_10;  // Small
        case 1:  return &lv_font_montserrat_12;  // Medium
        case 3:  return &lv_font_montserrat_18;  // X-Large
        case 2:                                  // Large
        default: return &lv_font_montserrat_14;
    }
}

// Palette for per-nick colors: distinct, readable on the dark-navy background.
const uint32_t NICK_COLORS[] = {
    0xE06C75, 0xE5C07B, 0x98C379, 0x56B6C2, 0x61AFEF, 0xC678DD,
    0xD19A66, 0x5FB3B3, 0xF5A0A0, 0x88C0D0, 0xB48EAD, 0xA3BE8C,
};

lv_color_t colorFor(LineStyle style) {
    switch (style) {
        case LINE_SELF:      return COL_SELF;
        case LINE_SYSTEM:    return COL_MUTED;
        case LINE_ERROR:     return COL_ERROR;
        case LINE_HIGHLIGHT: return COL_HILITE;
        case LINE_NORMAL:
        default:             return COL_TEXT;
    }
}

// Shared line-append: creates a wrapped chat label in the given color.
void appendLine(const char* text, lv_color_t color) {
    if (!chat) return;

    lv_obj_t* l = lv_label_create(chat);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, lv_pct(100));
    lv_obj_set_style_text_font(l, chatFont, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_label_set_text(l, text);

    // Bound memory: drop the oldest line once we exceed the cap.
    if (lv_obj_get_child_cnt(chat) > MAX_LINES) {
        lv_obj_del(lv_obj_get_child(chat, 0));
    }

    lv_obj_scroll_to_view(l, LV_ANIM_OFF);
}

// A borderless, square, padding-free bar helper.
lv_obj_t* makeBar(lv_coord_t y, lv_coord_t h) {
    lv_obj_t* bar = lv_obj_create(lv_scr_act());
    lv_obj_set_pos(bar, 0, y);
    lv_obj_set_size(bar, UI_SCREEN_W, h);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_bg_color(bar, COL_BAR, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(bar, 4, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    return bar;
}

lv_obj_t* makeBarLabel(lv_obj_t* parent, const lv_font_t* font, lv_color_t color) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_label_set_text(l, "");
    return l;
}

// Header clock. Shows wall-clock time (HH:MM:SS, local timezone) once NTP has
// set the system clock; falls back to uptime from boot until then.
void clockTimerCb(lv_timer_t*) {
    char buf[12];
    time_t now = time(nullptr);
    struct tm tm;

    // A plausible epoch (past ~2021) means NTP has landed; before that the RTC
    // is still counting from 0 and localtime would be meaningless.
    if (now > 1609459200 && localtime_r(&now, &tm)) {
        snprintf(buf, sizeof(buf), "%02d:%02d:%02d",
                 tm.tm_hour, tm.tm_min, tm.tm_sec);
    } else {
        uint32_t s = millis() / 1000;
        snprintf(buf, sizeof(buf), "%02u:%02u:%02u",
                 (unsigned)((s / 3600) % 24),
                 (unsigned)((s / 60) % 60),
                 (unsigned)(s % 60));
    }
    lv_label_set_text(clockLabel, buf);
}

// --- Modal list internals ---

// Repaint the selection highlight and keep it in view.
void menuHighlight() {
    if (!menuList) return;
    uint32_t n = lv_obj_get_child_cnt(menuList);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t* btn = lv_obj_get_child(menuList, i);
        bool sel = ((int)i == menuSel);
        lv_obj_set_style_bg_color(btn, sel ? COL_ACCENT : COL_BAR, 0);
        lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
        lv_obj_set_style_text_color(btn, sel ? COL_BG : COL_TEXT, 0);
        if (sel) lv_obj_scroll_to_view(btn, LV_ANIM_ON);
    }
}

void menuDestroy() {
    if (menuBox) lv_obj_del(menuBox);
    menuBox   = nullptr;
    menuList  = nullptr;
    menuCount = 0;
    menuCb    = nullptr;
}

// Tear the menu down first, then fire the callback, so menuActive() is false
// and the screen is clean while the callback runs (it may add lines, connect…).
void menuFire(int index) {
    ui::MenuSelectCb cb = menuCb;
    menuDestroy();
    if (cb) cb(index);
}

void menuItemClicked(lv_event_t* e) {
    lv_obj_t* btn = lv_event_get_target(e);
    menuFire((int)lv_obj_get_index(btn));  // child position == item index
}

}  // namespace

namespace ui {

void begin() {
    lv_obj_t* scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, COL_BG, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);

    // --- Header bar ---
    header = makeBar(0, UI_HEADER_H);
    lv_obj_set_style_border_side(header, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(header, COL_BAR_LINE, 0);
    lv_obj_set_style_border_width(header, 1, 0);

    leftLabel = makeBarLabel(header, &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(leftLabel, LV_ALIGN_LEFT_MID, 0, 0);

    clockLabel = makeBarLabel(header, &lv_font_montserrat_16, COL_ACCENT);
    lv_obj_align(clockLabel, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_text(clockLabel, "00:00:00");

    rightLabel = makeBarLabel(header, &lv_font_montserrat_12, COL_TEXT);
    lv_obj_align(rightLabel, LV_ALIGN_RIGHT_MID, 0, 0);

    lv_timer_create(clockTimerCb, 1000, nullptr);

    // --- Chat log (scrollable flex column) ---
    chat = lv_obj_create(scr);
    lv_obj_set_pos(chat, 0, UI_HEADER_H);
    lv_obj_set_size(chat, UI_SCREEN_W, UI_SCREEN_H - UI_HEADER_H - UI_FOOTER_H);
    lv_obj_set_style_radius(chat, 0, 0);
    lv_obj_set_style_border_width(chat, 0, 0);
    lv_obj_set_style_bg_color(chat, COL_BG, 0);
    lv_obj_set_style_bg_opa(chat, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(chat, 4, 0);
    lv_obj_set_style_pad_row(chat, 2, 0);
    lv_obj_set_flex_flow(chat, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(chat, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START);
    lv_obj_set_scrollbar_mode(chat, LV_SCROLLBAR_MODE_AUTO);

    // --- Footer bar ---
    footer = makeBar(UI_SCREEN_H - UI_FOOTER_H, UI_FOOTER_H);
    lv_obj_set_style_border_side(footer, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_color(footer, COL_BAR_LINE, 0);
    lv_obj_set_style_border_width(footer, 1, 0);

    footerLeft = makeBarLabel(footer, &lv_font_montserrat_12, COL_ACCENT);
    lv_obj_align(footerLeft, LV_ALIGN_LEFT_MID, 0, 0);

    footerRight = makeBarLabel(footer, &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(footerRight, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_label_set_text(footerRight, "[Enter] type");

    // --- Compose prompt (hidden until Enter) ---
    prompt = makeBar(UI_SCREEN_H - UI_FOOTER_H, UI_FOOTER_H);
    lv_obj_set_style_bg_color(prompt, COL_BAR_LINE, 0);
    lv_obj_set_style_pad_all(prompt, 2, 0);
    lv_obj_add_flag(prompt, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t* caret = makeBarLabel(prompt, &lv_font_montserrat_14, COL_ACCENT);
    lv_label_set_text(caret, ">");
    lv_obj_align(caret, LV_ALIGN_LEFT_MID, 2, 0);

    promptInput = lv_textarea_create(prompt);
    lv_textarea_set_one_line(promptInput, true);
    lv_textarea_set_placeholder_text(promptInput, "message or /command");
    lv_obj_set_size(promptInput, UI_SCREEN_W - 20, UI_FOOTER_H - 4);
    lv_obj_align(promptInput, LV_ALIGN_LEFT_MID, 14, 0);
    lv_obj_set_style_radius(promptInput, 0, 0);
    lv_obj_set_style_border_width(promptInput, 0, 0);
    lv_obj_set_style_bg_opa(promptInput, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(promptInput, 1, 0);
    lv_obj_set_style_text_font(promptInput, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(promptInput, COL_TEXT, 0);
}

void addLine(const char* text, LineStyle style) {
    appendLine(text, colorFor(style));
}

void addUserLine(const char* text, uint32_t rgb) {
    appendLine(text, lv_color_hex(rgb));
}

uint32_t nickColor(const char* nick) {
    uint32_t h = 5381;  // djb2
    for (const char* p = nick; *p; ++p) h = ((h << 5) + h) + (uint8_t)*p;
    return NICK_COLORS[h % (sizeof(NICK_COLORS) / sizeof(NICK_COLORS[0]))];
}

void setChatFontLevel(int level) {
    chatFont = fontForLevel(level);
    if (!chat) return;
    uint32_t n = lv_obj_get_child_cnt(chat);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_set_style_text_font(lv_obj_get_child(chat, i), chatFont, 0);
    }
}

void setHeaderLeft(const char* text)  { if (leftLabel)  lv_label_set_text(leftLabel, text); }
void setHeaderRight(const char* text) { if (rightLabel) lv_label_set_text(rightLabel, text); }

namespace {
void renderFooterLeft() {
    if (!footerLeft) return;
    String s = footerServer;
    if (footerChannel.length()) s += "  " + footerChannel;
    lv_label_set_text(footerLeft, s.c_str());
}
}  // namespace

void setFooterServer(const char* server) {
    footerServer = server ? server : "";
    renderFooterLeft();
}

void setFooter(const char* channel, const char* hint) {
    footerChannel = channel ? channel : "";
    renderFooterLeft();
    if (footerRight) lv_label_set_text(footerRight, hint ? hint : "");
}

void chatScroll(int dy) {
    if (chat) lv_obj_scroll_by(chat, 0, dy, LV_ANIM_ON);
}

bool promptActive() {
    return prompt && !lv_obj_has_flag(prompt, LV_OBJ_FLAG_HIDDEN);
}

void openPrompt() {
    if (!prompt) return;
    lv_textarea_set_text(promptInput, "");
    lv_obj_clear_flag(prompt, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(prompt);
}

void closePrompt() {
    if (!prompt) return;
    lv_textarea_set_text(promptInput, "");
    lv_obj_add_flag(prompt, LV_OBJ_FLAG_HIDDEN);
}

void promptAddChar(char c)   { if (promptInput) lv_textarea_add_char(promptInput, (uint32_t)c); }
void promptBackspace()       { if (promptInput) lv_textarea_del_char(promptInput); }
const char* promptText()     { return promptInput ? lv_textarea_get_text(promptInput) : ""; }

// --- Modal selectable list ---

void openMenu(const char* title, const char* const* items, int count, MenuSelectCb cb) {
    menuDestroy();  // replace any existing menu without firing its callback
    menuCb    = cb;
    menuCount = count;
    menuSel   = 0;

    menuBox = lv_obj_create(lv_scr_act());
    lv_obj_set_pos(menuBox, 0, 0);
    lv_obj_set_size(menuBox, UI_SCREEN_W, UI_SCREEN_H);
    lv_obj_set_style_radius(menuBox, 0, 0);
    lv_obj_set_style_border_width(menuBox, 0, 0);
    lv_obj_set_style_bg_color(menuBox, COL_BG, 0);
    lv_obj_set_style_bg_opa(menuBox, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(menuBox, 4, 0);
    lv_obj_set_flex_flow(menuBox, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(menuBox, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* t = lv_label_create(menuBox);
    lv_obj_set_style_text_font(t, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(t, COL_ACCENT, 0);
    lv_obj_set_style_pad_bottom(t, 2, 0);
    lv_label_set_text(t, title ? title : "");

    menuList = lv_list_create(menuBox);
    lv_obj_set_width(menuList, lv_pct(100));
    lv_obj_set_flex_grow(menuList, 1);
    lv_obj_set_style_radius(menuList, 0, 0);
    lv_obj_set_style_border_width(menuList, 0, 0);
    lv_obj_set_style_bg_color(menuList, COL_BG, 0);
    lv_obj_set_style_pad_all(menuList, 0, 0);
    lv_obj_set_style_pad_row(menuList, 2, 0);

    for (int i = 0; i < count; i++) {
        lv_obj_t* btn = lv_list_add_btn(menuList, NULL, items[i]);
        lv_obj_set_style_text_font(btn, &lv_font_montserrat_14, 0);
        lv_obj_set_style_radius(btn, 0, 0);
        lv_obj_add_event_cb(btn, menuItemClicked, LV_EVENT_CLICKED, NULL);
    }

    menuHighlight();
    lv_obj_move_foreground(menuBox);
}

bool menuActive() { return menuBox != nullptr; }

void menuMoveUp() {
    if (!menuBox || menuCount == 0) return;
    if (menuSel > 0) menuSel--;
    menuHighlight();
}

void menuMoveDown() {
    if (!menuBox || menuCount == 0) return;
    if (menuSel < menuCount - 1) menuSel++;
    menuHighlight();
}

void menuActivate() { if (menuBox) menuFire(menuSel); }
void menuCancel()   { if (menuBox) menuFire(-1); }

}  // namespace ui
