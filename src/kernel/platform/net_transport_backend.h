#pragma once
// Online co-op transport (docs/online_protocol.md, Transport): WebRTC data channels through libdatachannel, one
// peer connection per guest, star layout. Each connection carries a reliable ordered channel and an unreliable
// unordered one. Signaling is the caller's: descriptions are produced and consumed whole (every candidate
// gathered), so they can pass in-process, through files, or later through the signaling server.
// libdatachannel's headers stay in net_transport_backend.cpp.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace kernel {
namespace net {

enum class Channel : uint8_t { Reliable = 0, Unreliable = 1 };
enum class Role : uint8_t { Host, Guest };

struct TransportConfig {
    // Empty: every interface. "127.0.0.1" keeps a same-machine session on loopback.
    std::string bindAddress;
    // "stun:host:port" or "turn:user:pass@host:port"; none for a same-machine or LAN session.
    std::vector<std::string> iceServers;
    int gatherTimeoutMs = 5000;
};

struct TransportEvent {
    enum class Kind : uint8_t { Open, Closed, Message };
    Kind kind = Kind::Message;
    int peer = -1;
    Channel channel = Channel::Reliable;
    std::vector<uint8_t> data;
};

class NetTransport {
public:
    // Host: guests' connections; one of them may be a guest being refused.
    static constexpr int kMaxPeers = 4;

    NetTransport();
    ~NetTransport();
    NetTransport(const NetTransport&) = delete;
    NetTransport& operator=(const NetTransport&) = delete;

    bool start(Role role, const TransportConfig& config);
    void shutdown();
    Role role() const;

    // Host: a new connection and its offer. Returns the peer id, or -1 (no free peer, or gathering timed out).
    int hostCreateOffer(std::string& offer);
    bool hostAcceptAnswer(int peer, const std::string& answer);
    // Guest: the answer to the host's offer. The guest's single connection is peer 0.
    bool guestAcceptOffer(const std::string& offer, std::string& answer);

    // False when that channel of the peer is not open or the message is larger than the protocol allows.
    bool send(int peer, Channel channel, const uint8_t* data, size_t size);
    bool send(int peer, Channel channel, const std::vector<uint8_t>& data) {
        return send(peer, channel, data.data(), data.size());
    }
    bool isOpen(int peer) const;
    void closePeer(int peer);

    // Open fires once both channels of a peer are open; Closed once, when either closes or the connection fails.
    // A message can arrive before Open (one channel opened first).
    bool poll(TransportEvent& out);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace net
}  // namespace kernel
