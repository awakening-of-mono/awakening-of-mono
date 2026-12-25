#pragma once
// colossus.look_at: a mod colossus turns its head to the player through the
// game's own gaze IK. The colossi carry it as data: a GazeIKWork in work-module slot 0 (CharIkTypeDef GAZEIK), a
// motion IK chain whose node runs nico_gazeHeadIK4 with a PluralBoneIKParam2 and its limits, and a gaze addition
// channel whose nine-frame look motion turns the head by the turn and pitch the IK writes. DORMIN_P has none of
// them, so the host lays them out in PS2 memory: the work, the chain's sheets, the channel, and the look motion,
// whose frames turn the focus node about the body's up and side axes by the channel's limits. The game runs the rest:
// the setters, the IK and the addition pass. Included at the end of mod_colossus_backend.h;
// nothing here changes a ported body.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>

#include "../../manager/animation/gaze_ik.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../../manager/motion/anim_obj_def_struct.h"
#include "../animation/gaze_ik_work.h"

namespace gamecore {
namespace mod_colossus {

// The values of one colossus.look_at call; angles in degrees.
struct GazeSpec {
    int target = 0;  // 0 off, 1 the player, 2 a point
    int last = 1;    // the target before an off, which look_state keeps measuring against
    float point[3] = {0, 0, 0};
    float height = 0;
    int node = -1, aim = -1, depth = 2;
    float up = 25, down = 47, turn = 60, speed = 60, smooth = 0.5f, range = 90, hold = 1, back = 4.5f;
    bool faceRest = false;  // the face from the skeleton's rest pose, not the pose at the first call
};

struct Gaze {
    GazeSpec spec;
    bool rigged = false;  // the host built the work, chain and channel (the def has none)
    std::uint32_t base = 0, work = 0, channel = 0, stub = 0, res = 0, frames = 0, gac = 0, sub = 0, param = 0;
    int nodes = 0, focus = -1;
    // nico_gazeHeadIK4 measures its focus node's -Z. For a head bone that does not face down it (DORMIN_P's runs up
    // the neck), a child of the head is the focus node, its rest rotation held during the IK pass only with its -Z on
    // the face: the body's front as the head was posed at the first call.
    int aim = -1;
    float aimQ[4] = {0, 0, 0, 1}, aimSaved[4] = {0, 0, 0, 1};
    float face[3] = {0, 0, -1};  // the face's front in the head's frame
    float outside = 0;           // seconds the target has been outside the range (the host's range check)
    std::map<std::uint32_t, std::uint32_t> flags;  // motion record -> its flags word before bit 0 was set
    std::int32_t ikCalls = 0;
    // The block's next free byte, the gaze row's two sheets' slot words and its code word, and, per IK chain a playing
    // motion brings (the Fox's leg IK), a chain record whose sheet is that chain's rows and then the gaze row.
    std::uint32_t top = 0, focusSlot = 0, paramSlot = 0, handle = 0;
    std::map<std::uint32_t, std::uint32_t> combined;
};

constexpr std::uint32_t kGazeArena = 0x8000;
constexpr std::uint32_t kGazeSlots = 5;
constexpr int kGazeMaxNodes = 256;
constexpr std::uint8_t kKeyConstant = 0;        // decodeAnimKeyframeQuat: a 16-byte quaternion
constexpr std::uint8_t kKeyFloat3Stride16 = 1;  // three floats at +4, w rebuilt, its sign in byte 1

// ------------------------------------------------ quaternions, standard convention (column vectors)
// The game's quaternion e turns a vector by conj(e) here (its axisZ is R(conj(e)) ez), and a child's world is
// local (x) parent; with s = conj(e) the world is s_parent (x) s_local.

struct Q {
    float x, y, z, w;
};
inline Q qmulS(const Q& a, const Q& b) {
    return {a.w * b.x + b.w * a.x + a.y * b.z - a.z * b.y, a.w * b.y + b.w * a.y + a.z * b.x - a.x * b.z,
            a.w * b.z + b.w * a.z + a.x * b.y - a.y * b.x, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline Q qconj(const Q& a) {
    return {-a.x, -a.y, -a.z, a.w};
}
inline Q qload(std::uint32_t at) {
    const float* p = ps2ptr<const float>(at);
    return {p[0], p[1], p[2], p[3]};
}
inline void qrot(const Q& q, const float v[3], float out[3]) {
    const Q r = qmulS(qmulS(q, Q{v[0], v[1], v[2], 0.0f}), qconj(q));
    out[0] = r.x;
    out[1] = r.y;
    out[2] = r.z;
}
inline Q qaxis(const float a[3], float rad) {
    const float s = std::sin(rad * 0.5f);
    return {a[0] * s, a[1] * s, a[2] * s, std::cos(rad * 0.5f)};
}
inline bool norm3(float v[3]) {
    const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (!(l > 1e-6f))
        return false;
    v[0] /= l, v[1] /= l, v[2] /= l;
    return true;
}

// ------------------------------------------------ the rig

inline std::uint32_t skeletonBone(std::uint32_t skel, int i) {
    return rd(skel + 8u) + static_cast<std::uint32_t>(i) * 64u;
}
inline int skeletonParent(std::uint32_t skel, int i) {
    return static_cast<int>(rd(skeletonBone(skel, i) + 0x38u));
}
inline int headNodeByName(std::uint32_t skel) {
    using ::kernel::ps2mem::isMapped;
    const int n = static_cast<int>(rd(skel + 4u));
    for (const char* want : {"Bone_KAO", "Bone_HEAD", "head", "Head"})
        for (int i = 0; i < n && i < kGazeMaxNodes; ++i) {
            const std::uint32_t nm = rd(skeletonBone(skel, i));
            if (isMapped(nm, 1) &&
                std::strcmp(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(nm)), want) == 0)
                return i;
        }
    return -1;
}

// A node's world rotation this frame from the motion's local quaternions and the layout's.
inline bool nodeWorldRot(::manager::CharacterClass* cc, int node, Q& w, Q& layout) {
    const std::uint32_t skel = static_cast<std::uint32_t>(cc->skeleton);
    const std::uint32_t fk = static_cast<std::uint32_t>(cc->fkNodeQuaternions);
    const std::uint32_t lq = cc->layout.quatPtr.addr;
    if (skel == 0 || fk == 0 || lq == 0)
        return false;
    int chain[64];
    int n = 0;
    for (int i = node; i >= 0 && n < 64; i = skeletonParent(skel, i))
        chain[n++] = i;
    layout = qconj(qload(lq));
    w = layout;
    for (int k = n - 1; k >= 0; --k)
        w = qmulS(w, qconj(qload(fk + static_cast<std::uint32_t>(chain[k]) * 16u)));
    return true;
}

// The frame nico_gazeHeadIK4 measures from (getNthParentNodeWorldQuatAndPos and its loop): the posed world rotation
// of the node `levels` parents above `node`'s chain top, then the skeleton's rest rotations (bone +0x20) from that
// chain top down to `node`, the held aim rotation standing in for the aim node's.
inline bool gazeMeasured(const Gaze& g, ::manager::CharacterClass* cc, int node, int levels, Q& out, Q& layout) {
    const std::uint32_t skel = static_cast<std::uint32_t>(cc->skeleton);
    int chain[16];
    int n = 0;
    for (int i = node; i >= 0 && n <= levels && n < 16; i = skeletonParent(skel, i))
        chain[n++] = i;
    if (n <= levels)
        return false;
    const int top = chain[levels];
    const int above = skeletonParent(skel, top);
    if (above >= 0) {
        if (!nodeWorldRot(cc, above, out, layout))
            return false;
    } else {
        if (cc->layout.quatPtr.addr == 0)
            return false;
        layout = qconj(qload(cc->layout.quatPtr.addr));
        out = layout;
    }
    for (int k = levels; k >= 0; --k) {
        const Q e = chain[k] == g.aim ? Q{g.aimQ[0], g.aimQ[1], g.aimQ[2], g.aimQ[3]}
                                      : qload(skeletonBone(skel, chain[k]) + 0x20u);
        out = qmulS(out, qconj(e));
    }
    return true;
}

// The look motion's eight outer frames for this frame's pose: frame j+1 is the direction j x 45 degrees round from
// full pitch toward full turn, as interpCharacterMotionQuat picks its octants (atan2(turn, pitch)), a turn about the
// body's up and a pitch about the measured frame's side, by the channel's limits, in the head's own frame.
inline void gazeFrames(Gaze& g, ::manager::CharacterClass* cc) {
    Q w, layout;
    if (!nodeWorldRot(cc, g.focus, w, layout))
        return;
    Q wa, unused;
    if (!gazeMeasured(g, cc, g.aim >= 0 ? g.aim : g.focus, g.spec.depth, wa, unused))
        return;
    const float ez[3] = {0, 0, 1}, ey[3] = {0, 1, 0};
    float wz[3], up[3];
    qrot(wa, ez, wz);  // the measured node's frame, as the IK re-aims it on the body's up
    qrot(layout, ey, up);
    const float d = up[0] * wz[0] + up[1] * wz[1] + up[2] * wz[2];
    float fy[3] = {up[0] - d * wz[0], up[1] - d * wz[1], up[2] - d * wz[2]};
    if (!norm3(fy))
        return;
    float fx[3] = {fy[1] * wz[2] - fy[2] * wz[1], fy[2] * wz[0] - fy[0] * wz[2], fy[0] * wz[1] - fy[1] * wz[0]};
    norm3(fx);
    float a[3], b[3];
    qrot(qconj(w), fy, a);
    qrot(qconj(w), fx, b);
    const GazeSpec& sp = g.spec;
    for (int j = 0; j < 8; ++j) {
        const float psi = static_cast<float>(j) * 0.78539816f;
        const float t = std::sin(psi), p = std::cos(psi);
        const float turn = deg2rad(t * sp.turn);
        const float pitch = deg2rad(p * (p >= 0.0f ? sp.up : sp.down));
        Q e = qconj(qmulS(qaxis(a, turn), qaxis(b, pitch)));
        if (e.w < 0.0f)
            e = {-e.x, -e.y, -e.z, -e.w};
        float* f = ps2ptr<float>(g.frames + static_cast<std::uint32_t>(j + 1) * 16u);
        f[0] = 0.0f;  // kQuatKeyFloat3Stride16: byte 1 of word 0 is w's sign
        f[1] = e.x;
        f[2] = e.y;
        f[3] = e.z;
    }
}

// The aim node's local rotation: its -Z on the body's front and its Y on the body's up, in the head's frame as posed
// now (the game's convention: the conjugate of the column rotation).
inline bool gazeAimSetup(Gaze& g, ::manager::CharacterClass* cc) {
    // The face is the body's front as the head is posed now (or in the skeleton's rest pose), a fixed direction in the
    // head's frame.
    Q w, layout;
    if (!nodeWorldRot(cc, g.focus, w, layout))
        return false;
    if (g.spec.faceRest) {
        const std::uint32_t skel = static_cast<std::uint32_t>(cc->skeleton);
        int chain[64];
        int n = 0;
        for (int i = g.focus; i >= 0 && n < 64; i = skeletonParent(skel, i))
            chain[n++] = i;
        w = layout;
        for (int k = n - 1; k >= 0; --k)
            w = qmulS(w, qconj(qload(skeletonBone(skel, chain[k]) + 0x20u)));
    }
    const float ez[3] = {0, 0, 1}, ey[3] = {0, 1, 0};
    float front[3], up[3], z[3], y[3];
    qrot(layout, ez, front);  // a mod colossus faces its layout's +Z (colossus.spawn's yaw; DORMIN_P's feet)
    qrot(layout, ey, up);
    qrot(qconj(w), front, g.face);
    norm3(g.face);
    z[0] = -g.face[0], z[1] = -g.face[1], z[2] = -g.face[2];
    qrot(qconj(w), up, y);
    const float d = y[0] * z[0] + y[1] * z[1] + y[2] * z[2];
    y[0] -= d * z[0], y[1] -= d * z[1], y[2] -= d * z[2];
    if (!norm3(z) || !norm3(y))
        return false;
    const float x[3] = {y[1] * z[2] - y[2] * z[1], y[2] * z[0] - y[0] * z[2], y[0] * z[1] - y[1] * z[0]};
    // the column matrix [x y z] to a quaternion
    const float tr = x[0] + y[1] + z[2];
    Q q;
    if (tr > 0.0f) {
        const float s = std::sqrt(tr + 1.0f) * 2.0f;
        q = {(y[2] - z[1]) / s, (z[0] - x[2]) / s, (x[1] - y[0]) / s, 0.25f * s};
    } else if (x[0] > y[1] && x[0] > z[2]) {
        const float s = std::sqrt(1.0f + x[0] - y[1] - z[2]) * 2.0f;
        q = {0.25f * s, (y[0] + x[1]) / s, (z[0] + x[2]) / s, (y[2] - z[1]) / s};
    } else if (y[1] > z[2]) {
        const float s = std::sqrt(1.0f + y[1] - x[0] - z[2]) * 2.0f;
        q = {(y[0] + x[1]) / s, 0.25f * s, (z[1] + y[2]) / s, (z[0] - x[2]) / s};
    } else {
        const float s = std::sqrt(1.0f + z[2] - x[0] - y[1]) * 2.0f;
        q = {(z[0] + x[2]) / s, (z[1] + y[2]) / s, 0.25f * s, (x[1] - y[0]) / s};
    }
    const Q e = qconj(q);
    g.aimQ[0] = e.x, g.aimQ[1] = e.y, g.aimQ[2] = e.z, g.aimQ[3] = e.w;
    return true;
}

// The host's sheets in one block: a slot word per sheet (what a packed reference counts back to), then the sheet's
// header (+8 its record type, +0xC count, +0x10 records) and records.
struct GazeSheet {
    std::uint32_t slot = 0, header = 0, data = 0;
};
inline bool buildGaze(Slot& s, Gaze& g, std::string& err) {
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s.obj));
    const std::uint32_t skel = static_cast<std::uint32_t>(cc->skeleton);
    if (skel == 0)
        return err = "the colossus has no skeleton", false;
    g.nodes = static_cast<int>(rd(skel + 4u));
    if (g.nodes <= 0 || g.nodes > kGazeMaxNodes)
        return err = "the colossus's skeleton has " + std::to_string(g.nodes) + " nodes", false;
    g.focus = g.spec.node >= 0 ? g.spec.node : headNodeByName(skel);
    if (g.focus < 0 || g.focus >= g.nodes)
        return err = g.spec.node >= 0 ? "no skeleton node " + std::to_string(g.spec.node)
                                      : "no head node found by name: give opts.node",
               false;
    if (g.spec.aim >= 0) {
        if (g.spec.aim >= g.nodes || skeletonParent(skel, g.spec.aim) != g.focus)
            return err = "opts.aim_node must be a child of the head node " + std::to_string(g.focus), false;
        g.aim = g.spec.aim;
        if (!gazeAimSetup(g, cc))
            return err = "the head's pose gives no front to aim along", false;
    }
    const int ikNode = g.aim >= 0 ? g.aim : g.focus;
    int depth = 0;
    for (int i = ikNode; skeletonParent(skel, i) >= 0 && depth < g.spec.depth; i = skeletonParent(skel, i))
        ++depth;
    if (depth < g.spec.depth)
        return err = "node " + std::to_string(ikNode) + " has only " + std::to_string(depth) + " parents (depth " +
                     std::to_string(g.spec.depth) + ")",
               false;
    const std::uint32_t handle = codeWordOf("nico_gazeHeadIK4");
    if (handle == 0)
        return err = "nico_gazeHeadIK4 is not in this exe's name registry", false;

