#include "app.h"

#include <Arduino.h>
#include <WiFi.h>

#include "config.h"
#include "ui/ui.h"
#include "net/irc_client.h"
#include "net/irc_networks.h"

namespace {

IrcClient irc;
String currentNick   = DEFAULT_NICK;
String currentTarget = "";  // channel or nick that plain text is sent to

// --- small parsing helpers ---

String firstToken(const String& s) {
    int sp = s.indexOf(' ');
    return sp < 0 ? s : s.substring(0, sp);
}

String afterFirstToken(const String& s) {
    int sp = s.indexOf(' ');
    if (sp < 0) return "";
    String rest = s.substring(sp + 1);
    rest.trim();
    return rest;
}

void updateFooter() {
    ui::setFooter(currentTarget.length() ? currentTarget.c_str() : "(no channel)",
                  "[Enter] type");
}

void connectWifi() {
    ui::addLine("WiFi: connecting to \"" WIFI_SSID "\"...", LINE_SYSTEM);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
        delay(200);
        lv_timer_handler();  // keep the UI (and clock) alive while we wait
    }

    if (WiFi.status() == WL_CONNECTED) {
        ui::addLine((String("WiFi connected: ") + WiFi.localIP().toString()).c_str(),
                    LINE_SYSTEM);
        ui::setHeaderLeft("online");
    } else {
        ui::addLine("WiFi connection failed.", LINE_ERROR);
        ui::setHeaderLeft("offline");
    }
}

// --- command handlers ---

void cmdConnect(const String& args) {
    if (args.length() == 0) {
        ui::addLine("Usage: /connect <host> [port]", LINE_ERROR);
        return;
    }
    String host = firstToken(args);
    String portStr = afterFirstToken(args);
    uint16_t port = portStr.length() ? (uint16_t)portStr.toInt() : IRC_DEFAULT_PORT;

    ui::addLine((String("Connecting to ") + host + ":" + port + " ...").c_str(),
                LINE_SYSTEM);
    ui::setHeaderLeft("connecting");
    irc.setNick(currentNick.c_str());

    if (irc.connect(host.c_str(), port)) {
        ui::addLine("Socket connected; registering...", LINE_SYSTEM);
        ui::setHeaderLeft(host.c_str());
    } else {
        ui::addLine((String("Could not connect to ") + host).c_str(), LINE_ERROR);
        ui::setHeaderLeft("offline");
    }
}

void cmdNick(const String& args) {
    if (args.length() == 0) {
        ui::addLine("Usage: /nick <newnick>", LINE_ERROR);
        return;
    }
    currentNick = firstToken(args);
    irc.setNick(currentNick.c_str());
    ui::setHeaderRight(currentNick.c_str());
    ui::addLine((String("Nick set to ") + currentNick).c_str(), LINE_SYSTEM);
}

void cmdJoin(const String& args) {
    if (args.length() == 0) {
        ui::addLine("Usage: /join <#channel>", LINE_ERROR);
        return;
    }
    String chan = firstToken(args);
    irc.join(chan.c_str());
    currentTarget = chan;
    updateFooter();
}

void cmdPart(const String& args) {
    String chan = args.length() ? firstToken(args) : currentTarget;
    if (chan.length() == 0) {
        ui::addLine("No channel to part.", LINE_ERROR);
        return;
    }
    irc.part(chan.c_str());
    if (chan == currentTarget) {
        currentTarget = "";
        updateFooter();
    }
}

void cmdMsg(const String& args) {
    String target = firstToken(args);
    String text = afterFirstToken(args);
    if (target.length() == 0 || text.length() == 0) {
        ui::addLine("Usage: /msg <target> <message>", LINE_ERROR);
        return;
    }
    irc.privmsg(target.c_str(), text.c_str());
    ui::addLine((String("<") + currentNick + " -> " + target + "> " + text).c_str(),
                LINE_SELF);
}

void cmdMe(const String& args) {
    if (currentTarget.length() == 0 || args.length() == 0) {
        ui::addLine("Usage: /me <action> (join a channel first)", LINE_ERROR);
        return;
    }
    irc.action(currentTarget.c_str(), args.c_str());
    ui::addLine((String("* ") + currentNick + " " + args).c_str(), LINE_SELF);
}

