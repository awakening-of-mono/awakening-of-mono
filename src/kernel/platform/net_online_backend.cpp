// Online co-op: connection, session and snapshot streams (net_online_backend.h).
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
#include <mutex>
#include <random>
#include <sstream>
#include <thread>
#include <type_traits>
#include <utility>

#include <SDL.h>

#include "horse_colour_backend.h"
#include "net_session_backend.h"
#include "net_transport_backend.h"
#include "settings_backend.h"

namespace kernel {
namespace net {

namespace {

namespace fs = std::filesystem;

// HOST CHOICE: a snapshot each tick, 60 a second; the dev entry's exchange waits 120 s, and a host that has
// the reply waits 45 s for the guest (longer than one full round of ICE checks at 2 s each on every address).
constexpr uint32_t kSendIntervalMs = 14;
// HOST CHOICE: how far behind the other players are drawn at first, at least and at most; Playout finds the place
// between. A gap above kPauseMs is a game that stood still, not the network.
constexpr float kDelayFirstMs = 80.0f, kDelayLeastMs = 20.0f, kDelayMostMs = 200.0f, kDelaySpareMs = 4.0f;
constexpr int32_t kPauseMs = 400;
constexpr uint32_t kExchangeWaitMs = 120000;
constexpr uint32_t kConnectWaitMs = 45000;
constexpr uint32_t kFailLingerMs = 1000;  // a refusal still has to reach the guest
constexpr size_t kInterpKeep = 48;
constexpr const char* kDefaultServer = "stun:stun.cloudflare.com:3478";

template <class S> struct Timed {
    uint32_t t = 0;  // when its machine took it, by that machine's clock
    S s;
};

// When to draw what another machine sends. Its snapshots carry its own clock, so the time between two of them is right
// however unevenly they arrive. The delay is what the arrivals of late have needed for the next one to be there in time.
class Playout {
public:
    // The whole of a time a snapshot gives the low bits of: the one nearest to what that clock should say now.
    uint32_t sentAt(uint32_t nowMs, uint16_t time) const {
        if (!started_)
            return time;
        const uint32_t about = newest_ + (nowMs - heard_);
        const int16_t off = static_cast<int16_t>(static_cast<uint16_t>(time - static_cast<uint16_t>(about)));
        return about + static_cast<uint32_t>(static_cast<int32_t>(off));
    }
    void arrived(uint32_t nowMs, uint32_t sent) {
        const int32_t travel = static_cast<int32_t>(nowMs - sent);
        if (!started_) {
            *this = Playout{};
            started_ = true;
            newest_ = sent;
            offset_ = least_ = travel;
            since_ = at_ = heard_ = nowMs;
            return;
        }
        offset_ = std::min(offset_, travel);
        least_ = std::min(least_, travel);
        if (static_cast<int32_t>(sent - newest_) <= 0)
            return;
        const int32_t gap = travel - offset_ + static_cast<int32_t>(sent - newest_);
        if (gap < kPauseMs)
            need_ = std::max(need_, static_cast<float>(gap));
        newest_ = sent;
        heard_ = nowMs;
    }
    void step(uint32_t nowMs) {
        const float ms = std::min(static_cast<float>(nowMs - at_), 100.0f);
        at_ = nowMs;
        need_ = std::max(need_ - 0.008f * ms, 0.0f);
        const float to = std::clamp(need_ + kDelaySpareMs, kDelayLeastMs, kDelayMostMs);
        delay_ = to > delay_ ? std::min(to, delay_ + 0.1f * ms) : std::max(to, delay_ - 0.02f * ms);
        // The two clocks drift apart, and the way can get longer: every 2 s a little of what the shortest travel grew.
        if (nowMs - since_ >= 2000) {
            offset_ += std::min(least_ - offset_, 1);
            least_ = offset_ + kPauseMs;
            since_ = nowMs;
        }
    }
    uint32_t drawnAt(uint32_t nowMs) const {
        return nowMs - static_cast<uint32_t>(offset_) - static_cast<uint32_t>(delay_);
    }
    float delay() const { return delay_; }

private:
    bool started_ = false;
    uint32_t newest_ = 0, heard_ = 0;  // the newest snapshot's time, and when it came
    int32_t offset_ = 0, least_ = 0;   // arrival less the sender's time, the smallest of all and of the last 2 s
    uint32_t since_ = 0, at_ = 0;
    float need_ = kDelayFirstMs, delay_ = kDelayFirstMs;
};

// One kind of snapshot between the machines: send[src][dst] codes src's state toward dst (this machine's own, or a
// guest's the host relays).
template <class S, class Q> struct Streams {
    std::array<std::array<SnapshotSender<Q>, kMaxPlayers>, kMaxPlayers> send{};
    std::array<SnapshotRing<Q>, kMaxPlayers> recv{};
    std::array<bool, kMaxPlayers> haveNewest{};
    std::array<Q, kMaxPlayers> newest{};
    std::array<uint16_t, kMaxPlayers> newestTime{};   // as its snapshot said it
    std::array<uint32_t, kMaxPlayers> newestSince{};  // when it arrived
    std::array<uint8_t, kMaxPlayers> toAck{},
        toRelay{};  // by source: 1 and the slot to tell; a bit for each destination
    std::array<std::deque<Timed<S>>, kMaxPlayers> interp{};
    // The state drawn this tick, worked out once.
    std::array<S, kMaxPlayers> drawn{};
    std::array<uint32_t, kMaxPlayers> drawnTick{};

    void forget(int slot) {
        interp[slot].clear();
        recv[slot].clear();
        haveNewest[slot] = false;
        toAck[slot] = toRelay[slot] = 0;
        drawnTick[slot] = 0;
        for (auto& row : send)
            row[slot] = {};
        send[slot] = {};
    }
};

// One connection from its start to its end. The gathering thread holds its own reference, so one given up while it
// gathers ends with that thread. Until `phase` leaves Gathering, `peer` to `gatherError` are that thread's alone, and
// so is the transport for the first invite.
struct Online {
    enum Phase { Gathering, Gathered, GatherFailed };

