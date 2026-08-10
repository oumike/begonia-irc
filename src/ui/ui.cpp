#include "ui.h"

#include <Arduino.h>
#include <lvgl.h>
#include <time.h>
#include <vector>

#include "theme.h"

namespace {

lv_obj_t* header      = nullptr;
lv_obj_t* clockLabel  = nullptr;
lv_obj_t* leftLabel   = nullptr;
lv_obj_t* rightLabel  = nullptr;

// --- Channel tabs / buffers ---
// Each buffer is a channel (or the "status" buffer at index 0) with its own
// scrollable message column and a tab in the bar. Only the active buffer's
// column is visible.
struct Buffer {
    String    name;    // "status" or "#channel"
    lv_obj_t* cont;    // scrollable message column
    lv_obj_t* tab;     // tab label in the bar
    bool      unread;
};
std::vector<Buffer> buffers;
int       activeIdx = 0;
lv_obj_t* tabbar    = nullptr;
bool      blinkOn   = false;  // toggled by a timer to blink unread tabs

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

// --- Buffer / tab internals ---

void setActive(int idx);
void renderTabs();

bool isChannelName(const String& n) {
    return n.length() && (n[0] == '#' || n[0] == '&');
}

int findBuffer(const char* name) {
    for (size_t i = 0; i < buffers.size(); i++) {
        if (buffers[i].name == name) return (int)i;
    }
    return -1;
}

// The scrollable message column for one buffer, sized to the chat area.
lv_obj_t* makeChatContainer() {
    lv_obj_t* c = lv_obj_create(lv_scr_act());
    lv_obj_set_pos(c, 0, UI_HEADER_H + UI_TABBAR_H);
    lv_obj_set_size(c, UI_SCREEN_W,
                    UI_SCREEN_H - UI_HEADER_H - UI_TABBAR_H - UI_FOOTER_H);
    lv_obj_set_style_radius(c, 0, 0);
    lv_obj_set_style_border_width(c, 0, 0);
    lv_obj_set_style_bg_color(c, COL_BG, 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(c, 4, 0);
    lv_obj_set_style_pad_row(c, 2, 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START);
    lv_obj_set_scrollbar_mode(c, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_add_flag(c, LV_OBJ_FLAG_HIDDEN);  // shown when activated
    return c;
}

void tabClicked(lv_event_t* e) {
    lv_obj_t* tab = lv_event_get_target(e);
    for (size_t i = 0; i < buffers.size(); i++) {
        if (buffers[i].tab == tab) { setActive((int)i); return; }
    }
}

lv_obj_t* makeTab() {
    lv_obj_t* t = lv_label_create(tabbar);
    lv_obj_set_style_text_font(t, &lv_font_montserrat_12, 0);
    lv_obj_set_style_pad_hor(t, 4, 0);
    lv_obj_set_style_pad_ver(t, 1, 0);
    lv_obj_set_style_radius(t, 3, 0);
    lv_obj_set_style_bg_color(t, COL_ACCENT, 0);
    lv_obj_add_flag(t, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(t, tabClicked, LV_EVENT_CLICKED, NULL);
    return t;
}

int makeBuffer(const char* name) {
    Buffer b;
    b.name   = name;
    b.cont   = makeChatContainer();
    b.tab    = makeTab();
    b.unread = false;
    buffers.push_back(b);
    return (int)buffers.size() - 1;
}

void renderTabs() {
    for (size_t i = 0; i < buffers.size(); i++) {
        Buffer& b = buffers[i];
        String disp = (b.name == "status") ? "*" : b.name;
        lv_label_set_text(b.tab, (String((int)i + 1) + " " + disp).c_str());
        bool active = ((int)i == activeIdx);
        lv_obj_set_style_bg_opa(b.tab, active ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        // Unread tabs blink between amber and muted; active/read tabs are steady.
        lv_color_t txt = active ? COL_BG
                       : (b.unread ? (blinkOn ? COL_HILITE : COL_MUTED) : COL_MUTED);
        lv_obj_set_style_text_color(b.tab, txt, 0);
    }
}

// Toggle the blink phase and repaint the tabs while any are unread.
void blinkTimerCb(lv_timer_t*) {
    bool any = false;
    for (auto& b : buffers) if (b.unread) { any = true; break; }
    if (!any) return;
    blinkOn = !blinkOn;
    renderTabs();
}

void setActive(int idx) {
    if (idx < 0 || idx >= (int)buffers.size()) return;
    activeIdx = idx;
    for (size_t i = 0; i < buffers.size(); i++) {
        if ((int)i == idx) lv_obj_clear_flag(buffers[i].cont, LV_OBJ_FLAG_HIDDEN);
        else               lv_obj_add_flag(buffers[i].cont, LV_OBJ_FLAG_HIDDEN);
    }
    buffers[idx].unread = false;
    renderTabs();
}

// Append a wrapped line to buffer `idx` in the given color.
void appendTo(int idx, const char* text, lv_color_t color) {
    if (idx < 0 || idx >= (int)buffers.size()) return;
    lv_obj_t* cont = buffers[idx].cont;

    lv_obj_t* l = lv_label_create(cont);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, lv_pct(100));
    lv_obj_set_style_text_font(l, chatFont, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_label_set_text(l, text);

    if (lv_obj_get_child_cnt(cont) > MAX_LINES) {
        lv_obj_del(lv_obj_get_child(cont, 0));
    }

    if (idx == activeIdx) {
        lv_obj_scroll_to_view(l, LV_ANIM_OFF);
    } else if (!buffers[idx].unread) {
        buffers[idx].unread = true;
        blinkOn = true;  // light up immediately, then the timer blinks it
        renderTabs();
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

    // --- Tab bar (channels), directly under the header ---
    tabbar = lv_obj_create(scr);
    lv_obj_set_pos(tabbar, 0, UI_HEADER_H);
    lv_obj_set_size(tabbar, UI_SCREEN_W, UI_TABBAR_H);
    lv_obj_set_style_radius(tabbar, 0, 0);
    lv_obj_set_style_bg_color(tabbar, COL_BAR, 0);
    lv_obj_set_style_bg_opa(tabbar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(tabbar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(tabbar, COL_BAR_LINE, 0);
    lv_obj_set_style_border_width(tabbar, 1, 0);
    lv_obj_set_style_pad_all(tabbar, 1, 0);
    lv_obj_set_style_pad_column(tabbar, 3, 0);
    lv_obj_set_flex_flow(tabbar, LV_FLEX_FLOW_ROW);
    lv_obj_set_scroll_dir(tabbar, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(tabbar, LV_SCROLLBAR_MODE_OFF);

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

    // Status buffer (index 0) — server/system messages live here.
    makeBuffer("status");
    setActive(0);

    lv_timer_create(blinkTimerCb, 450, nullptr);  // blink unread channel tabs
}

void addLine(const char* text, LineStyle style) {
    appendTo(activeIdx, text, colorFor(style));
}

void addUserLine(const char* text, uint32_t rgb) {
    appendTo(activeIdx, text, lv_color_hex(rgb));
}

void addStatus(const char* text, LineStyle style) {
    appendTo(0, text, colorFor(style));
}

void addLineTo(const char* buffer, const char* text, LineStyle style) {
    int idx = findBuffer(buffer);
    appendTo(idx < 0 ? 0 : idx, text, colorFor(style));
}

void addUserLineTo(const char* buffer, const char* text, uint32_t rgb) {
    int idx = findBuffer(buffer);
    appendTo(idx < 0 ? 0 : idx, text, lv_color_hex(rgb));
}

void openBuffer(const char* name) {
    int idx = findBuffer(name);
    if (idx < 0) idx = makeBuffer(name);
    setActive(idx);
}

void closeBuffer(const char* name) {
    int idx = findBuffer(name);
    if (idx <= 0) return;  // 0 = status, can't close; <0 = not found
    lv_obj_del(buffers[idx].cont);
    lv_obj_del(buffers[idx].tab);
    buffers.erase(buffers.begin() + idx);
    if (activeIdx >= idx) activeIdx--;
    setActive(activeIdx < 0 ? 0 : activeIdx);
}

void selectBuffer(int index) { setActive(index); }

const char* activeChannel() {
    if (buffers.empty()) return "";
    const String& n = buffers[activeIdx].name;
    return isChannelName(n) ? n.c_str() : "";
}

uint32_t nickColor(const char* nick) {
    uint32_t h = 5381;  // djb2
    for (const char* p = nick; *p; ++p) h = ((h << 5) + h) + (uint8_t)*p;
    return NICK_COLORS[h % (sizeof(NICK_COLORS) / sizeof(NICK_COLORS[0]))];
}

void setChatFontLevel(int level) {
    chatFont = fontForLevel(level);
    for (auto& b : buffers) {
        uint32_t n = lv_obj_get_child_cnt(b.cont);
        for (uint32_t i = 0; i < n; i++) {
            lv_obj_set_style_text_font(lv_obj_get_child(b.cont, i), chatFont, 0);
        }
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
    if (!buffers.empty()) lv_obj_scroll_by(buffers[activeIdx].cont, 0, dy, LV_ANIM_ON);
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
