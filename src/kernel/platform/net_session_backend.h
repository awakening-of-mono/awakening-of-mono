#pragma once
// Online co-op session (docs/online_protocol.md, Session and Timing messages): handshake, slots, nicknames, join
// and leave, ping. Runs on the game thread over a NetTransport; replication and events pass through it as game
// messages. Nothing here touches game state.
#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "net_codec_backend.h"
#include "net_transport_backend.h"

namespace kernel {
namespace net {

struct SessionConfig {
    uint64_t buildHash = 0;
    uint64_t settingsHash = 0;
    uint8_t character = 0;
    std::string nickname;
    uint32_t pingIntervalMs = 1000;
    uint32_t timeoutMs = 30000;  // a first start can stop the game for 14 s while it builds a character
};

// FNV-1a 64 of the version string (protocol: Build hash).
inline uint64_t buildHashOf(const std::string& version) {
    return fnv1a64(version);
}
// FNV-1a 64 over "name=value\n" in the given order (protocol: Settings hash).
uint64_t settingsHashOf(const std::vector<std::pair<std::string, std::string>>& settings);

struct SessionPlayer {
    bool present = false;
    bool local = false;
    uint8_t character = 0;
    std::string nickname;
    // Round trip to that player's machine; only direct links (the host to each guest, a guest to the host). -1 none.
    float rttMs = -1;
    float rttSmoothedMs = -1;
};

struct SessionNotice {
    enum class Kind : uint8_t { Joined, Left, Welcomed, Refused, Ended, ConnectFailed };
    Kind kind = Kind::Joined;
    uint8_t slot = kNoSlot;
    WelcomeResult result = WelcomeResult::Ok;  // Refused: why (the host has the notice too)
    LeaveReason reason = LeaveReason::Quit;    // Left, Ended
};

struct GameMessage {
    uint8_t fromSlot = kNoSlot;
    Channel channel = Channel::Reliable;
    MsgType type = MsgType::Hit;
    Bytes data;  // the whole message, header included
};

class Session {
public:
    Session(NetTransport& transport, Role role, SessionConfig config);

    // Polls the transport, answers the handshake and pings, times out silent peers.
    void update(uint32_t nowMs);
    bool nextNotice(SessionNotice& out);
    bool nextMessage(GameMessage& out);

    Role role() const { return role_; }
    // The host is slot 0; a guest's slot once welcomed, else kNoSlot.
    uint8_t localSlot() const { return localSlot_; }
    bool active() const { return localSlot_ != kNoSlot && !ended_; }
    const SessionPlayer& player(int slot) const { return players_[slot]; }

    // Host: to one guest; guest: only to slot 0. What goes over the unreliable channel waits for flush, which puts it
    // together: a datagram's own cost is larger than most of these messages.
    bool sendTo(uint8_t slot, Channel channel, const Bytes& data);
    void flush();
    // Host: to every welcomed guest but exceptSlot. Guest: to the host.
    int broadcast(Channel channel, const Bytes& data, uint8_t exceptSlot = kNoSlot);
    void pingNow(uint32_t nowMs);
    void leave();

private:
    struct Link {
        bool used = false;
        uint8_t slot = kNoSlot;  // host: kNoSlot until its Hello is accepted
        uint32_t lastHeardMs = 0;
        uint32_t lastPingMs = 0;
        uint16_t pingSeq = 0;
        uint32_t closeAtMs = 0;  // a refused guest: closed once its Welcome had time to leave
        bool closing = false;
        std::vector<Bytes> waiting;  // for flush
    };

    void onOpen(int peer, uint32_t nowMs);
    void onClosed(int peer, LeaveReason reason);
    void onMessage(int peer, Channel channel, Bytes&& data, uint32_t nowMs);
    void hostHello(int peer, const uint8_t* p, size_t n, uint32_t nowMs);
    void refuse(int peer, WelcomeResult result, uint32_t nowMs);
    void removeSlot(uint8_t slot, LeaveReason reason);
    int peerOfSlot(uint8_t slot) const;

    NetTransport& transport_;
    Role role_;
    SessionConfig config_;
    uint8_t localSlot_ = kNoSlot;
    bool ended_ = false;
    std::array<SessionPlayer, kMaxPlayers> players_{};
    std::array<Link, NetTransport::kMaxPeers> links_{};
    std::deque<SessionNotice> notices_;
    std::deque<GameMessage> messages_;
};

}  // namespace net
}  // namespace kernel
