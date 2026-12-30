// PC upgrade (player_character != wander): the cutscene motions key the sword on the right hand and the sheath on
// the hips (OptBone_sword, OptBone_swordcase), each against Wander's own joints, so that on him the blade runs down
// the sheath. A converted character turns the same rotations about her own joints and her hands land beside it.
// While the blade is in the sheath or the left hand holds it, the arm is bent so the hand stands to her sheath as his
// stands to his; a sword no hand holds is moved alone. A sheath that hangs free at the belt is laid on the outside of
// her skirt, which is wider than his. Runs in ExecCharaGeometry after GetMotionMatrix, in cutscene
// motions only.
#include <string>
#include <vector>
#include "../../kernel/io/character_convert_backend.h"

namespace aom_reach {

using aom_skirt::add;
using aom_skirt::dot;
using aom_skirt::len;
using aom_skirt::mat_at;
using aom_skirt::mul;
using aom_skirt::row3;
using aom_skirt::sub;
using aom_skirt::unit;
using aom_skirt::V3;

constexpr int kBones = 29, kHips = 0, kSword = 0, kSheath = 1;
constexpr float kBladeLength = 0.58f, kSheathLength = 0.52f;  // sword.nmo and swordcase.nmo, both along -z
// A prop the ending's cuts key on one of the player's bones: its name and how far it runs along its local z.
struct PropMesh {
    const char* name;
    float back, front;
};
constexpr PropMesh kProps[] = {{"guard_A_sword", -0.95f, 0.19f}, {"arrow", -0.80f, 0.03f}};
struct Arm {
    int upper, fore, hand, fingers;  // the four finger bones follow `fingers`
};
constexpr Arm kRight{22, 23, 24, 25}, kLeft{14, 15, 16, 17};

// The disc's own player skeleton, read once.
struct WanderRig {
    int parent[kBones] = {};
    V3 offset[kBones] = {};
    std::vector<V3> option;
    bool ok = false;
};
inline const WanderRig& wander_rig() {
    static const WanderRig s_rig = [] {
        WanderRig r;
        ::kernel::character::PlayerJoints j;
        const std::string why = ::kernel::character::readPlayerJoints(
            [](uint64_t off, void* dst, size_t n) { return ::kernel::nicoDisc().read(off, dst, n); }, j);
        if (!why.empty() || j.bones.size() != kBones || j.options.size() <= kSheath) {
            SDL_Log("[cutscene-reach] the disc's player skeleton: %s", why.empty() ? "unexpected size" : why.c_str());
            return r;
        }
        for (int i = 0; i < kBones; ++i) {
            const auto& b = j.bones[static_cast<std::size_t>(i)];
            if (b.parent >= i)
                return r;
            r.parent[i] = b.parent;
            r.offset[i] = {b.offset[0], b.offset[1], b.offset[2]};
        }
        for (const auto& o : j.options)
            r.option.push_back({o.offset[0], o.offset[1], o.offset[2]});
        r.ok = true;
        return r;
    }();
    return s_rig;
}

// v in the frame whose axes are m's rows.
inline V3 by_rows(const V3& v, const float* m) {
    return {v[0] * m[0] + v[1] * m[4] + v[2] * m[8], v[0] * m[1] + v[1] * m[5] + v[2] * m[9],
            v[0] * m[2] + v[1] * m[6] + v[2] * m[10]};
}
// The way local -z points under quaternion q, in the game's own convention.
inline V3 minus_z(const float* q) {
    ::vu0::vec4f r0, r1, r2;
    ::vu0::quat_matrix_rows(::vu0::load(q), r0, r1, r2);
    return {-r2.x, -r2.y, -r2.z};
}
inline float seg_dist(const V3& p, const V3& a, const V3& b) {
    const V3 d = sub(b, a);
    const float l2 = dot(d, d);
    float t = l2 > 1e-9f ? dot(sub(p, a), d) / l2 : 0.0f;
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return len(sub(p, add(a, mul(d, t))));
}
// 1 up to `full`, 0 from `none` on.
inline float near_weight(float d, float full, float none) {
    float t = (none - d) / (none - full);
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t * t * (3.0f - 2.0f * t);
}

inline float* bone(uint32_t world, int b) {
    return ::kernel::ps2mem::ps2ptr<float>(world + static_cast<uint32_t>(b) * 0x40u);
}
inline void place(float* m, const V3& p) {
    m[12] = p[0];
    m[13] = p[1];
    m[14] = p[2];
}
// Turns m's axes by the rotation taking `from` onto `to`.
inline void swing(float* m, const V3& from, const V3& to) {
    float r[9];
    aom_skirt::swing_rows(unit(from), unit(to), r);
    for (int k = 0; k < 3; ++k) {
        const V3 v{m[k * 4], m[k * 4 + 1], m[k * 4 + 2]};
        for (int c = 0; c < 3; ++c)
            m[k * 4 + c] = v[0] * r[c] + v[1] * r[3 + c] + v[2] * r[6 + c];
    }
}

// Two-bone reach: the hand moves by `d` and keeps its turn, the elbow stays on its side.
inline void reach(uint32_t world, const Arm& arm, const V3& d) {
    const V3 s = row3(mat_at(world, arm.upper)), e = row3(mat_at(world, arm.fore)), h = row3(mat_at(world, arm.hand));
    const float a = len(sub(e, s)), b = len(sub(h, e));
    V3 t = add(h, d);
    const float most = (a + b) * 0.9995f;
    if (len(sub(t, s)) > most)
        t = add(s, mul(unit(sub(t, s)), most));
    const float l = len(sub(t, s));
    const V3 u = unit(sub(t, s));
    V3 side = sub(sub(e, s), mul(u, dot(sub(e, s), u)));
    if (l < 1e-4f || len(side) < 1e-5f)
        return;
    side = unit(side);
    const float x = (a * a - b * b + l * l) / (2.0f * l);
    const float y2 = a * a - x * x;
    const V3 e2 = add(s, add(mul(u, x), mul(side, y2 > 0.0f ? std::sqrt(y2) : 0.0f)));
    swing(bone(world, arm.upper), sub(e, s), sub(e2, s));
    swing(bone(world, arm.fore), sub(h, e), sub(t, e2));
    place(bone(world, arm.fore), e2);
    place(bone(world, arm.hand), t);
    for (int f = 0; f < 4; ++f) {
        float* const m = bone(world, arm.fingers + f);
        place(m, add(row3(m), sub(t, h)));
    }
}

// The prop stuck in a character's bone, in that bone's frame; `age` counts the character's moving steps since it was placed.
struct Stuck {
    int bone = 0, age = 1 << 20;
    V3 a{}, b{};
};
inline std::map<const uint8_t*, Stuck>& stuck() {
    static std::map<const uint8_t*, Stuck> s;
    return s;
}
inline V3 into_bone(const V3& p, const float* m) {
    const V3 d = sub(p, row3(m));
    return {dot(d, V3{m[0], m[1], m[2]}), dot(d, V3{m[4], m[5], m[6]}), dot(d, V3{m[8], m[9], m[10]})};
}

// The option nodes rewritten here: a frame that does not sample the motion again finds the last result in them.
struct OptionNode {
    V3 pos{};
    std::array<float, 4> quat{};
    bool operator==(const OptionNode& o) const { return pos == o.pos && quat == o.quat; }
};
struct Rewritten {
    OptionNode from[2], to[2];
    float free = 0.0f;    // the sheath hangs at the belt, in no hand
    float inside = 0.0f;  // the blade is in it
};
inline std::map<const uint8_t*, Rewritten>& rewritten() {
    static std::map<const uint8_t*, Rewritten> s;
    return s;
}
inline OptionNode read_option(const ::manager::CharacterClass* ccObj, int k) {
    const uint32_t at = static_cast<uint32_t>(k) * 16u;
    const float* const p =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(ccObj->optionNodeLocalPositions) + at);
    const float* const q =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(ccObj->optionNodeLocalQuaternions) + at);
    return {{p[0], p[1], p[2]}, {q[0], q[1], q[2], q[3]}};
}
inline void write_option(const ::manager::CharacterClass* ccObj, int k, const OptionNode& n) {
    const uint32_t at = static_cast<uint32_t>(k) * 16u;
    float* const p = ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(ccObj->optionNodeLocalPositions) + at);
    float* const q = ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(ccObj->optionNodeLocalQuaternions) + at);
    std::copy(n.pos.begin(), n.pos.end(), p);
    std::copy(n.quat.begin(), n.quat.end(), q);
}

