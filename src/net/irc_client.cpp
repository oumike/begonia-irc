#include "irc_client.h"

#include "config.h"
#include "../settings.h"
#include "../ui/ui.h"

namespace {

// Extract the nick portion of a "nick!user@host" prefix.
String nickOf(const String& prefix) {
    int bang = prefix.indexOf('!');
    return bang > 0 ? prefix.substring(0, bang) : prefix;
}

// Render a message from another user: amber if it mentions us, otherwise the
// user's stable color (when coloring is enabled), else the default text color.
void showFromUser(const String& line, const String& from, bool mention) {
    if (mention) {
        ui::addLine(line.c_str(), LINE_HIGHLIGHT);
    } else if (settings::colorsEnabled()) {
        ui::addUserLine(line.c_str(), ui::nickColor(from.c_str()));
    } else {
        ui::addLine(line.c_str(), LINE_NORMAL);
    }
}

}  // namespace

bool IrcClient::connect(const char* host, uint16_t port) {
    disconnect();

    if (_nick.length() == 0) {
        _nick = DEFAULT_NICK;
    }

    // TODO: TLS on 6697 via WiFiClientSecure once bring-up is solid.
    if (!_client.connect(host, port)) {
        return false;
    }

    _registered = false;
    sendRegistration();
    return true;
}

void IrcClient::disconnect() {
    if (_client.connected()) {
        _client.stop();
    }
    _registered = false;
    _rxbuf = "";
}

bool IrcClient::connected() {
    return _client.connected();
}

void IrcClient::setNick(const char* nick) {
    _nick = nick;
    if (connected()) {
        sendRaw(String("NICK ") + nick);
    }
}

void IrcClient::sendRegistration() {
    sendRaw(String("NICK ") + _nick);
    sendRaw(String("USER ") + DEFAULT_USER + " 0 * :" + DEFAULT_REALNAME);
}

void IrcClient::sendRaw(const String& line) {
    if (!_client.connected()) {
        ui::addLine("Not connected.", LINE_ERROR);
        return;
    }
    _client.print(line);
    _client.print("\r\n");
}

void IrcClient::join(const char* channel) {
    sendRaw(String("JOIN ") + channel);
}

void IrcClient::part(const char* channel) {
    sendRaw(String("PART ") + channel);
}

void IrcClient::privmsg(const char* target, const char* text) {
    sendRaw(String("PRIVMSG ") + target + " :" + text);
}

void IrcClient::action(const char* target, const char* text) {
    // CTCP ACTION: \x01ACTION <text>\x01
    sendRaw(String("PRIVMSG ") + target + " :\x01" "ACTION " + text + "\x01");
}

void IrcClient::loop() {
    while (_client.available()) {
        char c = _client.read();
        if (c == '\n') {
            _rxbuf.trim();  // drops trailing \r and stray whitespace
            if (_rxbuf.length() > 0) {
                handleLine(_rxbuf);
            }
            _rxbuf = "";
        } else {
            _rxbuf += c;
            if (_rxbuf.length() > 1024) {  // guard against a runaway line
                _rxbuf = "";
            }
        }
    }
}

void IrcClient::handleLine(const String& line) {
    // Keep-alive first.
    if (line.startsWith("PING")) {
        int colon = line.indexOf(':');
        String token = colon >= 0 ? line.substring(colon + 1) : line.substring(5);
        sendRaw(String("PONG :") + token);
        return;
    }

    // Split: [":" prefix SP] command [SP params].
    String rest = line;
    String prefix = "";
    if (rest.startsWith(":")) {
        int sp = rest.indexOf(' ');
        prefix = rest.substring(1, sp);
        rest = rest.substring(sp + 1);
    }

    int sp = rest.indexOf(' ');
    String cmd = (sp < 0) ? rest : rest.substring(0, sp);
    String params = (sp < 0) ? "" : rest.substring(sp + 1);
    String from = nickOf(prefix);

    if (cmd == "PRIVMSG" || cmd == "NOTICE") {
        int colon = params.indexOf(':');
        String target = params.substring(0, params.indexOf(' '));
        String msg = colon >= 0 ? params.substring(colon + 1) : "";

        // CTCP ACTION -> "* nick does something"
        if (msg.startsWith("\x01" "ACTION ")) {
            msg = msg.substring(8);
            msg.replace("\x01", "");
            showFromUser((String("* ") + from + " " + msg), from, /*mention=*/false);
            return;
        }

        bool mention = _nick.length() && msg.indexOf(_nick) >= 0;
        const char* wrap = (cmd == "NOTICE") ? "-" : "<";
        const char* wrapEnd = (cmd == "NOTICE") ? "-" : ">";
        showFromUser(String(wrap) + from + wrapEnd + " " + msg, from, mention);
        return;
    }

    if (cmd == "JOIN") {
        ui::addLine((String("* ") + from + " joined " + params).c_str(), LINE_SYSTEM);
        return;
    }
    if (cmd == "PART") {
        ui::addLine((String("* ") + from + " left " + params).c_str(), LINE_SYSTEM);
        return;
    }
    if (cmd == "QUIT") {
        ui::addLine((String("* ") + from + " quit").c_str(), LINE_SYSTEM);
        return;
    }
    if (cmd == "NICK") {
        ui::addLine((String("* ") + from + " is now " + params).c_str(), LINE_SYSTEM);
        return;
    }

    if (cmd == "001") {  // RPL_WELCOME
        _registered = true;
        ui::addLine("Registered with server.", LINE_SYSTEM);
        if (_onRegistered) _onRegistered();
    }

    // Numeric replies and anything else: show the human-readable trailing text.
    int colon = params.indexOf(':');
    String shown = colon >= 0 ? params.substring(colon + 1) : params;
    bool isError = (cmd.length() == 3 && (cmd[0] == '4' || cmd[0] == '5'));
    ui::addLine(shown.c_str(), isError ? LINE_ERROR : LINE_SYSTEM);
}
