#include "settings.h"

#include <Preferences.h>
#include <ArduinoJson.h>

#include "config.h"
#include "net/irc_networks.h"

namespace {

Preferences prefs;
constexpr const char* NS = "begonia";  // NVS namespace
bool g_firstRun = false;

// Populate the server list from the compile-time catalog (plaintext ports).
void seedServersFromCatalog() {
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (uint32_t i = 0; i < IRC_DEFAULT_NETWORKS_COUNT; i++) {
        const irc_network_t& n = IRC_DEFAULT_NETWORKS[i];
        JsonObject o = arr.add<JsonObject>();
        o["name"] = n.name;
        o["host"] = n.host;
        o["port"] = n.port_plain ? n.port_plain : IRC_DEFAULT_PORT;
        o["nick"] = "";  // empty -> use the global nick
    }
    String out;
    serializeJson(doc, out);
    prefs.putString("servers", out);
}

}  // namespace

namespace settings {

void begin() {
    prefs.begin(NS, false);  // read/write
    if (!prefs.getBool("init", false)) {  // fresh NVS (initial/erase install)
        g_firstRun = true;
        prefs.putBool("init", true);
    }
    if (prefs.getString("servers", "").length() == 0) {
        seedServersFromCatalog();
    }
}

bool firstRun() { return g_firstRun; }

String nick()                    { return prefs.getString("nick", DEFAULT_NICK); }
void   setNick(const String& n)  { prefs.putString("nick", n); }

String   serverHost()            { return prefs.getString("host", ""); }
uint16_t serverPort()            { return prefs.getUShort("port", IRC_DEFAULT_PORT); }
void     setServer(const String& host, uint16_t port) {
    prefs.putString("host", host);
    prefs.putUShort("port", port);
}

String channel()                    { return prefs.getString("chan", ""); }
void   setChannel(const String& c)  { prefs.putString("chan", c); }

String timezone()                    { return prefs.getString("tz", TIME_TZ); }
void   setTimezone(const String& tz) { prefs.putString("tz", tz); }

int  fontSize()             { return prefs.getInt("font", 2); }   // default Large
void setFontSize(int level) { prefs.putInt("font", level); }

bool colorsEnabled()          { return prefs.getBool("colors", true); }
void setColorsEnabled(bool on) { prefs.putBool("colors", on); }

int  theme()          { return prefs.getInt("theme", 0); }   // default Dark
void setTheme(int id) { prefs.putInt("theme", id); }

// --- server list ---

int serverCount() {
    JsonDocument doc;
    if (deserializeJson(doc, prefs.getString("servers", "[]"))) return 0;
    return doc.as<JsonArray>().size();
}

bool serverAt(int index, String& name, String& host, uint16_t& port,
              String& nick, String& channels) {
    JsonDocument doc;
    if (deserializeJson(doc, prefs.getString("servers", "[]"))) return false;
    JsonArray arr = doc.as<JsonArray>();
    if (index < 0 || index >= (int)arr.size()) return false;
    JsonObject o = arr[index];
    name = (const char*)(o["name"] | "");
    host = (const char*)(o["host"] | "");
    port = o["port"] | (uint16_t)IRC_DEFAULT_PORT;
    nick = (const char*)(o["nick"] | "");
    channels = "";
    for (JsonVariant v : o["channels"].as<JsonArray>()) {
        if (channels.length()) channels += " ";
        channels += (const char*)(v | "");
    }
    return true;
}

String serversJson()                       { return prefs.getString("servers", "[]"); }
void   setServersJson(const String& json)  { prefs.putString("servers", json); }

int autostartServerIndex() {
    JsonDocument doc;
    if (deserializeJson(doc, prefs.getString("servers", "[]"))) return -1;
    JsonArray arr = doc.as<JsonArray>();
    for (int i = 0; i < (int)arr.size(); i++) {
        if (arr[i]["autostart"] | false) return i;
    }
    return -1;
}

// --- whole-config round-trip ---

String exportJson() {
    JsonDocument doc;
    doc["nick"]     = nick();
    doc["timezone"] = timezone();
    doc["fontSize"] = fontSize();
    doc["colors"]   = colorsEnabled();
    doc["theme"]    = theme();

    JsonDocument sdoc;
    if (!deserializeJson(sdoc, serversJson())) {
        doc["servers"] = sdoc.as<JsonArray>();  // deep-copied into doc
    }

    String out;
    serializeJson(doc, out);
    return out;
}

bool importJson(const String& json) {
    JsonDocument doc;
    if (deserializeJson(doc, json)) return false;
    if (!doc["nick"].isNull())     setNick(doc["nick"].as<String>());
    if (!doc["timezone"].isNull()) setTimezone(doc["timezone"].as<String>());
    if (!doc["fontSize"].isNull()) setFontSize(doc["fontSize"].as<int>());
    if (!doc["colors"].isNull())   setColorsEnabled(doc["colors"].as<bool>());
    if (!doc["theme"].isNull())    setTheme(doc["theme"].as<int>());
    if (doc["servers"].is<JsonArray>()) {
        String s;
        serializeJson(doc["servers"], s);
        setServersJson(s);
    }
    return true;
}

}  // namespace settings
