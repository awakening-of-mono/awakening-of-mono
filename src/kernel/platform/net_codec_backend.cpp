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
    w.u32(m.target.packed());
    w.u8(m.part);
    w.u8(m.damageKind);
    w.f32(m.powerRatio);
    w.f32(m.gripRatio);
    w.f32(m.accessoryRatio);
    f32x3(w, m.point);
}
bool readBody(BitReader& r, HitMsg& m) {
    m.attacker = r.u8();
    m.target = StableId::unpack(r.u32());
    m.part = r.u8();
    m.damageKind = r.u8();
    m.powerRatio = r.f32();
    m.gripRatio = r.f32();
    m.accessoryRatio = r.f32();
    f32x3(r, m.point);
    return true;
}
void writeBody(BitWriter& w, const PickupRequestMsg& m) {
    w.u8(m.slot);
    w.u8(m.kind);
    w.u16(m.group);
    w.u8(m.index);
}
bool readBody(BitReader& r, PickupRequestMsg& m) {
    m.slot = r.u8();
    m.kind = r.u8();
    m.group = r.u16();
    m.index = r.u8();
    return true;
}
void writeBody(BitWriter& w, const PickupGrantMsg& m) {
    w.u8(m.slot);
    w.u8(m.kind);
    w.u16(m.group);
    w.u8(m.index);
    w.u8(m.granted);
}
bool readBody(BitReader& r, PickupGrantMsg& m) {
    m.slot = r.u8();
    m.kind = r.u8();
    m.group = r.u16();
    m.index = r.u8();
    m.granted = r.u8();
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
void writeBody(BitWriter& w, const FightStartMsg& m) {
    w.u8(m.starter);
    w.u8(m.colossus);
}
bool readBody(BitReader& r, FightStartMsg& m) {
    m.starter = r.u8();
    m.colossus = r.u8();
    return true;
}
void writeBody(BitWriter& w, const CutsceneStartMsg& m) {
    w.u8(m.starter);
    w.u16(m.demo);
}
bool readBody(BitReader& r, CutsceneStartMsg& m) {
    m.starter = r.u8();
    m.demo = r.u16();
    return true;
}
void writeBody(BitWriter& w, const CutsceneEndMsg& m) {
    w.u16(m.demo);
    f32x3(w, m.place);
    w.f32(m.yaw);
}
bool readBody(BitReader& r, CutsceneEndMsg& m) {
    m.demo = r.u16();
    f32x3(r, m.place);
    m.yaw = r.f32();
    return true;
}
void writeBody(BitWriter& w, const SaveMsg& m) {
    w.u8(m.slot);
    w.u16(m.savePoint);
}
bool readBody(BitReader& r, SaveMsg& m) {
    m.slot = r.u8();
    m.savePoint = r.u16();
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

void encode(const PickupRequestMsg& m, Bytes& out) {
    encodeMsg(MsgType::PickupRequest, m, out);
}
bool decode(const uint8_t* p, size_t n, PickupRequestMsg& m) {
    return decodeMsg(MsgType::PickupRequest, p, n, m);
}

void encode(const PickupGrantMsg& m, Bytes& out) {
    encodeMsg(MsgType::PickupGrant, m, out);
}
bool decode(const uint8_t* p, size_t n, PickupGrantMsg& m) {
    return decodeMsg(MsgType::PickupGrant, p, n, m);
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

void encode(const FightStartMsg& m, Bytes& out) {
    encodeMsg(MsgType::FightStart, m, out);
}
bool decode(const uint8_t* p, size_t n, FightStartMsg& m) {
    return decodeMsg(MsgType::FightStart, p, n, m);
}

void encode(const CutsceneStartMsg& m, Bytes& out) {
    encodeMsg(MsgType::CutsceneStart, m, out);
}
bool decode(const uint8_t* p, size_t n, CutsceneStartMsg& m) {
    return decodeMsg(MsgType::CutsceneStart, p, n, m);
}

void encode(const CutsceneEndMsg& m, Bytes& out) {
    encodeMsg(MsgType::CutsceneEnd, m, out);
}
bool decode(const uint8_t* p, size_t n, CutsceneEndMsg& m) {
    return decodeMsg(MsgType::CutsceneEnd, p, n, m);
}

void encode(const SaveMsg& m, Bytes& out) {
    encodeMsg(MsgType::Save, m, out);
}
bool decode(const uint8_t* p, size_t n, SaveMsg& m) {
    return decodeMsg(MsgType::Save, p, n, m);
}

// ---- Quantisation (protocol: Quantised fields) ----

namespace {

constexpr int kPosBits = 24;
constexpr float kPosScale = 256.0f;
constexpr int kOffsetBits = 20;
constexpr float kOffsetScale = 1024.0f;
constexpr int kFrameBits = 20;
constexpr float kFrameScale = 64.0f;
constexpr int kRateBits = 16;
constexpr float kRateScale = 1024.0f;
constexpr int kQuatBits = 15;
constexpr int kBoneBits = 10;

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
    {3, kPosBits},  {1, 2 + 3 * kQuatBits},
    {1, 16},        {1, kFrameBits},
    {1, kRateBits}, {1, 6},
    {1, 32},        {1, 32},
    {1, 32},        {1, 32},
    {1, 4},         {1, 8},
    {1, 2},         {1, 32},
    {1, 8},         {3, kOffsetBits},
    {1, 3},         {1, 3},
    {1, 3},         {1, 32},
    {1, 32},        {1, 16},
};

constexpr FieldSpec kWorldFields[WorldStateQ::kScalars] = {
    {1, 4},  {1, 8},          {1, 8},  {1, 8},  {1, 8}, {1, 32}, {3, kPosBits}, {1, 2 + 3 * kQuatBits},
    {1, 16}, {1, kFrameBits}, {1, 32}, {1, 32},
};

constexpr FieldSpec kHorseFields[8] = {
    {1, 32}, {1, kPosBits}, {1, kPosBits}, {1, kPosBits}, {1, 2 + 3 * kQuatBits}, {1, 16}, {1, kFrameBits}, {1, 3},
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
    q.v[11][0] = s.heldItem;
    q.v[12][0] = mask(s.gripFlags, 2);
    q.v[13][0] = s.attached.packed();
    q.v[14][0] = s.attachedNode;
    qPos(q.v[15], s.attachedOffset, kOffsetScale, kOffsetBits);
    q.v[16][0] = mask(s.attachState, 3);
    q.v[17][0] = mask(s.ridingSlot, 3);
    q.v[18][0] = mask(s.down, 3);
    q.v[19][0] = qF32(s.bleed);
    q.v[20][0] = qF32(s.reviveHold);
    q.v[21][0] = s.flags;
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
    s.heldItem = static_cast<uint8_t>(q.v[11][0]);
    s.gripFlags = static_cast<uint8_t>(q.v[12][0]);
    s.attached = StableId::unpack(static_cast<uint32_t>(q.v[13][0]));
    s.attachedNode = static_cast<uint8_t>(q.v[14][0]);
    dqPos(q.v[15], s.attachedOffset, kOffsetScale, kOffsetBits);
    s.attachState = static_cast<uint8_t>(q.v[16][0]);
    s.ridingSlot = static_cast<uint8_t>(q.v[17][0]);
    s.down = static_cast<uint8_t>(q.v[18][0]);
    s.bleed = dqF32(q.v[19][0]);
    s.reviveHold = dqF32(q.v[20][0]);
    s.flags = static_cast<uint16_t>(q.v[21][0]);
    return s;
}

WorldStateQ quantise(const WorldState& s) {
    WorldStateQ q;
    q.v[0][0] = mask(s.flowState, 4);
    q.v[1][0] = s.gameMode;
    q.v[2][0] = s.flags;
    q.v[3][0] = s.segmentVariation;
    q.v[4][0] = s.activeColossus;
    q.v[5][0] = s.colossus.packed();
    qPos(q.v[6], s.colossusPos, kPosScale, kPosBits);
    q.v[7][0] = packQuat(s.colossusQuat, kQuatBits);
    q.v[8][0] = s.colossusMotion;
    q.v[9][0] = qUnsigned(s.colossusFrame, kFrameScale, kFrameBits);
    q.v[10][0] = qF32(s.colossusLife);
    q.v[11][0] = qF32(s.colossusMaxLife);
    const size_t parts = std::min(s.partDamage.size(), kMaxParts);
    for (size_t i = 0; i < parts; ++i)
        q.parts.push_back(static_cast<uint32_t>(qF32(s.partDamage[i])));
    const size_t bones = std::min(s.bones.size(), kMaxBones);
    for (size_t i = 0; i < bones; ++i)
        q.bones.push_back(static_cast<uint32_t>(packQuat(s.bones[i].data(), kBoneBits)));
    const size_t horses = std::min(s.horses.size(), kMaxHorses);
    for (size_t i = 0; i < horses; ++i) {
        const HorseState& h = s.horses[i];
        HorseQ hq;
        hq.v[0] = h.id.packed();
        for (int k = 0; k < 3; ++k)
            hq.v[1 + k] = qSigned(h.pos[k], kPosScale, kPosBits);
        hq.v[4] = packQuat(h.quat, kQuatBits);
        hq.v[5] = h.motion;
        hq.v[6] = qUnsigned(h.frame, kFrameScale, kFrameBits);
        hq.v[7] = mask(h.rider, 3);
        q.horses.push_back(hq);
    }
    return q;
}

WorldState dequantise(const WorldStateQ& q) {
    WorldState s;
    s.flowState = static_cast<uint8_t>(q.v[0][0]);
    s.gameMode = static_cast<uint8_t>(q.v[1][0]);
    s.flags = static_cast<uint8_t>(q.v[2][0]);
    s.segmentVariation = static_cast<uint8_t>(q.v[3][0]);
    s.activeColossus = static_cast<uint8_t>(q.v[4][0]);
    s.colossus = StableId::unpack(static_cast<uint32_t>(q.v[5][0]));
    dqPos(q.v[6], s.colossusPos, kPosScale, kPosBits);
    unpackQuat(q.v[7][0], kQuatBits, s.colossusQuat);
    s.colossusMotion = static_cast<MotionId>(q.v[8][0]);
    s.colossusFrame = dqUnsigned(q.v[9][0], kFrameScale);
    s.colossusLife = dqF32(q.v[10][0]);
    s.colossusMaxLife = dqF32(q.v[11][0]);
    for (uint32_t p : q.parts)
        s.partDamage.push_back(dqF32(p));
    for (uint32_t b : q.bones) {
        std::array<float, 4> quat;
        unpackQuat(b, kBoneBits, quat.data());
        s.bones.push_back(quat);
    }
    for (const HorseQ& hq : q.horses) {
        HorseState h;
        h.id = StableId::unpack(static_cast<uint32_t>(hq.v[0]));
        for (int k = 0; k < 3; ++k)
            h.pos[k] = dqSigned(hq.v[1 + k], kPosScale, kPosBits);
        unpackQuat(hq.v[4], kQuatBits, h.quat);
        h.motion = static_cast<MotionId>(hq.v[5]);
        h.frame = dqUnsigned(hq.v[6], kFrameScale);
        h.rider = static_cast<uint8_t>(hq.v[7]);
        s.horses.push_back(h);
    }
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
    if (h.type == MsgType::PlayerSnapshot)
        h.slot = r.u8();
    else if (h.type == MsgType::WorldSnapshot)
        h.slot = kNoSlot;
    else
        return false;
    h.sequence = r.u16();
    h.baseline = r.u16();
    return !r.overflow();
}

void encodePlayerSnapshot(uint8_t slot, uint16_t sequence, uint16_t baselineSeq, const PlayerStateQ* base,
                          const PlayerStateQ& cur, Bytes& out) {
    static const PlayerStateQ kZero{};
    const PlayerStateQ& b = base ? *base : kZero;
    BitWriter w(out);
    header(w, MsgType::PlayerSnapshot);
    w.u8(slot);
    w.u16(sequence);
    w.u16(base ? baselineSeq : kNoBaseline);
    uint32_t changed = 0;
    for (int i = 0; i < PlayerStateQ::kFields; ++i)
        if (cur.v[i] != b.v[i])
            changed |= 1u << i;
    w.bits(changed, PlayerStateQ::kFields);
    for (int i = 0; i < PlayerStateQ::kFields; ++i)
        if (changed & (1u << i))
            writeField(w, cur.v[i], kPlayerFields[i]);
}

bool decodePlayerSnapshot(const uint8_t* p, size_t n, const PlayerStateQ* base, SnapshotHeader& h, PlayerStateQ& out) {
    if (!peekSnapshot(p, n, h) || h.type != MsgType::PlayerSnapshot)
        return false;
    if ((h.baseline == kNoBaseline) != (base == nullptr))
        return false;
    BitReader r(p, n);
    r.bits(56);  // header 16, slot 8, sequence 16, baseline 16
    static const PlayerStateQ kZero{};
    out = base ? *base : kZero;
    const uint32_t changed = static_cast<uint32_t>(r.bits(PlayerStateQ::kFields));
    for (int i = 0; i < PlayerStateQ::kFields; ++i)
        if (changed & (1u << i))
            readField(r, out.v[i], kPlayerFields[i]);
    return r.atEnd();
}

void encodeWorldSnapshot(uint16_t sequence, uint16_t baselineSeq, const WorldStateQ* base, const WorldStateQ& cur,
                         Bytes& out) {
    static const WorldStateQ kZero{};
    const WorldStateQ& b = base ? *base : kZero;
    BitWriter w(out);
    header(w, MsgType::WorldSnapshot);
    w.u16(sequence);
    w.u16(base ? baselineSeq : kNoBaseline);

    const size_t nParts = std::min(cur.parts.size(), kMaxParts);
    const size_t nBones = std::min(cur.bones.size(), kMaxBones);
    const size_t nHorses = std::min(cur.horses.size(), kMaxHorses);
    uint32_t changed = 0;
    for (int i = 0; i < WorldStateQ::kScalars; ++i)
        if (cur.v[i] != b.v[i])
            changed |= 1u << i;
    if (nParts != b.parts.size())
        changed |= 1u << 12;
    if (nParts != b.parts.size() || !std::equal(cur.parts.begin(), cur.parts.begin() + nParts, b.parts.begin()))
        changed |= 1u << 13;
    if (nBones != b.bones.size())
        changed |= 1u << 14;
    bool boneDiff = nBones != b.bones.size();
    for (size_t i = 0; i < nBones && !boneDiff; ++i)
        boneDiff = cur.bones[i] != b.bones[i];
    if (boneDiff)
        changed |= 1u << 15;
    if (nHorses != b.horses.size())
        changed |= 1u << 16;
    if (nHorses != b.horses.size() || !std::equal(cur.horses.begin(), cur.horses.begin() + nHorses, b.horses.begin()))
        changed |= 1u << 17;

    w.bits(changed, 18);
    for (int i = 0; i < WorldStateQ::kScalars; ++i)
        if (changed & (1u << i))
            writeField(w, cur.v[i], kWorldFields[i]);
    if (changed & (1u << 12))
        w.bits(nParts, 4);
    if (changed & (1u << 13))
        for (size_t i = 0; i < nParts; ++i)
            w.u32(cur.parts[i]);
    if (changed & (1u << 14))
        w.bits(nBones, 8);
    if (changed & (1u << 15)) {
        for (size_t i = 0; i < nBones; ++i)
            w.bits(i >= b.bones.size() || cur.bones[i] != b.bones[i], 1);
        for (size_t i = 0; i < nBones; ++i)
            if (i >= b.bones.size() || cur.bones[i] != b.bones[i])
                w.u32(cur.bones[i]);
    }
    if (changed & (1u << 16))
        w.bits(nHorses, 3);
    if (changed & (1u << 17))
        for (size_t i = 0; i < nHorses; ++i)
            for (int k = 0; k < 8; ++k)
                w.bits(cur.horses[i].v[k], kHorseFields[k].bits);
}

bool decodeWorldSnapshot(const uint8_t* p, size_t n, const WorldStateQ* base, SnapshotHeader& h, WorldStateQ& out) {
    if (!peekSnapshot(p, n, h) || h.type != MsgType::WorldSnapshot)
        return false;
    if ((h.baseline == kNoBaseline) != (base == nullptr))
        return false;
    BitReader r(p, n);
    r.bits(48);  // header 16, sequence 16, baseline 16
    static const WorldStateQ kZero{};
    const WorldStateQ& b = base ? *base : kZero;
    out = b;
    const uint32_t changed = static_cast<uint32_t>(r.bits(18));
    for (int i = 0; i < WorldStateQ::kScalars; ++i)
        if (changed & (1u << i))
            readField(r, out.v[i], kWorldFields[i]);
    size_t nParts = b.parts.size();
    if (changed & (1u << 12))
        nParts = static_cast<size_t>(r.bits(4));
    if (nParts > kMaxParts)
        return false;
    if (changed & (1u << 13)) {
        out.parts.assign(nParts, 0);
        for (size_t i = 0; i < nParts; ++i)
            out.parts[i] = r.u32();
    } else if (nParts != b.parts.size()) {
        return false;
    }
    size_t nBones = b.bones.size();
    if (changed & (1u << 14))
        nBones = static_cast<size_t>(r.bits(8));
    if (nBones > kMaxBones)
        return false;
    if (changed & (1u << 15)) {
        std::vector<uint8_t> bit(nBones);
        for (size_t i = 0; i < nBones; ++i)
            bit[i] = static_cast<uint8_t>(r.bits(1));
        out.bones.resize(nBones);
        for (size_t i = 0; i < nBones; ++i) {
            if (bit[i])
                out.bones[i] = r.u32();
            else if (i < b.bones.size())
                out.bones[i] = b.bones[i];
            else
                return false;
        }
    } else if (nBones != b.bones.size()) {
        return false;
    }
    size_t nHorses = b.horses.size();
    if (changed & (1u << 16))
        nHorses = static_cast<size_t>(r.bits(3));
    if (nHorses > kMaxHorses)
        return false;
    if (changed & (1u << 17)) {
        out.horses.assign(nHorses, HorseQ{});
        for (size_t i = 0; i < nHorses; ++i)
            for (int k = 0; k < 8; ++k)
                out.horses[i].v[k] = r.bits(kHorseFields[k].bits);
    } else if (nHorses != b.horses.size()) {
        return false;
    }
    return r.atEnd();
}

}  // namespace net
}  // namespace kernel
