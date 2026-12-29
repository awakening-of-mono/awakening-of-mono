// Online co-op session (net_session_backend.h).
#include "net_session_backend.h"

namespace kernel {
namespace net {

namespace {
constexpr uint32_t kRefuseLingerMs = 500;
// HOST CHOICE: the longest bundle. With the layers below it, it still fits a datagram no router has to split.
constexpr size_t kMaxBundle = 1100;
}

uint64_t settingsHashOf(const std::vector<std::pair<std::string, std::string>>& settings) {
    uint64_t h = 1469598103934665603ull;  // FNV-1a 64 offset basis
    for (const auto& [name, value] : settings) {
        h = fnv1a64(name, h);
        h = fnv1a64("=", 1, h);
        h = fnv1a64(value, h);
        h = fnv1a64("\n", 1, h);
    }
    return h;
}

Session::Session(NetTransport& transport, Role role, SessionConfig config)
    : transport_(transport), role_(role), config_(std::move(config)) {
    if (role_ == Role::Host) {
        localSlot_ = 0;
        players_[0].present = true;
        players_[0].local = true;
        players_[0].character = config_.character;
        players_[0].nickname = config_.nickname;
    }
}

int Session::peerOfSlot(uint8_t slot) const {
    if (role_ == Role::Guest)
        return slot == 0 && links_[0].used ? 0 : -1;
    for (int i = 0; i < NetTransport::kMaxPeers; ++i)
        if (links_[i].used && links_[i].slot == slot)
            return i;
    return -1;
}

bool Session::sendTo(uint8_t slot, Channel channel, const Bytes& data) {
    const int peer = peerOfSlot(slot);
    if (peer < 0)
        return false;
    if (channel == Channel::Reliable || data.size() > kMaxBundle)
        return transport_.send(peer, channel, data);
    if (!transport_.isOpen(peer))
        return false;
    links_[peer].waiting.push_back(data);
    return true;
}

void Session::flush() {
    for (int i = 0; i < NetTransport::kMaxPeers; ++i) {
        std::vector<Bytes>& waiting = links_[i].waiting;
        for (size_t first = 0; first < waiting.size();) {
            Bytes b{kProtocolVersion, static_cast<uint8_t>(MsgType::Bundle)};
            size_t end = first;
            while (end < waiting.size() && (end == first || b.size() + 2 + waiting[end].size() <= kMaxBundle)) {
                const Bytes& m = waiting[end++];
                b.push_back(static_cast<uint8_t>(m.size()));
                b.push_back(static_cast<uint8_t>(m.size() >> 8));
                b.insert(b.end(), m.begin(), m.end());
            }
            transport_.send(i, Channel::Unreliable, end == first + 1 ? waiting[first] : b);
            first = end;
        }
        waiting.clear();
    }
}

int Session::broadcast(Channel channel, const Bytes& data, uint8_t exceptSlot) {
    int sent = 0;
    for (int i = 0; i < NetTransport::kMaxPeers; ++i) {
        const Link& l = links_[i];
        if (!l.used || l.closing || l.slot == kNoSlot || l.slot == exceptSlot)
            continue;
        if (role_ == Role::Guest && i != 0)
            continue;
        sent += transport_.send(i, channel, data) ? 1 : 0;
    }
    return sent;
}

void Session::pingNow(uint32_t nowMs) {
    for (int i = 0; i < NetTransport::kMaxPeers; ++i) {
        Link& l = links_[i];
        if (!l.used || l.closing)
            continue;
        PingMsg ping{l.pingSeq = nextSequence(l.pingSeq), nowMs};
        Bytes b;
        encode(ping, b);
        transport_.send(i, Channel::Unreliable, b);
        l.lastPingMs = nowMs;
    }
}

void Session::leave() {
    LeaveMsg m{role_ == Role::Host ? LeaveReason::HostClosed : LeaveReason::Quit};
    Bytes b;
    encode(m, b);
    for (int i = 0; i < NetTransport::kMaxPeers; ++i) {
        if (!links_[i].used)
            continue;
        transport_.send(i, Channel::Reliable, b);
        transport_.closePeer(i);
        links_[i] = Link{};
    }
    for (int s = 0; s < kMaxPlayers; ++s)
        if (!players_[s].local)
            players_[s] = SessionPlayer{};
    ended_ = true;
}

void Session::removeSlot(uint8_t slot, LeaveReason reason) {
    if (slot >= kMaxPlayers || !players_[slot].present || players_[slot].local)
        return;
    players_[slot] = SessionPlayer{};
    notices_.push_back({SessionNotice::Kind::Left, slot, WelcomeResult::Ok, reason});
    if (role_ == Role::Host) {
        PlayerLeftMsg m{slot, reason};
        Bytes b;
        encode(m, b);
        broadcast(Channel::Reliable, b, slot);
    }
}

void Session::refuse(int peer, WelcomeResult result, uint32_t nowMs) {
    WelcomeMsg w;
    w.result = result;
    Bytes b;
    encode(w, b);
    transport_.send(peer, Channel::Reliable, b);
    links_[peer].closing = true;
    links_[peer].closeAtMs = nowMs + kRefuseLingerMs;
    notices_.push_back({SessionNotice::Kind::Refused, kNoSlot, result});
}

void Session::hostHello(int peer, const uint8_t* p, size_t n, uint32_t nowMs) {
    Link& l = links_[peer];
    if (l.slot != kNoSlot || l.closing)
        return;
    uint8_t version = 0;
    MsgType type{};
    peekHeader(p, n, version, type);
    if (version != kProtocolVersion)
        return refuse(peer, WelcomeResult::VersionMismatch, nowMs);
    HelloMsg h;
    if (!decode(p, n, h))
        return;
    if (h.buildHash != config_.buildHash)
        return refuse(peer, WelcomeResult::BuildMismatch, nowMs);
    if (h.settingsHash != config_.settingsHash)
        return refuse(peer, WelcomeResult::SettingsMismatch, nowMs);
    if (h.nickname.empty() || h.nickname.size() > kMaxNickname)
        return refuse(peer, WelcomeResult::BadNickname, nowMs);
    uint8_t slot = kNoSlot;
    for (uint8_t s = 1; s < kMaxPlayers && slot == kNoSlot; ++s)
        if (!players_[s].present)
            slot = s;
    if (slot == kNoSlot)
        return refuse(peer, WelcomeResult::Full, nowMs);

    l.slot = slot;
    SessionPlayer& pl = players_[slot];
    pl = SessionPlayer{};
    pl.present = true;
    pl.character = h.character;
    pl.nickname = h.nickname;

    WelcomeMsg w;
    w.result = WelcomeResult::Ok;
    w.slot = slot;
    for (uint8_t s = 0; s < kMaxPlayers; ++s)
        if (players_[s].present)
            w.roster.push_back({s, players_[s].character, players_[s].nickname});
    Bytes b;
    encode(w, b);
    transport_.send(peer, Channel::Reliable, b);

    PlayerJoinedMsg j{{slot, pl.character, pl.nickname}};
    Bytes jb;
    encode(j, jb);
    broadcast(Channel::Reliable, jb, slot);
    notices_.push_back({SessionNotice::Kind::Joined, slot});
}

void Session::onOpen(int peer, uint32_t nowMs) {
    Link& l = links_[peer];
    if (!l.used) {
        l = Link{};
        l.used = true;
    }
    l.lastHeardMs = nowMs;
    l.lastPingMs = nowMs;
    if (role_ == Role::Guest) {
        l.slot = 0;  // the guest's one link is the host
        HelloMsg h{config_.buildHash, config_.settingsHash, config_.character, config_.nickname};
        Bytes b;
        encode(h, b);
        transport_.send(peer, Channel::Reliable, b);
    }
}

void Session::onClosed(int peer, LeaveReason reason) {
    Link l = links_[peer];
    links_[peer] = Link{};
    transport_.closePeer(peer);
    if (!l.used) {
        notices_.push_back({SessionNotice::Kind::ConnectFailed, kNoSlot});
        return;
    }
    if (role_ == Role::Host) {
        if (l.slot != kNoSlot)
            removeSlot(l.slot, reason);
        return;
    }
    // A guest that loses the host has no session left.
    for (int s = 0; s < kMaxPlayers; ++s)
        if (!players_[s].local)
            players_[s] = SessionPlayer{};
    if (!ended_)
        notices_.push_back({SessionNotice::Kind::Ended, 0, WelcomeResult::Ok,
                            reason == LeaveReason::Quit ? LeaveReason::HostClosed : reason});
    ended_ = true;
}

void Session::onMessage(int peer, Channel channel, Bytes&& data, uint32_t nowMs) {
    Link& l = links_[peer];
    if (!l.used) {
        // A message ahead of Open (one channel opened first).
        l = Link{};
        l.used = true;
        l.lastPingMs = nowMs;
        if (role_ == Role::Guest)
            l.slot = 0;
    }
    l.lastHeardMs = nowMs;
    uint8_t version = 0;
    MsgType type{};
    if (!peekHeader(data.data(), data.size(), version, type))
        return;
    const uint8_t* p = data.data();
    const size_t n = data.size();

    if (type == MsgType::Bundle && version == kProtocolVersion) {
        for (size_t at = 2; at + 2 <= n && links_[peer].used;) {
            const size_t size = p[at] | static_cast<size_t>(p[at + 1]) << 8;
            at += 2;
            if (size == 0 || at + size > n || (size >= 2 && p[at + 1] == static_cast<uint8_t>(MsgType::Bundle)))
                return;
            onMessage(peer, channel, Bytes(p + at, p + at + size), nowMs);
            at += size;
        }
        return;
    }
    if (role_ == Role::Host && type == MsgType::Hello)
        return hostHello(peer, p, n, nowMs);
    if (role_ == Role::Guest && type == MsgType::Welcome) {
        WelcomeMsg w;
        if (version != kProtocolVersion) {
            w.result = WelcomeResult::VersionMismatch;
        } else if (!decode(p, n, w)) {
            return;
        }
        if (w.result != WelcomeResult::Ok || w.slot == 0 || w.slot >= kMaxPlayers) {
            notices_.push_back({SessionNotice::Kind::Refused, kNoSlot, w.result});
            ended_ = true;
            links_[peer].closing = true;
            links_[peer].closeAtMs = nowMs;
            return;
        }
        localSlot_ = w.slot;
        for (const RosterEntry& e : w.roster) {
            if (e.slot >= kMaxPlayers)
                continue;
            SessionPlayer& pl = players_[e.slot];
            pl.present = true;
            pl.local = e.slot == localSlot_;
            pl.character = e.character;
            pl.nickname = e.nickname;
        }
        notices_.push_back({SessionNotice::Kind::Welcomed, localSlot_});
        return;
    }
    if (version != kProtocolVersion)
        return;
    switch (type) {
    case MsgType::Ping: {
        PingMsg ping;
        if (!decode(p, n, ping))
            return;
        PongMsg pong{ping.sequence, ping.timeMs};
        Bytes b;
        encode(pong, b);
        transport_.send(peer, Channel::Unreliable, b);
        return;
    }
    case MsgType::Pong: {
        PongMsg pong;
        if (!decode(p, n, pong) || l.slot == kNoSlot)
            return;
        SessionPlayer& pl = players_[l.slot];
        pl.rttMs = static_cast<float>(nowMs - pong.timeMs);
        pl.rttSmoothedMs = pl.rttSmoothedMs < 0 ? pl.rttMs : pl.rttSmoothedMs + (pl.rttMs - pl.rttSmoothedMs) / 8;
        return;
    }
    case MsgType::Leave: {
        LeaveMsg m;
        if (!decode(p, n, m))
            return;
        onClosed(peer, m.reason);
        return;
    }
    case MsgType::PlayerJoined: {
        PlayerJoinedMsg m;
        if (role_ != Role::Guest || !decode(p, n, m) || m.player.slot >= kMaxPlayers || m.player.slot == localSlot_)
            return;
        SessionPlayer& pl = players_[m.player.slot];
        pl = SessionPlayer{};
        pl.present = true;
        pl.character = m.player.character;
        pl.nickname = m.player.nickname;
        notices_.push_back({SessionNotice::Kind::Joined, m.player.slot});
        return;
    }
    case MsgType::PlayerLeft: {
        PlayerLeftMsg m;
        if (role_ != Role::Guest || !decode(p, n, m))
            return;
        removeSlot(m.slot, m.reason);
        return;
    }
    case MsgType::Hello:
    case MsgType::Welcome:
    case MsgType::Bundle:
        return;
    default:
        break;
    }
    // Game messages: only from a welcomed peer.
    if (l.slot == kNoSlot || (role_ == Role::Guest && localSlot_ == kNoSlot))
        return;
    messages_.push_back({l.slot, channel, type, std::move(data)});
}

void Session::update(uint32_t nowMs) {
    flush();
    TransportEvent e;
    while (transport_.poll(e)) {
        switch (e.kind) {
        case TransportEvent::Kind::Open:
            onOpen(e.peer, nowMs);
            break;
        case TransportEvent::Kind::Closed:
            onClosed(e.peer, LeaveReason::Quit);
            break;
        case TransportEvent::Kind::Message:
            onMessage(e.peer, e.channel, std::move(e.data), nowMs);
            break;
        }
    }
    for (int i = 0; i < NetTransport::kMaxPeers; ++i) {
        Link& l = links_[i];
        if (!l.used)
            continue;
        if (l.closing) {
            if (static_cast<int32_t>(nowMs - l.closeAtMs) >= 0) {
                transport_.closePeer(i);
                l = Link{};
            }
            continue;
        }
        if (nowMs - l.lastHeardMs > config_.timeoutMs) {
            onClosed(i, LeaveReason::TimedOut);
            continue;
        }
        if (nowMs - l.lastPingMs >= config_.pingIntervalMs) {
            PingMsg ping{l.pingSeq = nextSequence(l.pingSeq), nowMs};
            Bytes b;
            encode(ping, b);
            transport_.send(i, Channel::Unreliable, b);
            l.lastPingMs = nowMs;
        }
    }
}

bool Session::nextNotice(SessionNotice& out) {
    if (notices_.empty())
        return false;
    out = notices_.front();
    notices_.pop_front();
    return true;
}

bool Session::nextMessage(GameMessage& out) {
    if (messages_.empty())
        return false;
    out = std::move(messages_.front());
    messages_.pop_front();
    return true;
}

}  // namespace net
}  // namespace kernel
