// Online co-op, step 3 (net_online_backend.h).
#include "net_online_backend.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <thread>

#include <SDL.h>

#include "net_session_backend.h"
#include "net_transport_backend.h"

namespace kernel {
namespace net {

namespace {

namespace fs = std::filesystem;

// HOST CHOICE: 30 snapshots a second, drawn 100 ms behind, the exchange waits 120 s (plan, Replication).
constexpr uint32_t kSendIntervalMs = 33;
constexpr uint32_t kDelayMs = 100;
constexpr uint32_t kExchangeWaitMs = 120000;
constexpr size_t kInterpKeep = 32;

struct Timed {
    uint32_t t = 0;
    PlayerState s;
};

struct Online {
    OnlineConfig config;
    NetTransport transport;
    std::unique_ptr<Session> session;
    std::thread exchange;
    std::atomic<int> exchangeState{0};  // 0 running, 1 connected, 2 failed
    bool started = false;
    bool sessionLive = false;
    // Streams: send[src][dst] codes src's state toward dst (own state, or a relayed guest's on the host).
    std::array<std::array<SnapshotSender<PlayerStateQ>, kMaxPlayers>, kMaxPlayers> send{};
    std::array<SnapshotRing<PlayerStateQ>, kMaxPlayers> recv{};
    std::array<bool, kMaxPlayers> haveNewest{};
    std::array<PlayerStateQ, kMaxPlayers> newestQ{};
    std::array<std::deque<Timed>, kMaxPlayers> interp{};
    uint32_t lastSendMs = 0;
    // Per-second counters.
    uint32_t windowStart = 0;
    int applied = 0, sent = 0, bytesIn = 0, bytesOut = 0;
    OnlineStats last;
};

Online& online() {
    static Online o;
    return o;
}

void writeAtomically(const fs::path& path, const std::string& text) {
    const fs::path tmp = path.string() + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        f << text;
    }
    std::error_code ec;
    fs::rename(tmp, path, ec);
}

bool waitForFile(const fs::path& path, std::string& text) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(kExchangeWaitMs);
    while (std::chrono::steady_clock::now() < until) {
        std::error_code ec;
        if (fs::exists(path, ec)) {
            std::ifstream f(path, std::ios::binary);
            std::stringstream ss;
            ss << f.rdbuf();
            text = ss.str();
            if (!text.empty())
                return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
}

void runExchange(Online* o) {
    const fs::path dir(o->config.dir);
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path offerPath = dir / "offer.sdp", answerPath = dir / "answer.sdp";
    bool ok = false;
    if (o->config.host) {
        fs::remove(answerPath, ec);
        std::string offer, answer;
        const int peer = o->transport.hostCreateOffer(offer);
        if (peer >= 0) {
            writeAtomically(offerPath, offer);
            SDL_Log("[net] host: offer written to %s; waiting for the answer", offerPath.string().c_str());
            ok = waitForFile(answerPath, answer) && o->transport.hostAcceptAnswer(peer, answer);
        }
        fs::remove(offerPath, ec);
        fs::remove(answerPath, ec);
    } else {
        std::string offer, answer;
        SDL_Log("[net] guest: waiting for the offer in %s", dir.string().c_str());
        if (waitForFile(offerPath, offer) && o->transport.guestAcceptOffer(offer, answer)) {
            fs::remove(offerPath, ec);
            writeAtomically(answerPath, answer);
            ok = true;
        }
    }
    SDL_Log("[net] exchange %s", ok ? "done" : "FAILED");
    o->exchangeState.store(ok ? 1 : 2);
}

float lerp(float a, float b, float u) {
    return a + (b - a) * u;
}

PlayerState interpolate(const PlayerState& a, const PlayerState& b, float u) {
    PlayerState out = u < 0.5f ? a : b;
    for (int i = 0; i < 3; ++i)
        out.pos[i] = lerp(a.pos[i], b.pos[i], u);
    float dot = 0;
    for (int i = 0; i < 4; ++i)
        dot += a.quat[i] * b.quat[i];
    const float sign = dot < 0 ? -1.0f : 1.0f;
    float len = 0;
    for (int i = 0; i < 4; ++i) {
        out.quat[i] = lerp(a.quat[i], sign * b.quat[i], u);
        len += out.quat[i] * out.quat[i];
    }
    len = std::sqrt(len);
    if (len > 0)
        for (float& q : out.quat)
            q /= len;
    if (a.motion == b.motion && b.frame >= a.frame)
        out.frame = lerp(a.frame, b.frame, u);
    return out;
}

void onSnapshot(Online& o, const GameMessage& m, uint32_t nowMs) {
    SnapshotHeader h;
    if (!peekSnapshot(m.data.data(), m.data.size(), h) || h.type != MsgType::PlayerSnapshot || h.slot >= kMaxPlayers ||
        h.slot == o.session->localSlot())
        return;
    // A guest's own stream reaches the host directly; any other slot comes through the host.
    if (o.session->role() == Role::Host && h.slot != m.fromSlot)
        return;
    const PlayerStateQ* base = nullptr;
    if (h.baseline != kNoBaseline) {
        base = o.recv[h.slot].find(h.baseline);
        if (base == nullptr)
            return;
    }
    PlayerStateQ q;
    if (!decodePlayerSnapshot(m.data.data(), m.data.size(), base, h, q))
        return;
    o.bytesIn += static_cast<int>(m.data.size());
    const bool newer = !o.recv[h.slot].hasNewest() || sequenceNewer(h.sequence, o.recv[h.slot].newest());
    o.recv[h.slot].put(h.sequence, q);
    SnapshotAckMsg ack{MsgType::PlayerSnapshot, h.slot, o.recv[h.slot].newest()};
    Bytes b;
    encode(ack, b);
    o.session->sendTo(m.fromSlot, Channel::Unreliable, b);
    if (!newer)
        return;
    o.haveNewest[h.slot] = true;
    o.newestQ[h.slot] = q;
    std::deque<Timed>& d = o.interp[h.slot];
    d.push_back({nowMs, dequantise(q)});
    while (d.size() > kInterpKeep)
        d.pop_front();
    ++o.applied;
}

void sendStream(Online& o, uint8_t src, uint8_t dst, const PlayerStateQ& q) {
    SnapshotSender<PlayerStateQ>& s = o.send[src][dst];
    uint16_t baseSeq = kNoBaseline;
    const PlayerStateQ* base = s.baseline(baseSeq);
    const uint16_t seq = s.next;
    s.next = nextSequence(s.next);
    Bytes b;
    encodePlayerSnapshot(src, seq, baseSeq, base, q, b);
    s.sent.put(seq, q);
    if (o.session->sendTo(dst, Channel::Unreliable, b)) {
        ++o.sent;
        o.bytesOut += static_cast<int>(b.size());
    }
}

}  // namespace

bool onlineConfigFromEnv(OnlineConfig& out) {
    const char* host = std::getenv("AOM_NET_HOST");
    const char* join = std::getenv("AOM_NET_JOIN");
    const char* v = (host && *host) ? host : ((join && *join) ? join : nullptr);
    if (v == nullptr)
        return false;
    out.host = host && *host;
    if (std::strcmp(v, "1") == 0) {
        std::error_code ec;
        out.dir = (fs::temp_directory_path(ec) / "aom_net_local").string();
    } else {
        out.dir = v;
    }
    const char* nick = std::getenv("AOM_NET_NICK");
    out.nickname = (nick && *nick) ? nick : (out.host ? "Host" : "Guest");
    return true;
}

void onlineStart(const OnlineConfig& config) {
    Online& o = online();
    if (o.started)
        return;
    o.started = true;
    o.config = config;
    TransportConfig tc;
    tc.bindAddress = "127.0.0.1";
    const Role role = config.host ? Role::Host : Role::Guest;
    if (!o.transport.start(role, tc)) {
        SDL_Log("[net] transport start FAILED");
        o.exchangeState.store(2);
        return;
    }
    SessionConfig sc;
    sc.buildHash = config.buildHash;
    sc.settingsHash = settingsHashOf({{"coop", "1"}});
    sc.character = config.character;
    sc.nickname = config.nickname;
    o.session = std::make_unique<Session>(o.transport, role, sc);
    SDL_Log("[net] %s, exchange folder %s, nickname %s", config.host ? "host" : "guest", config.dir.c_str(),
            config.nickname.c_str());
    o.exchange = std::thread(runExchange, &o);
    o.exchange.detach();
}

bool onlineStarted() {
    return online().started;
}

void onlineTick(uint32_t nowMs, const PlayerState* own) {
    Online& o = online();
    if (!o.started || o.exchangeState.load() != 1 || !o.session)
        return;
    o.session->update(nowMs);
    SessionNotice n;
    while (o.session->nextNotice(n)) {
        SDL_Log("[net] notice %d slot %d result %s reason %d", static_cast<int>(n.kind), n.slot,
                welcomeResultName(n.result), static_cast<int>(n.reason));
        if (n.kind == SessionNotice::Kind::Left && n.slot < kMaxPlayers) {
            o.interp[n.slot].clear();
            o.recv[n.slot].clear();
            o.haveNewest[n.slot] = false;
            for (auto& row : o.send)
                row[n.slot] = {};
            o.send[n.slot] = {};
        }
    }
    GameMessage m;
    while (o.session->nextMessage(m)) {
        if (m.type == MsgType::PlayerSnapshot) {
            onSnapshot(o, m, nowMs);
        } else if (m.type == MsgType::SnapshotAck) {
            SnapshotAckMsg a;
            if (decode(m.data.data(), m.data.size(), a) && a.kind == MsgType::PlayerSnapshot && a.slot < kMaxPlayers &&
                m.fromSlot < kMaxPlayers)
                o.send[a.slot][m.fromSlot].onAck(a.sequence);
        }
    }
    const uint8_t me = o.session->localSlot();
    if (me < kMaxPlayers && own != nullptr && nowMs - o.lastSendMs >= kSendIntervalMs) {
        o.lastSendMs = nowMs;
        const PlayerStateQ q = quantise(*own);
        if (o.session->role() == Role::Guest) {
            sendStream(o, me, 0, q);
        } else {
            for (uint8_t dst = 1; dst < kMaxPlayers; ++dst) {
                if (!o.session->player(dst).present)
                    continue;
                sendStream(o, 0, dst, q);
                for (uint8_t src = 1; src < kMaxPlayers; ++src)
                    if (src != dst && o.haveNewest[src])
                        sendStream(o, src, dst, o.newestQ[src]);
            }
        }
    }
    if (nowMs - o.windowStart >= 1000) {
        o.last.snapshotsPerSecond = o.applied;
        o.last.sentPerSecond = o.sent;
        o.last.bytesInPerSecond = o.bytesIn;
        o.last.bytesOutPerSecond = o.bytesOut;
        const int peerSlot = o.session->role() == Role::Guest ? 0 : 1;
        o.last.rttMs = o.session->player(peerSlot).rttSmoothedMs;
        o.applied = o.sent = o.bytesIn = o.bytesOut = 0;
        o.windowStart = nowMs;
    }
}

uint8_t onlineLocalSlot() {
    const Online& o = online();
    return o.session && o.exchangeState.load() == 1 ? o.session->localSlot() : kNoSlot;
}

bool onlineSlotPresent(int slot) {
    const Online& o = online();
    return slot >= 0 && slot < kMaxPlayers && o.session && o.session->player(slot).present;
}

bool onlineRemoteState(int slot, uint32_t nowMs, PlayerState& out) {
    const Online& o = online();
    if (slot < 0 || slot >= kMaxPlayers || o.interp[slot].empty())
        return false;
    const std::deque<Timed>& d = o.interp[slot];
    const uint32_t t = nowMs - kDelayMs;
    if (static_cast<int32_t>(t - d.front().t) <= 0) {
        out = d.front().s;
        return true;
    }
    for (size_t i = 1; i < d.size(); ++i) {
        if (static_cast<int32_t>(t - d[i].t) <= 0) {
            const Timed& a = d[i - 1];
            const Timed& b = d[i];
            const float span = static_cast<float>(b.t - a.t);
            const float u = span > 0 ? static_cast<float>(t - a.t) / span : 1.0f;
            out = interpolate(a.s, b.s, u);
            return true;
        }
    }
    out = d.back().s;
    return true;
}

bool onlineNewestState(int slot, PlayerState& out) {
    const Online& o = online();
    if (slot < 0 || slot >= kMaxPlayers || o.interp[slot].empty())
        return false;
    out = o.interp[slot].back().s;
    return true;
}

OnlineStats onlineStats() {
    return online().last;
}

}  // namespace net
}  // namespace kernel
