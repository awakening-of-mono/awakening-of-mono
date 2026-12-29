// Online co-op self-test (net_selftest_backend.h).
#include "net_selftest_backend.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <thread>

#include "net_codec_backend.h"
#include "net_invite_backend.h"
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
    s.ground = 0x5800000200001ull;
    s.groundObject = {0x4A41AC46u, 7};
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
    s.bodyNode = 21;
    s.bodyPos[1] = 0.75f;
    s.bodyQuat[0] = std::sin(0.2f);
    s.bodyQuat[3] = std::cos(0.2f);
    s.gripFlags = 2;
    s.colossus = 3;
    s.attached.state = 3;
    for (uint32_t i = 0; i < 11; ++i)
        s.attached.words[i] = 0x3F000000u + i * 0x10101u;
    s.ridingSlot = 7;
    s.down = 0;
    s.bleed = 0;
    s.reviveHold = 0;
    s.flags = kPlayerVisible | kPlayerHasHorse;
    s.horsePos[0] = -305.5f;
    s.horsePos[1] = 9.75f;
    s.horsePos[2] = -281.25f;
    s.horseQuat[1] = std::sin(0.4f);
    s.horseQuat[3] = std::cos(0.4f);
    s.horseMotion = 7;
    s.horseFrame = 3.5f;
    s.horseSpeed = 1.5f;
    s.wear = 0x42;
    s.horseColour = 11;
    s.character = 1;
    return s;
}

