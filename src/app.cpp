#include "app.h"

#include <Arduino.h>
#include <WiFi.h>
#include <lvgl.h>  // lv_timer_handler() while WiFi connects

#include "config.h"
#include "settings.h"
#include "storage.h"
#include "ui/ui.h"
#include "net/irc_client.h"
#include "net/irc_networks.h"
#include "net/webconfig.h"

namespace {

IrcClient irc;
String currentNick   = DEFAULT_NICK;
String currentTarget = "";  // channel or nick that plain text is sent to
String currentServerHost = "";   // host of the active connection (for stats)
String pendingJoins = "";        // space-separated channels to join once registered

void syncTime();  // defined below; called from connectWifi()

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
                  "Enter:type  c:server");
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
        syncTime();
    } else {
        ui::addLine("WiFi connection failed.", LINE_ERROR);
        ui::setHeaderLeft("offline");
    }
}

// Start SNTP and wait briefly for the first sync. The header clock reads the
// system clock directly, so it switches from uptime to wall-clock on its own
// once time is set (see ui::clockTimerCb).
void syncTime() {
    ui::addLine("Time: syncing via NTP...", LINE_SYSTEM);
    configTzTime(settings::timezone().c_str(), NTP_SERVER1, NTP_SERVER2);

    struct tm tm;
    uint32_t start = millis();
    while (!getLocalTime(&tm, 0) && millis() - start < 8000) {
        delay(200);
        lv_timer_handler();  // keep the UI (and clock) alive while we wait
    }

    if (getLocalTime(&tm, 0)) {
        char buf[32];
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S %Z", &tm);
        ui::addLine((String("Time synced: ") + buf).c_str(), LINE_SYSTEM);
    } else {
        ui::addLine("Time sync failed; showing uptime.", LINE_ERROR);
    }
}

// Reset the header/footer to the disconnected state.
void markDisconnected() {
    currentServerHost = "";
    pendingJoins = "";
    ui::setHeaderLeft("offline");
    ui::setFooterServer("Not Connected");
}

// Fires when the server accepts registration. JOIN is only valid once
// registered, so any auto-join (per-server channels, or the resumed channel)
// is deferred to here. `pendingJoins` is a space-separated channel list.
void afterRegister() {
    if (pendingJoins.length() == 0) return;
    String remaining = pendingJoins;
    pendingJoins = "";
    remaining.trim();
    while (remaining.length()) {
        int sp = remaining.indexOf(' ');
        String chan = (sp < 0) ? remaining : remaining.substring(0, sp);
        remaining = (sp < 0) ? "" : remaining.substring(sp + 1);
        remaining.trim();
        if (chan.length()) {
            irc.join(chan.c_str());
            currentTarget = chan;  // last one becomes the active target
            settings::setChannel(chan);
        }
    }
    updateFooter();
}

// --- command handlers ---

void cmdConnect(const String& args) {
    if (args.length() == 0) {
        ui::addLine("Usage: /connect <host> [port]", LINE_ERROR);
        return;
    }
    pendingJoins = "";  // fresh connection; saved-server/resume paths set this after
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
        ui::setFooterServer(host.c_str());
        currentServerHost = host;
        settings::setServer(host, port);  // remember for next boot
    } else {
        ui::addLine((String("Could not connect to ") + host).c_str(), LINE_ERROR);
        ui::setHeaderLeft("offline");
        ui::setFooterServer("Not Connected");
    }
}