    if (s.gazeArena == 0)
        s.gazeArena = takeBlock(host().freeGazes, kGazeArena);
    if (s.gazeArena == 0)
        return err = "no memory for the gaze records", false;
    g.base = s.gazeArena;
    std::memset(ps2ptr<std::uint8_t>(g.base), 0, kGazeArena);
    std::uint32_t top = kGazeSlots * 4u, nSlots = 0;
    auto take = [&](std::uint32_t n, std::uint32_t align) {
        top = (top + align - 1u) & ~(align - 1u);
        const std::uint32_t a = g.base + top;
        top += n;
        return a;
    };
    auto desc = [&](const char* typeName, std::uint32_t recSize) {
        std::uint32_t a = 0;
        if (::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(typeName), a) && a != 0 &&
            rd(a + 0xCu) == recSize)
            return a;
        const std::uint32_t d = take(0x20, 0x10);
        wr(d + 0xCu, recSize);
        return d;
    };
    auto sheet = [&](const char* typeName, std::uint32_t recSize) {
        GazeSheet sh;
        sh.slot = g.base + 4u * nSlots++;
        sh.header = take(0x28, 0x10);
        sh.data = take(recSize, 0x10);
        wr(sh.header + 0x08u, desc(typeName, recSize));
        wr(sh.header + 0x0Cu, 1u);
        wr(sh.header + 0x10u, sh.data);
        wr(sh.slot, sh.header);
        return sh;
    };
    auto ref = [](const GazeSheet& sh, std::uint32_t at) {
        wr(at, (at - sh.slot) & ::kernel::ps2mem::kBackRefOffsetMask);
    };

