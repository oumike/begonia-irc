#include "ui.h"

#include <Arduino.h>
#include <lvgl.h>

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

constexpr uint32_t MAX_LINES = 150;  // ring cap to bound memory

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

// Uptime clock (HH:MM:SS from boot). Placeholder until NTP is wired up.
void clockTimerCb(lv_timer_t*) {
    uint32_t s = millis() / 1000;
    char buf[12];
    snprintf(buf, sizeof(buf), "%02u:%02u:%02u",
             (unsigned)((s / 3600) % 24),
             (unsigned)((s / 60) % 60),
             (unsigned)(s % 60));
    lv_label_set_text(clockLabel, buf);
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
    if (!chat) return;

    lv_obj_t* l = lv_label_create(chat);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, lv_pct(100));
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, colorFor(style), 0);
    lv_label_set_text(l, text);

    // Bound memory: drop the oldest line once we exceed the cap.
    if (lv_obj_get_child_cnt(chat) > MAX_LINES) {
        lv_obj_del(lv_obj_get_child(chat, 0));
    }

    lv_obj_scroll_to_view(l, LV_ANIM_OFF);
}

void setHeaderLeft(const char* text)  { if (leftLabel)  lv_label_set_text(leftLabel, text); }
void setHeaderRight(const char* text) { if (rightLabel) lv_label_set_text(rightLabel, text); }

void setFooter(const char* left, const char* right) {
    if (footerLeft)  lv_label_set_text(footerLeft, left ? left : "");
    if (footerRight) lv_label_set_text(footerRight, right ? right : "");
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
void promptBackspace()       { if (promptInput) lv_textarea_delete_char(promptInput); }
const char* promptText()     { return promptInput ? lv_textarea_get_text(promptInput) : ""; }

}  // namespace ui