inline void step(uint8_t* cc) {
    const ::manager::CharacterClass* const ccObj = reinterpret_cast<const ::manager::CharacterClass*>(cc);
    if (ccObj->layout.nbNodes <= kBones)
        return;
    const WanderRig& rig = wander_rig();  // read at the first load, not at the first cut
    if (!rig.ok || ccObj->demoMotionMode != 1)
        return;
    const uint32_t world = ccObj->layout.nodeMatrices2.addr, skel = static_cast<uint32_t>(ccObj->skeleton);
    const uint32_t posArr = static_cast<uint32_t>(ccObj->optionNodeLocalPositions);
    const uint32_t quatArr = static_cast<uint32_t>(ccObj->optionNodeLocalQuaternions);
    if (world < 0x10000u || skel < 0x10000u || posArr < 0x10000u || quatArr < 0x10000u)
        return;
    const ::manager::SkeletonRec* const rec = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(skel);
    if (rec->ikCount != static_cast<int32_t>(rig.option.size()))
        return;
    const ::manager::SkeletonNode* const nodes = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonNode>(rec->nodes);
    for (int i = 1; i < kBones; ++i)
        if (nodes[i].parent != rig.parent[i])
            return;  // not the player's skeleton
    const float scale = ccObj->layout.scale[0];
    V3 his[kBones];
    for (int i = 0; i < kBones; ++i) {
        const int up = rig.parent[i];  // the hips and the belly are both roots
        his[i] = up < 0 ? row3(mat_at(world, i)) : add(his[up], by_rows(mul(rig.offset[i], scale), mat_at(world, up)));
    }

    const auto had = rewritten().find(cc);
    Rewritten now;
    for (const int k : {kSword, kSheath}) {
        now.from[k] = read_option(ccObj, k);
        if (had != rewritten().end() && had->second.to[k] == now.from[k])
            now.from[k] = had->second.from[k];
        write_option(ccObj, k, now.from[k]);
        now.to[k] = now.from[k];
    }
    const V3 sword = now.from[kSword].pos, sheath = now.from[kSheath].pos;
    // a node no track moves stands at her skeleton's place for it: his is his skeleton's
    const auto hisOption = [&](int k, const V3& p) {
        const float* const own =
            ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonOptionNode>(rec->ikNodes)[k].localOffset;
        return p[0] == own[0] && p[1] == own[1] && p[2] == own[2] ? rig.option[static_cast<std::size_t>(k)] : p;
    };
    const auto axis = [&](int k, int on) {
        return by_rows(minus_z(::kernel::ps2mem::ps2ptr<const float>(quatArr + static_cast<uint32_t>(k) * 16u)),
                       mat_at(world, on));
    };
    const float* const hips = mat_at(world, kHips);
    const V3 herSheath = add(row3(hips), by_rows(mul(sheath, scale), hips));
    const V3 hisSheath = add(his[kHips], by_rows(mul(hisOption(kSheath, sheath), scale), hips));
    const V3 sheathAxis = axis(kSheath, kHips), swordAxis = axis(kSword, kRight.hand);
    const V3 hisSheathEnd = add(hisSheath, mul(sheathAxis, kSheathLength * scale));
    const V3 hisSword =
        add(his[kRight.hand], by_rows(mul(hisOption(kSword, sword), scale), mat_at(world, kRight.hand)));
    const V3 hisTip = add(hisSword, mul(swordAxis, kBladeLength * scale));
    const auto miss = [&](const Arm& arm) {
        return sub(sub(herSheath, row3(mat_at(world, arm.hand))), sub(hisSheath, his[arm.hand]));
    };

    // the sheath off the belt's place is in the left hand
    const float held = 1.0f - near_weight(len(sub(sheath, rig.option[kSheath])), 0.02f, 0.05f);
    const float touch = near_weight(seg_dist(his[kLeft.hand], hisSheath, hisSheathEnd), 0.065f * scale, 0.10f * scale);
    const float left = held * touch;
    const V3 dl = mul(miss(kLeft), left);

    // the blade in the sheath or going in: its tip in it and along it, or its hilt at the mouth
    const float tip = near_weight(seg_dist(hisTip, hisSheath, hisSheathEnd), 0.08f * scale, 0.30f * scale) *
                      near_weight(1.0f - dot(sheathAxis, swordAxis), 0.1f, 0.35f);
    const float hilt = near_weight(len(sub(hisSword, hisSheath)), 0.10f * scale, 0.20f * scale);
    now.inside = tip > hilt ? tip : hilt;
    const V3 dr = mul(miss(kRight), now.inside);

    // a hand on a prop stuck in the body keeps his hold of it
    const V3 start = row3(mat_at(world, kRight.hand));
    if (const auto it = stuck().find(cc); it != stuck().end() && it->second.age <= 1) {
        Stuck& k = it->second;
        k.age += ccObj->preprocessDeltaTime > 0.0f ? 1 : 0;
        const float* const m = mat_at(world, k.bone);
        const V3 a = add(his[k.bone], by_rows(k.a, m)), b = add(his[k.bone], by_rows(k.b, m));
        for (const Arm* arm : {&kRight, &kLeft}) {
            const float w = near_weight(seg_dist(his[arm->hand], a, b), 0.09f * scale, 0.16f * scale);
            const V3 d = sub(sub(row3(m), row3(mat_at(world, arm->hand))), sub(his[k.bone], his[arm->hand]));
            if (w > 0.0f)
                reach(world, *arm, mul(d, w));
        }
    }
    // the hand goes with the sword while it is on the grip; a sword left in the sheath moves alone
    const float grip = near_weight(len(sword), 0.07f, 0.14f);
    const V3 onProp = sub(row3(mat_at(world, kRight.hand)), start);
    if (grip > 0.0f && len(dr) > 0.0f)
        reach(world, kRight, mul(dr, grip));
    if (left > 0.0f)
        reach(world, kLeft, dl);
    const V3 rest = sub(add(dr, mul(onProp, grip)), sub(row3(mat_at(world, kRight.hand)), start));
    V3 to = sword;
    if (len(rest) > 1e-5f) {
        const float* const m = mat_at(world, kRight.hand);
        const V3 local{dot(rest, V3{m[0], m[1], m[2]}), dot(rest, V3{m[4], m[5], m[6]}),
                       dot(rest, V3{m[8], m[9], m[10]})};
        to = add(sword, mul(local, 1.0f / scale));
    }
    now.to[kSword].pos = to;
    write_option(ccObj, kSword, now.to[kSword]);
    now.free = (1.0f - held) * (1.0f - now.inside * (touch > grip ? touch : grip));
    rewritten()[cc] = now;
}