    const GazeSheet focus = sheet("_SkelFocusDef", 12);
    const GazeSheet gac = sheet("_GazeAddChannelDef", 20);
    const GazeSheet sub = sheet("_PluralBoneIKSubParam", 20);
    const GazeSheet param = sheet("_PluralBoneIKParam2", 20);
    const GazeSheet chain = sheet("_MotIKCtrlDef", 12);
    wr(focus.data + 8u, static_cast<std::uint32_t>(ikNode));
    ref(gac, param.data + 0u);
    wr(param.data + 4u, static_cast<std::uint32_t>(g.spec.depth));
    ref(sub, param.data + 8u);
    wrf(param.data + 12u, 5.0f);  // PluralBoneIKParam2KNIGHT_HEAD's last two words
    wrf(param.data + 16u, 0.5f);
    ref(focus, chain.data + 0u);
    wr(chain.data + 4u, handle);
    ref(param, chain.data + 8u);
    g.gac = gac.data;
    g.sub = sub.data;
    g.param = param.data;

    // A motion record the IK pass reads only for its chain (+0x30), handed to CalcNodeQuaternionWithIK in place of
    // the playing one, whose chain is empty.
    g.stub = take(kMotionStride, 0x10);
    ref(chain, g.stub + 0x30u);
    g.focusSlot = focus.slot;
    g.paramSlot = param.slot;
    g.handle = handle;

