#pragma once
// Online co-op, step 3: the dev entry (AOM_NET_HOST / AOM_NET_JOIN with a
// file exchange of the offer and answer), the session, and the player snapshot streams with their interpolation.
// Pure network: the game side (what a player's state is, and where a puppet's pose goes) is link/bridges/net_puppet.h.
#include <cstdint>
#include <string>

#include "net_codec_backend.h"

namespace kernel {
namespace net {

struct OnlineConfig {
    bool host = false;
    std::string dir;  // the exchange folder
    std::string nickname;
    uint64_t buildHash = 0;
    uint8_t character = 0;
};

// Reads AOM_NET_HOST / AOM_NET_JOIN / AOM_NET_NICK. False when neither is set.
bool onlineConfigFromEnv(OnlineConfig& out);

// Starts the transport and the exchange thread. Once only.
void onlineStart(const OnlineConfig& config);
bool onlineStarted();

// The game thread, once a frame: polls the session, decodes snapshots, acknowledges them, relays (host), and sends
// this machine's player (own: null while it has none) at 30 Hz.
void onlineTick(uint32_t nowMs, const PlayerState* own);

// This machine's network slot; kNoSlot until welcomed.
uint8_t onlineLocalSlot();
bool onlineSlotPresent(int slot);
// A remote slot's state drawn 100 ms behind nowMs; false before its first snapshot.
bool onlineRemoteState(int slot, uint32_t nowMs, PlayerState& out);
// The newest decoded state of a slot, undelayed (for measurement); false before its first snapshot.
bool onlineNewestState(int slot, PlayerState& out);

struct OnlineStats {
    float rttMs = -1;            // the smoothed round trip to the host (guest) or to the first guest (host)
    int snapshotsPerSecond = 0;  // snapshots applied from the other slots in the last whole second
    int sentPerSecond = 0;
    int bytesInPerSecond = 0, bytesOutPerSecond = 0;
};
OnlineStats onlineStats();

}  // namespace net
}  // namespace kernel
