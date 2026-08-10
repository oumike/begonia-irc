#pragma once

#include <Arduino.h>
#include <WiFiClient.h>
#include <vector>

// Minimal plaintext IRC connection (port 6667). TLS (6697) is a planned
// follow-up — see connect().
//
// Incoming server activity is rendered by calling ui::addLine() directly.

class IrcClient {
public:
    bool connect(const char* host, uint16_t port);
    void disconnect();
    bool connected();

    void setNick(const char* nick);
    const String& nick() const { return _nick; }
    bool registered() const { return _registered; }  // server accepted us (001 seen)

    // Called once when the server accepts registration (RPL_WELCOME / 001).
    // Used to auto-join a saved channel on reconnect.
    void onRegistered(void (*cb)()) { _onRegistered = cb; }

    // Pump incoming bytes. Call frequently from loop().
    void loop();

    void join(const char* channel);
    void part(const char* channel);
    void privmsg(const char* target, const char* text);
    void action(const char* target, const char* text);
    void sendRaw(const String& line);

    // Current members of a channel (for the 'u' user list); nullptr if unknown.
    const std::vector<String>* members(const String& channel) const;

private:
    struct ChanState {
        String              name;
        std::vector<String> members;
        bool                loading;  // mid NAMES burst (353s before 366)
    };

    WiFiClient _client;
    String     _nick     = "";
    String     _rxbuf    = "";
    bool        _registered = false;
    void      (*_onRegistered)() = nullptr;
    std::vector<ChanState> _chans;

    void sendRegistration();
    void handleLine(const String& line);

    // Membership bookkeeping.
    ChanState* findChan(const String& name);
    ChanState& ensureChan(const String& name);
    void       dropChan(const String& name);
    void       addMember(const String& chan, const String& nick);
    void       removeMember(const String& chan, const String& nick);
    void       removeMemberEverywhere(const String& nick);
    void       renameMemberEverywhere(const String& oldNick, const String& newNick);
};