    // The look motion (the first 0x20 bytes of an AnimObjResource): per node a key type and key data; every node but
    // the focus holds the identity.
    g.res = take(0x20, 0x10);
    const std::uint32_t types = take(static_cast<std::uint32_t>(g.nodes), 0x10);
    const std::uint32_t data = take(static_cast<std::uint32_t>(g.nodes) * 4u, 0x10);
    const std::uint32_t ident = take(16, 0x10);
    g.frames = take(9u * 16u, 0x10);
    wrf(ident + 12u, 1.0f);
    ::manager::AnimObjResource* const res = ps2ptr<::manager::AnimObjResource>(g.res);
    res->frameCount = 9;
    res->nodeTypes = types;
    res->nodeRecs = data;
    for (int i = 0; i < g.nodes; ++i) {
        *ps2ptr<std::uint8_t>(types + static_cast<std::uint32_t>(i)) = i == g.focus ? kKeyFloat3Stride16 : kKeyConstant;
        wr(data + static_cast<std::uint32_t>(i) * 4u, i == g.focus ? g.frames : ident);
    }
    g.work = take(sizeof(::manager::GazeIKWork), 0x10);
    g.channel = take(16, 0x10);
    if (top > kGazeArena)
        return err = "the gaze rig does not fit its block", false;
    g.top = top;
    ::manager::initGazeIKWork(static_cast<std::int32_t>(s.obj), 0, ps2ptr<::manager::GazeIKWork>(g.work));
    wr(g.channel + 8u, g.res);
    cc->workModules[0] = g.work;
    cc->gazeAddChannelDefs = static_cast<std::int32_t>(g.channel);
    cc->gazeAddChannelCount = 1;
    g.rigged = true;
    return true;
}

// The channel's limits, the IK's rates and the setters' values from the spec.
inline void gazeApply(Gaze& g, ::manager::CharacterClass* cc) {
    const GazeSpec& sp = g.spec;
    if (g.rigged) {
        wrf(g.gac + 4u, sp.up);
        wrf(g.gac + 8u, sp.down);
        wrf(g.gac + 12u, sp.turn);
        wrf(g.gac + 16u, sp.turn);
        wrf(g.sub + 0u, sp.smooth);
        wrf(g.sub + 4u, sp.speed);
        wrf(g.sub + 8u, 2.0f);  // PluralBoneIKSubParamKNIGHT: the range under which the head is on target
        wrf(g.sub + 12u, sp.back);
        wrf(g.sub + 16u, sp.hold);
    }
    // The IK's own range test measures from the body's -Z; a mod colossus faces +Z, so the host tests the range
    // (gazeTick) and the IK's is opened.
    ::gamecore::setGoingAngleGazeIKWork(cc, g.rigged ? 180.0f : sp.range);
}