ColossusState sampleColossus() {
    ColossusState c;
    c.boss = 3;
    c.pos[0] = 1200.5f;
    c.pos[1] = 30.0f;
    c.pos[2] = -2200.75f;
    c.quat[1] = std::sin(0.7f);
    c.quat[3] = std::cos(0.7f);
    c.motion = {0x89ABCDEFu, 41};
    c.frame = 120.5f;
    c.speed = 1.0f;
    c.blendFrames = 10.0f;
    c.controlMode = {0x12345678u, 2};
    c.mode = {0xCAFEF00Du, 17};
    c.modeCount = 250;
    c.flags = kColossusModeStarted;
    c.target = 2;
    c.partDamage.assign(21, 0.0f);
    c.partDamage[2] = 0.4f;
    c.partDamage[20] = 100.0f;
    c.arena = 0x20401u;
    c.added = {{{0x89ABCDEFu, 7}, 3}, {}, {{0x01234567u, 260}, 255}};
    return c;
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

    const SnapshotAckMsg ack{MsgType::ColossusSnapshot, 2, 77};
    const HitMsg hit{1, 3, 2, 5, 1, 1.0f, 42.5f, {3, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}}};
    const PickupMsg pickup{2, 1, 37, 4, 1.5f, 4.0f};
    const ReviveProgressMsg rev{1, 2, 1.25f, 0};
    const KillRewardMsg kill{1, 3, 0x5};
    const SceneMsg scene{2, 1, 3, 1};
    const WorldMsg world{WorldKind::Saved, kWorldPowers, 0x89ABCDEFu, Bytes(0x3C90, 0x5A), Bytes(512, 7)};
    const VoiceMsg voice{2, 0x89ABCDEFu, 517};
    const SigilsMsg sigils{1, 3, {{0x8C000049u, 0x21u}, {}, {7u}}};
    const RushMsg rush{1, kRushRuns | kRushStands, 4, 1, 15, 15, kWorldPowers, {61.5f, 0.0f, 3.25f}};
    c.check(roundTrip(rush), "Rush");
    const PauseMsg pause{2, 1, 250};
    c.check(roundTrip(pause), "Pause");
    c.check(roundTrip(voice), "Voice");
    c.check(roundTrip(sigils), "Sigils");
    c.check(roundTrip(ack), "SnapshotAck");
    c.check(roundTrip(hit), "Hit");
    c.check(roundTrip(pickup), "Pickup");
    c.check(roundTrip(rev), "ReviveProgress");
    c.check(roundTrip(kill), "KillReward");
    c.check(roundTrip(scene), "Scene");
    c.check(roundTrip(world), "World");
    Bytes wb;
    encode(world, wb);
    c.check(wb.size() <= kMaxMessage, "World fits a message");
    auto add = [&game](MsgType t, auto msg) {
        GameSample g{t, {}};
        encode(msg, g.bytes);
        game.push_back(std::move(g));
    };
    add(MsgType::SnapshotAck, ack);
    add(MsgType::Hit, hit);
    add(MsgType::Pickup, pickup);
    add(MsgType::ReviveProgress, rev);
    add(MsgType::KillReward, kill);
    add(MsgType::Scene, scene);
    add(MsgType::World, world);
    add(MsgType::Voice, voice);
    add(MsgType::Sigils, sigils);
    add(MsgType::Rush, rush);
    add(MsgType::Pause, pause);

    // Player snapshot: quantisation error, a full snapshot and a delta.
    const PlayerState ps = samplePlayer();
    const PlayerStateQ pq = quantise(ps);
    const PlayerState pd = dequantise(pq);
    bool close = true;
    for (int i = 0; i < 3; ++i) {
        close = close && std::fabs(pd.pos[i] - ps.pos[i]) <= 0.5f / 256.0f + 1e-4f;
        close = close && std::fabs(pd.horsePos[i] - ps.horsePos[i]) <= 0.5f / 256.0f + 1e-4f;
    }
    close = close && quatDot(pd.quat, ps.quat) > 0.99999f && pd.hp == ps.hp && pd.grip == ps.grip &&
            pd.wear == ps.wear && pd.ground == ps.ground && pd.groundObject == ps.groundObject &&
            pd.horseColour == ps.horseColour && pd.character == ps.character;
    close = close && quatDot(pd.horseQuat, ps.horseQuat) > 0.99999f && pd.horseMotion == ps.horseMotion;
    close = close && std::fabs(pd.horseFrame - ps.horseFrame) <= 0.5f / 64.0f;
    close = close && std::fabs(pd.horseSpeed - ps.horseSpeed) <= 0.5f / 1024.0f;
    close = close && std::fabs(pd.frame - ps.frame) <= 0.5f / 64.0f && pd.attached == ps.attached &&
            pd.colossus == ps.colossus && pd.bodyNode == ps.bodyNode && pd.bodyPos[1] == ps.bodyPos[1] &&
            quatDot(pd.bodyQuat, ps.bodyQuat) > 0.99999f;
    c.check(close, "PlayerState quantisation");
    c.check(quantise(pd) == pq, "PlayerState requantise stable");

    Bytes full;
    encodePlayerSnapshot(1, 10, 54321, kNoBaseline, nullptr, pq, full);
    SnapshotHeader h;
    PlayerStateQ back;
    c.check(decodePlayerSnapshot(full.data(), full.size(), nullptr, h, back) && back == pq && h.slot == 1 &&
                h.sequence == 10 && h.baseline == kNoBaseline && h.time == 54321,
            "PlayerSnapshot full");
    PlayerState ps2 = ps;
    ps2.pos[0] += 0.75f;
    ps2.hp = 80.0f;
    ps2.frame += 1.0f;
    const PlayerStateQ pq2 = quantise(ps2);
    Bytes delta;
    encodePlayerSnapshot(1, 11, 0, 10, &pq, pq2, delta);
    c.check(decodePlayerSnapshot(delta.data(), delta.size(), &pq, h, back) && back == pq2 && h.baseline == 10,
            "PlayerSnapshot delta");
    c.check(delta.size() < full.size() / 2, "PlayerSnapshot delta smaller");
    Bytes same;
    encodePlayerSnapshot(1, 12, 0, 11, &pq2, pq2, same);
    c.check(same.size() == 14, "PlayerSnapshot unchanged = header + mask");  // 9 header bytes + 34 mask bits
    c.check(!decodePlayerSnapshot(delta.data(), delta.size(), nullptr, h, back), "delta without baseline refused");
    game.push_back({MsgType::PlayerSnapshot, full});

    // Colossus snapshot: full, then a strike on one part and a new mode.
    const ColossusState cs1 = sampleColossus();
    const ColossusStateQ cq = quantise(cs1);
    const ColossusState cd = dequantise(cq);
    c.check(quantise(cd) == cq && cd.motion == cs1.motion && cd.mode == cs1.mode && cd.modeCount == cs1.modeCount &&
                cd.partDamage == cs1.partDamage && cd.added == cs1.added && cd.arena == cs1.arena &&
                quatDot(cd.quat, cs1.quat) > 0.99999f,
            "ColossusState quantisation");
    Bytes cfull;
    encodeColossusSnapshot(2, 5, 0, kNoBaseline, nullptr, cq, cfull);
    ColossusStateQ cback;
    c.check(decodeColossusSnapshot(cfull.data(), cfull.size(), nullptr, h, cback) && cback == cq && h.slot == 2,
            "ColossusSnapshot full");
    ColossusState cs2 = cs1;
    cs2.partDamage[2] = 0.6f;
    cs2.mode.row = 18;
    ++cs2.modeCount;
    const ColossusStateQ cq2 = quantise(cs2);
    Bytes cdelta;
    encodeColossusSnapshot(2, 6, 0, 5, &cq, cq2, cdelta);
    c.check(decodeColossusSnapshot(cdelta.data(), cdelta.size(), &cq, h, cback) && cback == cq2,
            "ColossusSnapshot delta");
    c.check(cdelta.size() < cfull.size(), "ColossusSnapshot delta smaller");
    ColossusState cs3 = cs2;
    cs3.boss = 4;
    cs3.partDamage.resize(2);
    const ColossusStateQ cq3 = quantise(cs3);
    Bytes cshrink;
    encodeColossusSnapshot(2, 7, 0, 6, &cq2, cq3, cshrink);
    c.check(decodeColossusSnapshot(cshrink.data(), cshrink.size(), &cq2, h, cback) && cback == cq3,
            "ColossusSnapshot part count changes");
    game.push_back({MsgType::ColossusSnapshot, cfull});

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

