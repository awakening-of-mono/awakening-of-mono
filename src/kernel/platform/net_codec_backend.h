#pragma once
// Online co-op message codec: the byte layouts of docs/online_protocol.md (kProtocolVersion). Pure data, no
// transport and no game state; the session and, from step 3, the replication code build on it.
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "net_stable_id_backend.h"

namespace kernel {
namespace net {

inline constexpr uint8_t kProtocolVersion = 20;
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
    ColossusSnapshot = 0x11,
    SnapshotAck = 0x12,
    Bundle = 0x13,
    Hit = 0x20,
    Pickup = 0x21,
    ReviveProgress = 0x23,
    KillReward = 0x24,
    Scene = 0x25,
    World = 0x28,
    Voice = 0x29,
    Sigils = 0x2A,
    Rush = 0x2B,
    Pause = 0x2C,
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

// A record of the game's data that both machines hold: its sheet's name hash and its row. 0 names none.
struct RecordKey {
    uint32_t sheet = 0;
    uint16_t row = 0;
    friend bool operator==(const RecordKey&, const RecordKey&) = default;
};

// A place on a colossus's body (the game's GeometryPointer less its object): a triangle and the point on it, which
// both machines hold as the body's collision data is the same. state 0: none.
struct SurfacePoint {
    uint8_t state = 0;
    uint32_t words[11] = {};
    friend bool operator==(const SurfacePoint&, const SurfacePoint&) = default;
};

// A player's strike on a colossus another machine controls: that machine replays the attack letter and takes `damage`
// off part `part` (kNoPart: the strike met no damage surface).
inline constexpr uint8_t kNoPart = 0xFF;
struct HitMsg {
    uint8_t attacker = 0;
    uint8_t boss = 0;
    uint8_t part = kNoPart;
    uint8_t weapon = 0;  // DamageWeaponType, as its low byte
    uint8_t killing = 0;
    float attackParam = 0;
    float damage = 0;
    SurfacePoint point;
    friend bool operator==(const HitMsg&, const HitMsg&) = default;
};
// Something eaten by player `slot`, with what it gives. Or, from the host, how many of how many players have eaten the
// garden's fruit (`group`, `index`), and that all have.
inline constexpr uint8_t kPickupFruit = 0, kPickupTail = 1, kPickupGarden = 2, kPickupGlider = 3;
struct PickupMsg {
    uint8_t slot = 0;
    uint8_t kind = kPickupFruit;
    uint16_t group = 0;  // its tree or area
    uint8_t index = 0;
    float maxHp = 0, maxGrip = 0;
    friend bool operator==(const PickupMsg&, const PickupMsg&) = default;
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
// A colossus's scene on the machine of player `slot`.
struct SceneMsg {
    uint8_t slot = 0;
    uint8_t kind = 0;  // 1 entrance, 2 death, 3 return to the shrine, 4 ending
    uint8_t colossus = 0;
    uint8_t phase = 0;  // 0 starts, 1 skipped, 2 ends
    friend bool operator==(const SceneMsg&, const SceneMsg&) = default;
};
// The host's game, which every player plays in. Ask: a guest is ready to enter it; the host answers with Enter once it
// is in play itself. Changed: the host has started another game. Saved: the host has saved. Rules: only `flags` count.
enum class WorldKind : uint8_t { Ask = 0, Changed = 1, Enter = 2, Saved = 3, Rules = 4 };
inline constexpr uint8_t kWorldPowers = 1u << 0;  // from the host: masks and cloaks have their powers
inline constexpr uint8_t kWorldHub = 1u << 1;     // Ask, Enter: to get ready in, at the shrine, apart from the others
struct WorldMsg {
    WorldKind kind = WorldKind::Ask;
    uint8_t flags = 0;
    uint32_t replaces = 0;         // Saved: the hash of the save this one took the place of; 0: none
    std::vector<uint8_t> image;    // Enter, Saved: the game's progress, as its save holds it
    std::vector<uint8_t> pickups;  // and what co-op adds to it
    friend bool operator==(const WorldMsg&, const WorldMsg&) = default;
};

// Player `slot` spoke: the sound's sheet, by its name's hash, and row.
struct VoiceMsg {
    uint8_t slot = 0;
    uint32_t sheet = 0;
    uint16_t row = 0;
    friend bool operator==(const VoiceMsg&, const VoiceMsg&) = default;
};
// The collision triangles of colossus `boss` that player `slot`, who controls it, has its extra sigils on.
inline constexpr size_t kMaxSigils = 4, kMaxSigilTriangles = 256;
struct SigilsMsg {
    uint8_t slot = 0;
    uint8_t boss = 0;
    std::vector<std::vector<uint32_t>> triangles;  // by sigil
    friend bool operator==(const SigilsMsg&, const SigilsMsg&) = default;
};

// The game is paused for everyone, or goes on, by player `slot`. The higher `serial` counts, of two alike the lower slot's.
struct PauseMsg {
    uint8_t slot = 0;
    uint8_t on = 0;
    uint8_t serial = 0;
    friend bool operator==(const PauseMsg&, const PauseMsg&) = default;
};

// Player `slot`'s place in a Boss Rush everyone plays.
inline constexpr uint8_t kRushRuns = 1u << 0;    // it is in the run; without it nothing else counts
inline constexpr uint8_t kRushStands = 1u << 1;  // and not down, nor out of it
inline constexpr uint8_t kRushOver = 1u << 2;    // its game-over menu is up
inline constexpr uint8_t kRushFights = 1u << 3;  // it is past its colossus's entrance
inline constexpr int kRushColossi = 16;
struct RushMsg {
    uint8_t slot = 0;
    uint8_t flags = 0;
    uint8_t serial = 0;              // the run's number, the host's count
    uint8_t mode = 0;                // 0 Normal, 1 Hard
    uint8_t row = 0;                 // the colossus it is at, 0 to 15
    uint8_t defeated = 0;            // colossi down
    uint8_t rules = 0;               // from the host: the World flags
    float split[kRushColossi] = {};  // each fight's seconds; 0: none
    friend bool operator==(const RushMsg&, const RushMsg&) = default;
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
AOM_NET_MESSAGE(PickupMsg)
AOM_NET_MESSAGE(VoiceMsg)
AOM_NET_MESSAGE(SigilsMsg)
AOM_NET_MESSAGE(RushMsg)
AOM_NET_MESSAGE(PauseMsg)
AOM_NET_MESSAGE(ReviveProgressMsg)
AOM_NET_MESSAGE(KillRewardMsg)
AOM_NET_MESSAGE(SceneMsg)
AOM_NET_MESSAGE(WorldMsg)
#undef AOM_NET_MESSAGE

// ---- Snapshots ----

inline constexpr uint8_t kNoBoss = 0xFF;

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
    uint8_t gripFlags = 0;
    // The colossus this machine has in play (kNoBoss: none; kPlayerOwnsColossus: and controls), and the place on it the
    // player stands or hangs on.
    uint8_t colossus = kNoBoss;
    SurfacePoint attached;
    // With kPlayerOnColossus: the player's place and turn in the frame of the body's node `bodyNode`, so it moves with
    // the body each machine draws.
    uint8_t bodyNode = 0;
    float bodyPos[3] = {};
    float bodyQuat[4] = {0, 0, 0, 1};
    uint8_t ridingSlot = 7;
    uint8_t down = 0;
    float bleed = 0;
    float reviveHold = 0;
    uint16_t flags = 0;
    // The player's own horse, whether ridden or not; read only with kPlayerHasHorse in flags.
    float horsePos[3] = {};
    float horseQuat[4] = {0, 0, 0, 1};
    MotionId horseMotion = kNoMotion;
    float horseFrame = 0;
    float horseSpeed = 0;
    uint8_t character = 0;  // OnlineLook::character
    uint8_t wear = 0;       // the masks and cloaks worn: bit i is the game's item i + 1, masks 1 to 4 and cloaks 5 to 7
    uint8_t horseColour = 0;  // horse_colour_backend.h
    // What a colossus asks of a player it is after: the attribute of what it stands on or swims over (its horse, when it
    // rides), and the game object that is.
    uint64_t ground = 0;
    RecordKey groundObject;
};
inline constexpr uint16_t kPlayerVisible = 1u << 0;
inline constexpr uint16_t kPlayerHasHorse = 1u << 4;
inline constexpr uint16_t kPlayerOwnsColossus = 1u << 5;
inline constexpr uint16_t kPlayerOnColossus = 1u << 6;
inline constexpr uint16_t kPlayerHoldsGrab = 1u << 7;  // the grab button, which revives a downed player beside it
inline constexpr uint16_t kPlayerAway = 1u
                                        << 8;  // not in the host's game: at the title or in the hub; nothing else holds
inline constexpr uint16_t kPlayerGlides = 1u << 9;     // the glider is open
inline constexpr uint16_t kPlayerTorchLit = 1u << 10;  // holds the torch (weaponType), and it burns
inline constexpr uint16_t kPlayerInWater = 1u << 11;
inline constexpr uint8_t kDownWaits = 1u << 0;  // PlayerState::down: down, and can be revived

// The quantised form: what is compared, sent and kept as a baseline. Field i of the protocol table is v[i].
struct PlayerStateQ {
    static constexpr int kFields = 34;
    std::array<std::array<uint64_t, 3>, kFields> v{};
    friend bool operator==(const PlayerStateQ&, const PlayerStateQ&) = default;
};

// A colossus as the machine that controls it sees it (protocol: ColossusState).
struct ColossusState {
    uint8_t boss = kNoBoss;
    float pos[3] = {};
    float quat[4] = {0, 0, 0, 1};
    RecordKey motion;
    float frame = 0;
    float speed = 0;
    float blendFrames = 0;  // the frames the motion blended in over
    RecordKey controlMode;
    RecordKey mode;         // the brain's mode
    uint8_t modeCount = 0;  // counts mode entries: the brain can enter the mode it is in again
    uint8_t flags = 0;      // bit 0: the mode's own motion has started
    uint8_t target = 7;     // the slot it is after
    // What the colossus does to its arena. Barba: bit i - 1, wall i is down. Basaran: one more than the frame its geysers
    // are at, 0 not known.
    uint32_t arena = 0;
    std::vector<float> partDamage;  // up to kMaxParts
    // The motions its body adds to the first one, by place; `count` goes up each time one starts there.
    struct Added {
        RecordKey motion;
        uint8_t count = 0;
        friend bool operator==(const Added&, const Added&) = default;
    };
    std::vector<Added> added;  // up to kMaxAdded
};
inline constexpr uint8_t kColossusModeStarted = 1u << 0;
inline constexpr uint8_t kColossusBroken = 1u << 1;  // its armour is off, or its weapon down

struct ColossusStateQ {
    static constexpr int kScalars = 15;  // protocol fields 0..14
    std::array<std::array<uint64_t, 3>, kScalars> v{};
    std::vector<uint32_t> parts;
    std::vector<ColossusState::Added> added;
    friend bool operator==(const ColossusStateQ&, const ColossusStateQ&) = default;
};

inline constexpr size_t kMaxParts = 63, kMaxAdded = 15;

PlayerStateQ quantise(const PlayerState& s);
PlayerState dequantise(const PlayerStateQ& q);
ColossusStateQ quantise(const ColossusState& s);
ColossusState dequantise(const ColossusStateQ& q);

// Quaternion smallest-three in 2 + 3 x bitsPer bits (protocol: quat, bone).
uint64_t packQuat(const float q[4], int bitsPer);
void unpackQuat(uint64_t v, int bitsPer, float q[4]);

struct SnapshotHeader {
    MsgType type = MsgType::PlayerSnapshot;
    uint8_t slot = kNoSlot;  // the machine it comes from
    uint16_t sequence = 0;
    uint16_t baseline = kNoBaseline;
    uint16_t time = 0;  // the low bits of the milliseconds that machine took it at, by its own clock
};
// Reads the header of a PlayerSnapshot or ColossusSnapshot; false for anything else.
bool peekSnapshot(const uint8_t* p, size_t n, SnapshotHeader& h);

// base null: a full snapshot (baseline kNoBaseline). The body holds only the fields that differ from base.
void encodePlayerSnapshot(uint8_t slot, uint16_t sequence, uint16_t time, uint16_t baselineSeq,
                          const PlayerStateQ* base, const PlayerStateQ& cur, Bytes& out);
bool decodePlayerSnapshot(const uint8_t* p, size_t n, const PlayerStateQ* base, SnapshotHeader& h, PlayerStateQ& out);
void encodeColossusSnapshot(uint8_t slot, uint16_t sequence, uint16_t time, uint16_t baselineSeq,
                            const ColossusStateQ* base, const ColossusStateQ& cur, Bytes& out);
bool decodeColossusSnapshot(const uint8_t* p, size_t n, const ColossusStateQ* base, SnapshotHeader& h,
                            ColossusStateQ& out);

// The last 64 snapshots of one stream, by sequence (protocol: Snapshots). The sender keeps what it sent and the
// newest ack; the receiver keeps what it decoded.
template <class Q> class SnapshotRing {
public:
    static constexpr int kSize = 64;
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