// After the skirt is posed: the free sheath, and a sword in it, pushed out through the cloth of its side.
inline void sheath_on_skirt(uint8_t* cc, const aom_skirt::State& skirt) {
    const ::manager::CharacterClass* const ccObj = reinterpret_cast<const ::manager::CharacterClass*>(cc);
    const auto it = rewritten().find(cc);
    if (ccObj->demoMotionMode != 1 || it == rewritten().end() || it->second.free <= 0.0f || skirt.chains < 6)
        return;
    constexpr int kSides[2] = {4, 5};  // S_R, S_L
    constexpr float kClear = 0.03f;    // the sheath's half thickness and the cloth
    const uint32_t world = ccObj->layout.nodeMatrices2.addr;
    const float scale = ccObj->layout.scale[0];
    OptionNode& node = it->second.to[kSheath];
    const float* const hips = mat_at(world, kHips);
    const V3 mouth = add(row3(hips), by_rows(mul(node.pos, scale), hips));
    const V3 axis = unit(by_rows(minus_z(node.quat.data()), hips));

    V3 strand[2][aom_skirt::kNodes];
    for (int s = 0; s < 2; ++s) {
        for (int l = 0; l < aom_skirt::kLinks; ++l)
            strand[s][l] = row3(mat_at(world, skirt.chain[kSides[s]].bone[l]));
        strand[s][4] = add(strand[s][3], sub(strand[s][3], strand[s][2]));
    }
    const int side = len(sub(mouth, strand[0][0])) < len(sub(mouth, strand[1][0])) ? 0 : 1;
    const V3* const x = strand[side];
    const V3 down = unit(sub(x[4], x[0]));
    V3 out = sub(add(x[1], x[2]), add(strand[1 - side][1], strand[1 - side][2]));
    out = unit(sub(out, mul(down, dot(out, down))));
    // lying down the skirt goes with the legs (lie_down), and the sheath stays where the motion has it
    const float w = it->second.free * near_weight(1.0f - hips[9], 0.2f, 0.55f);
    if (w <= 0.0f)
        return;

    // how far each point of the sheath must move out to clear the strand beside it
    const auto need = [&](float t) {
        const V3 p = add(mouth, mul(axis, t * kSheathLength * scale));
        const float h = dot(sub(p, x[0]), down);
        int j = 0;
        while (j < aom_skirt::kLinks - 1 && dot(sub(x[j + 1], x[0]), down) < h)
            ++j;
        const V3 seg = sub(x[j + 1], x[j]);
        const float along = dot(seg, down);
        const float u = along > 1e-4f ? (h - dot(sub(x[j], x[0]), down)) / along : 0.0f;
        const V3 q = add(x[j], mul(seg, j == 0 && u < 0.0f ? 0.0f : u));
        return kClear - dot(sub(p, q), out);
    };
    float top = need(0.0f), end = need(1.0f), more = 0.0f;
    top = top > 0.0f ? top : 0.0f;
    end = end > 0.0f ? end : 0.0f;
    for (const float t : {0.25f, 0.5f, 0.75f}) {
        const float d = need(t) - (top + (end - top) * t);
        more = d > more ? d : more;
    }
    const V3 mouth2 = add(mouth, mul(out, w * (top + more)));
    const V3 end2 = add(add(mouth, mul(axis, kSheathLength * scale)), mul(out, w * (end + more)));
    const V3 axis2 = unit(sub(end2, mouth2));

    float turn[9];
    aom_skirt::swing_rows(axis, axis2, turn);
    const auto carry = [&](int k, int on) {
        OptionNode& n = it->second.to[k];
        const float* const m = mat_at(world, on);
        const V3 v = sub(add(row3(m), by_rows(mul(n.pos, scale), m)), mouth);
        const V3 turned{v[0] * turn[0] + v[1] * turn[3] + v[2] * turn[6],
                        v[0] * turn[1] + v[1] * turn[4] + v[2] * turn[7],
                        v[0] * turn[2] + v[1] * turn[5] + v[2] * turn[8]};
        n.pos = mul(into_bone(add(mouth2, turned), m), 1.0f / scale);
        const V3 at = row3(m), a = unit(into_bone(add(at, axis), m)), b = unit(into_bone(add(at, axis2), m));
        const float c = 1.0f + dot(a, b);
        const V3 r{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
        const float l = std::sqrt(dot(r, r) + c * c);
        // the game's rows turn by the conjugate, so the swing goes on the right, conjugated
        const ::vu0::vec4f q =
            ::vu0::quat_mul(::vu0::load(n.quat.data()), ::vu0::vec4f{-r[0] / l, -r[1] / l, -r[2] / l, c / l});
        n.quat = {q.x, q.y, q.z, q.w};
        write_option(ccObj, k, n);
    };
    if (it->second.inside > 0.5f)
        carry(kSword, kRight.hand);
    carry(kSheath, kHips);
}

// updateObjectGeo has placed `child` on bone `node` of character `parent`, or on an object that hangs there.
inline void prop_placed(int32_t child, int32_t parent, int32_t node, const float* pos, const float* quat) {
    ::manager::CharacterClass* cc = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent))));
    if (const ::manager::LayoutClass* const by =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent)));
        cc == nullptr && by != nullptr && by->hasGeometryPointer && by->geometryPointer.object != 0) {
        node = by->geometryPointer.parentNodeId;
        cc = reinterpret_cast<::manager::CharacterClass*>(::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(by->geometryPointer.object))));
    }
    const ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child)));
    const uint32_t name = lc->name.addr;
    if (name < 0x10000u)
        return;
    const char* const nm = ::kernel::ps2mem::ps2ptr<const char>(name);
    if (cc == nullptr || cc->layout.nbNodes <= kBones || node >= kBones)
        return;
    node = node < 0 ? kHips : node;  // placed with the whole body: her hips stand where his do
    for (const PropMesh& p : kProps) {
        if (std::strcmp(nm, p.name) != 0)
            continue;
        const float scale = cc->layout.scale[0];
        const V3 at{pos[0], pos[1], pos[2]}, z = minus_z(quat);
        const float* const m = mat_at(cc->layout.nodeMatrices4.addr, node);
        Stuck& k = stuck()[reinterpret_cast<const uint8_t*>(cc)];
        k.bone = node;
        k.a = into_bone(add(at, mul(z, -p.front * scale)), m);
        k.b = into_bone(add(at, mul(z, -p.back * scale)), m);
        k.age = 0;
    }
}

}  // namespace aom_reach

extern "C" void aomcc_cutscene_prop_placed(int32_t child, int32_t parent, int32_t node, const float* pos,
                                           const float* quat) {
    if (::kernel::nicoOverlay().convertedCharacterInPlay())
        aom_reach::prop_placed(child, parent, node, pos, quat);
}

extern "C" void aomcc_cutscene_reach_step(uint8_t* cc) {
    if (!::kernel::nicoOverlay().convertedCharacterInPlay())
        return;
    aom_reach::step(cc);
}
