// Online co-op message codec (docs/online_protocol.md).
#include "net_codec_backend.h"

#include <algorithm>
#include <cmath>

namespace kernel {
namespace net {

const char* welcomeResultName(WelcomeResult r) {
    switch (r) {
    case WelcomeResult::Ok:
        return "ok";
    case WelcomeResult::VersionMismatch:
        return "version-mismatch";
    case WelcomeResult::BuildMismatch:
        return "build-mismatch";
    case WelcomeResult::SettingsMismatch:
        return "settings-mismatch";
    case WelcomeResult::Full:
        return "full";
    case WelcomeResult::BadNickname:
        return "bad-nickname";
    }
    return "unknown";
}

void BitWriter::bits(uint64_t v, int n) {
    if (n < 64)
        v &= (1ull << n) - 1;
    while (n > 0) {
        const size_t byte = bitPos_ / 8;
        const int off = static_cast<int>(bitPos_ % 8);
        if (byte >= out_.size())
            out_.push_back(0);
        const int take = std::min(8 - off, n);
        out_[byte] |= static_cast<uint8_t>((v & ((1u << take) - 1)) << off);
        v >>= take;
        n -= take;
        bitPos_ += take;
    }
}

void BitWriter::str8(const std::string& s) {
    const size_t n = std::min<size_t>(s.size(), 255);
    u8(static_cast<uint8_t>(n));
    for (size_t i = 0; i < n; ++i)
        u8(static_cast<uint8_t>(s[i]));
}

uint64_t BitReader::bits(int n) {
    if (bitPos_ + n > n_ * 8) {
        overflow_ = true;
        bitPos_ = n_ * 8;
        return 0;
    }
    uint64_t v = 0;
    int got = 0;
    while (got < n) {
        const size_t byte = bitPos_ / 8;
        const int off = static_cast<int>(bitPos_ % 8);
        const int take = std::min(8 - off, n - got);
        v |= static_cast<uint64_t>((p_[byte] >> off) & ((1u << take) - 1)) << got;
        got += take;
        bitPos_ += take;
    }
    return v;
}

std::string BitReader::str8() {
    const uint8_t n = u8();
    std::string s;
    for (uint8_t i = 0; i < n && !overflow_; ++i)
        s.push_back(static_cast<char>(u8()));
    return s;
}

bool peekHeader(const uint8_t* p, size_t n, uint8_t& version, MsgType& type) {
    if (n < 2)
        return false;
    version = p[0];
    type = static_cast<MsgType>(p[1]);
    return true;
}

uint64_t fnv1a64(const void* p, size_t n, uint64_t h) {
    const uint8_t* b = static_cast<const uint8_t*>(p);
    for (size_t i = 0; i < n; ++i) {
        h ^= b[i];
        h *= 1099511628211ull;
    }
    return h;
}

namespace {

void header(BitWriter& w, MsgType t) {
    w.u8(kProtocolVersion);
    w.u8(static_cast<uint8_t>(t));
}

bool openMsg(BitReader& r, MsgType t) {
    const uint8_t v = r.u8();
    const uint8_t ty = r.u8();
    return !r.overflow() && v == kProtocolVersion && ty == static_cast<uint8_t>(t);
}

void roster(BitWriter& w, const RosterEntry& e) {
    w.u8(e.slot);
    w.u8(e.character);
    w.str8(e.nickname);
}
RosterEntry roster(BitReader& r) {
    RosterEntry e;
    e.slot = r.u8();
    e.character = r.u8();
    e.nickname = r.str8();
    return e;
}

void f32x3(BitWriter& w, const float* v) {
    for (int i = 0; i < 3; ++i)
        w.f32(v[i]);
}
void f32x3(BitReader& r, float* v) {
    for (int i = 0; i < 3; ++i)
        v[i] = r.f32();
}

}  // namespace

// Each message: its body writer and reader (after the two header bytes).
namespace {

void writeBody(BitWriter& w, const HelloMsg& m) {
    w.u64(m.buildHash);
    w.u64(m.settingsHash);
    w.u8(m.character);
    w.str8(m.nickname);
}
bool readBody(BitReader& r, HelloMsg& m) {
    m.buildHash = r.u64();
    m.settingsHash = r.u64();
    m.character = r.u8();
    m.nickname = r.str8();
    return true;
}
void writeBody(BitWriter& w, const WelcomeMsg& m) {
    w.u8(static_cast<uint8_t>(m.result));
    w.u8(m.slot);
    const size_t count = std::min<size_t>(m.roster.size(), kMaxPlayers);
    w.u8(static_cast<uint8_t>(count));
    for (size_t i = 0; i < count; ++i)
        roster(w, m.roster[i]);
}
bool readBody(BitReader& r, WelcomeMsg& m) {
    m.result = static_cast<WelcomeResult>(r.u8());
    m.slot = r.u8();
    const uint8_t count = r.u8();
    if (count > kMaxPlayers)
        return false;
    m.roster.clear();
    for (uint8_t i = 0; i < count && !r.overflow(); ++i)
        m.roster.push_back(roster(r));
    return true;
}
void writeBody(BitWriter& w, const PlayerJoinedMsg& m) {
    roster(w, m.player);
}
bool readBody(BitReader& r, PlayerJoinedMsg& m) {
    m.player = roster(r);
    return true;
}
void writeBody(BitWriter& w, const PlayerLeftMsg& m) {
    w.u8(m.slot);
    w.u8(static_cast<uint8_t>(m.reason));
}
bool readBody(BitReader& r, PlayerLeftMsg& m) {
    m.slot = r.u8();
    m.reason = static_cast<LeaveReason>(r.u8());
    return true;
}
void writeBody(BitWriter& w, const LeaveMsg& m) {
    w.u8(static_cast<uint8_t>(m.reason));
}
bool readBody(BitReader& r, LeaveMsg& m) {
    m.reason = static_cast<LeaveReason>(r.u8());
    return true;
}
void writeBody(BitWriter& w, const PingMsg& m) {
    w.u16(m.sequence);
    w.u32(m.timeMs);
}
bool readBody(BitReader& r, PingMsg& m) {
    m.sequence = r.u16();
    m.timeMs = r.u32();
    return true;
}
void writeBody(BitWriter& w, const PongMsg& m) {
    w.u16(m.sequence);
    w.u32(m.timeMs);
}
bool readBody(BitReader& r, PongMsg& m) {
    m.sequence = r.u16();
    m.timeMs = r.u32();
    return true;
}
void writeBody(BitWriter& w, const SnapshotAckMsg& m) {
    w.u8(static_cast<uint8_t>(m.kind));
    w.u8(m.slot);
    w.u16(m.sequence);
}
bool readBody(BitReader& r, SnapshotAckMsg& m) {
    m.kind = static_cast<MsgType>(r.u8());
    m.slot = r.u8();
    m.sequence = r.u16();
    return true;
}
void writeBody(BitWriter& w, const HitMsg& m) {
    w.u8(m.attacker);
    w.u8(m.boss);
    w.u8(m.part);
    w.u8(m.weapon);
    w.u8(m.killing);
    w.f32(m.attackParam);
    w.f32(m.damage);
    w.u8(m.point.state);
    for (uint32_t v : m.point.words)
        w.u32(v);
}
bool readBody(BitReader& r, HitMsg& m) {
    m.attacker = r.u8();
    m.boss = r.u8();
    m.part = r.u8();
    m.weapon = r.u8();
    m.killing = r.u8();
    m.attackParam = r.f32();
    m.damage = r.f32();
    m.point.state = r.u8();
    for (uint32_t& v : m.point.words)
        v = r.u32();
    return true;
}
void writeBody(BitWriter& w, const PickupMsg& m) {
    w.u8(m.slot);
    w.u8(m.kind);
    w.u16(m.group);
    w.u8(m.index);
    w.f32(m.maxHp);
    w.f32(m.maxGrip);
}
bool readBody(BitReader& r, PickupMsg& m) {
    m.slot = r.u8();
    m.kind = r.u8();
    m.group = r.u16();
    m.index = r.u8();
    m.maxHp = r.f32();
    m.maxGrip = r.f32();
    return true;
}
void writeBody(BitWriter& w, const ReviveProgressMsg& m) {
    w.u8(m.reviver);
    w.u8(m.revived);
    w.f32(m.holdSeconds);
    w.u8(m.done);
}
bool readBody(BitReader& r, ReviveProgressMsg& m) {
    m.reviver = r.u8();
    m.revived = r.u8();
    m.holdSeconds = r.f32();
    m.done = r.u8();
    return true;
}
void writeBody(BitWriter& w, const KillRewardMsg& m) {
    w.u8(m.slot);
    w.u8(m.colossus);
    w.u8(m.flags);
}
bool readBody(BitReader& r, KillRewardMsg& m) {
    m.slot = r.u8();
    m.colossus = r.u8();
    m.flags = r.u8();
    return true;
}
void writeBody(BitWriter& w, const SceneMsg& m) {
    w.u8(m.slot);
    w.u8(m.kind);
    w.u8(m.colossus);
    w.u8(m.phase);
}
bool readBody(BitReader& r, SceneMsg& m) {
    m.slot = r.u8();
    m.kind = r.u8();
    m.colossus = r.u8();
    m.phase = r.u8();
    return true;
}
void block(BitWriter& w, const std::vector<uint8_t>& v) {
    w.u16(static_cast<uint16_t>(v.size()));
    for (const uint8_t b : v)
        w.u8(b);
}
void block(BitReader& r, std::vector<uint8_t>& v) {
    const size_t n = r.u16();
    v.clear();
    for (size_t i = 0; i < n && !r.overflow(); ++i)
        v.push_back(r.u8());
}
void writeBody(BitWriter& w, const WorldMsg& m) {
    w.u8(static_cast<uint8_t>(m.kind));
    w.u8(m.flags);
    w.u32(m.replaces);
    block(w, m.image);
    block(w, m.pickups);
}
bool readBody(BitReader& r, WorldMsg& m) {
    const uint8_t kind = r.u8();
    m.kind = static_cast<WorldKind>(kind);
    m.flags = r.u8();
    m.replaces = r.u32();
    block(r, m.image);
    block(r, m.pickups);
    return kind <= static_cast<uint8_t>(WorldKind::Rules);
}
void writeBody(BitWriter& w, const VoiceMsg& m) {
    w.u8(m.slot);
    w.u32(m.sheet);
    w.u16(m.row);
}
bool readBody(BitReader& r, VoiceMsg& m) {
    m.slot = r.u8();
    m.sheet = r.u32();
    m.row = r.u16();
    return true;
}
void writeBody(BitWriter& w, const PauseMsg& m) {
    for (const uint8_t b : {m.slot, m.on, m.serial})
        w.u8(b);
}
bool readBody(BitReader& r, PauseMsg& m) {
    for (uint8_t* const b : {&m.slot, &m.on, &m.serial})
        *b = r.u8();
    return m.on <= 1;
}
void writeBody(BitWriter& w, const RushMsg& m) {
    for (const uint8_t b : {m.slot, m.flags, m.serial, m.mode, m.row, m.defeated, m.rules})
        w.u8(b);
    for (const float s : m.split)
        w.f32(s);
}
bool readBody(BitReader& r, RushMsg& m) {
    for (uint8_t* const b : {&m.slot, &m.flags, &m.serial, &m.mode, &m.row, &m.defeated, &m.rules})
        *b = r.u8();
    for (float& s : m.split)
        s = r.f32();
    return m.row < kRushColossi && m.defeated <= kRushColossi;
}
void writeBody(BitWriter& w, const SigilsMsg& m) {
    w.u8(m.slot);
    w.u8(m.boss);
    w.u8(static_cast<uint8_t>(m.triangles.size()));
    for (const std::vector<uint32_t>& one : m.triangles) {
        w.u16(static_cast<uint16_t>(one.size()));
        for (const uint32_t t : one)
            w.u32(t);
    }
}
bool readBody(BitReader& r, SigilsMsg& m) {
    m.slot = r.u8();
    m.boss = r.u8();
    const size_t sigils = r.u8();
    if (sigils > kMaxSigils)
        return false;
    m.triangles.assign(sigils, {});
    for (std::vector<uint32_t>& one : m.triangles) {
        const size_t n = r.u16();
        if (n > kMaxSigilTriangles)
            return false;
        one.resize(n);
        for (uint32_t& t : one)
            t = r.u32();
    }
    return true;
}
template <class T> void encodeMsg(MsgType type, const T& m, Bytes& out) {
    BitWriter w(out);
    header(w, type);
    writeBody(w, m);
}
template <class T> bool decodeMsg(MsgType type, const uint8_t* p, size_t n, T& m) {
    BitReader r(p, n);
    return openMsg(r, type) && readBody(r, m) && r.atEnd();
}

}  // namespace

void encode(const HelloMsg& m, Bytes& out) {
    encodeMsg(MsgType::Hello, m, out);
}
bool decode(const uint8_t* p, size_t n, HelloMsg& m) {
    return decodeMsg(MsgType::Hello, p, n, m);
}

void encode(const WelcomeMsg& m, Bytes& out) {
    encodeMsg(MsgType::Welcome, m, out);
}
bool decode(const uint8_t* p, size_t n, WelcomeMsg& m) {
    return decodeMsg(MsgType::Welcome, p, n, m);
}

void encode(const PlayerJoinedMsg& m, Bytes& out) {
    encodeMsg(MsgType::PlayerJoined, m, out);
}
bool decode(const uint8_t* p, size_t n, PlayerJoinedMsg& m) {
    return decodeMsg(MsgType::PlayerJoined, p, n, m);
}

void encode(const PlayerLeftMsg& m, Bytes& out) {
    encodeMsg(MsgType::PlayerLeft, m, out);
}
bool decode(const uint8_t* p, size_t n, PlayerLeftMsg& m) {
    return decodeMsg(MsgType::PlayerLeft, p, n, m);
}

void encode(const LeaveMsg& m, Bytes& out) {
    encodeMsg(MsgType::Leave, m, out);
}
bool decode(const uint8_t* p, size_t n, LeaveMsg& m) {
    return decodeMsg(MsgType::Leave, p, n, m);
}

void encode(const PingMsg& m, Bytes& out) {
    encodeMsg(MsgType::Ping, m, out);
}
bool decode(const uint8_t* p, size_t n, PingMsg& m) {
    return decodeMsg(MsgType::Ping, p, n, m);
}

void encode(const PongMsg& m, Bytes& out) {
    encodeMsg(MsgType::Pong, m, out);
}
bool decode(const uint8_t* p, size_t n, PongMsg& m) {
    return decodeMsg(MsgType::Pong, p, n, m);
}

void encode(const SnapshotAckMsg& m, Bytes& out) {
    encodeMsg(MsgType::SnapshotAck, m, out);
}
bool decode(const uint8_t* p, size_t n, SnapshotAckMsg& m) {
    return decodeMsg(MsgType::SnapshotAck, p, n, m);
}

void encode(const HitMsg& m, Bytes& out) {
    encodeMsg(MsgType::Hit, m, out);
}
bool decode(const uint8_t* p, size_t n, HitMsg& m) {
    return decodeMsg(MsgType::Hit, p, n, m);
}

void encode(const PickupMsg& m, Bytes& out) {
    encodeMsg(MsgType::Pickup, m, out);
}
bool decode(const uint8_t* p, size_t n, PickupMsg& m) {
    return decodeMsg(MsgType::Pickup, p, n, m);
}

void encode(const ReviveProgressMsg& m, Bytes& out) {
    encodeMsg(MsgType::ReviveProgress, m, out);
}
bool decode(const uint8_t* p, size_t n, ReviveProgressMsg& m) {
    return decodeMsg(MsgType::ReviveProgress, p, n, m);
}

void encode(const KillRewardMsg& m, Bytes& out) {
    encodeMsg(MsgType::KillReward, m, out);
}
bool decode(const uint8_t* p, size_t n, KillRewardMsg& m) {
    return decodeMsg(MsgType::KillReward, p, n, m);
}

void encode(const SceneMsg& m, Bytes& out) {
    encodeMsg(MsgType::Scene, m, out);
}
bool decode(const uint8_t* p, size_t n, SceneMsg& m) {
    return decodeMsg(MsgType::Scene, p, n, m);
}

void encode(const VoiceMsg& m, Bytes& out) {
    encodeMsg(MsgType::Voice, m, out);
}
bool decode(const uint8_t* p, size_t n, VoiceMsg& m) {
    return decodeMsg(MsgType::Voice, p, n, m);
}

void encode(const SigilsMsg& m, Bytes& out) {
    encodeMsg(MsgType::Sigils, m, out);
}
bool decode(const uint8_t* p, size_t n, SigilsMsg& m) {
    return decodeMsg(MsgType::Sigils, p, n, m);
}

void encode(const PauseMsg& m, Bytes& out) {
    encodeMsg(MsgType::Pause, m, out);
}
bool decode(const uint8_t* p, size_t n, PauseMsg& m) {
    return decodeMsg(MsgType::Pause, p, n, m);
}

void encode(const RushMsg& m, Bytes& out) {
    encodeMsg(MsgType::Rush, m, out);
}
bool decode(const uint8_t* p, size_t n, RushMsg& m) {
    return decodeMsg(MsgType::Rush, p, n, m);
}

void encode(const WorldMsg& m, Bytes& out) {
    encodeMsg(MsgType::World, m, out);
}
bool decode(const uint8_t* p, size_t n, WorldMsg& m) {
    return decodeMsg(MsgType::World, p, n, m);
}

// ---- Quantisation (protocol: Quantised fields) ----

namespace {

constexpr int kPosBits = 24;
constexpr float kPosScale = 256.0f;
constexpr int kFrameBits = 20;
constexpr float kFrameScale = 64.0f;
constexpr int kRateBits = 16;
constexpr float kRateScale = 1024.0f;
constexpr int kQuatBits = 15;

uint64_t mask(uint64_t v, int bits) {
    return bits >= 64 ? v : v & ((1ull << bits) - 1);
}
int64_t signExtend(uint64_t v, int bits) {
    const uint64_t sign = 1ull << (bits - 1);
    return static_cast<int64_t>((mask(v, bits) ^ sign) - sign);
}
uint64_t qSigned(float x, float scale, int bits) {
    const double lim = static_cast<double>((1ll << (bits - 1)) - 1);
    double v = std::nearbyint(static_cast<double>(x) * scale);
    if (!(v == v))
        v = 0;
    v = std::clamp(v, -lim, lim);
    return mask(static_cast<uint64_t>(static_cast<int64_t>(v)), bits);
}
float dqSigned(uint64_t v, float scale, int bits) {
    return static_cast<float>(signExtend(v, bits)) / scale;
}
uint64_t qUnsigned(float x, float scale, int bits) {
    const double lim = static_cast<double>((1ll << bits) - 1);
    double v = std::nearbyint(static_cast<double>(x) * scale);
    if (!(v == v))
        v = 0;
    return static_cast<uint64_t>(std::clamp(v, 0.0, lim));
}
float dqUnsigned(uint64_t v, float scale) {
    return static_cast<float>(v) / scale;
}
uint64_t qF32(float x) {
    uint32_t u;
    std::memcpy(&u, &x, 4);
    return u;
}
float dqF32(uint64_t v) {
    const uint32_t u = static_cast<uint32_t>(v);
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}

// One field of a block: up to three words of `bits` each.
struct FieldSpec {
    uint8_t words;
    uint8_t bits;
};

constexpr FieldSpec kPlayerFields[PlayerStateQ::kFields] = {
    {3, kPosBits},           // 0 position
    {1, 2 + 3 * kQuatBits},  // 1 orientation
    {1, 16},                 // 2 motion
    {1, kFrameBits},         // 3 motion frame
    {1, kRateBits},          // 4 motion speed
    {1, 6},                  // 5 control mode
    {1, 32},                 // 6 HP
    {1, 32},                 // 7 grip
    {1, 32},                 // 8 max HP
    {1, 32},                 // 9 max grip
    {1, 4},                  // 10 weapon type
    {1, 8},                  // 11 body node
    {1, 2},                  // 12 grip flags
    {1, 8},                  // 13 colossus in play
    {1, 8},                  // 14 attached point: state
    {3, 32},                 // 15 attached point: words 0..2
    {3, 32},                 // 16 attached point: words 3..5
    {1, 3},                  // 17 ridden horse
    {1, 3},                  // 18 down state
    {1, 32},                 // 19 bleed-out time
    {1, 32},                 // 20 revive hold time
    {1, 16},                 // 21 state flags
    {3, kPosBits},           // 22 own horse position
    {1, 2 + 3 * kQuatBits},  // 23 own horse orientation
    {1, 16},                 // 24 own horse motion
    {1, kFrameBits},         // 25 own horse motion frame
    {1, kRateBits},          // 26 own horse motion speed
    {3, 32},                 // 27 attached point: words 6..8
    {2, 32},                 // 28 attached point: words 9..10
    {3, kPosBits},           // 29 place on the body
    {1, 2 + 3 * kQuatBits},  // 30 turn on the body
    {1, 12},                 // 31 masks and cloaks worn, horse colour, character
    {2, 32},                 // 32 attribute of the ground
    {2, 32},                 // 33 object of the ground
};

constexpr FieldSpec kColossusFields[ColossusStateQ::kScalars] = {
    {1, 8},         {3, kPosBits}, {1, 2 + 3 * kQuatBits},
    {1, 32},        {1, 16},       {1, kFrameBits},
    {1, kRateBits}, {1, 32},       {1, 32},
    {1, 16},        {1, 32},       {1, 16},
    {1, 16},        {1, 3},        {1, 32},
};

void writeField(BitWriter& w, const std::array<uint64_t, 3>& f, FieldSpec s) {
    for (int i = 0; i < s.words; ++i)
        w.bits(f[i], s.bits);
}
void readField(BitReader& r, std::array<uint64_t, 3>& f, FieldSpec s) {
    for (int i = 0; i < s.words; ++i)
        f[i] = r.bits(s.bits);
}

void qPos(std::array<uint64_t, 3>& f, const float* p, float scale, int bits) {
    for (int i = 0; i < 3; ++i)
        f[i] = qSigned(p[i], scale, bits);
}
void dqPos(const std::array<uint64_t, 3>& f, float* p, float scale, int bits) {
    for (int i = 0; i < 3; ++i)
        p[i] = dqSigned(f[i], scale, bits);
}

}  // namespace

uint64_t packQuat(const float qin[4], int bitsPer) {
    float q[4] = {qin[0], qin[1], qin[2], qin[3]};
    const float len = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (!(len > 1e-12f)) {
        q[0] = q[1] = q[2] = 0;
        q[3] = 1;
    } else {
        for (float& c : q)
            c /= len;
    }
    int big = 0;
    for (int i = 1; i < 4; ++i)
        if (std::fabs(q[i]) > std::fabs(q[big]))
            big = i;
    if (q[big] < 0)
        for (float& c : q)
            c = -c;
    const float scale = static_cast<float>((1 << (bitsPer - 1)) - 1) * 1.41421356f;
    uint64_t v = static_cast<uint64_t>(big);
    int shift = 2;
    for (int i = 0; i < 4; ++i) {
        if (i == big)
            continue;
        v |= qSigned(q[i], scale, bitsPer) << shift;
        shift += bitsPer;
    }
    return v;
}

void unpackQuat(uint64_t v, int bitsPer, float q[4]) {
    const int big = static_cast<int>(v & 3);
    const float scale = static_cast<float>((1 << (bitsPer - 1)) - 1) * 1.41421356f;
    int shift = 2;
    float sum = 0;
    for (int i = 0; i < 4; ++i) {
        if (i == big)
            continue;
        q[i] = dqSigned(v >> shift, scale, bitsPer);
        sum += q[i] * q[i];
        shift += bitsPer;
    }
    q[big] = std::sqrt(std::max(0.0f, 1.0f - sum));
}

PlayerStateQ quantise(const PlayerState& s) {
    PlayerStateQ q;
    qPos(q.v[0], s.pos, kPosScale, kPosBits);
    q.v[1][0] = packQuat(s.quat, kQuatBits);
    q.v[2][0] = s.motion;
    q.v[3][0] = qUnsigned(s.frame, kFrameScale, kFrameBits);
    q.v[4][0] = qSigned(s.speed, kRateScale, kRateBits);
    q.v[5][0] = mask(s.controlMode, 6);
    q.v[6][0] = qF32(s.hp);
    q.v[7][0] = qF32(s.grip);
    q.v[8][0] = qF32(s.maxHp);
    q.v[9][0] = qF32(s.maxGrip);
    q.v[10][0] = mask(s.weaponType, 4);
    q.v[11][0] = s.bodyNode;
    q.v[12][0] = mask(s.gripFlags, 2);
    q.v[13][0] = s.colossus;
    q.v[14][0] = s.attached.state;
    for (int i = 0; i < 3; ++i) {
        q.v[15][i] = s.attached.words[i];
        q.v[16][i] = s.attached.words[3 + i];
        q.v[27][i] = s.attached.words[6 + i];
    }
    q.v[28][0] = s.attached.words[9];
    q.v[28][1] = s.attached.words[10];
    qPos(q.v[29], s.bodyPos, kPosScale, kPosBits);
    q.v[30][0] = packQuat(s.bodyQuat, kQuatBits);
    q.v[17][0] = mask(s.ridingSlot, 3);
    q.v[18][0] = mask(s.down, 3);
    q.v[19][0] = qF32(s.bleed);
    q.v[20][0] = qF32(s.reviveHold);
    q.v[21][0] = s.flags;
    qPos(q.v[22], s.horsePos, kPosScale, kPosBits);
    q.v[23][0] = packQuat(s.horseQuat, kQuatBits);
    q.v[24][0] = s.horseMotion;
    q.v[25][0] = qUnsigned(s.horseFrame, kFrameScale, kFrameBits);
    q.v[26][0] = qSigned(s.horseSpeed, kRateScale, kRateBits);
    q.v[31][0] = mask(s.wear, 7) | mask(s.horseColour, 4) << 7 | mask(s.character, 1) << 11;
    q.v[32][0] = s.ground & 0xFFFFFFFFu;
    q.v[32][1] = s.ground >> 32;
    q.v[33][0] = s.groundObject.sheet;
    q.v[33][1] = s.groundObject.row;
    return q;
}

PlayerState dequantise(const PlayerStateQ& q) {
    PlayerState s;
    dqPos(q.v[0], s.pos, kPosScale, kPosBits);
    unpackQuat(q.v[1][0], kQuatBits, s.quat);
    s.motion = static_cast<MotionId>(q.v[2][0]);
    s.frame = dqUnsigned(q.v[3][0], kFrameScale);
    s.speed = dqSigned(q.v[4][0], kRateScale, kRateBits);
    s.controlMode = static_cast<uint8_t>(q.v[5][0]);
    s.hp = dqF32(q.v[6][0]);
    s.grip = dqF32(q.v[7][0]);
    s.maxHp = dqF32(q.v[8][0]);
    s.maxGrip = dqF32(q.v[9][0]);
    s.weaponType = static_cast<uint8_t>(q.v[10][0]);
    s.bodyNode = static_cast<uint8_t>(q.v[11][0]);
    s.gripFlags = static_cast<uint8_t>(q.v[12][0]);
    s.colossus = static_cast<uint8_t>(q.v[13][0]);
    s.attached.state = static_cast<uint8_t>(q.v[14][0]);
    for (int i = 0; i < 3; ++i) {
        s.attached.words[i] = static_cast<uint32_t>(q.v[15][i]);
        s.attached.words[3 + i] = static_cast<uint32_t>(q.v[16][i]);
        s.attached.words[6 + i] = static_cast<uint32_t>(q.v[27][i]);
    }
    s.attached.words[9] = static_cast<uint32_t>(q.v[28][0]);
    s.attached.words[10] = static_cast<uint32_t>(q.v[28][1]);
    dqPos(q.v[29], s.bodyPos, kPosScale, kPosBits);
    unpackQuat(q.v[30][0], kQuatBits, s.bodyQuat);
    s.ridingSlot = static_cast<uint8_t>(q.v[17][0]);
    s.down = static_cast<uint8_t>(q.v[18][0]);
    s.bleed = dqF32(q.v[19][0]);
    s.reviveHold = dqF32(q.v[20][0]);
    s.flags = static_cast<uint16_t>(q.v[21][0]);
    dqPos(q.v[22], s.horsePos, kPosScale, kPosBits);
    unpackQuat(q.v[23][0], kQuatBits, s.horseQuat);
    s.horseMotion = static_cast<MotionId>(q.v[24][0]);
    s.horseFrame = dqUnsigned(q.v[25][0], kFrameScale);
    s.horseSpeed = dqSigned(q.v[26][0], kRateScale, kRateBits);
    s.wear = static_cast<uint8_t>(q.v[31][0] & 0x7Fu);
    s.horseColour = static_cast<uint8_t>((q.v[31][0] >> 7) & 0xFu);
    s.character = static_cast<uint8_t>((q.v[31][0] >> 11) & 1u);
    s.ground = q.v[32][0] | q.v[32][1] << 32;
    s.groundObject = {static_cast<uint32_t>(q.v[33][0]), static_cast<uint16_t>(q.v[33][1])};
    return s;
}

ColossusStateQ quantise(const ColossusState& s) {
    ColossusStateQ q;
    q.v[0][0] = s.boss;
    qPos(q.v[1], s.pos, kPosScale, kPosBits);
    q.v[2][0] = packQuat(s.quat, kQuatBits);
    q.v[3][0] = s.motion.sheet;
    q.v[4][0] = s.motion.row;
    q.v[5][0] = qUnsigned(s.frame, kFrameScale, kFrameBits);
    q.v[6][0] = qSigned(s.speed, kRateScale, kRateBits);
    q.v[7][0] = qF32(s.blendFrames);
    q.v[8][0] = s.controlMode.sheet;
    q.v[9][0] = s.controlMode.row;
    q.v[10][0] = s.mode.sheet;
    q.v[11][0] = s.mode.row;
    q.v[12][0] = static_cast<uint64_t>(s.modeCount) | (static_cast<uint64_t>(s.flags) << 8);
    q.v[13][0] = mask(s.target, 3);
    q.v[14][0] = s.arena;
    const size_t parts = std::min(s.partDamage.size(), kMaxParts);
    for (size_t i = 0; i < parts; ++i)
        q.parts.push_back(static_cast<uint32_t>(qF32(s.partDamage[i])));
    q.added.assign(s.added.begin(), s.added.begin() + static_cast<std::ptrdiff_t>(std::min(s.added.size(), kMaxAdded)));
    return q;
}

ColossusState dequantise(const ColossusStateQ& q) {
    ColossusState s;
    s.boss = static_cast<uint8_t>(q.v[0][0]);
    dqPos(q.v[1], s.pos, kPosScale, kPosBits);
    unpackQuat(q.v[2][0], kQuatBits, s.quat);
    s.motion = {static_cast<uint32_t>(q.v[3][0]), static_cast<uint16_t>(q.v[4][0])};
    s.frame = dqUnsigned(q.v[5][0], kFrameScale);
    s.speed = dqSigned(q.v[6][0], kRateScale, kRateBits);
    s.blendFrames = dqF32(q.v[7][0]);
    s.controlMode = {static_cast<uint32_t>(q.v[8][0]), static_cast<uint16_t>(q.v[9][0])};
    s.mode = {static_cast<uint32_t>(q.v[10][0]), static_cast<uint16_t>(q.v[11][0])};
    s.modeCount = static_cast<uint8_t>(q.v[12][0] & 0xFF);
    s.flags = static_cast<uint8_t>(q.v[12][0] >> 8);
    s.target = static_cast<uint8_t>(q.v[13][0]);
    s.arena = static_cast<uint32_t>(q.v[14][0]);
    for (uint32_t p : q.parts)
        s.partDamage.push_back(dqF32(p));
    s.added = q.added;
    return s;
}

// ---- Snapshot messages (protocol: Snapshots, Delta coding) ----

bool peekSnapshot(const uint8_t* p, size_t n, SnapshotHeader& h) {
    BitReader r(p, n);
    const uint8_t v = r.u8();
    const uint8_t t = r.u8();
    if (r.overflow() || v != kProtocolVersion)
        return false;
    h.type = static_cast<MsgType>(t);
    if (h.type != MsgType::PlayerSnapshot && h.type != MsgType::ColossusSnapshot)
        return false;
    h.slot = r.u8();
    h.sequence = r.u16();
    h.baseline = r.u16();
    h.time = r.u16();
    return !r.overflow();
}

void encodePlayerSnapshot(uint8_t slot, uint16_t sequence, uint16_t time, uint16_t baselineSeq,
                          const PlayerStateQ* base, const PlayerStateQ& cur, Bytes& out) {
    static const PlayerStateQ kZero{};
    const PlayerStateQ& b = base ? *base : kZero;
    BitWriter w(out);
    header(w, MsgType::PlayerSnapshot);
    w.u8(slot);
    w.u16(sequence);
    w.u16(base ? baselineSeq : kNoBaseline);
    w.u16(time);
    uint64_t changed = 0;
    for (int i = 0; i < PlayerStateQ::kFields; ++i)
        if (cur.v[i] != b.v[i])
            changed |= uint64_t{1} << i;
    w.bits(changed, PlayerStateQ::kFields);
    for (int i = 0; i < PlayerStateQ::kFields; ++i)
        if (changed & (uint64_t{1} << i))
            writeField(w, cur.v[i], kPlayerFields[i]);
}

bool decodePlayerSnapshot(const uint8_t* p, size_t n, const PlayerStateQ* base, SnapshotHeader& h, PlayerStateQ& out) {
    if (!peekSnapshot(p, n, h) || h.type != MsgType::PlayerSnapshot)
        return false;
    if ((h.baseline == kNoBaseline) != (base == nullptr))
        return false;
    BitReader r(p, n);
    r.bits(64);  // header 16, slot 8, sequence 16, baseline 16,
    r.bits(8);   // time 16
    static const PlayerStateQ kZero{};
    out = base ? *base : kZero;
    const uint64_t changed = r.bits(PlayerStateQ::kFields);
    for (int i = 0; i < PlayerStateQ::kFields; ++i)
        if (changed & (uint64_t{1} << i))
            readField(r, out.v[i], kPlayerFields[i]);
    return r.atEnd();
}

void encodeColossusSnapshot(uint8_t slot, uint16_t sequence, uint16_t time, uint16_t baselineSeq,
                            const ColossusStateQ* base, const ColossusStateQ& cur, Bytes& out) {
    static const ColossusStateQ kZero{};
    const ColossusStateQ& b = base ? *base : kZero;
    BitWriter w(out);
    header(w, MsgType::ColossusSnapshot);
    w.u8(slot);
    w.u16(sequence);
    w.u16(base ? baselineSeq : kNoBaseline);
    w.u16(time);
    constexpr int kPartsBit = ColossusStateQ::kScalars;
    uint32_t changed = 0;
    for (int i = 0; i < ColossusStateQ::kScalars; ++i)
        if (cur.v[i] != b.v[i])
            changed |= 1u << i;
    if (cur.parts != b.parts)
        changed |= 1u << kPartsBit;
    if (cur.added != b.added)
        changed |= 1u << (kPartsBit + 1);
    w.bits(changed, kPartsBit + 2);
    for (int i = 0; i < ColossusStateQ::kScalars; ++i)
        if (changed & (1u << i))
            writeField(w, cur.v[i], kColossusFields[i]);
    if (changed & (1u << kPartsBit)) {
        w.bits(cur.parts.size(), 6);
        for (uint32_t p : cur.parts)
            w.u32(p);
    }
    if (changed & (1u << (kPartsBit + 1))) {
        w.bits(cur.added.size(), 4);
        for (const ColossusState::Added& a : cur.added) {
            w.u32(a.motion.sheet);
            w.u16(a.motion.row);
            w.u8(a.count);
        }
    }
}

bool decodeColossusSnapshot(const uint8_t* p, size_t n, const ColossusStateQ* base, SnapshotHeader& h,
                            ColossusStateQ& out) {
    if (!peekSnapshot(p, n, h) || h.type != MsgType::ColossusSnapshot)
        return false;
    if ((h.baseline == kNoBaseline) != (base == nullptr))
        return false;
    BitReader r(p, n);
    r.bits(64);  // header 16, slot 8, sequence 16, baseline 16,
    r.bits(8);   // time 16
    static const ColossusStateQ kZero{};
    out = base ? *base : kZero;
    constexpr int kPartsBit = ColossusStateQ::kScalars;
    const uint32_t changed = static_cast<uint32_t>(r.bits(kPartsBit + 2));
    for (int i = 0; i < ColossusStateQ::kScalars; ++i)
        if (changed & (1u << i))
            readField(r, out.v[i], kColossusFields[i]);
    if (changed & (1u << kPartsBit)) {
        out.parts.assign(static_cast<size_t>(r.bits(6)), 0);
        for (uint32_t& v : out.parts)
            v = r.u32();
    }
    if (changed & (1u << (kPartsBit + 1))) {
        out.added.assign(static_cast<size_t>(r.bits(4)), {});
        for (ColossusState::Added& a : out.added) {
            a.motion.sheet = r.u32();
            a.motion.row = r.u16();
            a.count = r.u8();
        }
    }
    return r.atEnd();
}

}  // namespace net
}  // namespace kernel