void cmdNick(const String& args) {
    if (args.length() == 0) {
        ui::addLine("Usage: /nick <newnick>", LINE_ERROR);
        return;
    }
    currentNick = firstToken(args);
    irc.setNick(currentNick.c_str());
    settings::setNick(currentNick);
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
    settings::setChannel(chan);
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
        settings::setChannel("");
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
        markDisconnected();
    }
    else if (cmd == "/quit") {
        irc.sendRaw(String("QUIT :") + (args.length() ? args : "begonia-irc"));
        irc.disconnect();
        ui::addLine("Disconnected.", LINE_SYSTEM);
        markDisconnected();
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

// --- server picker ('c' shortcut) + web connect ---

// Connect to a saved server by its index in the persisted list. If the entry
// carries its own nick, adopt it. Plaintext port for now (TLS is on the roadmap).
void connectToSavedServer(int index) {
    String name, host, nick, channels;
    uint16_t port;
    if (!settings::serverAt(index, name, host, port, nick, channels)) return;
    if (nick.length()) {
        currentNick = nick;
        settings::setNick(nick);
        ui::setHeaderRight(currentNick.c_str());
    }
    cmdConnect(host + " " + port);
    // Auto-join this server's configured channels once registered.
    if (irc.connected()) pendingJoins = channels;
}

void onServerChosen(int index) {
    if (index < 0) return;  // cancelled
    connectToSavedServer(index);
}

void openServerPicker() {
    int n = settings::serverCount();
    if (n <= 0) {
        ui::addLine("No servers configured (add some in the web config).", LINE_ERROR);
        return;
    }
    // Storage must outlive openMenu(); the labels are copied into the widgets.
    constexpr int MAX = 32;
    static String      labels[MAX];
    static const char* items[MAX];
    if (n > MAX) n = MAX;
    for (int i = 0; i < n; i++) {
        String name, host, nick, channels;
        uint16_t port;
        settings::serverAt(i, name, host, port, nick, channels);
        labels[i] = name + "  (" + host + ")";
        items[i]  = labels[i].c_str();
    }
    ui::openMenu("Connect to server   [j/k, Enter]", items, n, onServerChosen);
}

// Re-read settings changed from the web UI and apply them live.
void applyWebSettings() {
    currentNick = settings::nick();
    ui::setHeaderRight(currentNick.c_str());
    if (irc.connected()) irc.setNick(currentNick.c_str());
    configTzTime(settings::timezone().c_str(), NTP_SERVER1, NTP_SERVER2);
    ui::setChatFontLevel(settings::fontSize());
    // Color on/off is read live by the IRC client, so nothing to apply here.
}

// Publish a status snapshot for the web UI (see webconfig.h for the threading
// rationale — fixed buffers, written only from this loop). Uses cached state so
// it never touches NVS on the hot path.
void publishStatus() {
    webconfig::Status s = {};
    strncpy(s.nick, currentNick.c_str(), sizeof(s.nick) - 1);
    const char* server = irc.connected() ? currentServerHost.c_str() : "Not Connected";
    strncpy(s.server, server, sizeof(s.server) - 1);
    strncpy(s.channel, currentTarget.c_str(), sizeof(s.channel) - 1);
    s.connected  = irc.connected();
    s.registered = irc.registered();
    webconfig::setStatus(s);
}

}  // namespace

