# begonia-irc

An LVGL-based IRC client firmware for the [LilyGo T-Deck](https://www.lilygo.cc/products/t-deck) (ESP32-S3).

## Layout

The screen is a header bar, a scrolling chat log, and a footer bar:

- **Header** — network/status (left), an NTP-synced clock (center), your nick (right).
- **Chat** — scrolling message log, dark-navy theme.
- **Footer** — connected server + current channel (left), input hint (right).

Press **Enter** to open the compose prompt, type a message or `/command`, and press
**Enter** again to send (**Esc** cancels, **Backspace** edits).

## Navigation

From the main screen:

- **c** — open the server picker (pick a network from the built-in catalog and connect).
- **j** / **k** — scroll the chat log up / down.
- **Enter** — open the compose prompt.

In any list (e.g. the server picker): **j** = up, **k** = down, **Enter** = select,
**Backspace** = close / back out (**Esc** also works). The T-Deck's touchscreen also
works — **tap** an item to select it, **drag** to scroll.

In the compose prompt, **Backspace** edits the text, and backs out (closes the prompt)
once the input is empty.

## Commands (irssi-style)

```
/connect <host> [port]     connect (default port 6667, plaintext)
/disconnect                close the connection
/nick <name>               change nick
/join <#channel>           join and make it the active target
/part [#channel]           leave a channel
/msg <target> <text>       private/other-channel message
/me <action>               CTCP action to the active channel
/raw <line>                send a raw IRC line
/networks                  list the built-in network catalog
/quit                      QUIT and disconnect
/help                      command help
```

Plain text (no leading `/`) is sent to the active channel.

## Build & flash (PlatformIO)

```
pio run -t upload      # build + flash over USB
pio device monitor     # serial log @ 115200
```

### Configuration

- **Default nick:** `BegoniaUser` (see `src/config.h`).
- **WiFi credentials** are *temporarily* in `platformio.ini` (`WIFI_SSID` / `WIFI_PASS`)
  for bring-up. Move these out before making the repo public.

### Persistence

The nick, last-connected server, and last channel are saved to NVS flash. On
boot the client restores the nick, reconnects to that server, and rejoins the
channel automatically — so a reboot resumes the previous session. (`/part`
clears the saved channel; changing nick or connecting elsewhere updates the
saved values.)

### Web configuration

Once online, the device runs a small web UI (open on the local network) at
`http://<device-ip>/` — the IP is printed to the chat log and serial at boot.
From there you can:

- **Settings** — nick, timezone (POSIX TZ), chat **font size** (Small / Medium /
  Large / X-Large), and a **Color nicknames** toggle.
- **Servers** — add / delete IRC servers (name, host, port, optional per-server
  nick, and a list of **channels** to auto-join on connect). This list is the
  same one the on-device **c** picker uses, and it's persisted in NVS. Buttons
  let you connect/disconnect remotely.
- **Stats** — connection state, server/channel/nick, IP, WiFi RSSI, uptime, free
  heap, SD-card status (auto-refreshing).
- **Import / Export** — save the whole config (settings + server list) to
  `/begonia-config.json` on the microSD card, or load it back. Handy for backups
  and copying a setup between devices.

Each nick in chat is rendered in a stable, "random" color (hashed from the nick)
so the same person keeps the same color; a mention of your own nick still shows
in amber. Coloring can be turned off in Settings.

The server list is seeded from the built-in catalog on first boot. HTTP requests
run on a separate task; all live IRC/UI actions are marshalled back to the main
loop, so the UI stays single-threaded.

## Status / roadmap

- [x] Display + keyboard bring-up, dark-navy LVGL UI
- [x] Plaintext IRC, `/connect` and core commands, PING/PONG keep-alive
- [ ] TLS (port 6697) via `WiFiClientSecure`
- [ ] SASL auth (Libera/OFTC)
- [x] Real clock via NTP (timezone hardcoded to US Eastern; config TODO)
- [x] Persist nick / last server / last channel across reboots (NVS)
- [x] Web config (settings, editable server list, live stats) over STA WiFi
- [x] Config import/export to microSD (`/begonia-config.json`)
- [ ] Multiple buffers / channel switching, trackball navigation
