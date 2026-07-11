#pragma once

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

// Appends a line to the chat log and scrolls to it.
void addLine(const char* text, LineStyle style = LINE_NORMAL);

// Header: left = network/status, right = nick. Clock is managed internally.
void setHeaderLeft(const char* text);
void setHeaderRight(const char* text);

// Footer: left = current target/channel, right = a short hint.
void setFooter(const char* left, const char* right);

// --- Compose prompt (driven by the physical keyboard) ---
bool  promptActive();
void  openPrompt();
void  closePrompt();
void  promptAddChar(char c);
void  promptBackspace();
const char* promptText();

}  // namespace ui
