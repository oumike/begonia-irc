#pragma once

#include <stdint.h>

// begonia-irc screen: header bar (clock) + chat log + footer bar, plus the
// compose prompt that slides in when the user presses Enter.

enum LineStyle {
    LINE_NORMAL,   // regular chat / server text
    LINE_SELF,     // messages you sent
    LINE_SYSTEM,   // connection + client status
    LINE_ERROR,    // errors
    LINE_HIGHLIGHT // mentions of your nick
};

namespace ui {

// Builds the screen. Call after board::begin().
void begin();

// Appends a line to the ACTIVE buffer and scrolls to it.
void addLine(const char* text, LineStyle style = LINE_NORMAL);

// Appends a chat line in an explicit color (0xRRGGBB) — used for per-nick colors.
void addUserLine(const char* text, uint32_t rgb);

// Appends to the status buffer (server/system messages, PMs).
void addStatus(const char* text, LineStyle style = LINE_NORMAL);

// Append to a named buffer (a channel). Falls back to the status buffer if no
// such buffer exists. Marks the tab unread if it isn't the active one.
void addLineTo(const char* buffer, const char* text, LineStyle style = LINE_NORMAL);
void addUserLineTo(const char* buffer, const char* text, uint32_t rgb);

// --- Channel tabs / buffers ---
// Create a buffer+tab for `name` (or just activate it if it already exists).
void openBuffer(const char* name);
// Remove a buffer+tab and activate a neighbor. The status buffer can't close.
void closeBuffer(const char* name);
// Activate tab `index` (0-based) if it exists.
void selectBuffer(int index);
// Active buffer's name if it's a channel (# or &), else "" (e.g. the status buffer).
const char* activeChannel();

// A stable, "random" color (0xRRGGBB) derived from a nick, for coloring chat.
uint32_t nickColor(const char* nick);

// Chat body font size: 0 = Small, 1 = Medium, 2 = Large, 3 = X-Large. Applies
// to existing lines and all future ones.
void setChatFontLevel(int level);

// Header: left = network/status, right = nick. Clock is managed internally.
void setHeaderLeft(const char* text);
void setHeaderRight(const char* text);

// Footer left segment reads "<server>  <channel>". The server (connection
// state) and the channel+hint are set independently.
void setFooterServer(const char* server);          // e.g. "Libera.Chat" / "Not Connected"
void setFooter(const char* channel, const char* hint);

// Scroll the chat log. dy > 0 reveals earlier messages, dy < 0 later ones.
void chatScroll(int dy);

// --- Compose prompt (driven by the physical keyboard) ---
bool  promptActive();
void  openPrompt();
void  closePrompt();
void  promptAddChar(char c);
void  promptBackspace();
const char* promptText();

// --- Modal selectable list ---
// A list overlay navigated with the keyboard (j = up, k = down, Enter =
// activate, Esc = cancel) or by touch (tap an item; drag to scroll). The
// callback fires with the chosen index, or -1 if cancelled.
typedef void (*MenuSelectCb)(int index);
void openMenu(const char* title, const char* const* items, int count, MenuSelectCb cb);
bool menuActive();
void menuMoveUp();     // 'j'
void menuMoveDown();   // 'k'
void menuActivate();   // Enter
void menuCancel();     // Esc

}  // namespace ui
