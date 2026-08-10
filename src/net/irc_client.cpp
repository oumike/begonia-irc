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

bool isChannel(const String& s) {
    return s.length() && (s[0] == '#' || s[0] == '&');
}

String firstToken(const String& s) {
    int sp = s.indexOf(' ');
    return sp < 0 ? s : s.substring(0, sp);
}

// Drop a leading membership-status prefix (@ op, + voice, etc.) from a NAMES nick.
String stripPrefix(const String& n) {
    if (n.length() && strchr("@+%~&", n[0])) return n.substring(1);
    return n;
}

// Render a message from another user into a buffer: amber if it mentions us,
// else the user's stable color (when enabled), else the default text color.
void showFromUser(const String& buf, const String& line, const String& from, bool mention) {
    if (mention) {
        ui::addLineTo(buf.c_str(), line.c_str(), LINE_HIGHLIGHT);
    } else if (settings::colorsEnabled()) {
        ui::addUserLineTo(buf.c_str(), line.c_str(), ui::nickColor(from.c_str()));
    } else {
        ui::addLineTo(buf.c_str(), line.c_str(), LINE_NORMAL);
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
    _chans.clear();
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
        String target = firstToken(params);
        String msg = colon >= 0 ? params.substring(colon + 1) : "";
        // Channel messages go to the channel tab; PMs to us go to status.
        String buf = isChannel(target) ? target : String("status");

        // CTCP ACTION -> "* nick does something"
        if (msg.startsWith("\x01" "ACTION ")) {
            msg = msg.substring(8);
            msg.replace("\x01", "");
            showFromUser(buf, String("* ") + from + " " + msg, from, /*mention=*/false);
            return;
        }

        bool mention = _nick.length() && msg.indexOf(_nick) >= 0;
        const char* wrap = (cmd == "NOTICE") ? "-" : "<";
        const char* wrapEnd = (cmd == "NOTICE") ? "-" : ">";
        showFromUser(buf, String(wrap) + from + wrapEnd + " " + msg, from, mention);
        return;
    }

    if (cmd == "JOIN") {
        String chan = firstToken(params);
        if (chan.startsWith(":")) chan = chan.substring(1);
        addMember(chan, from);
        ui::addLineTo(chan.c_str(), (String("* ") + from + " joined " + chan).c_str(),
                      LINE_SYSTEM);
        return;
    }
    if (cmd == "PART") {
        String chan = firstToken(params);
        ui::addLineTo(chan.c_str(), (String("* ") + from + " left " + chan).c_str(),
                      LINE_SYSTEM);
        if (from == _nick) dropChan(chan);      // I left — forget the channel
        else               removeMember(chan, from);
        return;
    }
    if (cmd == "QUIT") {
        removeMemberEverywhere(from);
        ui::addStatus((String("* ") + from + " quit").c_str(), LINE_SYSTEM);
        return;
    }
    if (cmd == "NICK") {
        String newNick = params;
        if (newNick.startsWith(":")) newNick = newNick.substring(1);
        renameMemberEverywhere(from, newNick);
        ui::addStatus((String("* ") + from + " is now " + newNick).c_str(), LINE_SYSTEM);
        return;
    }

    if (cmd == "353") {  // RPL_NAMREPLY: "<me> = #chan :nick1 @nick2 ..."
        int colon = params.indexOf(':');
        String head = colon >= 0 ? params.substring(0, colon) : params;
        String names = colon >= 0 ? params.substring(colon + 1) : "";
        // The channel is the token in the head that starts with # or &.
        String chan;
        while (head.length()) {
            String tok = firstToken(head);
            int sp = head.indexOf(' ');
            head = (sp < 0) ? "" : head.substring(sp + 1);
            if (isChannel(tok)) { chan = tok; break; }
        }
        if (chan.length()) {
            ChanState& c = ensureChan(chan);
            if (!c.loading) { c.members.clear(); c.loading = true; }
            names.trim();
            while (names.length()) {
                String n = firstToken(names);
                int sp = names.indexOf(' ');
                names = (sp < 0) ? "" : names.substring(sp + 1);
                if (n.length()) c.members.push_back(stripPrefix(n));
            }
        }
        return;
    }
    if (cmd == "366") {  // RPL_ENDOFNAMES: "<me> #chan :End of /NAMES list."
        String rest2 = params;
        int sp2 = rest2.indexOf(' ');
        String chan = (sp2 < 0) ? "" : firstToken(rest2.substring(sp2 + 1));
        ChanState* c = findChan(chan);
        if (c) c->loading = false;
        return;
    }

    if (cmd == "001") {  // RPL_WELCOME
        _registered = true;
        ui::addStatus("Registered with server.", LINE_SYSTEM);
        if (_onRegistered) _onRegistered();
    }

    // Numeric replies and anything else: show the human-readable trailing text
    // on the status tab.
    int colon = params.indexOf(':');
    String shown = colon >= 0 ? params.substring(colon + 1) : params;
    bool isError = (cmd.length() == 3 && (cmd[0] == '4' || cmd[0] == '5'));
    ui::addStatus(shown.c_str(), isError ? LINE_ERROR : LINE_SYSTEM);
}

// --- membership bookkeeping ---

IrcClient::ChanState* IrcClient::findChan(const String& name) {
    for (auto& c : _chans) if (c.name == name) return &c;
    return nullptr;
}

IrcClient::ChanState& IrcClient::ensureChan(const String& name) {
    ChanState* c = findChan(name);
    if (c) return *c;
    _chans.push_back(ChanState{name, {}, false});
    return _chans.back();
}

void IrcClient::dropChan(const String& name) {
    for (size_t i = 0; i < _chans.size(); i++) {
        if (_chans[i].name == name) { _chans.erase(_chans.begin() + i); return; }
    }
}

void IrcClient::addMember(const String& chan, const String& nick) {
    ChanState& c = ensureChan(chan);
    for (auto& m : c.members) if (m == nick) return;
    c.members.push_back(nick);
}

void IrcClient::removeMember(const String& chan, const String& nick) {
    ChanState* c = findChan(chan);
    if (!c) return;
    for (size_t i = 0; i < c->members.size(); i++) {
        if (c->members[i] == nick) { c->members.erase(c->members.begin() + i); return; }
    }
}

void IrcClient::removeMemberEverywhere(const String& nick) {
    for (auto& c : _chans) {
        for (size_t i = 0; i < c.members.size(); i++) {
            if (c.members[i] == nick) { c.members.erase(c.members.begin() + i); break; }
        }
    }
}

void IrcClient::renameMemberEverywhere(const String& oldNick, const String& newNick) {
    for (auto& c : _chans) {
        for (auto& m : c.members) if (m == oldNick) m = newNick;
    }
}

const std::vector<String>* IrcClient::members(const String& channel) const {
    for (auto& c : _chans) if (c.name == channel) return &c.members;
    return nullptr;
}