// As two players do it: an invite code one way, a reply code the other.
bool connect(Node& host, Node& guest, uint32_t replyDelayMs = 0) {
    std::string offer, answer;
    const int peer = host.transport.hostCreateOffer(offer);
    if (peer < 0)
        return false;
    const uint32_t tag = inviteTagOf(offer);
    Invite got;
    if (decodeInvite(encodeInvite({InviteKind::Invite, tag, offer}), InviteKind::Invite, 0, got) != InviteError::None ||
        !guest.transport.guestAcceptOffer(got.description, answer))
        return false;
    const std::string reply = encodeInvite({InviteKind::Reply, got.tag, answer});
    if (replyDelayMs != 0)
        std::this_thread::sleep_for(std::chrono::milliseconds(replyDelayMs));
    return decodeInvite(reply, InviteKind::Reply, tag, got) == InviteError::None &&
           host.transport.hostAcceptAnswer(peer, got.description);
}

void inviteChecks(Checks& c) {
    const std::string print =
        "00:11:22:33:44:55:66:77:88:99:AA:BB:CC:DD:EE:FF:00:11:22:33:44:55:66:77:88:99:AA:BB:CC:DD:EE:FF";
    const std::string sdp = "v=0\r\na=setup:actpass\r\na=ice-ufrag:abCD\r\na=ice-pwd:0123456789abcdefghijkl\r\n"
                            "a=fingerprint:sha-256 " +
                            print +
                            "\r\n"
                            "a=candidate:1 1 UDP 2122317823 192.168.1.20 50000 typ host\r\n"
                            "a=candidate:2 1 UDP 2122317567 2001:db8::8:800:200c:417a 50000 typ host\r\n"
                            "a=candidate:3 1 TCP 1 192.168.1.20 9 typ host tcptype active\r\n"
                            "a=candidate:4 1 UDP 1686109951 203.0.113.7 61000 typ srflx raddr 0.0.0.0 rport 0\r\n";
    const uint32_t tag = inviteTagOf(sdp);
    const std::string code = encodeInvite({InviteKind::Invite, tag, sdp});
    Invite got;
    auto err = [&got](const std::string& text, InviteKind kind = InviteKind::Invite, uint32_t expected = 0) {
        return decodeInvite(text, kind, expected, got);
    };
    const bool round = !code.empty() && err(code) == InviteError::None && got.tag == tag;
    c.check(round && got.description.find("a=ice-ufrag:abCD\r\n") != std::string::npos &&
                got.description.find("a=ice-pwd:0123456789abcdefghijkl\r\n") != std::string::npos &&
                got.description.find(print) != std::string::npos &&
                got.description.find(" 192.168.1.20 50000 typ host\r\n") != std::string::npos &&
                got.description.find(" 2001:db8:0:0:8:800:200c:417a 50000 typ host\r\n") != std::string::npos &&
                got.description.find(" 203.0.113.7 61000 typ srflx\r\n") != std::string::npos &&
                got.description.find("TCP") == std::string::npos,
            "invite round trip");
    c.check(encodeInvite({InviteKind::Invite, tag, got.description}) == code, "invite of a decoded invite");
    c.check(err("here: \n" + code.substr(0, 60) + "\r\n" + code.substr(60) + "\nbye") == InviteError::None,
            "invite inside a message");
    std::string marked;
    for (size_t i = 0; i < code.size(); ++i)
        marked += (i != 0 && i % 40 == 0 ? "\n> \xE2\x80\x8B" : "") +
                  std::string(1, static_cast<char>(std::tolower(code[i])));
    c.check(err("[00:12, 27/12] Ana: `" + marked + "`\n[00:13, 27/12] Ana: here") == InviteError::None,
            "invite as a chat changes it");
    const std::string old = encodeInvite({InviteKind::Invite, tag, sdp, 1});
    c.check(old.compare(0, 4, "AOM-") == 0 && err(old) == InviteError::None && got.format == 1 && got.tag == tag &&
                err(old + "\n" + code) == InviteError::None && got.format == 2,
            "invite of format 1");
    c.check(err(code.substr(0, 90)) == InviteError::CutShort, "cut invite");
    bool damaged = err("hello") == InviteError::NotACode && err("") == InviteError::NotACode;
    for (size_t n = 4; n < code.size(); ++n)
        damaged = damaged && err(code.substr(0, n)) != InviteError::None;
    for (size_t i = 4; i < code.size(); ++i) {
        std::string bad = code;
        bad[i] = bad[i] == 'A' ? 'B' : 'A';
        // The last letter also holds padding bits that no field reads.
        damaged = damaged && (i + 1 == code.size() || err(bad) != InviteError::None);
    }
    c.check(damaged, "damaged invites refused");
    const std::string reply = encodeInvite({InviteKind::Reply, tag, sdp});
    c.check(err(reply) == InviteError::NotAnInvite && err(code, InviteKind::Reply, tag) == InviteError::OwnInvite &&
                err(code, InviteKind::Reply, tag + 1) == InviteError::OtherHost &&
                err(reply, InviteKind::Reply, tag + 1) == InviteError::OtherInvite &&
                err(reply, InviteKind::Reply, tag) == InviteError::None,
            "replies match their invite");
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
    inviteChecks(c);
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
    SnapshotSender<ColossusStateQ> wsend;
    SnapshotRing<ColossusStateQ> wrecv;
    const ColossusStateQ w1 = quantise(sampleColossus());
    ColossusState w2s = sampleColossus();
    w2s.pos[1] += 2.0f;
    w2s.frame += 1.0f;
    const ColossusStateQ w2 = quantise(w2s);
    bool stream = true;
    for (const ColossusStateQ* cur : {&w1, &w2}) {
        uint16_t baseSeq = kNoBaseline;
        const ColossusStateQ* b = wsend.baseline(baseSeq);
        const uint16_t seq = wsend.next;
        wsend.next = nextSequence(wsend.next);
        wsend.sent.put(seq, *cur);
        Bytes msg;
        encodeColossusSnapshot(0, seq, 0, baseSeq, b, *cur, msg);
        guests[1].messages.clear();
        host.messages.clear();
        stream = stream && host.session->sendTo(2, Channel::Unreliable, msg) &&
                 pumpUntil(all, 3000, [&] { return !guests[1].messages.empty(); });
        if (!stream)
            break;
        const GameMessage& m = guests[1].messages.front();
        SnapshotHeader sh;
        ColossusStateQ got;
        stream = peekSnapshot(m.data.data(), m.data.size(), sh) && sh.sequence == seq &&
                 (cur == &w1 ? sh.baseline == kNoBaseline : sh.baseline == 0);
        const ColossusStateQ* rb = sh.baseline == kNoBaseline ? nullptr : wrecv.find(sh.baseline);
        stream = stream && decodeColossusSnapshot(m.data.data(), m.data.size(), rb, sh, got) && got == *cur;
        if (!stream)
            break;
        wrecv.put(sh.sequence, got);
        Bytes ackb;
        encode(SnapshotAckMsg{MsgType::ColossusSnapshot, 0, sh.sequence}, ackb);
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

bool runLateReplyTest(uint32_t delayMs, std::string& line) {
    TransportConfig tc;
    SessionConfig sc;
    sc.nickname = "Late";
    Node host, guest;
    bool ok = host.transport.start(Role::Host, tc) && guest.transport.start(Role::Guest, tc);
    host.session = std::make_unique<Session>(host.transport, Role::Host, sc);
    guest.session = std::make_unique<Session>(guest.transport, Role::Guest, sc);
    std::vector<Node*> all{&host, &guest};
    ok = ok && connect(host, guest, delayMs);
    const uint32_t t0 = nowMs();
    ok = ok && pumpUntil(all, 45000, [&] { return guest.session->localSlot() != kNoSlot; });
    const uint32_t took = nowMs() - t0;
    ok = ok && !pumpUntil(all, 5000, [&] { return !host.session->player(1).present; });
    for (Node* n : all) {
        n->session.reset();
        n->transport.shutdown();
    }
    line = std::string("[net-late] ") + (ok ? "PASS" : "FAIL") + " reply given after " + std::to_string(delayMs) +
           " ms, connected in " + std::to_string(took) + " ms";
    return ok;
}

}  // namespace net
}  // namespace kernel