namespace app {

void begin() {
    settings::begin();
    currentNick = settings::nick();       // restore saved nick (or default)
    irc.onRegistered(afterRegister);      // auto-join channels on reconnect
    ui::setChatFontLevel(settings::fontSize());

    ui::setHeaderRight(currentNick.c_str());
    ui::setHeaderLeft("offline");
    updateFooter();
    ui::addLine("begonia-irc — press Enter to type, /help for commands.", LINE_SYSTEM);

    ui::addLine(storage::begin() ? "SD card mounted."
                                 : "No SD card (config import/export disabled).",
                LINE_SYSTEM);

    connectWifi();

    if (WiFi.status() == WL_CONNECTED) {
        webconfig::begin();  // config UI at http://<device-ip>/
        ui::addLine((String("Web config: http://") + WiFi.localIP().toString() + "/").c_str(),
                    LINE_SYSTEM);
    }

    // Resume the last session: reconnect to the saved server (afterRegister
    // then rejoins the saved channel once the server accepts us).
    String host = settings::serverHost();
    if (host.length() && WiFi.status() == WL_CONNECTED) {
        ui::addLine((String("Resuming last server ") + host + "...").c_str(), LINE_SYSTEM);
        cmdConnect(host + " " + settings::serverPort());
        if (irc.connected()) pendingJoins = settings::channel();  // rejoin where we were
    }
}

void loop() {
    irc.loop();

    // Reflect a dropped connection (server-side QUIT, network loss) in the
    // chrome the moment it happens.
    static bool wasConnected = false;
    bool nowConnected = irc.connected();
    if (wasConnected && !nowConnected) {
        ui::addLine("Connection lost.", LINE_ERROR);
        markDisconnected();
    }
    wasConnected = nowConnected;

    // Perform any action requested from the web config (runs here, on the main
    // thread, so all IRC/UI work stays single-threaded).
    int arg = 0;
    switch (webconfig::takeAction(&arg)) {
        case webconfig::ACT_CONNECT:
            connectToSavedServer(arg);
            break;
        case webconfig::ACT_DISCONNECT:
            irc.disconnect();
            ui::addLine("Disconnected (web).", LINE_SYSTEM);
            markDisconnected();
            break;
        case webconfig::ACT_APPLY_SETTINGS:
            applyWebSettings();
            break;
        case webconfig::ACT_EXPORT: {
            // SD I/O runs here (main loop), never in the async web task, so it
            // can't collide with LVGL's display flushes on the shared SPI bus.
            bool ok = storage::available() &&
                      storage::writeText(storage::CONFIG_PATH, settings::exportJson());
            webconfig::setResult(ok ? "Exported to SD (/begonia-config.json)"
                                    : "Export failed — no SD card?");
            ui::addLine(ok ? "Config exported to SD." : "Config export failed.",
                        ok ? LINE_SYSTEM : LINE_ERROR);
            break;
        }
        case webconfig::ACT_IMPORT: {
            String data;
            bool ok = storage::available() &&
                      storage::readText(storage::CONFIG_PATH, data) &&
                      settings::importJson(data);
            if (ok) applyWebSettings();  // reflect imported nick/tz/font live
            webconfig::setResult(ok ? "Imported from SD (/begonia-config.json)"
                                    : "Import failed — no file or SD card?");
            ui::addLine(ok ? "Config imported from SD." : "Config import failed.",
                        ok ? LINE_SYSTEM : LINE_ERROR);
            break;
        }
        case webconfig::ACT_NONE:
        default:
            break;
    }

    // Refresh the web-facing status snapshot a couple of times a second.
    static uint32_t lastPublish = 0;
    if (millis() - lastPublish > 500) {
        lastPublish = millis();
        publishStatus();
    }
}

void onKey(char c) {
    // Highest priority: an open modal list. j = up, k = down, Enter = activate,
    // Backspace (or Esc) = close (touch taps are handled inside the menu itself).
    if (ui::menuActive()) {
        switch (c) {
            case 'j':  ui::menuMoveUp();   break;
            case 'k':  ui::menuMoveDown(); break;
            case '\r':
            case '\n': ui::menuActivate(); break;
            case 8:     // backspace -> back out
            case 127:
            case 27:   ui::menuCancel();   break;
        }
        return;
    }

    // Compose mode.
    if (ui::promptActive()) {
        switch (c) {
            case '\r':
            case '\n': {
                String text = ui::promptText();
                ui::closePrompt();
                submit(text);
                break;
            }
            case 8:     // backspace: edit while there's text, else back out
            case 127:
                if (ui::promptText()[0] == '\0') ui::closePrompt();
                else                             ui::promptBackspace();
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
        return;
    }

    // Idle main screen: single-key shortcuts.
    switch (c) {
        case '\r':
        case '\n': ui::openPrompt();    break;
        case 'c':  openServerPicker();  break;
        case 'j':  ui::chatScroll(+40); break;  // scroll toward earlier messages
        case 'k':  ui::chatScroll(-40); break;  // scroll toward later messages
    }
}

}  // namespace app
