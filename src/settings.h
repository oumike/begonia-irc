#pragma once

#include <Arduino.h>

// Persists a little session state (nick, last-connected server, last channel)
// in NVS flash so the client resumes where it left off after a reboot.

namespace settings {

// Opens the NVS namespace. Call once from setup(), before any getter/setter.
void begin();

// True if this boot was the first after a flash/erase (fresh NVS). Latched
// during begin(); stays true for the whole session, false on later boots.
bool firstRun();

String   nick();
void     setNick(const String& nick);

String   serverHost();                 // "" if never connected
uint16_t serverPort();
void     setServer(const String& host, uint16_t port);

String   channel();                    // "" if not in a channel
void     setChannel(const String& channel);

String   timezone();                   // POSIX TZ string (default: TIME_TZ)
void     setTimezone(const String& tz);

int      fontSize();                    // chat font level 0..3 (default 2 = Large)
void     setFontSize(int level);

bool     colorsEnabled();               // per-nick coloring in chat (default true)
void     setColorsEnabled(bool on);

int      theme();                       // 0=Dark, 1=Light, 2=Black (default 0)
void     setTheme(int id);

// --- User-editable server list (managed via the web config) ---
// Stored as a JSON array of {name, host, port, nick, channels[]}. Seeded from
// the built-in catalog on first boot. The 'c' picker and web UI both read this.
int      serverCount();
// `channels` is returned space-separated (e.g. "#foo #bar").
bool     serverAt(int index, String& name, String& host, uint16_t& port,
                  String& nick, String& channels);
String   serversJson();                // raw JSON array (for the web API)
void     setServersJson(const String& json);
int      autostartServerIndex();       // server flagged "connect at startup", or -1

// --- Whole-config round-trip (for SD import/export) ---
String   exportJson();                 // all settings + servers as one JSON doc
bool     importJson(const String& json);  // apply a previously exported config

}  // namespace settings