inline void gazeRestoreFlags(Gaze& g) {
    for (const auto& kv : g.flags)
        if (::kernel::ps2mem::isMapped(kv.first + 0x68u, 4))
            wr(kv.first + 0x68u, kv.second);
    g.flags.clear();
}

// A chain record for a playing motion that has its own IK chain: its rows, each packed reference re-pointed at a slot
// word of this block holding the same sheet header, then the gaze row. Built once the chain's first row has run
// (CalcNodeQuaternionWithIK resolves its code word and focus import in place); 0 until then or when it cannot be.
inline std::uint32_t gazeCombined(Gaze& g, std::uint32_t rec) {
    using ::kernel::ps2mem::isMapped;
    const std::uint32_t at = rec + 0x30u, tag = rd(at), back = tag & ::kernel::ps2mem::kBackRefOffsetMask;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    if (back == 0 || !isMapped(at - back, 4))
        return 0;
    const std::uint32_t hdr = rd(at - back);
    if (hdr == 0 || hdr == undef || !isMapped(hdr, 0x14))
        return 0;
    auto it = g.combined.find(hdr);
    if (it != g.combined.end())
        return it->second;
    const std::uint32_t n = rd(hdr + 0xCu), rows = rd(hdr + 0x10u);
    if (n == 0 || n > 64 || rd(rd(hdr + 8u) + 0xCu) != 12u || !isMapped(rows, n * 12u) || rd(rows + 4u) < 0x10000u)
        return 0;
    std::uint32_t top = g.top;
    auto take = [&](std::uint32_t size, std::uint32_t align) {
        top = (top + align - 1u) & ~(align - 1u);
        const std::uint32_t a = g.base + top;
        top += size;
        return a;
    };
    const std::uint32_t slots = take(8u * n + 4u, 4), header = take(0x28, 0x10);
    const std::uint32_t out = take(12u * (n + 1u), 0x10), stub = take(kMotionStride, 0x10);
    if (top > kGazeArena)
        return 0;
    std::memset(ps2ptr<std::uint8_t>(g.base + g.top), 0, top - g.top);
    std::uint32_t slot = slots;
    for (std::uint32_t i = 0; i < n; ++i) {
        const std::uint32_t src = rows + 12u * i, dst = out + 12u * i;
        wr(dst + 4u, rd(src + 4u));
        for (const std::uint32_t off : {0u, 8u}) {
            const std::uint32_t w = rd(src + off), b = w & ::kernel::ps2mem::kBackRefOffsetMask;
            if (b == 0) {
                wr(dst + off, w);
                continue;
            }
            const std::uint32_t h = rd(src + off - b);
            if (h == 0 || h == undef)
                return 0;
            wr(slot, h);
            wr(dst + off, (w & ~::kernel::ps2mem::kBackRefOffsetMask) |
                              ((dst + off - slot) & ::kernel::ps2mem::kBackRefOffsetMask));
            slot += 4u;
        }
    }
    const std::uint32_t gaze = out + 12u * n;
    wr(gaze + 0u, (gaze - g.focusSlot) & ::kernel::ps2mem::kBackRefOffsetMask);
    wr(gaze + 4u, g.handle);
    wr(gaze + 8u, (gaze + 8u - g.paramSlot) & ::kernel::ps2mem::kBackRefOffsetMask);
    wr(header + 0x08u, rd(hdr + 8u));
    wr(header + 0x0Cu, n + 1u);
    wr(header + 0x10u, out);
    wr(slot, header);
    wr(stub + 0x30u, (stub + 0x30u - slot) & ::kernel::ps2mem::kBackRefOffsetMask);
    g.top = top;
    g.combined[hdr] = stub;
    return stub;
}

// Whether colossus.look_at's gaze may turn the head while record `rec` plays: not when its group.json motion options
// say look false (tools/import_gltf.py: an action's aom_look, the map's motion_options).
inline bool gazeAllowedBy(const Slot& s, std::uint32_t rec) {
    const char* const nm = rec != 0 ? motionRecordName(rec) : nullptr;
    ::kernel::platform::ModMotionDefaults d;
    return nm == nullptr || !::kernel::platform::modMotionDefaults(s.object, nm, d) || !d.hasLook || d.look;
}

