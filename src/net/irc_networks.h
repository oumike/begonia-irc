#pragma once

// Default IRC network list shipped with rhino-irc.
//
// This is the built-in catalog the client offers on first run. User-added and
// user-edited networks should be persisted separately (e.g. NVS/SPIFFS) and
// take precedence over these defaults.
//
// Ports follow the near-universal convention: 6667 plaintext, 6697 TLS.
// TLS is the default; plaintext is retained only for legacy/manual use.

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const char *name;       // Display name
    const char *host;       // Connect hostname (may be a round-robin record)
    uint16_t    port_plain; // Plaintext port (0 if not offered)
    uint16_t    port_tls;   // TLS port (0 if not offered)
    bool        sasl;       // Network commonly expects SASL for authed joins
    bool        round_robin;// Hostname resolves to a random server each connect
    const char *notes;      // Short human-facing description
} irc_network_t;

// Ordered roughly by relevance for an open-source / tech audience.
static const irc_network_t IRC_DEFAULT_NETWORKS[] = {
    { "Libera.Chat", "irc.libera.chat",    6667, 6697, true,  false,
      "FOSS/tech; freenode successor; largest for open source" },
    { "OFTC",        "irc.oftc.net",       6667, 6697, true,  false,
      "Debian, Tor, infrastructure projects" },
    { "EFnet",       "irc.efnet.org",      6667, 6697, false, true,
      "One of the oldest; no central services/registration" },
    { "Undernet",    "irc.undernet.org",   6667, 6697, false, true,
      "Large; channel service via X" },
    { "QuakeNet",    "irc.quakenet.org",   6667, 6697, false, true,
      "Gaming-focused; very large" },
    { "IRCnet",      "open.ircnet.net",    6667, 6697, false, true,
      "Old-school European network" },
    { "Rizon",       "irc.rizon.net",      6667, 6697, false, true,
      "Anime/fansub and general chat" },
    { "DALnet",      "irc.dal.net",        6667, 6697, false, true,
      "Long-running chat communities" },
    { "Snoonet",     "irc.snoonet.org",    6667, 6697, false, false,
      "Reddit-adjacent communities" },
    { "GameSurge",   "irc.gamesurge.net",  6667, 6697, false, true,
      "Gaming" },
    { "Hackint",     "irc.hackint.org",    6667, 6697, false, false,
      "CCC / hacker community" },
    { "freenode",    "irc.freenode.net",   6667, 6697, false, false,
      "Largely abandoned post-2021; legacy only" },
};

static const uint32_t IRC_DEFAULT_NETWORKS_COUNT =
    sizeof(IRC_DEFAULT_NETWORKS) / sizeof(IRC_DEFAULT_NETWORKS[0]);
