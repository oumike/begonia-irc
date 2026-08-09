#pragma once

#include <Arduino.h>

// On-device web configuration server (STA mode; browse to the device's IP).
// Manages settings and the server list (both persisted via `settings`) and
// shows live stats.
//
// The HTTP handlers run in the AsyncTCP task, NOT the main loop. To keep things
// simple and race-free, they only ever:
//   * read/write NVS through `settings` (NVS has its own locking), and
//   * exchange data with the app through the tiny mailbox below.
// The app publishes a status snapshot (setStatus) and polls for actions
// (takeAction) from its own loop, so all live IRC/UI work stays single-threaded.

namespace webconfig {

// Live status the web UI displays. Fixed buffers (not String) so a concurrent
// read from the HTTP task can't trip over a String reallocation.
struct Status {
    char nick[40];
    char server[64];     // host, or "Not Connected"
    char channel[40];
    bool connected;
    bool registered;
};

// An action requested from the web UI, performed by the app on its next loop.
enum Action {
    ACT_NONE,
    ACT_CONNECT,          // arg = server index
    ACT_DISCONNECT,
    ACT_APPLY_SETTINGS,   // nick / timezone changed in NVS
    ACT_EXPORT,           // write config to SD
    ACT_IMPORT,           // load config from SD
};

// Start the HTTP server. Call once, after WiFi is connected.
void begin();

// App -> web: publish the current status for /api/stats.
void setStatus(const Status& s);

// App -> web: a short result line for the last import/export (shown in the UI).
void setResult(const char* msg);

// Web -> app: pop the pending action (ACT_NONE if none). Poll from loop().
Action takeAction(int* arg);

}  // namespace webconfig