// Before CalcNodeQuaternionWithIK (the host hook, or the pose window's depth hook): for a rigged colossus, its look
// frames follow this frame's pose, the playing motion allows a gaze (flags bit 0, which nico_gazeHeadIK4 reads), and
// the IK pass gets the host chain in place of the playing motion's (alone, or after the motion's own rows).
inline Gaze* gazeIkArgs(Frame& f) {
    Slot* const s = slotOfObj(static_cast<std::uint32_t>(f.args[0].i));
    if (s == nullptr || !s->gaze || !s->gaze->rigged || s->state != State::Ready)
        return nullptr;
    Gaze& g = *s->gaze;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s->obj));
    if (cc->workModules[0] != g.work || static_cast<std::uint32_t>(cc->gazeAddChannelDefs) != g.channel)
        return nullptr;
    const std::uint32_t rec = static_cast<std::uint32_t>(f.args[1].i);
    if (rec == 0)
        return nullptr;
    const std::uint32_t chain = rd(rec + 0x30u) == 0 ? g.stub : gazeCombined(g, rec);
    if (chain == 0)
        return nullptr;
    const std::uint32_t cur = cc->animation.curAnimation.addr;
    auto allow = [&](std::uint32_t m) {
        if (m != 0 && (rd(m + 0x68u) & 1u) == 0) {
            g.flags.emplace(m, rd(m + 0x68u));
            wr(m + 0x68u, rd(m + 0x68u) | 1u);
        }
    };
    if (gazeAllowedBy(*s, cur)) {
        allow(cur);
    } else if (auto it = g.flags.find(cur); it != g.flags.end()) {
        // A motion whose group options say look false: its record keeps the game's bit 0 (clear), so
        // nico_gazeHeadIK4 lets the head go back and the motion's own neck and head show.
        wr(cur + 0x68u, it->second);
        g.flags.erase(it);
    }
    // nico_gazeHeadIK4 stops the gaze while an addition slot holds a record without bit 0 (+68 not -2); DORMIN_P's
    // reaction stays in its slot, so the held records get the bit too.
    std::uint32_t e = static_cast<std::uint32_t>(cc->additionMotions);
    for (int i = 0; i < cc->additionMotionCount && e != 0; ++i, e += 128u)
        allow(rd(e + 4u));
    if (g.aim >= 0) {
        // nico_gazeHeadIK4 builds the measured frame from the Nth parent's posed matrix and the skeleton's rest
        // rotations below it (bone +0x20), so the aim node's rest rotation is the one held.
        float* const q =
            ps2ptr<::manager::SkeletonNode>(skeletonBone(static_cast<std::uint32_t>(cc->skeleton), g.aim))->baseQuat;
        std::memcpy(g.aimSaved, q, 16);
        std::memcpy(q, g.aimQ, 16);
    }
    gazeFrames(g, cc);
    f.args[1].i = static_cast<long long>(chain);
    f.argsChanged = true;
    ++g.ikCalls;
    return &g;
}
// After the IK pass: the held child gets its own rotation back for the drawn pose.
inline void gazeIkAfter(Gaze* g, std::int32_t charObj) {
    if (g == nullptr || g->aim < 0)
        return;
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(charObj)));
    std::memcpy(
        ps2ptr<::manager::SkeletonNode>(skeletonBone(static_cast<std::uint32_t>(cc->skeleton), g->aim))->baseQuat,
        g->aimSaved, 16);
}
inline bool hookGazeIk(Frame& f) {
    using ::kernel::platform::modhook::load;
    Gaze* const g = gazeIkArgs(f);
    if (g == nullptr || g->aim < 0)
        return false;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::CalcNodeQuaternionWithIK] = 1;
    ::manager::CalcNodeQuaternionWithIK(load<std::int32_t>(f.args[0]), load<std::uint32_t>(f.args[1]),
                                        load<std::uint8_t*>(f.args[2]), load<std::int32_t>(f.args[3]),
                                        load<float>(f.args[4]));
    gazeIkAfter(g, load<std::int32_t>(f.args[0]));
    return true;
}
inline bool gazeAny() {
    for (const Slot& x : host().slots)
        if (x.gaze && x.gaze->rigged && x.state == State::Ready)
            return true;
    return false;
}
inline void gazeHooks() {
    setIkHook();
}

inline bool gazeTarget(const GazeSpec& sp, float t[4]);

// A table brain whose modes name a look drives the gaze itself, through the game's gaze status and updateGazeCtrlWork.
inline bool gazeByBrain(const Slot& s) {
    return s.brain && s.brain->lookModes && s.brain->inited;
}

// Each brain tick after the table brain's step (whose updateGazeCtrlWork clears the exec without gaze records):
// the target through updateGazeIKWork, as updateGazeCtrlWork hands a colossus's. When the brain's modes drive the
// gaze, the step has set the exec and the target already; look_at(h, nil) and the host's range test can still stop
// it.
inline void gazeTick(Slot& s, ::manager::CharacterClass* cc) {
    if (!s.gaze || cc->workModules[0] == 0)
        return;
    float t[4] = {0, 0, 0, 1};
    const bool byBrain = gazeByBrain(s);
    ::manager::GazeIKWork* const gz = ps2ptr<::manager::GazeIKWork>(cc->workModules[0]);
    if (byBrain) {
        if (s.gaze->spec.target == 0 || s.defeated) {
            ::gamecore::setExecGazeIKWork(cc, 0);
            return;
        }
        if (gz->exec == 0)
            return;
        std::memcpy(t, gz->targetPos, sizeof t);
    } else if (!gazeTarget(s.gaze->spec, t) || s.defeated) {
        ::gamecore::setExecGazeIKWork(cc, 0);
        return;
    }
    Gaze& g = *s.gaze;
    if (g.rigged) {
        // The range test the IK makes for the colossi, from the body's front: past `range` for `hold` seconds the
        // look stops and the head goes back to rest.
        float root[3], f[3];
        const float ez[3] = {0, 0, 1};
        if (posOf(s.obj, root) && cc->layout.quatPtr.addr != 0) {
            qrot(qconj(qload(cc->layout.quatPtr.addr)), ez, f);
            float fh[3] = {f[0], 0, f[2]}, dh[3] = {t[0] - root[0], 0, t[2] - root[2]};
            const bool in = !norm3(fh) || !norm3(dh) ||
                            rad2deg(std::acos(std::clamp(fh[0] * dh[0] + fh[2] * dh[2], -1.0f, 1.0f))) <= g.spec.range;
            g.outside = in ? 0.0f : g.outside + 1.0f / 60.0f;
            if (g.outside > g.spec.hold) {
                ::gamecore::setExecGazeIKWork(cc, 0);
                return;
            }
        }
    }
    if (byBrain)
        return;
    ::gamecore::setExecGazeIKWork(cc, 1);
    ::gamecore::setGazeModeGazeIKWork(cc, 0);
    ::gamecore::updateGazeIKWork(cc, t);
}