    OnlineConfig config;
    NetTransport transport;
    std::unique_ptr<Session> session;
    std::atomic<int> phase{Gathering};
    int peer = -1;     // host: the invited guest's connection
    uint32_t tag = 0;  // the invite's
    std::string code;
    bool outside = false;
    InviteError gatherError = InviteError::None;
    std::mutex replyMutex;  // the dev entry's thread reads the reply from a file
    std::string fileReply;

    OnlineState state = OnlineState::Preparing;
    // A connected host's further invite; the fields above are then its own.
    OnlineState invite = OnlineState::Off;
    OnlineProblem inviteProblem = OnlineProblem::None;
    OnlineProblem problem = OnlineProblem::None;
    InviteError inviteError = InviteError::None;
    WelcomeResult refusal = WelcomeResult::Ok;
    uint32_t connectingSince = 0, failedAt = 0;
    bool closed = false;
    Streams<PlayerState, PlayerStateQ> players;
    Streams<ColossusState, ColossusStateQ> colossi;
    std::array<Playout, kMaxPlayers> playouts{};
    uint32_t nowMs = 0, tick = 0;
    bool ownsColossus = false;
    ColossusStateQ ownColossus;
    std::deque<HitMsg> strikes;  // for the colossus this machine controls
    std::deque<uint8_t> kills;
    std::deque<PickupMsg> pickups;
    std::deque<SceneMsg> scenes;
    std::deque<VoiceMsg> voices;
    std::deque<SigilsMsg> sigils;
    std::deque<RushMsg> rushes;
    std::deque<PauseMsg> pauses;
    std::deque<std::pair<uint8_t, WorldMsg>> worlds;  // by sender
    uint32_t lastSendMs = 0;
    // Per-second counters.
    uint32_t windowStart = 0;
    int applied = 0, sent = 0, bytesIn = 0, bytesOut = 0;
    OnlineStats last;
};

bool apartNow = false;

std::shared_ptr<Online>& online() {
    static std::shared_ptr<Online> o;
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

// Different for two instances started together.
uint64_t wallTag() {
    return static_cast<uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count()) ^
           std::random_device{}();
}

bool readFile(const fs::path& path, std::string& text) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    text = ss.str();
    return !text.empty();
}

bool waitForFile(const fs::path& path, std::string& text) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(kExchangeWaitMs);
    while (std::chrono::steady_clock::now() < until) {
        if (readFile(path, text))
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
}

// How many addresses of each kind a description offers, for the log: the counts, never the addresses.
std::string addressCounts(const std::string& description) {
    const auto count = [&](const char* kind) {
        int n = 0;
        for (size_t at = description.find(kind); at != std::string::npos; at = description.find(kind, at + 1))
            ++n;
        return std::to_string(n);
    };
    return "local " + count(" typ host") + ", internet " + count(" typ srflx") + ", relay " + count(" typ relay");
}

// The gathering thread. Codes and addresses are never logged: a crash report quotes the log.
void gather(const std::shared_ptr<Online>& o) {
    const bool files = !o->config.dir.empty();
    const fs::path dir = fs::u8path(o->config.dir);
    const fs::path invitePath = dir / "invite.txt", replyPath = dir / "reply.txt";
    std::error_code ec;
    if (files)
        fs::create_directories(dir, ec);
    std::string description, code;
    const uint32_t startedAt = SDL_GetTicks();
    if (o->config.host) {
        if (files)
            fs::remove(replyPath, ec);
        o->peer = o->transport.hostCreateOffer(description);
        if (o->peer >= 0) {
            o->tag = inviteTagOf(description);
            code = encodeInvite({InviteKind::Invite, o->tag, description});
        }
    } else {
        std::string text = o->config.invite;
        if (files) {
            // Taken by renaming it, so of two guests waiting only one answers it. Two renames at the same moment can
            // both succeed, the later one on what is the other's by then: the file is its who can remove it.
            const fs::path mine = dir / ("invite." + std::to_string(wallTag()) + ".txt");
            const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(kExchangeWaitMs);
            for (bool taken = false; !taken && std::chrono::steady_clock::now() < until;) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                fs::rename(invitePath, mine, ec);
                if (ec)
                    continue;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                taken = readFile(mine, text) && fs::remove(mine, ec);
            }
        }
        Invite invite;
        o->gatherError = decodeInvite(text, InviteKind::Invite, 0, invite);
        if (o->gatherError == InviteError::None && o->transport.guestAcceptOffer(invite.description, description)) {
            SDL_Log("[net] guest: invite accepted (%s)", addressCounts(invite.description).c_str());
            o->tag = invite.tag;
            code = encodeInvite({InviteKind::Reply, o->tag, description, invite.format});
        }
    }
    o->outside =
        description.find(" typ srflx") != std::string::npos || description.find(" typ relay") != std::string::npos;
    const bool ok = !code.empty();
    SDL_Log("[net] %s: addresses %s (%s) after %u ms", o->config.host ? "host" : "guest", ok ? "gathered" : "FAILED",
            addressCounts(description).c_str(), static_cast<unsigned>(SDL_GetTicks() - startedAt));
    o->code = code;
    o->phase.store(ok ? Online::Gathered : Online::GatherFailed, std::memory_order_release);
    if (!files || !ok)
        return;
    writeAtomically(o->config.host ? invitePath : replyPath, code);
    if (!o->config.host)
        return;
    std::string reply;
    if (waitForFile(replyPath, reply)) {
        std::lock_guard<std::mutex> lock(o->replyMutex);
        o->fileReply = reply;
    }
    fs::remove(invitePath, ec);
    fs::remove(replyPath, ec);
}

// 0 while `since`, read during this frame, is ahead of the frame's own time.
uint32_t elapsed(uint32_t nowMs, uint32_t since) {
    const int32_t d = static_cast<int32_t>(nowMs - since);
    return d > 0 ? static_cast<uint32_t>(d) : 0;
}

void fail(Online& o, OnlineProblem problem) {
    if (o.state == OnlineState::Failed)
        return;
    o.state = OnlineState::Failed;
    o.problem = problem;
    o.failedAt = SDL_GetTicks();
    SDL_Log("[net] ended: problem %d", static_cast<int>(problem));
}

bool submitReply(Online& o, const std::string& text) {
    OnlineState& state = o.state == OnlineState::Connected ? o.invite : o.state;
    if (state != OnlineState::InviteReady)
        return false;
    Invite reply;
    o.inviteError = decodeInvite(text, InviteKind::Reply, o.tag, reply);
    if (o.inviteError == InviteError::None && !o.transport.hostAcceptAnswer(o.peer, reply.description))
        o.inviteError = InviteError::Damaged;
    if (o.inviteError != InviteError::None) {
        SDL_Log("[net] host: reply refused (%d): %zu bytes pasted, a code %s", static_cast<int>(o.inviteError),
                text.size(), o.inviteError == InviteError::NotACode ? "is not in them" : "is in them");
        return false;
    }
    SDL_Log("[net] host: reply accepted (%s)", addressCounts(reply.description).c_str());
    state = OnlineState::Connecting;
    o.connectingSince = SDL_GetTicks();
    return true;
}

int playersPresent(const Online& o) {
    int n = 0;
    for (int s = 0; s < kMaxPlayers; ++s)
        n += o.session->player(s).present ? 1 : 0;
    return n;
}

void endInvite(Online& o, OnlineProblem problem) {
    if (problem != OnlineProblem::None)
        o.transport.closePeer(o.peer);
    o.invite = OnlineState::Off;
    o.inviteProblem = problem;
    if (problem != OnlineProblem::None)
        SDL_Log("[net] host: the further invite came to nothing: problem %d", static_cast<int>(problem));
}

void takeFileReply(Online& o) {
    std::string reply;
    {
        std::lock_guard<std::mutex> lock(o.replyMutex);
        reply.swap(o.fileReply);
    }
    if (!reply.empty())
        submitReply(o, reply);
}

// A connected host's further invite, once a frame. The dev entry makes them itself until AOM_NET_PLAYERS are there.
void inviteTick(Online& o, uint32_t nowMs) {
    if (!o.config.host)
        return;
    if (o.invite == OnlineState::Preparing) {
        const int phase = o.phase.load(std::memory_order_acquire);
        if (phase == Online::Gathered)
            o.invite = OnlineState::InviteReady;
        else if (phase == Online::GatherFailed)
            endInvite(o, OnlineProblem::NoNetwork);
    }
    if (o.config.dir.empty()) {
        if (o.invite == OnlineState::Connecting && elapsed(nowMs, o.connectingSince) > kConnectWaitMs)
            endInvite(o, OnlineProblem::NoConnection);
        return;
    }
    static const char* const wanted = std::getenv("AOM_NET_PLAYERS");
    if (o.invite == OnlineState::Off && wanted != nullptr && playersPresent(o) < std::atoi(wanted))
        onlineInviteAnother();
    else if (o.invite == OnlineState::InviteReady)
        takeFileReply(o);
}

float lerp(float a, float b, float u) {
    return a + (b - a) * u;
}

void interpolateBody(const float (&posA)[3], const float (&posB)[3], const float (&quatA)[4], const float (&quatB)[4],
                     float u, float (&pos)[3], float (&quat)[4]) {
    for (int i = 0; i < 3; ++i)
        pos[i] = lerp(posA[i], posB[i], u);
    float dot = 0;
    for (int i = 0; i < 4; ++i)
        dot += quatA[i] * quatB[i];
    const float sign = dot < 0 ? -1.0f : 1.0f;
    float len = 0;
    for (int i = 0; i < 4; ++i) {
        quat[i] = lerp(quatA[i], sign * quatB[i], u);
        len += quat[i] * quat[i];
    }
    len = std::sqrt(len);
    if (len > 0)
        for (float& q : quat)
            q /= len;
}

PlayerState interpolate(const PlayerState& a, const PlayerState& b, float u) {
    PlayerState out = u < 0.5f ? a : b;
    interpolateBody(a.pos, b.pos, a.quat, b.quat, u, out.pos, out.quat);
    if (a.motion == b.motion && b.frame >= a.frame)
        out.frame = lerp(a.frame, b.frame, u);
    if ((a.flags & b.flags & kPlayerOnColossus) != 0 && a.bodyNode == b.bodyNode && a.colossus == b.colossus)
        interpolateBody(a.bodyPos, b.bodyPos, a.bodyQuat, b.bodyQuat, u, out.bodyPos, out.bodyQuat);
    if ((a.flags & b.flags & kPlayerHasHorse) != 0) {
        interpolateBody(a.horsePos, b.horsePos, a.horseQuat, b.horseQuat, u, out.horsePos, out.horseQuat);
        if (a.horseMotion == b.horseMotion && b.horseFrame >= a.horseFrame)
            out.horseFrame = lerp(a.horseFrame, b.horseFrame, u);
    }
    return out;
}

ColossusState interpolate(const ColossusState& a, const ColossusState& b, float u) {
    ColossusState out = u < 0.5f ? a : b;
    if (a.boss != b.boss)
        return out;
    interpolateBody(a.pos, b.pos, a.quat, b.quat, u, out.pos, out.quat);
    if (a.motion == b.motion && b.frame >= a.frame)
        out.frame = lerp(a.frame, b.frame, u);
    return out;
}

bool decodeAny(const Bytes& b, const PlayerStateQ* base, SnapshotHeader& h, PlayerStateQ& q) {
    return decodePlayerSnapshot(b.data(), b.size(), base, h, q);
}
bool decodeAny(const Bytes& b, const ColossusStateQ* base, SnapshotHeader& h, ColossusStateQ& q) {
    return decodeColossusSnapshot(b.data(), b.size(), base, h, q);
}
void encodeAny(uint8_t src, uint16_t seq, uint16_t time, uint16_t baseSeq, const PlayerStateQ* base,
               const PlayerStateQ& q, Bytes& b) {
    encodePlayerSnapshot(src, seq, time, baseSeq, base, q, b);
}
void encodeAny(uint8_t src, uint16_t seq, uint16_t time, uint16_t baseSeq, const ColossusStateQ* base,
               const ColossusStateQ& q, Bytes& b) {
    encodeColossusSnapshot(src, seq, time, baseSeq, base, q, b);
}

bool away(const PlayerStateQ& q) {
    return (q.v[21][0] & kPlayerAway) != 0;
}
bool away(const ColossusStateQ&) {
    return false;
}

template <class S, class Q> bool onSnapshot(Online& o, Streams<S, Q>& st, const GameMessage& m, uint32_t nowMs) {
    SnapshotHeader h;
    if (!peekSnapshot(m.data.data(), m.data.size(), h) || h.slot >= kMaxPlayers || h.slot == o.session->localSlot())
        return false;
    // A guest's own stream reaches the host directly; any other slot comes through the host.
    if (o.session->role() == Role::Host && h.slot != m.fromSlot)
        return false;
    const Q* base = nullptr;
    if (h.baseline != kNoBaseline) {
        base = st.recv[h.slot].find(h.baseline);
        if (base == nullptr)
            return false;
    }
    Q q;
    if (!decodeAny(m.data, base, h, q))
        return false;
    o.bytesIn += static_cast<int>(m.data.size());
    const bool newer = !st.recv[h.slot].hasNewest() || sequenceNewer(h.sequence, st.recv[h.slot].newest());
    st.recv[h.slot].put(h.sequence, q);
    st.toAck[h.slot] = static_cast<uint8_t>(m.fromSlot + 1);
    if (!newer)
        return false;
    st.haveNewest[h.slot] = true;
    st.newest[h.slot] = q;
    st.newestTime[h.slot] = h.time;
    st.newestSince[h.slot] = nowMs;
    st.toRelay[h.slot] = 0xFF;
    auto& d = st.interp[h.slot];
    if (away(q)) {
        d.clear();
        o.playouts[h.slot] = {};
        return true;
    }
    const uint32_t sentAt = o.playouts[h.slot].sentAt(nowMs, h.time);
    o.playouts[h.slot].arrived(nowMs, sentAt);
    d.push_back({sentAt, dequantise(q)});
    while (d.size() > kInterpKeep)
        d.pop_front();
    return true;
}

template <class S, class Q>
void sendStream(Online& o, Streams<S, Q>& st, uint8_t src, uint8_t dst, uint16_t time, const Q& q) {
    SnapshotSender<Q>& s = st.send[src][dst];
    uint16_t baseSeq = kNoBaseline;
    const Q* base = s.baseline(baseSeq);
    const uint16_t seq = s.next;
    s.next = nextSequence(s.next);
    Bytes b;
    encodeAny(src, seq, time, baseSeq, base, q, b);
    s.sent.put(seq, q);
    if (o.session->sendTo(dst, Channel::Unreliable, b)) {
        o.sent += std::is_same_v<Q, PlayerStateQ> ? 1 : 0;
        o.bytesOut += static_cast<int>(b.size());
    }
}

template <class S, class Q> void sendAcks(Online& o, Streams<S, Q>& st, MsgType kind) {
    for (uint8_t src = 0; src < kMaxPlayers; ++src) {
        if (st.toAck[src] == 0)
            continue;
        Bytes b;
        encode(SnapshotAckMsg{kind, src, st.recv[src].newest()}, b);
        o.session->sendTo(static_cast<uint8_t>(st.toAck[src] - 1), Channel::Unreliable, b);
        st.toAck[src] = 0;
    }
}

// This machine's own state to everyone, and on the host what each guest sent since the last time to the other guests.
template <class S, class Q> void sendAll(Online& o, Streams<S, Q>& st, const Q* own) {
    const uint8_t me = o.session->localSlot();
    const uint16_t time = static_cast<uint16_t>(o.nowMs);
    if (o.session->role() == Role::Guest) {
        if (own != nullptr)
            sendStream(o, st, me, 0, time, *own);
        return;
    }
    for (uint8_t dst = 1; dst < kMaxPlayers; ++dst) {
        if (!o.session->player(dst).present)
            continue;
        if (own != nullptr)
            sendStream(o, st, 0, dst, time, *own);
        for (uint8_t src = 1; src < kMaxPlayers; ++src)
            if (src != dst && st.haveNewest[src] && ((st.toRelay[src] >> dst) & 1u) != 0) {
                sendStream(o, st, src, dst, st.newestTime[src], st.newest[src]);
                st.toRelay[src] &= static_cast<uint8_t>(~(1u << dst));
            }
    }
}

template <class S> S stateAt(const std::deque<Timed<S>>& d, uint32_t t) {
    if (static_cast<int32_t>(t - d.front().t) <= 0)
        return d.front().s;
    for (size_t i = d.size(); --i > 0;)
        if (static_cast<int32_t>(t - d[i - 1].t) > 0) {
            if (static_cast<int32_t>(t - d[i].t) > 0)
                break;
            const float span = static_cast<float>(d[i].t - d[i - 1].t);
            return interpolate(d[i - 1].s, d[i].s, static_cast<float>(t - d[i - 1].t) / span);
        }
    return d.back().s;
}

template <class S, class Q> bool drawnState(Online& o, Streams<S, Q>& st, int slot, S& out) {
    if (slot < 0 || slot >= kMaxPlayers || st.interp[slot].empty())
        return false;
    if (st.drawnTick[slot] != o.tick) {
        st.drawnTick[slot] = o.tick;
        st.drawn[slot] = stateAt(st.interp[slot], o.playouts[slot].drawnAt(o.nowMs));
    }
    out = st.drawn[slot];
    return true;
}

// A strike reaches the machine that controls the colossus; from one guest to another it goes through the host.
void onStrike(Online& o, const GameMessage& m) {
    HitMsg hit;
    if (!decode(m.data.data(), m.data.size(), hit) || hit.attacker >= kMaxPlayers)
        return;
    if (o.ownsColossus && o.ownColossus.v[0][0] == hit.boss) {
        o.strikes.push_back(hit);
        return;
    }
    if (o.session->role() != Role::Host || hit.attacker != m.fromSlot)
        return;
    for (uint8_t dst = 1; dst < kMaxPlayers; ++dst)
        if (dst != m.fromSlot && o.colossi.haveNewest[dst] && o.colossi.newest[dst].v[0][0] == hit.boss &&
            (o.players.newest[dst].v[21][0] & kPlayerOwnsColossus) != 0) {
            o.session->sendTo(dst, Channel::Reliable, m.data);
            return;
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
    onlineConfigFromSettings(out);
    if (std::strcmp(v, "1") == 0) {
        std::error_code ec;
        out.dir = (fs::temp_directory_path(ec) / "aom_net_local").string();
        out.loopback = true;
        out.iceServers.clear();
    } else {
        out.dir = v;
    }
    const char* nick = std::getenv("AOM_NET_NICK");
    if (nick && *nick)
        out.nickname = nick;
    return true;
}

void onlineConfigFromSettings(OnlineConfig& out) {
    const char* nick = platform::setting("AOM_ONLINE_NICKNAME");
    out.nickname = (nick && *nick) ? nick : (out.host ? "Host" : "Guest");
    if (out.nickname.size() > kMaxNickname) {
        size_t n = kMaxNickname;
        while (n > 0 && (static_cast<unsigned char>(out.nickname[n]) & 0xC0) == 0x80)
            --n;
        out.nickname.resize(n);
    }
    const char* server = platform::setting("AOM_ONLINE_SERVER");
    std::stringstream list((server && *server) ? server : kDefaultServer);
    out.iceServers.clear();
    for (std::string s; std::getline(list, s, ',');) {
        const size_t first = s.find_first_not_of(' '), last = s.find_last_not_of(' ');
        if (first == std::string::npos)
            continue;
        s = s.substr(first, last - first + 1);
        if (s != "none")
            out.iceServers.push_back(s);
    }
}

void onlineStart(const OnlineConfig& config) {
    onlineLeave();
    auto o = std::make_shared<Online>();
    online() = o;
    o->config = config;
    TransportConfig tc;
    if (config.loopback)
        tc.bindAddress = "127.0.0.1";
    tc.iceServers = config.iceServers;
    const Role role = config.host ? Role::Host : Role::Guest;
    if (!o->transport.start(role, tc)) {
        SDL_Log("[net] transport start FAILED (online_server?)");
        fail(*o, OnlineProblem::NoNetwork);
        return;
    }
    SessionConfig sc;
    sc.buildHash = config.buildHash;
    sc.settingsHash = settingsHashOf({{"coop", "1"}});
    sc.character = config.character;
    sc.nickname = config.nickname;
    o->session = std::make_unique<Session>(o->transport, role, sc);
    SDL_Log("[net] starting as %s", config.host ? "host" : "guest");
    std::thread(gather, o).detach();
}

bool onlineSubmitReply(const std::string& text) {
    Online* const o = online().get();
    return o != nullptr && submitReply(*o, text);
}

void onlineLeave() {
    std::shared_ptr<Online> o = std::move(online());
    online().reset();
    if (o && o->session &&
        (o->phase.load(std::memory_order_acquire) != Online::Gathering || o->invite == OnlineState::Preparing))
        o->session->leave();
}

namespace {
OnlineGuest& guestNow(int slot) {
    static OnlineGuest guests[kMaxPlayers] = {};
    return guests[slot];
}
}  // namespace

void onlineSetGuest(uint8_t slot, OnlineGuest guest) {
    if (slot < kMaxPlayers)
        guestNow(slot) = guest;
}

OnlineStatus onlineStatus() {
    OnlineStatus st;
    const Online* const o = online().get();
    if (o == nullptr)
        return st;
    st.state = o->state;
    st.problem = o->problem;
    st.inviteError = o->inviteError;
    st.refusal = o->refusal;
    st.host = o->config.host;
    st.byHand = o->config.dir.empty();
    st.invite = o->invite;
    st.inviteProblem = o->inviteProblem;
    if (o->state == OnlineState::InviteReady || o->state == OnlineState::ReplyReady ||
        (o->state == OnlineState::Connected && o->invite == OnlineState::InviteReady)) {
        st.code = o->code;
        st.tag = o->tag;
        st.outside = o->outside;
    }
    if (o->state == OnlineState::Connected) {
        st.players.push_back(o->config.nickname);
        st.seen.push_back(true);
        st.guests.push_back(OnlineGuest::None);
        for (int s = 0; s < kMaxPlayers; ++s)
            if (o->session->player(s).present && !o->session->player(s).local) {
                st.players.push_back(o->session->player(s).nickname);
                st.seen.push_back(!o->players.interp[s].empty());
                st.guests.push_back(st.host ? guestNow(s) : OnlineGuest::None);
            }
        st.full = playersPresent(*o) >= kMaxPlayers;
    }
    return st;
}

void onlineInviteAnother() {
    const std::shared_ptr<Online>& o = online();
    if (!o || !o->config.host || o->state != OnlineState::Connected || o->invite != OnlineState::Off ||
        playersPresent(*o) >= kMaxPlayers)
        return;
    o->invite = OnlineState::Preparing;
    o->inviteProblem = OnlineProblem::None;
    o->inviteError = o->gatherError = InviteError::None;
    o->peer = -1;
    o->phase.store(Online::Gathering, std::memory_order_release);
    std::thread(gather, o).detach();
}

void onlineCancelInvite() {
    Online* const o = online().get();
    if (o == nullptr || (o->invite != OnlineState::InviteReady && o->invite != OnlineState::Connecting))
        return;
    o->transport.closePeer(o->peer);
    endInvite(*o, OnlineProblem::None);
}

void onlineTick(uint32_t nowMs, const PlayerState* own, bool away) {
    if (!online())
        return;
    Online& o = *online();
    o.nowMs = nowMs;
    ++o.tick;
    if (o.state == OnlineState::Failed) {
        if (o.closed || !o.session ||
            (o.phase.load(std::memory_order_acquire) == Online::Gathering && o.invite != OnlineState::Preparing))
            return;
        o.session->update(nowMs);
        if (elapsed(nowMs, o.failedAt) > kFailLingerMs) {
            o.session->leave();
            o.transport.shutdown();
            o.closed = true;
        }
        return;
    }
    if (o.state == OnlineState::Preparing) {
        const int phase = o.phase.load(std::memory_order_acquire);
        if (phase == Online::Gathering)
            return;
        if (phase == Online::GatherFailed) {
            o.inviteError = o.gatherError;
            fail(o, o.gatherError != InviteError::None ? OnlineProblem::BadCode : OnlineProblem::NoNetwork);
            return;
        }
        o.state = o.config.host ? OnlineState::InviteReady : OnlineState::ReplyReady;
    }
    if (o.state == OnlineState::InviteReady && !o.config.dir.empty())
        takeFileReply(o);
    if (o.state == OnlineState::Connected)
        inviteTick(o, nowMs);
    o.session->update(nowMs);
    SessionNotice n;
    while (o.session->nextNotice(n)) {
        SDL_Log("[net] notice %d slot %d result %s reason %d", static_cast<int>(n.kind), n.slot,
                welcomeResultName(n.result), static_cast<int>(n.reason));
        if (n.kind == SessionNotice::Kind::Left && n.slot < kMaxPlayers) {
            o.players.forget(n.slot);
            o.colossi.forget(n.slot);
            o.playouts[n.slot] = {};
        }
        // A connected host plays on whatever becomes of a further invite.
        if (o.config.host && o.state == OnlineState::Connected) {
            if (n.kind == SessionNotice::Kind::Joined && o.invite == OnlineState::Connecting)
                endInvite(o, OnlineProblem::None);
            if (n.kind == SessionNotice::Kind::Refused) {
                o.refusal = n.result;
                o.invite = OnlineState::Off;  // the session closes the connection once the refusal is out
                o.inviteProblem = OnlineProblem::Refused;
                continue;
            }
            if (n.kind == SessionNotice::Kind::ConnectFailed) {
                if (o.invite == OnlineState::Connecting)
                    endInvite(o, OnlineProblem::NoConnection);
                continue;
            }
        }
        switch (n.kind) {
        case SessionNotice::Kind::Joined:
        case SessionNotice::Kind::Welcomed:
            o.state = OnlineState::Connected;
            break;
        case SessionNotice::Kind::Refused:
            o.refusal = n.result;
            fail(o, OnlineProblem::Refused);
            break;
        case SessionNotice::Kind::ConnectFailed:
            fail(o, OnlineProblem::NoConnection);
            break;
        case SessionNotice::Kind::Ended:
            fail(o, OnlineProblem::Lost);
            break;
        case SessionNotice::Kind::Left: {
            bool anyone = false;
            for (int s = 0; s < kMaxPlayers; ++s)
                anyone = anyone || (o.session->player(s).present && !o.session->player(s).local);
            if (!anyone)
                fail(o, OnlineProblem::Lost);
            break;
        }
        }
    }
    if (o.state == OnlineState::Connecting && elapsed(nowMs, o.connectingSince) > kConnectWaitMs)
        fail(o, OnlineProblem::NoConnection);
    if (o.state == OnlineState::Failed)
        return;
    GameMessage m;
    while (o.session->nextMessage(m)) {
        if (m.type == MsgType::PlayerSnapshot) {
            o.applied += onSnapshot(o, o.players, m, nowMs) ? 1 : 0;
        } else if (m.type == MsgType::ColossusSnapshot) {
            onSnapshot(o, o.colossi, m, nowMs);
        } else if (m.type == MsgType::Hit) {
            onStrike(o, m);
        } else if (m.type == MsgType::KillReward) {
            KillRewardMsg kill;
            if (decode(m.data.data(), m.data.size(), kill)) {
                if (!apartNow)
                    o.kills.push_back(kill.colossus);
                if (o.session->role() == Role::Host)
                    o.session->broadcast(Channel::Reliable, m.data, m.fromSlot);
            }
        } else if (m.type == MsgType::Pickup) {
            PickupMsg pickup;
            if (decode(m.data.data(), m.data.size(), pickup)) {
                if (!apartNow)
                    o.pickups.push_back(pickup);
                if (o.session->role() == Role::Host)
                    o.session->broadcast(Channel::Reliable, m.data, m.fromSlot);
            }
        } else if (m.type == MsgType::Voice) {
            VoiceMsg voice;
            if (decode(m.data.data(), m.data.size(), voice)) {
                if (!apartNow)
                    o.voices.push_back(voice);
                if (o.session->role() == Role::Host)
                    o.session->broadcast(Channel::Reliable, m.data, m.fromSlot);
            }
        } else if (m.type == MsgType::Sigils) {
            SigilsMsg sigils;
            if (decode(m.data.data(), m.data.size(), sigils)) {
                if (!apartNow)
                    o.sigils.push_back(sigils);
                if (o.session->role() == Role::Host)
                    o.session->broadcast(Channel::Reliable, m.data, m.fromSlot);
            }
        } else if (m.type == MsgType::Pause) {
            PauseMsg pause;
            if (decode(m.data.data(), m.data.size(), pause)) {
                o.pauses.push_back(pause);
                if (o.session->role() == Role::Host)
                    o.session->broadcast(Channel::Reliable, m.data, m.fromSlot);
            }
        } else if (m.type == MsgType::Rush) {
            RushMsg rush;
            if (decode(m.data.data(), m.data.size(), rush)) {
                o.rushes.push_back(rush);
                if (o.session->role() == Role::Host)
                    o.session->broadcast(Channel::Reliable, m.data, m.fromSlot);
            }
        } else if (m.type == MsgType::Scene) {
            SceneMsg scene;
            if (decode(m.data.data(), m.data.size(), scene)) {
                if (!apartNow)
                    o.scenes.push_back(scene);
                if (o.session->role() == Role::Host)
                    o.session->broadcast(Channel::Reliable, m.data, m.fromSlot);
            }
        } else if (m.type == MsgType::World) {
            WorldMsg world;
            if (decode(m.data.data(), m.data.size(), world) &&
                (world.kind == WorldKind::Ask) == (o.session->role() == Role::Host)) {
                if (world.kind == WorldKind::Enter && (world.flags & kWorldHub) == 0)
                    apartNow = false;
                o.worlds.emplace_back(m.fromSlot, std::move(world));
            }
        } else if (m.type == MsgType::SnapshotAck) {
            SnapshotAckMsg a;
            if (decode(m.data.data(), m.data.size(), a) && a.slot < kMaxPlayers && m.fromSlot < kMaxPlayers) {
                if (a.kind == MsgType::PlayerSnapshot)
                    o.players.send[a.slot][m.fromSlot].onAck(a.sequence);
                else if (a.kind == MsgType::ColossusSnapshot)
                    o.colossi.send[a.slot][m.fromSlot].onAck(a.sequence);
            }
        }
    }
    if (o.session->localSlot() < kMaxPlayers && nowMs - o.lastSendMs >= kSendIntervalMs) {
        o.lastSendMs = nowMs;
        PlayerStateQ q;
        if (own != nullptr) {
            q = quantise(*own);
        } else if (away) {
            PlayerState gone;
            gone.flags = kPlayerAway;
            q = quantise(gone);
        }
        sendAll(o, o.players, own != nullptr || away ? &q : nullptr);
        sendAll(o, o.colossi, o.ownsColossus ? &o.ownColossus : nullptr);
    }
    sendAcks(o, o.players, MsgType::PlayerSnapshot);
    sendAcks(o, o.colossi, MsgType::ColossusSnapshot);
    o.session->flush();
    for (Playout& p : o.playouts)
        p.step(nowMs);
    if (nowMs - o.windowStart >= 1000) {
        o.last.snapshotsPerSecond = o.applied;
        o.last.sentPerSecond = o.sent;
        o.last.bytesInPerSecond = o.bytesIn;
        o.last.bytesOutPerSecond = o.bytesOut;
        const int peerSlot = o.session->role() == Role::Guest ? 0 : 1;
        o.last.rttMs = o.session->player(peerSlot).rttSmoothedMs;
        o.last.delayMs = o.playouts[peerSlot].delay();
        o.applied = o.sent = o.bytesIn = o.bytesOut = 0;
        o.windowStart = nowMs;
    }
}

void onlineSetApart(bool apart) {
    if (apart && !apartNow && online()) {
        online()->strikes.clear();
        online()->kills.clear();
        online()->pickups.clear();
        online()->scenes.clear();
    }
    apartNow = apart;
}

uint8_t onlineLocalSlot() {
    return apartNow ? kNoSlot : onlineSessionSlot();
}

uint8_t onlineSessionSlot() {
    const Online* const o = online().get();
    return o && o->state == OnlineState::Connected ? o->session->localSlot() : kNoSlot;
}

bool onlineSlotPresent(int slot) {
    const Online* const o = online().get();
    return o && !apartNow && o->state == OnlineState::Connected && slot >= 0 && slot < kMaxPlayers &&
           o->session->player(slot).present;
}

bool onlineRemoteState(int slot, PlayerState& out) {
    return online() && !apartNow && drawnState(*online(), online()->players, slot, out);
}

uint32_t onlineSilence(int slot) {
    const Online* const o = online().get();
    if (o == nullptr || slot < 0 || slot >= kMaxPlayers || o->players.interp[slot].empty())
        return 0xFFFFFFFFu;
    return elapsed(o->nowMs, o->players.newestSince[slot]);
}

bool onlineNewestState(int slot, PlayerState& out) {
    const Online* const o = online().get();
    if (o == nullptr || apartNow || slot < 0 || slot >= kMaxPlayers || o->players.interp[slot].empty())
        return false;
    out = o->players.interp[slot].back().s;
    return true;
}

void onlineSetColossus(const ColossusState* own) {
    if (!online())
        return;
    Online& o = *online();
    o.ownsColossus = own != nullptr;
    if (own != nullptr)
        o.ownColossus = quantise(*own);
    else
        o.strikes.clear();
}

bool onlineRemoteColossus(int slot, ColossusState& out) {
    return online() && !apartNow && drawnState(*online(), online()->colossi, slot, out);
}

bool onlineNewestColossus(int slot, ColossusState& out) {
    const Online* const o = online().get();
    if (o == nullptr || apartNow || slot < 0 || slot >= kMaxPlayers || o->colossi.interp[slot].empty())
        return false;
    out = o->colossi.interp[slot].back().s;
    return true;
}

void onlineSendStrike(int owner, const HitMsg& strike) {
    if (apartNow || !online() || online()->state != OnlineState::Connected)
        return;
    Bytes b;
    encode(strike, b);
    Session& session = *online()->session;
    session.sendTo(session.role() == Role::Guest ? uint8_t{0} : static_cast<uint8_t>(owner), Channel::Reliable, b);
}

void onlineSendKill(uint8_t boss) {
    if (apartNow || !online() || online()->state != OnlineState::Connected)
        return;
    Bytes b;
    encode(KillRewardMsg{online()->session->localSlot(), boss, 0}, b);
    online()->session->broadcast(Channel::Reliable, b, kNoSlot);
}

bool onlineNextKill(uint8_t& boss) {
    if (!online() || online()->kills.empty())
        return false;
    boss = online()->kills.front();
    online()->kills.pop_front();
    return true;
}

void onlineSendPickup(const PickupMsg& pickup) {
    if (apartNow || !online() || online()->state != OnlineState::Connected)
        return;
    Bytes b;
    encode(pickup, b);
    online()->session->broadcast(Channel::Reliable, b, kNoSlot);
}

bool onlineNextPickup(PickupMsg& out) {
    if (!online() || online()->pickups.empty())
        return false;
    out = online()->pickups.front();
    online()->pickups.pop_front();
    return true;
}

void onlineSendVoice(const VoiceMsg& voice) {
    if (apartNow || !online() || online()->state != OnlineState::Connected)
        return;
    Bytes b;
    encode(voice, b);
    online()->session->broadcast(Channel::Reliable, b, kNoSlot);
}

bool onlineNextVoice(VoiceMsg& out) {
    if (!online() || online()->voices.empty())
        return false;
    out = online()->voices.front();
    online()->voices.pop_front();
    return true;
}

void onlineSendSigils(const SigilsMsg& sigils, uint8_t slot) {
    if (apartNow || !online() || online()->state != OnlineState::Connected)
        return;
    Bytes b;
    encode(sigils, b);
    Session& session = *online()->session;
    session.sendTo(session.role() == Role::Guest ? uint8_t{0} : slot, Channel::Reliable, b);
}

bool onlineNextSigils(SigilsMsg& out) {
    if (!online() || online()->sigils.empty())
        return false;
    out = std::move(online()->sigils.front());
    online()->sigils.pop_front();
    return true;
}

void onlineSendPause(const PauseMsg& pause) {
    if (!online() || online()->state != OnlineState::Connected)
        return;
    Bytes b;
    encode(pause, b);
    online()->session->broadcast(Channel::Reliable, b, kNoSlot);
}

bool onlineNextPause(PauseMsg& out) {
    if (!online() || online()->pauses.empty())
        return false;
    out = online()->pauses.front();
    online()->pauses.pop_front();
    return true;
}

void onlineSendRush(const RushMsg& rush) {
    if (!online() || online()->state != OnlineState::Connected)
        return;
    Bytes b;
    encode(rush, b);
    online()->session->broadcast(Channel::Reliable, b, kNoSlot);
}

bool onlineNextRush(RushMsg& out) {
    if (!online() || online()->rushes.empty())
        return false;
    out = online()->rushes.front();
    online()->rushes.pop_front();
    return true;
}

void onlineSendScene(const SceneMsg& scene) {
    if (apartNow || !online() || online()->state != OnlineState::Connected)
        return;
    Bytes b;
    encode(scene, b);
    online()->session->broadcast(Channel::Reliable, b, kNoSlot);
}

bool onlineNextScene(SceneMsg& out) {
    if (!online() || online()->scenes.empty())
        return false;
    out = online()->scenes.front();
    online()->scenes.pop_front();
    return true;
}

void onlineSendWorld(const WorldMsg& world, uint8_t slot) {
    if (!online() || online()->state != OnlineState::Connected)
        return;
    Bytes b;
    encode(world, b);
    Session& session = *online()->session;
    if (session.role() == Role::Guest || slot == kNoSlot)
        session.broadcast(Channel::Reliable, b, kNoSlot);
    else
        session.sendTo(slot, Channel::Reliable, b);
}

bool onlineNextWorld(WorldMsg& out, uint8_t& fromSlot) {
    if (!online() || online()->worlds.empty())
        return false;
    fromSlot = online()->worlds.front().first;
    out = std::move(online()->worlds.front().second);
    online()->worlds.pop_front();
    return true;
}

namespace {
OnlineWorld worldNow = OnlineWorld::None;
bool worldHeld = false;
bool enterAsked = false;
bool menuNow = false;
bool lookChosen = false, characterChosen = false, monoReady = false;

OnlineLook& lookNow() {
    static OnlineLook look = [] {
        OnlineLook l;
        unsigned m = 0, c = 0, h = 0, who = 0;
        const char* const v = platform::setting("AOM_ONLINE_LOOK");
        const int read = v != nullptr ? std::sscanf(v, "%u,%u,%u,%u", &m, &c, &h, &who) : 0;
        if (read < 4) {  // kept before it held the character
            const char* const name = platform::setting("AOM_PLAYER_CHARACTER");
            who = name != nullptr && std::strcmp(name, "mono") == 0 ? 1 : 0;
        }
        l.character = who == 1 ? 1 : 0;
        if (read >= 3 && m <= 4 && c <= 3 && h < static_cast<unsigned>(platform::kHorseColourCount))
            l = {static_cast<uint8_t>(m), static_cast<uint8_t>(c), static_cast<uint8_t>(h), l.character};
        return l;
    }();
    return look;
}
}  // namespace

OnlineLook onlineLook() {
    return lookNow();
}

void onlineChooseLook(const OnlineLook& look) {
    characterChosen = characterChosen || look.character != lookNow().character;
    onlineNoteLook(look);
    lookChosen = true;
}

bool onlineLookChosen() {
    return lookChosen;
}

bool onlineCharacterChosen() {
    return characterChosen;
}
void onlineCharacterTaken() {
    characterChosen = false;
}
void onlineSetMonoReady(bool ready) {
    monoReady = ready;
}
bool onlineMonoReady() {
    return monoReady;
}

void onlineNoteLook(const OnlineLook& look) {
    lookChosen = false;
    if (look == lookNow())
        return;
    lookNow() = look;
    platform::SettingsBackend::get().save("online_look", std::to_string(look.mask) + "," + std::to_string(look.cloak) +
                                                             "," + std::to_string(look.horseColour) + "," +
                                                             std::to_string(look.character));
}

void onlineSetWorld(OnlineWorld world, bool held) {
    worldNow = world;
    worldHeld = held;
    enterAsked = enterAsked && (world == OnlineWorld::Left || world == OnlineWorld::Hub);
}

void onlineSetMenu(bool open) {
    menuNow = open;
}

bool onlineMenuOpen() {
    return menuNow;
}

OnlineWorld onlineWorld() {
    return worldNow;
}

bool onlineWorldHeld() {
    return worldHeld;
}

void onlineEnterWorld() {
    enterAsked = true;
}

bool onlineTakeEnterWorld() {
    return std::exchange(enterAsked, false);
}

bool onlineNextStrike(HitMsg& out) {
    if (!online() || online()->strikes.empty())
        return false;
    out = online()->strikes.front();
    online()->strikes.pop_front();
    return true;
}

OnlineStats onlineStats() {
    return online() ? online()->last : OnlineStats{};
}

}  // namespace net
}  // namespace kernel
