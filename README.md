# begonia-irc

An LVGL-based IRC client firmware for the [LilyGo T-Deck](https://www.lilygo.cc/products/t-deck) (ESP32-S3).

## Layout

The screen is a header bar, a scrolling chat log, and a footer bar:

- **Header** — network/status (left), an NTP-synced clock (center), your nick (right).
- **Tabs** — a bar of channel tabs directly under the header. The **status** tab
  (`*`) holds server/system messages; each joined channel gets its own tab. A tab
  turns amber when it has unread messages.
- **Chat** — the active tab's message log, dark-navy theme.
- **Footer** — connected server + active channel (left), input hint (right).

Press **Enter** to open the compose prompt, type a message or `/command`, and press
**Enter** again to send (**Esc** cancels, **Backspace** edits).

## Navigation

From the main screen:

- **c** — open the server picker (pick a network and connect).
- **u** — list the users in the active channel.
- **j** / **k** — scroll the active log up / down.
- **Enter** — open the compose prompt.

Switch channel tabs by **tapping** them on the touchscreen.

In any list (server picker, user list): **j** = up, **k** = down, **Enter** = select,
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
boot, if a server is flagged **Connect at startup** in the web config, the client
connects to it (with that server's nick and channels). Otherwise it resumes the
previous session — restores the nick, reconnects to the last server, and rejoins
the last channel. (`/part` clears the saved channel; changing nick or connecting
elsewhere updates the saved values.)

### Web configuration

Once online, the device runs a small web UI (open on the local network) at
`http://<device-ip>/` — the IP is printed to the chat log and serial at boot.
From there you can:

- **Settings** — nick, timezone (dropdown), chat **font size** (Small / Medium /
  Large / X-Large), a **Theme** picker (Begonia Default Dark / Default Light /
  Black — the device restarts automatically to apply it), and a **Color
  nicknames** toggle.
- **Servers** — add / edit / delete IRC servers (name, host, port, optional
  per-server nick, a list of **channels** to auto-join, and a **Connect at
  startup** radio — one server can be flagged to auto-connect on boot). Every
  field is editable inline; a per-server nick defaults to the global nick when
  left blank; channels are managed in a popup dialog. This list is the same one
  the on-device **c** picker uses, and it's persisted in NVS. Buttons let you
  connect/disconnect remotely.
- A single **Save** button at the bottom commits all settings and server edits at
  once (edits are held in the page until you press it).
- **Stats** — connection state, server/channel/nick, IP, WiFi RSSI, uptime, free
  heap, SD-card status (auto-refreshing).
- **Import / Export** — save the whole config (settings + server list) to
  `/begonia/begonia-conf.json` on the microSD card, or load it back. Handy for backups
  and copying a setup between devices. On a **fresh install** (or after an NVS
  erase), if that file already exists on the card, the device shows a Yes/No
  prompt on boot offering to import it.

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
- [x] Config import/export to microSD (`/begonia/begonia-conf.json`)
- [x] Multiple channels as tabs (tap to switch), per-channel user list (`u`)
- [ ] Trackball navigation, TLS, SASL