inline bool gazeSet(Slot& s, const ColossusCall& c, std::string& err) {
    GazeSpec sp;
    sp.target = static_cast<int>(num(c, 0));
    sp.point[0] = num(c, 1), sp.point[1] = num(c, 2), sp.point[2] = num(c, 3);
    sp.node = static_cast<int>(num(c, 4, -1));
    sp.aim = static_cast<int>(num(c, 14, -1));
    sp.depth = static_cast<int>(num(c, 5, -1));
    if (sp.depth < 0)
        sp.depth = sp.aim >= 0 ? 0 : 2;  // 0: the aim node under the head as posed
    sp.up = num(c, 6, 25), sp.down = num(c, 7, 47), sp.turn = num(c, 8, 60);
    sp.speed = num(c, 9, 60), sp.smooth = num(c, 10, 0.5f), sp.range = num(c, 11, 90), sp.hold = num(c, 12, 1);
    sp.height = num(c, 13, 0);
    sp.back = num(c, 15, 4.5f);
    sp.faceRest = num(c, 16) != 0.0f;
    if (sp.depth < (sp.aim >= 0 ? 0 : 1) || sp.depth > 8)
        return err = "opts.depth is 1 to 8 (0 to 8 with opts.aim_node)", false;
    for (float v : {sp.up, sp.down, sp.turn})
        if (!(v > 0.0f && v <= 90.0f))
            return err = "opts.up, opts.down and opts.turn are degrees above 0 and at most 90", false;
    if (!(sp.speed > 0.0f) || !(sp.smooth > 0.0f && sp.smooth <= 1.0f) || !(sp.range > 0.0f && sp.range <= 180.0f) ||
        !(sp.hold >= 0.0f) || !(sp.back >= 0.0f))
        return err = "opts.speed > 0, 0 < opts.smooth <= 1, 0 < opts.range <= 180, opts.hold and opts.back >= 0", false;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s.obj));
    if (!s.gaze) {
        auto g = std::make_shared<Gaze>();
        g->spec = sp;
        // A character whose def has its own gaze (thirteen colossi, the horses, the guards) is driven as it is.
        if (cc->workModules[0] == 0) {
            if (cc->gazeAddChannelCount != 0)
                return err = "the colossus has gaze channels but no gaze work", false;
            if (!buildGaze(s, *g, err))
                return false;
        }
        s.gaze = g;
        gazeHooks();
        // The head's axes from the motion's quaternions against its drawn matrix: the convention check.
        float dz = -1.0f, dy = -1.0f;
        Q w, layout;
        ::manager::LayoutClass* const lc = lcOf(s.obj);
        if (s.gaze->focus >= 0 && lc != nullptr && lc->nodeMatrices4.addr != 0 &&
            nodeWorldRot(cc, s.gaze->focus, w, layout)) {
            const float* m = &lc->nodeMatrices4.get()[s.gaze->focus].m[0][0];
            const float ez[3] = {0, 0, 1}, ey[3] = {0, 1, 0};
            float z[3], y[3], mz[3] = {m[8], m[9], m[10]}, my[3] = {m[4], m[5], m[6]};
            qrot(w, ez, z);
            qrot(w, ey, y);
            norm3(mz);
            norm3(my);
            dz = z[0] * mz[0] + z[1] * mz[1] + z[2] * mz[2];
            dy = y[0] * my[0] + y[1] * my[1] + y[2] * my[2];
        }
        std::fprintf(stderr,
                     "[colossus] %d: look_at rig: %s, focus node %d, aim node %d, depth %d, %d nodes, block 0x%08x, "
                     "face (%.2f, %.2f, %.2f), head axes against its matrix: z %.3f, y %.3f\n",
                     s.handle, s.gaze->rigged ? "host" : "the def's own", s.gaze->focus, s.gaze->aim, sp.depth,
                     s.gaze->nodes, s.gaze->base, s.gaze->face[0], s.gaze->face[1], s.gaze->face[2], dz, dy);
    } else if (sp.target == 0) {
        // nil: the head goes back to rest; the limits stay as they were.
        if (s.gaze->spec.target != 0)
            s.gaze->spec.last = s.gaze->spec.target;
        s.gaze->spec.target = 0;
        return true;
    } else if (s.gaze->rigged &&
               ((sp.node >= 0 && sp.node != s.gaze->focus) || (sp.aim >= 0 && sp.aim != s.gaze->spec.aim))) {
        return err = "opts.node and opts.aim_node are set by the first look_at of a colossus", false;
    }
    sp.node = s.gaze->spec.node, sp.aim = s.gaze->spec.aim, sp.depth = s.gaze->spec.depth;
    sp.faceRest = s.gaze->spec.faceRest;
    s.gaze->spec = sp;
    gazeApply(*s.gaze, cc);
    return true;
}

