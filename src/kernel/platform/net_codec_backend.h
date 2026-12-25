#pragma once
// Online co-op message codec: the byte layouts of docs/online_protocol.md (protocol version 1). Pure data, no
// transport and no game state; the session and, from step 3, the replication code build on it.
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "net_stable_id_backend.h"

namespace kernel {
namespace net {

inline constexpr uint8_t kProtocolVersion = 1;
inline constexpr int kMaxPlayers = 4;
inline constexpr size_t kMaxNickname = 24;
inline constexpr size_t kMaxMessage = 16 * 1024;
inline constexpr uint16_t kNoBaseline = 0xFFFF;
inline constexpr uint8_t kNoSlot = 0xFF;

enum class MsgType : uint8_t {
    Hello = 0x01,
    Welcome = 0x02,
    PlayerJoined = 0x03,
    PlayerLeft = 0x04,
    Leave = 0x05,
    Ping = 0x06,
    Pong = 0x07,
    PlayerSnapshot = 0x10,
    WorldSnapshot = 0x11,
    SnapshotAck = 0x12,
    Hit = 0x20,
    PickupRequest = 0x21,
    PickupGrant = 0x22,
    ReviveProgress = 0x23,
    KillReward = 0x24,
    FightStart = 0x25,
    CutsceneStart = 0x26,
    CutsceneEnd = 0x27,
    Save = 0x28,
};

enum class WelcomeResult : uint8_t {
    Ok = 0,
    VersionMismatch = 1,
    BuildMismatch = 2,
    SettingsMismatch = 3,
    Full = 4,
    BadNickname = 5,
};
const char* welcomeResultName(WelcomeResult r);

enum class LeaveReason : uint8_t { Quit = 0, TimedOut = 1, Refused = 2, HostClosed = 3 };

using Bytes = std::vector<uint8_t>;

// Bits least significant first (protocol: Encoding). Byte-aligned writes of 8/16/32/64 bits are little-endian.
class BitWriter {
public:
    explicit BitWriter(Bytes& out) : out_(out) {}
    void bits(uint64_t v, int n);
    void u8(uint8_t v) { bits(v, 8); }
    void u16(uint16_t v) { bits(v, 16); }
    void u32(uint32_t v) { bits(v, 32); }
    void u64(uint64_t v) { bits(v, 64); }
    void f32(float v) {
        uint32_t u;
        std::memcpy(&u, &v, 4);
        u32(u);
    }
    void str8(const std::string& s);
    size_t bitCount() const { return bitPos_; }

private:
    Bytes& out_;
    size_t bitPos_ = 0;
};

class BitReader {
public:
    BitReader(const uint8_t* p, size_t n) : p_(p), n_(n) {}
    uint64_t bits(int n);
    int64_t sbits(int n) {
        const uint64_t v = bits(n);
        const uint64_t sign = 1ull << (n - 1);
        return static_cast<int64_t>((v ^ sign) - sign);
    }
    uint8_t u8() { return static_cast<uint8_t>(bits(8)); }
    uint16_t u16() { return static_cast<uint16_t>(bits(16)); }
    uint32_t u32() { return static_cast<uint32_t>(bits(32)); }
    uint64_t u64() { return bits(64); }
    float f32() {
        const uint32_t u = u32();
        float v;
        std::memcpy(&v, &u, 4);
        return v;
    }
    std::string str8();
    bool overflow() const { return overflow_; }
    // True when every byte was read (the last one possibly only in part) and nothing ran past the end.
    bool atEnd() const { return !overflow_ && (bitPos_ + 7) / 8 == n_; }

private:
    const uint8_t* p_;
    size_t n_;
    size_t bitPos_ = 0;
    bool overflow_ = false;
};

// The header every message starts with. Returns false on a message shorter than the header.
bool peekHeader(const uint8_t* p, size_t n, uint8_t& version, MsgType& type);

// Sequence numbers wrap and skip kNoBaseline.
inline uint16_t nextSequence(uint16_t s) {
    const uint16_t n = static_cast<uint16_t>(s + 1);
    return n == kNoBaseline ? 0 : n;
}
inline bool sequenceNewer(uint16_t a, uint16_t b) {
    return static_cast<int16_t>(static_cast<uint16_t>(a - b)) > 0;
}

uint64_t fnv1a64(const void* p, size_t n, uint64_t h = 1469598103934665603ull);
inline uint64_t fnv1a64(const std::string& s, uint64_t h = 1469598103934665603ull) {
    return fnv1a64(s.data(), s.size(), h);
}

// ---- Session messages ----

struct RosterEntry {
    uint8_t slot = kNoSlot;
    uint8_t character = 0;
    std::string nickname;
    friend bool operator==(const RosterEntry&, const RosterEntry&) = default;
};

struct HelloMsg {
    uint64_t buildHash = 0;
    uint64_t settingsHash = 0;
    uint8_t character = 0;
    std::string nickname;
    friend bool operator==(const HelloMsg&, const HelloMsg&) = default;
};
struct WelcomeMsg {
    WelcomeResult result = WelcomeResult::Ok;
    uint8_t slot = kNoSlot;
    std::vector<RosterEntry> roster;
    friend bool operator==(const WelcomeMsg&, const WelcomeMsg&) = default;
};
struct PlayerJoinedMsg {
    RosterEntry player;
    friend bool operator==(const PlayerJoinedMsg&, const PlayerJoinedMsg&) = default;
};
struct PlayerLeftMsg {
    uint8_t slot = kNoSlot;
    LeaveReason reason = LeaveReason::Quit;
    friend bool operator==(const PlayerLeftMsg&, const PlayerLeftMsg&) = default;
};
struct LeaveMsg {
    LeaveReason reason = LeaveReason::Quit;
    friend bool operator==(const LeaveMsg&, const LeaveMsg&) = default;
};
struct PingMsg {
    uint16_t sequence = 0;
    uint32_t timeMs = 0;
    friend bool operator==(const PingMsg&, const PingMsg&) = default;
};
struct PongMsg {
    uint16_t sequence = 0;
    uint32_t timeMs = 0;
    friend bool operator==(const PongMsg&, const PongMsg&) = default;
};
struct SnapshotAckMsg {
    MsgType kind = MsgType::PlayerSnapshot;
    uint8_t slot = kNoSlot;
    uint16_t sequence = 0;
    friend bool operator==(const SnapshotAckMsg&, const SnapshotAckMsg&) = default;
};

// ---- Events ----

struct HitMsg {
    uint8_t attacker = 0;
    StableId target;
    uint8_t part = 0;
    uint8_t damageKind = 0;
    float powerRatio = 0, gripRatio = 0, accessoryRatio = 0;
    float point[3] = {};
    friend bool operator==(const HitMsg&, const HitMsg&) = default;
};
struct PickupRequestMsg {
    uint8_t slot = 0;
    uint8_t kind = 0;
    uint16_t group = 0;
    uint8_t index = 0;
    friend bool operator==(const PickupRequestMsg&, const PickupRequestMsg&) = default;
};
struct PickupGrantMsg {
    uint8_t slot = 0;
    uint8_t kind = 0;
    uint16_t group = 0;
    uint8_t index = 0;
    uint8_t granted = 0;
    friend bool operator==(const PickupGrantMsg&, const PickupGrantMsg&) = default;
};
struct ReviveProgressMsg {
    uint8_t reviver = 0;
    uint8_t revived = 0;
    float holdSeconds = 0;
    uint8_t done = 0;
    friend bool operator==(const ReviveProgressMsg&, const ReviveProgressMsg&) = default;
};
struct KillRewardMsg {
    uint8_t slot = 0;
    uint8_t colossus = 0;
    uint8_t flags = 0;
    friend bool operator==(const KillRewardMsg&, const KillRewardMsg&) = default;
};
struct FightStartMsg {
    uint8_t starter = 0;
    uint8_t colossus = 0;
    friend bool operator==(const FightStartMsg&, const FightStartMsg&) = default;
};
struct CutsceneStartMsg {
    uint8_t starter = 0;
    uint16_t demo = 0;
    friend bool operator==(const CutsceneStartMsg&, const CutsceneStartMsg&) = default;
};
struct CutsceneEndMsg {
    uint16_t demo = 0;
    float place[3] = {};
    float yaw = 0;
    friend bool operator==(const CutsceneEndMsg&, const CutsceneEndMsg&) = default;
};
struct SaveMsg {
    uint8_t slot = 0;
    uint16_t savePoint = 0;
    friend bool operator==(const SaveMsg&, const SaveMsg&) = default;
};

// encode() appends one whole message (header included) to out. decode() reads one whole message and fails on a
// wrong version, type or length.
#define AOM_NET_MESSAGE(T)                                                                                             \
    void encode(const T& m, Bytes& out);                                                                               \
    bool decode(const uint8_t* p, size_t n, T& m);
AOM_NET_MESSAGE(HelloMsg)
AOM_NET_MESSAGE(WelcomeMsg)
AOM_NET_MESSAGE(PlayerJoinedMsg)
AOM_NET_MESSAGE(PlayerLeftMsg)
AOM_NET_MESSAGE(LeaveMsg)
AOM_NET_MESSAGE(PingMsg)
AOM_NET_MESSAGE(PongMsg)
AOM_NET_MESSAGE(SnapshotAckMsg)
AOM_NET_MESSAGE(HitMsg)
AOM_NET_MESSAGE(PickupRequestMsg)
AOM_NET_MESSAGE(PickupGrantMsg)
AOM_NET_MESSAGE(ReviveProgressMsg)
AOM_NET_MESSAGE(KillRewardMsg)
AOM_NET_MESSAGE(FightStartMsg)
AOM_NET_MESSAGE(CutsceneStartMsg)
AOM_NET_MESSAGE(CutsceneEndMsg)
AOM_NET_MESSAGE(SaveMsg)
#undef AOM_NET_MESSAGE

// ---- Snapshots ----

// A player as the game sees it (protocol: PlayerState).
struct PlayerState {
    float pos[3] = {};
    float quat[4] = {0, 0, 0, 1};
    MotionId motion = kNoMotion;
    float frame = 0;
    float speed = 0;
    uint8_t controlMode = 0;
    float hp = 0, grip = 0, maxHp = 0, maxGrip = 0;
    uint8_t weaponType = 0;
    uint8_t heldItem = 0;
    uint8_t gripFlags = 0;
    StableId attached;
    uint8_t attachedNode = 0;
    float attachedOffset[3] = {};
    uint8_t attachState = 0;
    uint8_t ridingSlot = 7;
    uint8_t down = 0;
    float bleed = 0;
    float reviveHold = 0;
    uint16_t flags = 0;
};

// The quantised form: what is compared, sent and kept as a baseline. Field i of the protocol table is v[i].
struct PlayerStateQ {
    static constexpr int kFields = 22;
    std::array<std::array<uint64_t, 3>, kFields> v{};
    friend bool operator==(const PlayerStateQ&, const PlayerStateQ&) = default;
};

struct HorseState {
    StableId id;
    float pos[3] = {};
    float quat[4] = {0, 0, 0, 1};
    MotionId motion = kNoMotion;
    float frame = 0;
    uint8_t rider = 7;
};

// The host's world (protocol: WorldState).
struct WorldState {
    uint8_t flowState = 0;
    uint8_t gameMode = 0;
    uint8_t flags = 0;
    uint8_t segmentVariation = 0;
    uint8_t activeColossus = 0xFF;
    StableId colossus;
    float colossusPos[3] = {};
    float colossusQuat[4] = {0, 0, 0, 1};
    MotionId colossusMotion = kNoMotion;
    float colossusFrame = 0;
    float colossusLife = 0;
    float colossusMaxLife = 0;
    std::vector<float> partDamage;            // up to 15
    std::vector<std::array<float, 4>> bones;  // up to 127 quaternions
    std::vector<HorseState> horses;           // up to 4
};

struct HorseQ {
    std::array<uint64_t, 8> v{};  // id, pos x, y, z, quat, motion, frame, rider
    friend bool operator==(const HorseQ&, const HorseQ&) = default;
};
struct WorldStateQ {
    static constexpr int kScalars = 12;  // protocol fields 0..11
    std::array<std::array<uint64_t, 3>, kScalars> v{};
    std::vector<uint32_t> parts;
    std::vector<uint32_t> bones;
    std::vector<HorseQ> horses;
    friend bool operator==(const WorldStateQ&, const WorldStateQ&) = default;
};

inline constexpr size_t kMaxParts = 15;
inline constexpr size_t kMaxBones = 127;
inline constexpr size_t kMaxHorses = 4;

PlayerStateQ quantise(const PlayerState& s);
PlayerState dequantise(const PlayerStateQ& q);
WorldStateQ quantise(const WorldState& s);
WorldState dequantise(const WorldStateQ& q);

// Quaternion smallest-three in 2 + 3 x bitsPer bits (protocol: quat, bone).
uint64_t packQuat(const float q[4], int bitsPer);
void unpackQuat(uint64_t v, int bitsPer, float q[4]);

struct SnapshotHeader {
    MsgType type = MsgType::PlayerSnapshot;
    uint8_t slot = kNoSlot;  // PlayerSnapshot only
    uint16_t sequence = 0;
    uint16_t baseline = kNoBaseline;
};
// Reads the header of a PlayerSnapshot or WorldSnapshot; false for anything else.
bool peekSnapshot(const uint8_t* p, size_t n, SnapshotHeader& h);

// base null: a full snapshot (baseline kNoBaseline). The body holds only the fields that differ from base.
void encodePlayerSnapshot(uint8_t slot, uint16_t sequence, uint16_t baselineSeq, const PlayerStateQ* base,
                          const PlayerStateQ& cur, Bytes& out);
bool decodePlayerSnapshot(const uint8_t* p, size_t n, const PlayerStateQ* base, SnapshotHeader& h, PlayerStateQ& out);
void encodeWorldSnapshot(uint16_t sequence, uint16_t baselineSeq, const WorldStateQ* base, const WorldStateQ& cur,
                         Bytes& out);
bool decodeWorldSnapshot(const uint8_t* p, size_t n, const WorldStateQ* base, SnapshotHeader& h, WorldStateQ& out);

// The last 32 snapshots of one stream, by sequence (protocol: Snapshots). The sender keeps what it sent and the
// newest ack; the receiver keeps what it decoded.
template <class Q> class SnapshotRing {
public:
    static constexpr int kSize = 32;
    void put(uint16_t seq, const Q& q) {
        Slot& s = slots_[seq % kSize];
        s.seq = seq;
        s.valid = true;
        s.q = q;
        if (!haveNewest_ || sequenceNewer(seq, newest_)) {
            newest_ = seq;
            haveNewest_ = true;
        }
    }
    const Q* find(uint16_t seq) const {
        const Slot& s = slots_[seq % kSize];
        return s.valid && s.seq == seq ? &s.q : nullptr;
    }
    bool hasNewest() const { return haveNewest_; }
    uint16_t newest() const { return newest_; }
    void clear() { *this = SnapshotRing{}; }

private:
    struct Slot {
        uint16_t seq = 0;
        bool valid = false;
        Q q{};
    };
    std::array<Slot, kSize> slots_{};
    uint16_t newest_ = 0;
    bool haveNewest_ = false;
};

// One sender stream toward one receiver: sequences, history and the newest ack.
template <class Q> struct SnapshotSender {
    SnapshotRing<Q> sent;
    uint16_t next = 0;
    uint16_t acked = kNoBaseline;
    void onAck(uint16_t seq) {
        if (sent.find(seq) && (acked == kNoBaseline || sequenceNewer(seq, acked)))
            acked = seq;
    }
    // The baseline to code the next snapshot against; null (and kNoBaseline) when none is held.
    const Q* baseline(uint16_t& seq) const {
        const Q* b = acked == kNoBaseline ? nullptr : sent.find(acked);
        seq = b ? acked : kNoBaseline;
        return b;
    }
};

}  // namespace net
}  // namespace kernel
