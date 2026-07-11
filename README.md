# begonia-irc

An LVGL-based IRC client firmware for the [LilyGo T-Deck](https://www.lilygo.cc/products/t-deck) (ESP32-S3).

## Layout

The screen is a header bar, a scrolling chat log, and a footer bar:

- **Header** — network/status (left), an uptime clock (center), your nick (right).
- **Chat** — scrolling message log, dark-navy theme.
- **Footer** — current channel (left), input hint (right).

Press **Enter** to open the compose prompt, type a message or `/command`, and press
**Enter** again to send (**Esc** cancels, **Backspace** edits).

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

## Status / roadmap

- [x] Display + keyboard bring-up, dark-navy LVGL UI
- [x] Plaintext IRC, `/connect` and core commands, PING/PONG keep-alive
- [ ] TLS (port 6697) via `WiFiClientSecure`
- [ ] SASL auth (Libera/OFTC)
- [ ] Real clock via NTP (currently uptime)
- [ ] Multiple buffers / channel switching, trackball navigation