// A table brain whose modes name a look needs a gaze work: the rig look_at builds (with its defaults when look_at has
// not been called), and each gaze status's going angle as gazeApply sets it.
inline bool gazeForBrain(Slot& s, TableBrain& tb, std::string& err) {
    if (!s.gaze) {
        ColossusCall c;
        c.num = {1.0};  // the player, until the first mode's gaze status sets its own
        if (!gazeSet(s, c, err))
            return err = "a mode's look needs the head's rig: " + err, false;
    }
    const float going = s.gaze->rigged ? 180.0f : s.gaze->spec.range;
    for (const BrainLook& lk : tb.looks)
        if (lk.status != 0)
            wrf(lk.status + 0x04u, going);
    std::fprintf(stderr, "[colossus] %d: the brain's modes drive the gaze (going angle %.0f)\n", s.handle, going);
    return true;
}

// Before the object goes: the motion records keep no host bit, and the IK hook lets go.
inline void gazeDrop(Slot& s) {
    if (!s.gaze)
        return;
    gazeRestoreFlags(*s.gaze);
    s.gaze.reset();
    gazeHooks();
}

inline bool gazeTarget(const GazeSpec& sp, float t[4]) {
    bool have = false;
    if (sp.target == 1)
        have = posOf(playerObj(), t);
    else if (sp.target == 2) {
        std::memcpy(t, sp.point, sizeof sp.point);
        have = true;
    }
    t[1] += sp.height;
    t[3] = 1.0f;
    return have;
}

// The angle between the face (`face` in the head's drawn matrix, whose rows are its axes) and the direction from the
// head to the target (the last one while the look is off): all round, and across the ground only. Negative when
// there is nothing to measure.
inline void gazeError(const Slot& s, int node, const float face[3], float& all, float& yaw) {
    all = yaw = -1.0f;
    ::manager::LayoutClass* const lc = lcOf(s.obj);
    float t[4] = {0, 0, 0, 1};
    GazeSpec sp = s.gaze->spec;
    if (sp.target == 0)
        sp.target = sp.last;
    bool have = false;
    if (gazeByBrain(s)) {
        // The target the brain's mode handed the IK.
        const std::uint32_t w = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s.obj))->workModules[0];
        if (w != 0) {
            std::memcpy(t, ps2ptr<const ::manager::GazeIKWork>(w)->targetPos, sizeof t);
            have = true;
        }
    } else {
        have = gazeTarget(sp, t);
    }
    if (lc == nullptr || lc->nodeMatrices4.addr == 0 || node < 0 || node >= lc->nbNodes || !have)
        return;
    const float* m = &lc->nodeMatrices4.get()[node].m[0][0];
    float f[3] = {face[0] * m[0] + face[1] * m[4] + face[2] * m[8], face[0] * m[1] + face[1] * m[5] + face[2] * m[9],
                  face[0] * m[2] + face[1] * m[6] + face[2] * m[10]};
    float d[3] = {t[0] - m[12], t[1] - m[13], t[2] - m[14]};
    if (!norm3(f) || !norm3(d))
        return;
    all = rad2deg(std::acos(std::clamp(f[0] * d[0] + f[1] * d[1] + f[2] * d[2], -1.0f, 1.0f)));
    float fh[3] = {f[0], 0, f[2]}, dh[3] = {d[0], 0, d[2]};
    if (norm3(fh) && norm3(dh))
        yaw = rad2deg(std::acos(std::clamp(fh[0] * dh[0] + fh[2] * dh[2], -1.0f, 1.0f)));
}

// exec, executed, the IK's turn and pitch (degrees), the channel's turn and pitch, the IK passes run through the host
// chain, the head node, and the face's angle off the target (all round, across the ground).
inline void gazeState(const Slot& s, ColossusCall& c) {
    if (!s.gaze) {
        for (int i = 0; i < 10; ++i)
            c.out.push_back(i >= 8 ? -1 : 0);
        return;
    }
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s.obj));
    const std::uint32_t w = cc->workModules[0];
    const ::manager::GazeIKWork* const gz = w != 0 ? ps2ptr<const ::manager::GazeIKWork>(w) : nullptr;
    c.out.push_back(gz != nullptr ? gz->exec : 0);
    c.out.push_back(gz != nullptr ? gz->gazeExecuted : 0);
    c.out.push_back(gz != nullptr ? rad2deg(gz->turnAngle) : 0);
    c.out.push_back(gz != nullptr ? rad2deg(gz->pitchAngle) : 0);
    const std::uint32_t ch = static_cast<std::uint32_t>(cc->gazeAddChannelDefs);
    c.out.push_back(ch != 0 && cc->gazeAddChannelCount != 0 ? rdf(ch) : 0);
    c.out.push_back(ch != 0 && cc->gazeAddChannelCount != 0 ? rdf(ch + 4u) : 0);
    c.out.push_back(static_cast<double>(s.gaze->ikCalls));
    int node = s.gaze->focus;
    if (node < 0)
        node = s.gaze->spec.node >= 0 ? s.gaze->spec.node : headNodeByName(static_cast<std::uint32_t>(cc->skeleton));
    c.out.push_back(node);
    float all, yaw;
    gazeError(s, node, s.gaze->face, all, yaw);
    c.out.push_back(all);
    c.out.push_back(yaw);
}

}  // namespace mod_colossus
}  // namespace gamecore