void cmdNetworks() {
    ui::addLine("Built-in networks:", LINE_SYSTEM);
    for (uint32_t i = 0; i < IRC_DEFAULT_NETWORKS_COUNT; i++) {
        const irc_network_t& n = IRC_DEFAULT_NETWORKS[i];
        ui::addLine((String("  ") + n.name + "  " + n.host).c_str(), LINE_NORMAL);
    }
}

void cmdHelp() {
    ui::addLine("Commands:", LINE_SYSTEM);
    ui::addLine("  /connect <host> [port]   /disconnect", LINE_NORMAL);
    ui::addLine("  /nick <name>   /join <#chan>   /part [#chan]", LINE_NORMAL);
    ui::addLine("  /msg <target> <text>   /me <action>", LINE_NORMAL);
    ui::addLine("  /raw <line>   /networks   /quit   /help", LINE_NORMAL);
    ui::addLine("  Plain text -> current channel.", LINE_NORMAL);
}

void handleCommand(const String& input) {
    String cmd = firstToken(input);
    cmd.toLowerCase();
    String args = afterFirstToken(input);

    if (cmd == "/connect" || cmd == "/server")      cmdConnect(args);
    else if (cmd == "/nick")                        cmdNick(args);
    else if (cmd == "/join")                        cmdJoin(args);
    else if (cmd == "/part")                        cmdPart(args);
    else if (cmd == "/msg")                         cmdMsg(args);
    else if (cmd == "/me")                          cmdMe(args);
    else if (cmd == "/raw" || cmd == "/quote")      irc.sendRaw(args);
    else if (cmd == "/networks")                    cmdNetworks();
    else if (cmd == "/help")                        cmdHelp();
    else if (cmd == "/disconnect") {
        irc.disconnect();
        ui::addLine("Disconnected.", LINE_SYSTEM);
        ui::setHeaderLeft("offline");
    }
    else if (cmd == "/quit") {
        irc.sendRaw(String("QUIT :") + (args.length() ? args : "begonia-irc"));
        irc.disconnect();
        ui::addLine("Disconnected.", LINE_SYSTEM);
        ui::setHeaderLeft("offline");
    }
    else {
        ui::addLine((String("Unknown command: ") + cmd).c_str(), LINE_ERROR);
    }
}

void submit(String input) {
    input.trim();
    if (input.length() == 0) return;

    if (input.startsWith("/")) {
        handleCommand(input);
        return;
    }

    // Plain text -> message to the current target.
    if (!irc.connected()) {
        ui::addLine("Not connected. Try /connect <host>", LINE_ERROR);
        return;
    }
    if (currentTarget.length() == 0) {
        ui::addLine("No channel. Try /join <#channel>", LINE_ERROR);
        return;
    }
    irc.privmsg(currentTarget.c_str(), input.c_str());
    ui::addLine((String("<") + currentNick + "> " + input).c_str(), LINE_SELF);
}

}  // namespace

namespace app {

void begin() {
    ui::setHeaderRight(currentNick.c_str());
    ui::setHeaderLeft("offline");
    updateFooter();
    ui::addLine("begonia-irc — press Enter to type, /help for commands.", LINE_SYSTEM);
    connectWifi();
}

void loop() {
    irc.loop();
}

void onKey(char c) {
    if (!ui::promptActive()) {
        if (c == '\r' || c == '\n') {
            ui::openPrompt();
        }
        return;
    }

    // Compose mode.
    switch (c) {
        case '\r':
        case '\n': {
            String text = ui::promptText();
            ui::closePrompt();
            submit(text);
            break;
        }
        case 8:     // backspace
        case 127:   // delete
            ui::promptBackspace();
            break;
        case 27:    // esc -> cancel
            ui::closePrompt();
            break;
        default:
            if (c >= 32 && c < 127) {
                ui::promptAddChar(c);
            }
            break;
    }
}

}  // namespace app
