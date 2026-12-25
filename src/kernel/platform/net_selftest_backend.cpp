// Online co-op self-test (net_selftest_backend.h).
#include "net_selftest_backend.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <thread>

#include "net_codec_backend.h"
#include "net_session_backend.h"
#include "net_transport_backend.h"

namespace kernel {
namespace net {

namespace {

uint32_t nowMs() {
    using namespace std::chrono;
    return static_cast<uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

struct Checks {
    int passed = 0;
    int total = 0;
    std::string firstFail;
    void check(bool ok, const char* what) {
        ++total;
        if (ok)
            ++passed;
        else if (firstFail.empty())
            firstFail = what;
    }
    bool ok() const { return passed == total; }
};

template <class T> bool roundTrip(const T& m) {
    Bytes b;
    encode(m, b);
    T back{};
    if (!decode(b.data(), b.size(), back) || !(back == m))
        return false;
    // A truncated message and one with a byte too many are refused.
    T cut{};
    if (b.size() > 2 && decode(b.data(), b.size() - 1, cut))
        return false;
    b.push_back(0);
    return !decode(b.data(), b.size(), cut);
}

// One sample of every game message (snapshots and events), as the transport test sends them.
struct GameSample {
    MsgType type;
    Bytes bytes;
};

PlayerState samplePlayer() {
    PlayerState s;
    s.pos[0] = -300.0f;
    s.pos[1] = 11.3f;
    s.pos[2] = -278.0f;
    const float h = 0.5f * 1.2f;
    s.quat[0] = 0;
    s.quat[1] = std::sin(h);
    s.quat[2] = 0;
    s.quat[3] = std::cos(h);
    s.motion = 42;
    s.frame = 17.25f;
    s.speed = 1.0f;
    s.controlMode = 5;
    s.hp = 81.5f;
    s.grip = 63.25f;
    s.maxHp = 100.0f;
    s.maxGrip = 100.0f;
    s.weaponType = 1;
    s.heldItem = 3;
    s.gripFlags = 2;
    s.attached = {12, 7};
    s.attachedNode = 19;
    s.attachedOffset[0] = 0.5f;
    s.attachedOffset[1] = -1.25f;
    s.attachedOffset[2] = 3.0f;
    s.attachState = 1;
    s.ridingSlot = 7;
    s.down = 0;
    s.bleed = 0;
    s.reviveHold = 0;
    s.flags = 0x1;
    return s;
}

WorldState sampleWorld() {
    WorldState w;
    w.flowState = 0;
    w.gameMode = 2;
    w.flags = 0x2;
    w.segmentVariation = 1;
    w.activeColossus = 3;
    w.colossus = {40, 1};
    w.colossusPos[0] = 1200.5f;
    w.colossusPos[1] = 30.0f;
    w.colossusPos[2] = -2200.75f;
    w.colossusMotion = 9;
    w.colossusFrame = 120.5f;
    w.colossusLife = 0.75f;
    w.colossusMaxLife = 1.0f;
    w.partDamage = {0.1f, 0.0f, 0.4f, 0.25f};
    for (int i = 0; i < 79; ++i) {
        const float a = 0.01f * static_cast<float>(i);
        w.bones.push_back({std::sin(a), 0.0f, 0.0f, std::cos(a)});
    }
    HorseState h;
    h.id = {6, 2};
    h.pos[0] = -310.0f;
    h.pos[2] = -270.0f;
    h.motion = 3;
    h.frame = 4.0f;
    h.rider = 0;
    w.horses.push_back(h);
    h.id = {6, 3};
    h.rider = 7;
    w.horses.push_back(h);
    return w;
}

float quatDot(const float* a, const float* b) {
    return std::fabs(a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]);
}

void codecChecks(Checks& c, std::vector<GameSample>& game) {
    c.check(roundTrip(HelloMsg{0x1122334455667788ull, 0x99AABBCCDDEEFF00ull, 2, "Wander"}), "Hello");
    WelcomeMsg w{WelcomeResult::Ok, 2, {{0, 0, "Host"}, {1, 1, "Mono"}, {2, 0, "Wander"}}};
    c.check(roundTrip(w), "Welcome");
    c.check(roundTrip(WelcomeMsg{WelcomeResult::Full, kNoSlot, {}}), "Welcome refused");
    c.check(roundTrip(PlayerJoinedMsg{{3, 1, "Dormin"}}), "PlayerJoined");
    c.check(roundTrip(PlayerLeftMsg{3, LeaveReason::TimedOut}), "PlayerLeft");
    c.check(roundTrip(LeaveMsg{LeaveReason::Quit}), "Leave");
    c.check(roundTrip(PingMsg{65000, 123456789u}), "Ping");
    c.check(roundTrip(PongMsg{65000, 123456789u}), "Pong");

    // Header layout: version then type.
    Bytes hb;
    encode(PingMsg{1, 2}, hb);
    c.check(hb.size() == 8 && hb[0] == kProtocolVersion && hb[1] == 0x06 && hb[2] == 1 && hb[4] == 2, "Ping bytes");
    // Another version's message is refused.
    hb[0] = kProtocolVersion + 1;
    PingMsg pv;
    c.check(!decode(hb.data(), hb.size(), pv), "version refused");

    const SnapshotAckMsg ack{MsgType::WorldSnapshot, kNoSlot, 77};
    const HitMsg hit{1, {40, 1}, 3, 2, 1.25f, 0.5f, 1.1f, {1.0f, 2.0f, -3.5f}};
    const PickupRequestMsg preq{2, 1, 37, 4};
    const PickupGrantMsg pgr{2, 1, 37, 4, 1};
    const ReviveProgressMsg rev{1, 2, 1.25f, 0};
    const KillRewardMsg kill{1, 3, 0x5};
    const FightStartMsg fight{2, 3};
    const CutsceneStartMsg cs{0, 1201};
    const CutsceneEndMsg ce{1201, {-300.0f, 11.3f, -278.0f}, 1.5f};
    const SaveMsg save{0, 14};
    c.check(roundTrip(ack), "SnapshotAck");
    c.check(roundTrip(hit), "Hit");
    c.check(roundTrip(preq), "PickupRequest");
    c.check(roundTrip(pgr), "PickupGrant");
    c.check(roundTrip(rev), "ReviveProgress");
    c.check(roundTrip(kill), "KillReward");
    c.check(roundTrip(fight), "FightStart");
    c.check(roundTrip(cs), "CutsceneStart");
    c.check(roundTrip(ce), "CutsceneEnd");
    c.check(roundTrip(save), "Save");
    auto add = [&game](MsgType t, auto msg) {
        GameSample g{t, {}};
        encode(msg, g.bytes);
        game.push_back(std::move(g));
    };
    add(MsgType::SnapshotAck, ack);
    add(MsgType::Hit, hit);
    add(MsgType::PickupRequest, preq);
    add(MsgType::PickupGrant, pgr);
    add(MsgType::ReviveProgress, rev);
    add(MsgType::KillReward, kill);
    add(MsgType::FightStart, fight);
    add(MsgType::CutsceneStart, cs);
    add(MsgType::CutsceneEnd, ce);
    add(MsgType::Save, save);

    // Player snapshot: quantisation error, a full snapshot and a delta.
    const PlayerState ps = samplePlayer();
    const PlayerStateQ pq = quantise(ps);
    const PlayerState pd = dequantise(pq);
    bool close = true;
    for (int i = 0; i < 3; ++i) {
        close = close && std::fabs(pd.pos[i] - ps.pos[i]) <= 0.5f / 256.0f + 1e-4f;
        close = close && std::fabs(pd.attachedOffset[i] - ps.attachedOffset[i]) <= 0.5f / 1024.0f + 1e-6f;
    }
    close = close && quatDot(pd.quat, ps.quat) > 0.99999f && pd.hp == ps.hp && pd.grip == ps.grip;
    close = close && std::fabs(pd.frame - ps.frame) <= 0.5f / 64.0f && pd.attached == ps.attached;
    c.check(close, "PlayerState quantisation");
    c.check(quantise(pd) == pq, "PlayerState requantise stable");

    Bytes full;
    encodePlayerSnapshot(1, 10, kNoBaseline, nullptr, pq, full);
    SnapshotHeader h;
    PlayerStateQ back;
    c.check(decodePlayerSnapshot(full.data(), full.size(), nullptr, h, back) && back == pq && h.slot == 1 &&
                h.sequence == 10 && h.baseline == kNoBaseline,
            "PlayerSnapshot full");
    PlayerState ps2 = ps;
    ps2.pos[0] += 0.75f;
    ps2.hp = 80.0f;
    ps2.frame += 1.0f;
    const PlayerStateQ pq2 = quantise(ps2);
    Bytes delta;
    encodePlayerSnapshot(1, 11, 10, &pq, pq2, delta);
    c.check(decodePlayerSnapshot(delta.data(), delta.size(), &pq, h, back) && back == pq2 && h.baseline == 10,
            "PlayerSnapshot delta");
    c.check(delta.size() < full.size() / 2, "PlayerSnapshot delta smaller");
    Bytes same;
    encodePlayerSnapshot(1, 12, 11, &pq2, pq2, same);
    c.check(same.size() == 10, "PlayerSnapshot unchanged = header + mask");  // 7 header bytes + 22 mask bits
    c.check(!decodePlayerSnapshot(delta.data(), delta.size(), nullptr, h, back), "delta without baseline refused");
    game.push_back({MsgType::PlayerSnapshot, full});

    // World snapshot: full, then three bones and the life changed.
    const WorldState ws = sampleWorld();
    const WorldStateQ wq = quantise(ws);
    c.check(quantise(dequantise(wq)) == wq, "WorldState requantise stable");
    Bytes wfull;
    encodeWorldSnapshot(5, kNoBaseline, nullptr, wq, wfull);
    WorldStateQ wback;
    c.check(decodeWorldSnapshot(wfull.data(), wfull.size(), nullptr, h, wback) && wback == wq, "WorldSnapshot full");
    WorldState ws2 = ws;
    ws2.colossusLife = 0.5f;
    for (int i : {3, 40, 78})
        ws2.bones[i] = {0.0f, std::sin(0.3f), 0.0f, std::cos(0.3f)};
    ws2.partDamage[2] = 0.6f;
    const WorldStateQ wq2 = quantise(ws2);
    Bytes wdelta;
    encodeWorldSnapshot(6, 5, &wq, wq2, wdelta);
    c.check(decodeWorldSnapshot(wdelta.data(), wdelta.size(), &wq, h, wback) && wback == wq2, "WorldSnapshot delta");
    c.check(wdelta.size() < wfull.size() / 4, "WorldSnapshot delta smaller");
    WorldState ws3 = ws2;
    ws3.bones.resize(20);
    ws3.horses.pop_back();
    const WorldStateQ wq3 = quantise(ws3);
    Bytes wshrink;
    encodeWorldSnapshot(7, 6, &wq2, wq3, wshrink);
    c.check(decodeWorldSnapshot(wshrink.data(), wshrink.size(), &wq2, h, wback) && wback == wq3,
            "WorldSnapshot counts change");
    GameSample g{MsgType::WorldSnapshot, wfull};
    game.push_back(std::move(g));

    // Sequences wrap and skip the no-baseline value; the ring finds what it holds.
    c.check(nextSequence(0xFFFE) == 0 && sequenceNewer(1, 0xFFFE) && !sequenceNewer(0xFFFE, 1), "sequence wrap");
    SnapshotSender<PlayerStateQ> sender;
    sender.sent.put(3, pq);
    uint16_t bs = 0;
    c.check(sender.baseline(bs) == nullptr && bs == kNoBaseline, "no baseline before an ack");
    sender.onAck(3);
    c.check(sender.baseline(bs) != nullptr && bs == 3, "baseline after an ack");
    sender.sent.put(3 + SnapshotRing<PlayerStateQ>::kSize, pq2);
    c.check(sender.baseline(bs) == nullptr, "baseline aged out of the ring");

    // Stable id table.
    StableIdTable table;
    table.bind({12, 7}, 0x01A00000u);
    table.bind({12, 8}, 0x01A00400u);
    table.bind({13, 1}, 0x01B00000u);
    c.check(table.object({12, 7}) == 0x01A00000u && table.id(0x01A00400u) == StableId{12, 8}, "id table lookup");
    table.unbindStage(12);
    c.check(table.size() == 1 && table.object({12, 7}) == 0 && !table.id(0x01A00000u).valid(), "id table stage");
}

struct Node {
    NetTransport transport;
    std::unique_ptr<Session> session;
    std::vector<SessionNotice> notices;
    std::vector<GameMessage> messages;
};

void pump(Node& n, uint32_t t) {
    n.session->update(t);
    SessionNotice no;
    while (n.session->nextNotice(no))
        n.notices.push_back(no);
    GameMessage m;
    while (n.session->nextMessage(m))
        n.messages.push_back(std::move(m));
}

// Runs every node's update until pred holds or timeoutMs passes.
bool pumpUntil(std::vector<Node*>& nodes, uint32_t timeoutMs, const std::function<bool()>& pred) {
    const uint32_t start = nowMs();
    for (;;) {
        const uint32_t t = nowMs();
        for (Node* n : nodes)
            pump(*n, t);
        if (pred())
            return true;
        if (t - start > timeoutMs)
            return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

bool connect(Node& host, Node& guest) {
    std::string offer, answer;
    const int peer = host.transport.hostCreateOffer(offer);
    return peer >= 0 && guest.transport.guestAcceptOffer(offer, answer) &&
           host.transport.hostAcceptAnswer(peer, answer);
}

bool hasNotice(const Node& n, SessionNotice::Kind k, uint8_t slot) {
    for (const SessionNotice& no : n.notices)
        if (no.kind == k && no.slot == slot)
            return true;
    return false;
}

}  // namespace

bool runSelfTest(uint64_t buildHash, std::string& line) {
    const uint32_t t0 = nowMs();
    Checks c;
    std::vector<GameSample> game;
    codecChecks(c, game);
    const int codecPassed = c.passed, codecTotal = c.total;

    TransportConfig tc;
    tc.bindAddress = "127.0.0.1";
    SessionConfig base;
    base.buildHash = buildHash;
    base.settingsHash = settingsHashOf({{"selftest", "1"}});

    Node host;
    std::array<Node, 3> guests;
    std::vector<Node*> all{&host, &guests[0], &guests[1], &guests[2]};
    static const char* const kNames[] = {"Host", "Mono", "Wander", "Agro"};
    bool started = host.transport.start(Role::Host, tc);
    SessionConfig hc = base;
    hc.nickname = kNames[0];
    host.session = std::make_unique<Session>(host.transport, Role::Host, hc);
    for (int i = 0; i < 3; ++i) {
        started = guests[i].transport.start(Role::Guest, tc) && started;
        SessionConfig gc = base;
        gc.nickname = kNames[i + 1];
        gc.character = static_cast<uint8_t>(i);
        guests[i].session = std::make_unique<Session>(guests[i].transport, Role::Guest, gc);
    }
    c.check(started, "transport start");

    // Joins one at a time, so the slots are 1, 2, 3 in order.
    bool joined = true;
    for (int i = 0; i < 3 && joined; ++i) {
        joined = connect(host, guests[i]);
        joined = joined && pumpUntil(all, 10000, [&] { return guests[i].session->localSlot() != kNoSlot; });
    }
    c.check(joined, "three guests welcomed");
    // The earlier guests learn of later ones through PlayerJoined, which can still be in flight.
    bool roster = joined && pumpUntil(all, 5000, [&] {
                      for (const Node& g : guests)
                          for (int s = 0; s < kMaxPlayers; ++s)
                              if (!g.session->player(s).present)
                                  return false;
                      return true;
                  });
    for (int i = 0; i < 3 && roster; ++i) {
        roster = guests[i].session->localSlot() == i + 1;
        for (int s = 0; s < kMaxPlayers && roster; ++s)
            roster = guests[i].session->player(s).present && guests[i].session->player(s).nickname == kNames[s];
    }
    for (int s = 0; s < kMaxPlayers && roster; ++s)
        roster = host.session->player(s).present && host.session->player(s).nickname == kNames[s];
    c.check(roster, "slots and nicknames");
    c.check(hasNotice(guests[0], SessionNotice::Kind::Joined, 2) &&
                hasNotice(guests[0], SessionNotice::Kind::Joined, 3) && hasNotice(host, SessionNotice::Kind::Joined, 1),
            "join notices");

    // Refusals: a wrong build, then a full session.
    Node bad, late;
    std::vector<Node*> withBad{&host, &guests[0], &guests[1], &guests[2], &bad};
    bad.transport.start(Role::Guest, tc);
    SessionConfig bc = base;
    bc.nickname = "Other";
    bc.buildHash = buildHash ^ 1;
    bad.session = std::make_unique<Session>(bad.transport, Role::Guest, bc);
    const bool badOk = connect(host, bad) &&
                       pumpUntil(withBad, 10000, [&] { return hasNotice(bad, SessionNotice::Kind::Refused, kNoSlot); });
    c.check(badOk && !bad.notices.empty() && bad.notices.back().result == WelcomeResult::BuildMismatch,
            "build mismatch refused");
    // The host frees the refused peer after its linger.
    pumpUntil(withBad, 2000, [] { return false; });
    std::vector<Node*> withLate{&host, &guests[0], &guests[1], &guests[2], &late};
    late.transport.start(Role::Guest, tc);
    SessionConfig lc = base;
    lc.nickname = "Late";
    late.session = std::make_unique<Session>(late.transport, Role::Guest, lc);
    const bool lateOk = connect(host, late) && pumpUntil(withLate, 10000, [&] {
                            return hasNotice(late, SessionNotice::Kind::Refused, kNoSlot);
                        });
    c.check(lateOk && !late.notices.empty() && late.notices.back().result == WelcomeResult::Full, "full refused");
    bad.session.reset();
    bad.transport.shutdown();
    late.session.reset();
    late.transport.shutdown();

    // Every game message, both channels, both directions (host to guest 1, guest 1 to host).
    int sent = 0;
    for (const GameSample& g : game)
        for (Channel ch : {Channel::Reliable, Channel::Unreliable}) {
            sent += host.session->sendTo(1, ch, g.bytes) ? 1 : 0;
            sent += guests[0].session->sendTo(0, ch, g.bytes) ? 1 : 0;
        }
    const int expected = static_cast<int>(game.size()) * 4;
    auto delivered = [&] { return static_cast<int>(host.messages.size() + guests[0].messages.size()) >= expected; };
    pumpUntil(all, 5000, delivered);
    int matched = 0;
    for (const Node* n : {&host, &guests[0]})
        for (const GameMessage& m : n->messages)
            for (const GameSample& g : game)
                if (m.type == g.type && m.data == g.bytes) {
                    ++matched;
                    break;
                }
    c.check(sent == expected && matched == expected, "game messages on both channels");

    // Snapshot stream over the wire: full, ack, then a delta against the acked one.
    SnapshotSender<WorldStateQ> wsend;
    SnapshotRing<WorldStateQ> wrecv;
    const WorldStateQ w1 = quantise(sampleWorld());
    WorldState w2s = sampleWorld();
    w2s.colossusPos[1] += 2.0f;
    w2s.bones[10] = {0.0f, 0.0f, std::sin(0.2f), std::cos(0.2f)};
    const WorldStateQ w2 = quantise(w2s);
    bool stream = true;
    for (const WorldStateQ* cur : {&w1, &w2}) {
        uint16_t baseSeq = kNoBaseline;
        const WorldStateQ* b = wsend.baseline(baseSeq);
        const uint16_t seq = wsend.next;
        wsend.next = nextSequence(wsend.next);
        wsend.sent.put(seq, *cur);
        Bytes msg;
        encodeWorldSnapshot(seq, baseSeq, b, *cur, msg);
        guests[1].messages.clear();
        host.messages.clear();
        stream = stream && host.session->sendTo(2, Channel::Unreliable, msg) &&
                 pumpUntil(all, 3000, [&] { return !guests[1].messages.empty(); });
        if (!stream)
            break;
        const GameMessage& m = guests[1].messages.front();
        SnapshotHeader sh;
        WorldStateQ got;
        stream = peekSnapshot(m.data.data(), m.data.size(), sh) && sh.sequence == seq &&
                 (cur == &w1 ? sh.baseline == kNoBaseline : sh.baseline == 0);
        const WorldStateQ* rb = sh.baseline == kNoBaseline ? nullptr : wrecv.find(sh.baseline);
        stream = stream && decodeWorldSnapshot(m.data.data(), m.data.size(), rb, sh, got) && got == *cur;
        if (!stream)
            break;
        wrecv.put(sh.sequence, got);
        Bytes ackb;
        encode(SnapshotAckMsg{MsgType::WorldSnapshot, kNoSlot, sh.sequence}, ackb);
        stream = guests[1].session->sendTo(0, Channel::Unreliable, ackb) &&
                 pumpUntil(all, 3000, [&] { return !host.messages.empty(); });
        SnapshotAckMsg a;
        stream = stream && decode(host.messages.front().data.data(), host.messages.front().data.size(), a) &&
                 host.messages.front().fromSlot == 2;
        if (stream)
            wsend.onAck(a.sequence);
    }
    c.check(stream, "snapshot stream with acks");

    // Ping: every link measures a round trip.
    const uint32_t tp = nowMs();
    for (Node* n : all)
        n->session->pingNow(tp);
    const bool pinged = pumpUntil(all, 5000, [&] {
        for (int s = 1; s < kMaxPlayers; ++s)
            if (host.session->player(s).rttMs < 0 || guests[s - 1].session->player(0).rttMs < 0)
                return false;
        return true;
    });
    c.check(pinged, "ping on every link");
    float rttMax = 0;
    for (int s = 1; s < kMaxPlayers; ++s)
        rttMax = std::max(rttMax, host.session->player(s).rttMs);

    // Leave: guest 3 quits; the host and the others see slot 3 go.
    guests[2].session->leave();
    const bool left = pumpUntil(all, 5000, [&] {
        return hasNotice(host, SessionNotice::Kind::Left, 3) && hasNotice(guests[0], SessionNotice::Kind::Left, 3) &&
               hasNotice(guests[1], SessionNotice::Kind::Left, 3);
    });
    c.check(left && !host.session->player(3).present && !guests[0].session->player(3).present, "leave");

    // The host closes; the remaining guests' sessions end.
    host.session->leave();
    const bool ended = pumpUntil(all, 5000, [&] {
        return hasNotice(guests[0], SessionNotice::Kind::Ended, 0) &&
               hasNotice(guests[1], SessionNotice::Kind::Ended, 0);
    });
    c.check(ended, "host close ends the guests");

    for (Node* n : all) {
        n->session.reset();
        n->transport.shutdown();
    }

    char buf[512];
    if (c.ok()) {
        std::snprintf(buf, sizeof buf,
                      "[net-selftest] PASS protocol %u: codec %d/%d, 4 players over localhost (slots 1 2 3), refused "
                      "build-mismatch + full, %d/%d game messages on both channels, snapshot delta + ack, rtt max %.1f "
                      "ms, leave + host close, %u ms",
                      static_cast<unsigned>(kProtocolVersion), codecPassed, codecTotal, matched, expected, rttMax,
                      nowMs() - t0);
    } else {
        std::snprintf(buf, sizeof buf, "[net-selftest] FAIL %d/%d checks, first failure: %s (%u ms)", c.passed, c.total,
                      c.firstFail.c_str(), nowMs() - t0);
    }
    line = buf;
    return c.ok();
}

}  // namespace net
}  // namespace kernel
