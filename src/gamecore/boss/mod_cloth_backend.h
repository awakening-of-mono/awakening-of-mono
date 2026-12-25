#pragma once
// Mods: cloth and chains, the game side of the Lua `cloth` table. Included
// at the end of mod_colossus_backend.h, whose helpers it uses; the Lua side is in
// kernel/platform/mod_colossus_lua_backend.cpp. No ported body changes.
//
// The game's cloth is one simulation (MANAGER cloth_dynamics.h): a cloth work (lc+0x178) holds 0x90-byte chain
// records, each run from a 0x34-byte def of its .cls (lc+0x180): strands x nodes, k (+0xC), gravity (+0x14), damping
// (+0x18), stiffness (+0x1C), wind (+0x20), and per strand a rest segment length and two bone-anchored points (node 0
// pinned at the first, the strand pulled toward the second). GetClothDynamics steps every chain: ClothForceDrive,
// ClothConstraintSolve, ClothVelocityIntegrate, or the def's custom simulation (the mantle's, Agro's, the robes'),
// which calls the same three through getClothDynamics with its own constraint.
//
// Game chains: a host hook after GetClothDynamics notes each object it steps; cloth.tune writes a def's five values
// (every user of that .cls sees them, as the game's own data would) and keeps the originals, written back by
// cloth.reset and when the mod unloads.
//
// Mod chains: a type-1 chain record (one strand, the fringe's kind: no mesh, no child objects) built by the game's
// InitClothChains from a def the host writes, anchored on the colossus's own bones: node 0 on the first bone's joint,
// the pull point the motion's tip of the last bone. In the pose window (the world matrices of the motion's pose, before
// the palettes) it is stepped as GetClothDynamics steps a chain, with the robes' cylinder constraint
// (minotaurClothConstraint) for the colliders, and each bone of the chain is then turned to lie along the nodes.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <limits>
#include <map>
#include <string>
#include <vector>
#include "../../manager/motion/motion_ik_struct.h"
#include "boss_cloth.h"

namespace manager {
inline std::int32_t UnlinkSecureParentInfo(std::int32_t info);  // collision/secure_parent_info_link.h
}

namespace gamecore {
namespace mod_colossus {

namespace cl {

constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
// The five def values cloth.tune and cloth.chain take, in this order (ClothChainDef offsets).
inline const char* const kKeys[5] = {"pull", "gravity", "damping", "stiffness", "wind"};
inline const std::uint32_t kOffs[5] = {0xC, 0x14, 0x18, 0x1C, 0x20};
// A mod chain left without a value takes these: Agro's long chains ('horsechainlong', 1 x 11, the game's
// longest type-1 chain).
inline const float kDefaults[5] = {0.1f, 1.0f, 0.0f, 0.2f, 0.2f};

struct Collider {
    int a = -1, b = -1;
    float r = 0;
};
// One node against one cylinder of a minotaurClothConstraint call (cloth.contacts, cloth.chain_state's contacts): its
// place along the cylinder (0 at the end the bone frame sits on, inside up to length) before and after the call, and
// its distance from the axis before the call, after the call's push alone and after the call (the push, then the
// rest-length pull toward the node above).
struct Contact {
    int strand = 0, node = 0, collider = 0;
    float along = 0, alongAfter = 0, length = 0, radius = 0, before = 0, pushed = 0, after = 0;
};
// A call's nodes before it and after its push alone, every strand's x y z w in turn.
struct ContactRun {
    std::uint32_t chain = 0;
    int strands = 0, nodes = 0;
    std::vector<float> before, pushed;
};
struct GameContacts {
    int steps = 0;
    std::vector<Contact> contacts;
};
// The catch's push is the player's run: the fastest of his steps over the last kRunWindow seconds, so a jump the
// game's edge handling slowed before the catch still swings the rope. A step faster than kTeleport across is a
// teleport, not a run, and is left out.
constexpr int kRunSteps = 120;
constexpr float kRunWindow = 1.0f;
constexpr float kTeleport = 30.0f;
// The grab gives the held node his speed at the catch at once; the rest of his run waits until the game's hold has
// lasted kSettle seconds and is then given over kRamp seconds, so a late catch (a jump the game slowed short of an
// edge, caught at about a third of his run) is not torn off the hands that are still closing on it.
constexpr float kSettle = 0.15f;
constexpr float kRamp = 0.3f;
// The held surface's slope the control walk reads while he holds a rope: straight under him, as a ceiling's; a wall's
// while his body is against one.
constexpr float kFreeHangSlope = 180.0f;
constexpr float kWallSlope = 90.0f;
// The wall counts for this long after his body last found it, so a search that loses it for a tick while his legs
// move does not start the hang again under feet that are still on it.
constexpr float kWallHold = 0.5f;

struct Chain {
    int id = 0;
    std::string owner;  // the mod key; "" for a chain the group declared (dropped with the colossus)
    int handle = 0;
    std::vector<int> bones;  // the first bone to the last, each the next one's parent
    int nodes = 0;
    float v[5] = {0, 0, 0, 0, 0};
    std::vector<Collider> cols;
    bool hasAir = false;  // a mod's own wind (cloth.chain_set air), stepped in place of the body's record
    float air[3] = {0, 0, 0};
    bool ownWind = false;           // the last step read the body's own wind record (lc+0x19C)
    float wind[4] = {0, 0, 0, 0};   // that step's wind record: +0x70 and +0x84
    std::vector<float> capsules;    // the last step's colliders: joint, joint, world radius (7 a collider)
    std::vector<Contact> contacts;  // the last step's nodes against its colliders
    std::uint32_t block = 0;        // chain record, def, strand def, two anchors, a still wind record
    std::uint32_t mem = 0;          // InitClothChains' node block
    float tipLocal[3] = {0, 0, 0};
    bool built = false;
    int steps = 0;
    float dt = 0, coef = 0;               // the colossus's own step and its inverse (CharacterClass +0xCE0 / +0xCE4)
    std::vector<float> simNodes, joints;  // the last step's nodes, and the bones' joints and tip after the turn
    std::vector<float> motion, layShare, layRun;  // lay's and the hold's storage, kept between frames
    std::vector<float> layPos, layQuat;  // lay's joints as it turns the bones, and the bones' quaternions before
    std::vector<M3> layRows;             // lay's bones' world rotation rows as it turns them
    float target[3] = {0, 0, 0};         // the pull point: the motion's tip
    // The player's hold (cloth.chain_set weight): weight 0 leaves the chain alone while the player holds its bones.
    float weight = 0;
    bool catching = false;  // the player's hold is on one of the chain's bones, held or still being caught
    bool held = false;      // the player held one of the chain's bones at the last step (a GRIP mode)
    int heldNode = -1;      // the node the weight hangs on, 0-based
    int grabs = 0;
    float grip[3] = {0, 0, 0};      // the player's grip point, from his own geometry pointer, before the last step
    float gripRope = -1;            // its distance from the bones' line as last laid (what the collision was posed by)
    float gripMotion = -1;          // its distance from the motion's line of the same bones
    float gripAlong = -1;           // its place along the bones as last laid, on the bone his hold names
    float gripSlip = -1;            // its distance from where the pin puts his hands on the same pose
    float push[3] = {0, 0, 0};      // the held node's speed once the last grab's whole push was given
    float pushFrom[3] = {0, 0, 0};  // the player's speed that grab took: his run
    float catchNow[3] = {0, 0, 0};  // his speed at the catch, given at the grab
    float heldFor = 0;              // seconds the hold has lasted
    float rampLeft = 0;             // the share of the rest of his run still to give (1 until it starts)
    float rampFull[3] = {0, 0, 0};  // the rest of his run's change to the node's speed, whole
    bool pinned = false;            // pin holds his geometry pointer at the grab (ropeBeforeWalk puts it back)
    float wallFor = 0;              // seconds a wall found by his body still counts (ropeBeforeWalk)
    ::manager::GeometryPointer pin{};
    float seen[2][3] = {};  // the player's place at the last two steps
    int seenCount = 0;
    float run[kRunSteps][4] = {};  // his speed over each of his last steps and the step's length, newest at runAt
    int runCount = 0, runAt = 0;
};
constexpr std::uint32_t kChainOff = 0, kDefOff = 0x90, kRowOff = 0xD0, kRootOff = 0x100, kPullOff = 0x120,
                        kWindOff = 0x140, kBlockBytes = 0x1D0;

struct Tune {
    std::string owner;
    std::uint32_t obj = 0, def = 0;
    int chain = 0;
    float orig[5] = {0, 0, 0, 0, 0};
};
struct State {
    std::map<int, Chain> chains;
    int nextId = 1;
    bool hooked = false;
    std::map<std::uint32_t, std::chrono::steady_clock::time_point> seen;  // objects GetClothDynamics stepped
    std::map<std::uint32_t, Tune> tunes;                                  // by def address
    bool contactWatch = false;  // minotaurClothConstraint's calls are measured (cloth.contacts)
    int contactBusy = 0;        // a call the host makes or measures itself: the watch passes it by
    bool pendingOk = false;
    ContactRun pending;                           // the watched call under way
    std::map<std::uint32_t, GameContacts> games;  // by chain record address
};
inline State& st() {
    static State s;
    return s;
}

inline std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> out;
    std::size_t at = 0;
    for (;;) {
        const std::size_t e = s.find('\x1f', at);
        out.push_back(s.substr(at, e == std::string::npos ? std::string::npos : e - at));
        if (e == std::string::npos)
            break;
        at = e + 1;
    }
    return out;
}

inline bool hookSeen(Frame& f) {
    using ::kernel::platform::modhook::load;
    const std::uint32_t obj = static_cast<std::uint32_t>(load<std::int32_t>(f.args[0]));
    if (obj != 0)
        st().seen[obj] = std::chrono::steady_clock::now();
    return false;
}
inline void hook() {
    if (st().hooked)
        return;
    st().hooked = ::kernel::platform::modHooksSetHostAfter("GetClothDynamics", &hookSeen);
}

// An object's cloth work, with every word a listing reads checked mapped: an object stepped within the window can
// be gone since (with every mod on, a stage change at the title's attract demo freed one; its chain def then named
// a strand table at 0x14000000).
inline ::manager::ClothWork* clothWorkOf(std::uint32_t obj) {
    using ::kernel::ps2mem::isMapped;
    ::manager::LayoutClass* const lc = lcOf(obj);
    if (lc == nullptr || !isMapped(reinterpret_cast<std::uintptr_t>(lc), sizeof(::manager::LayoutClass)) ||
        lc->clothDefs.addr == 0 || !isMapped(lc->clothWork.addr, sizeof(::manager::ClothWork)))
        return nullptr;
    ::manager::ClothWork* const w = lc->clothWork.get();
    const int n = w->chainCount;
    if (n < 0 || n > 256 || !isMapped(w->chains.addr, sizeof(::manager::ClothChain) * static_cast<std::size_t>(n)))
        return nullptr;
    for (int i = 0; i < n; ++i) {
        const std::uint32_t def = static_cast<std::uint32_t>(w->chains.get()[i].clothDef);
        if (!isMapped(def, sizeof(::manager::ClothChainDef)) ||
            !isMapped(static_cast<std::uint32_t>(ps2ptr<const ::manager::ClothChainDef>(def)->strandAnchorTable),
                      sizeof(::manager::ClothStrandAnchorDef)))
            return nullptr;
    }
    return w;
}

// The objects with cloth stepped within the last half second, and their chains.
inline std::vector<std::uint32_t> liveObjects() {
    std::vector<std::uint32_t> out;
    const auto now = std::chrono::steady_clock::now();
    for (auto it = st().seen.begin(); it != st().seen.end();) {
        if (now - it->second > std::chrono::seconds(2)) {
            it = st().seen.erase(it);
            continue;
        }
        if (now - it->second < std::chrono::milliseconds(500) && clothWorkOf(it->first) != nullptr)
            out.push_back(it->first);
        ++it;
    }
    return out;
}
inline ::manager::ClothChain* gameChain(std::uint32_t obj, int i) {
    ::manager::ClothWork* const w = clothWorkOf(obj);
    if (w == nullptr)
        return nullptr;
    if (i < 0 || i >= w->chainCount)
        return nullptr;
    return w->chains.get() + i;
}
inline void restore(const Tune& t) {
    const ::manager::ClothChain* const ch = gameChain(t.obj, t.chain);
    if (ch == nullptr || static_cast<std::uint32_t>(ch->clothDef) != t.def)
        return;  // its .cls went with its object; a reload brings the file's own values
    for (int k = 0; k < 5; ++k)
        wrf(t.def + kOffs[k], t.orig[k]);
}

// ---------------------------------------------------------------- mod chains

inline ::manager::CharacterClass* ccOf(const Slot& s) {
    return s.obj != 0 ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s.obj)) : nullptr;
}
// Each node's parent, from the skeleton's first-child / next-sibling links (-1 for node 0 and its siblings,
// which GetMotionMatrix walks as roots).
inline std::vector<int> parents(const Slot& s) {
    std::vector<int> par;
    ::manager::CharacterClass* const cc = ccOf(s);
    ::manager::LayoutClass* const lc = lcOf(s.obj);
    if (cc == nullptr || lc == nullptr || cc->skeleton == 0)
        return par;
    const auto* rec = ps2ptr<const ::manager::SkeletonRec>(static_cast<std::uint32_t>(cc->skeleton));
    const int n = std::min<int>(rec->nodeCount, lc->nbNodes);
    if (n <= 0 || rec->nodes == 0)
        return par;
    const auto* nodes = ps2ptr<const ::manager::SkeletonNode>(rec->nodes);
    par.assign(static_cast<std::size_t>(n), -1);
    std::vector<std::pair<int, int>> stack = {{0, -1}};  // node, parent
    std::vector<char> seen(static_cast<std::size_t>(n), 0);
    while (!stack.empty()) {
        const auto [p, up] = stack.back();
        stack.pop_back();
        if (p < 0 || p >= n || seen[static_cast<std::size_t>(p)])
            continue;
        seen[static_cast<std::size_t>(p)] = 1;
        par[static_cast<std::size_t>(p)] = up;
        stack.push_back({nodes[p].nextSibling, up});
        stack.push_back({nodes[p].firstChild, p});
    }
    return par;
}
inline int firstChild(const Slot& s, int i) {
    ::manager::CharacterClass* const cc = ccOf(s);
    if (cc == nullptr || cc->skeleton == 0)
        return -1;
    const auto* rec = ps2ptr<const ::manager::SkeletonRec>(static_cast<std::uint32_t>(cc->skeleton));
    if (i < 0 || i >= rec->nodeCount)
        return -1;
    const int c = ps2ptr<const ::manager::SkeletonNode>(rec->nodes)[i].firstChild;
    return c >= 0 && c < rec->nodeCount ? c : -1;
}

// A point in node i's frame of the pose being built, and back.
inline void toWorld(int i, const float l[3], float w[3]) {
    const float* m = poseMatrix(i);
    for (int k = 0; k < 3; ++k)
        w[k] = l[0] * m[k] + l[1] * m[4 + k] + l[2] * m[8 + k] + m[12 + k];
}
inline void toLocal(int i, const float w[3], float l[3]) {
    const float* m = poseMatrix(i);
    const float d[3] = {w[0] - m[12], w[1] - m[13], w[2] - m[14]};
    for (int r = 0; r < 3; ++r) {
        const float* row = m + r * 4;
        const float n2 = row[0] * row[0] + row[1] * row[1] + row[2] * row[2];
        l[r] = n2 > 1e-12f ? (d[0] * row[0] + d[1] * row[1] + d[2] * row[2]) / n2 : 0.0f;
    }
}
inline float dist3(const float* a, const float* b) {
    const float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    return std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
}
// The motion's joints of the chain's bones and its tip, in the pose being built, into j (its storage kept).
inline void poseJoints(const Chain& c, std::vector<float>& j) {
    j.clear();
    for (int b : c.bones) {
        float p[3];
        posePos(b, p);
        j.insert(j.end(), p, p + 3);
    }
    float t[3];
    toWorld(c.bones.back(), c.tipLocal, t);
    j.insert(j.end(), t, t + 3);
}
// nums from `at`: 1 and the air's x, y, z (set it), -1 (back to the body's wind), else left as it is.
inline void setAir(Chain& ch, const ColossusCall& c, std::size_t at) {
    const float f = num(c, at, 0);
    if (f > 0) {
        ch.hasAir = true;
        for (int k = 0; k < 3; ++k)
            ch.air[k] = num(c, at + 1 + static_cast<std::size_t>(k), 0);
    } else if (f < 0) {
        ch.hasAir = false;
    }
}
inline void writeDef(const Chain& c) {
    for (int k = 0; k < 5; ++k)
        wrf(c.block + kDefOff + kOffs[k], c.v[k]);
}
// nums from `at`: the air block (setAir), then the player's weight (NaN: left as it is).
inline void setWeight(Chain& ch, const ColossusCall& c, std::size_t airAt) {
    const std::size_t at = airAt + (num(c, airAt, 0) > 0 ? 4u : 1u);
    const float w = num(c, at, kNaN);
    if (!std::isnan(w))
        ch.weight = std::max(0.0f, w);
}

// The distance from point p to the polyline of xyz triples pts, and where along it the nearest point lies (in
// segments from the first point).
inline float toLine(const std::vector<float>& pts, const float* p, float* along = nullptr) {
    float best = -1, at = 0;
    for (std::size_t i = 0; i + 5 < pts.size(); i += 3) {
        const float* a = &pts[i];
        const float d[3] = {pts[i + 3] - a[0], pts[i + 4] - a[1], pts[i + 5] - a[2]};
        const float w[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
        const float dd = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        const float u =
            dd > 1e-12f ? std::fmax(0.0f, std::fmin(1.0f, (w[0] * d[0] + w[1] * d[1] + w[2] * d[2]) / dd)) : 0.0f;
        const float q[3] = {a[0] + u * d[0] - p[0], a[1] + u * d[1] - p[1], a[2] + u * d[2] - p[2]};
        const float l = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
        if (best < 0 || l < best) {
            best = l;
            at = static_cast<float>(i / 3) + u;
        }
    }
    if (along != nullptr)
        *along = at;
    return best;
}

inline float across(const float* v) {
    return std::sqrt(v[0] * v[0] + v[2] * v[2]);
}

// Where along the chain (from its first joint, over the bones as last laid: the pose the collision it was read from was
// posed by) point p lies, projected on bone i's line. The nearest point over the whole chain is no measure of a hold:
// p lies on the catch tube off the axis by the held node, and the free end below the hands bends past it.
inline float gripAlongBone(const Chain& c, std::size_t i, const float* p) {
    if (c.joints.size() < (i + 2) * 3)
        return -1;
    float run = 0;
    for (std::size_t k = 0; k < i; ++k)
        run += dist3(&c.joints[k * 3], &c.joints[k * 3 + 3]);
    const float* a = &c.joints[i * 3];
    const float d[3] = {a[3] - a[0], a[4] - a[1], a[5] - a[2]};
    const float l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(l > 1e-6f))
        return run;
    return run + ((p[0] - a[0]) * d[0] + (p[1] - a[1]) * d[1] + (p[2] - a[2]) * d[2]) / l;
}

// When the catch starts: the player's run, the fastest across of his steps over the last kRunWindow seconds (his speed
// now when none is recorded). A jump pressed near a cliff's edge is caught after the game has slowed him there.
inline void catchPush(Chain& c, const float* now, bool moving) {
    float span = 0, best = -1, back = 0, sum[3] = {0, 0, 0};
    int at = c.runAt, n = 0;
    for (int i = 0; i < c.runCount && span < kRunWindow; ++i, at = (at + kRunSteps - 1) % kRunSteps) {
        const float* r = c.run[at];
        span += r[3];
        const float a = across(r);
        if (a > kTeleport)
            continue;
        for (int k = 0; k < 3; ++k)
            sum[k] += r[k];
        ++n;
        if (a > best) {
            best = a;
            back = span - r[3];
            std::memcpy(c.pushFrom, r, 3 * sizeof(float));
        }
    }
    if (best < 0)
        for (int k = 0; k < 3; ++k)
            c.pushFrom[k] = moving ? now[k] : 0.0f;
    for (int k = 0; k < 3; ++k)
        c.catchNow[k] = moving ? now[k] : 0.0f;
    const float mean[3] = {n > 0 ? sum[0] / n : 0.0f, 0.0f, n > 0 ? sum[2] / n : 0.0f};
    std::fprintf(stderr,
                 "[cloth] chain %d: the catch; the player's speed now (%.2f, %.2f, %.2f) %.2f across, his run (the "
                 "fastest of his last %.2f s, %.2f s back) (%.2f, %.2f, %.2f) %.2f across; their mean %.2f across\n",
                 c.id, static_cast<double>(now[0]), static_cast<double>(now[1]), static_cast<double>(now[2]),
                 static_cast<double>(moving ? across(now) : 0.0f), static_cast<double>(span), static_cast<double>(back),
                 static_cast<double>(c.pushFrom[0]), static_cast<double>(c.pushFrom[1]),
                 static_cast<double>(c.pushFrom[2]), static_cast<double>(across(c.pushFrom)),
                 static_cast<double>(across(mean)));
}

// Before a step: whether the player holds one of the chain's bones (his geometry pointer on the colossus, its
// collision group a bone of the chain, and he in a holding mode: a GRIP or HANG one, the swinging rope's dangle among
// them), his grip point (GetGeometryPointerPosition of that pointer, the collision as the last pose laid it), the held
// node, and his speed over each step. The catch starts when the pointer lands on the chain, and takes his run then
// (catchPush); the hold is his only once the game puts him in a holding mode (a few steps on: a rope moving off under
// the catching hands loses the catch). The held node is the one nearest the grip at that grab and stays it while he
// holds (he does not climb the rope: ropeBeforeWalk). The grab shares his speed at the catch into the node: its speed
// becomes (its own + weight x his) / (1 + weight); the rest of his run, weight / (1 + weight) x (run - catch speed),
// follows once the hold has settled (kSettle), spread over kRamp.
inline void holdRead(const Slot& s, Chain& c, float coef) {
    const std::uint32_t pobj = playerObj();
    ::manager::LayoutClass* const plc = lcOf(pobj);
    float pp[3];
    const bool placed = plc != nullptr && posOf(pobj, pp);
    float pv[3] = {0, 0, 0};
    const bool moving = placed && c.seenCount >= 2;
    if (moving) {
        c.runAt = (c.runAt + 1) % kRunSteps;
        for (int k = 0; k < 3; ++k)
            c.run[c.runAt][k] = pv[k] = (c.seen[0][k] - c.seen[1][k]) * coef;
        c.run[c.runAt][3] = c.dt;
        c.runCount = std::min(kRunSteps, c.runCount + 1);
    }
    if (placed) {
        for (int k = 0; k < 3; ++k) {
            c.seen[1][k] = c.seen[0][k];
            c.seen[0][k] = pp[k];
        }
        c.seenCount = std::min(2, c.seenCount + 1);
    } else {
        c.seenCount = c.runCount = 0;
    }
    bool on = false;
    if (placed && playerOnBody(s.obj)) {
        const std::int32_t state = plc->geometryPointer.state;
        const int group =
            static_cast<int>((static_cast<std::uint32_t>(plc->geometryPointer.parentNodeId) >> 24) & 0x7Fu);
        if (state >= ::manager::kGeoPtrCollisionNodeLocal && state <= ::manager::kGeoPtrCollisionZNormal)
            on = std::find(c.bones.begin(), c.bones.end(), group) != c.bones.end();
    }
    if (on && !c.catching)
        catchPush(c, pv, moving);
    c.catching = on;
    const ::manager::CharacterClass* const pcc =
        on ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(pobj)) : nullptr;
    const char* const mode = pcc != nullptr ? playerModeName(pcc->controlMode) : "";
    const bool held = std::strstr(mode, "GRIP") != nullptr || std::strstr(mode, "HANG") != nullptr;
    const bool grab = held && !c.held;
    c.held = held;
    if (!held || c.simNodes.size() < 6) {
        c.heldNode = -1;
        c.gripRope = c.gripMotion = c.gripAlong = c.gripSlip = -1;
        c.heldFor = 0;
        c.rampLeft = 0;
        c.pinned = false;
        c.wallFor = 0;
        return;
    }
    ::manager::GeometryPointer g = plc->geometryPointer;
    alignas(16) float out[4] = {0, 0, 0, 1};
    namespace mh = ::kernel::platform::modhook;
    if (mh::g_on[::aom_mod_id::GetGeometryPointerPosition])
        mh::g_consume[::aom_mod_id::GetGeometryPointerPosition] = 1;
    ::manager::GetGeometryPointerPosition(out, &g);
    for (int k = 0; k < 3; ++k)
        c.grip[k] = out[k];
    c.gripRope = c.joints.size() >= 6 ? toLine(c.joints, c.grip) : -1;
    poseJoints(c, c.motion);
    c.gripMotion = toLine(c.motion, c.grip);
    const int group = static_cast<int>((static_cast<std::uint32_t>(g.parentNodeId) >> 24) & 0x7Fu);
    const auto b = std::find(c.bones.begin(), c.bones.end(), group);
    c.gripAlong = b != c.bones.end() ? gripAlongBone(c, static_cast<std::size_t>(b - c.bones.begin()), c.grip) : -1;
    c.gripSlip = -1;
    if (c.pinned && !grab) {
        ::manager::GeometryPointer q = c.pin;
        alignas(16) float at[4] = {0, 0, 0, 1};
        if (mh::g_on[::aom_mod_id::GetGeometryPointerPosition])
            mh::g_consume[::aom_mod_id::GetGeometryPointerPosition] = 1;
        ::manager::GetGeometryPointerPosition(at, &q);
        c.gripSlip = dist3(at, c.grip);
    }
    if (grab || c.heldNode < 1) {
        // The node at the lower end of the bone his hands hold: that bone then lies on the taut rope above the held
        // node, so the triangle he holds turns with the swing. The node nearest the grip can be its upper end, which
        // leaves the bone on the free end below, and his body (set square to that triangle) whipping with it.
        float along = 0;
        toLine(c.simNodes, c.grip, &along);
        int node = static_cast<int>(std::lround(along));
        const std::size_t lower = static_cast<std::size_t>(b - c.bones.begin()) + 1;
        if (b != c.bones.end() && c.joints.size() >= (lower + 1) * 3) {
            toLine(c.simNodes, &c.joints[lower * 3], &along);
            node = static_cast<int>(std::lround(along));
        }
        c.heldNode = std::max(1, std::min(c.nodes - 1, node));
    }
    const bool settling = !grab && c.heldFor < kSettle;
    c.heldFor = grab ? 0.0f : c.heldFor + c.dt;
    if (!(c.weight > 0.0f) || !c.built) {
        c.grabs += grab ? 1 : 0;
        return;
    }
    const auto* chain = ps2ptr<const ::manager::ClothChain>(c.block + kChainOff);
    const auto* sr = ps2ptr<const ::manager::ClothStrand>(static_cast<std::uint32_t>(chain->strands));
    float* vel =
        ps2ptr<float>(static_cast<std::uint32_t>(sr->velocities) + static_cast<std::uint32_t>(c.heldNode) * 16u);
    const float share = c.weight / (1.0f + c.weight);
    if (grab) {
        ++c.grabs;
        c.pin = plc->geometryPointer;
        c.pinned = true;
        for (int k = 0; k < 3; ++k) {
            vel[k] = (vel[k] + c.weight * c.catchNow[k]) / (1.0f + c.weight);
            c.push[k] = vel[k];
            c.rampFull[k] = share * (c.pushFrom[k] - c.catchNow[k]);
        }
        c.rampLeft = 1.0f;
        return;
    }
    if (settling || !(c.rampLeft > 0.0f))
        return;
    const float part = kRamp > 0.0f ? std::min(c.rampLeft, c.dt / kRamp) : c.rampLeft;
    c.rampLeft -= part;
    for (int k = 0; k < 3; ++k)
        vel[k] += part * c.rampFull[k];
    if (!(c.rampLeft > 0.0f))
        for (int k = 0; k < 3; ++k)
            c.push[k] = vel[k];
}

inline void clampTo(float* p, const float* a, float most) {
    const float d[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
    const float l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (l > most && l > 1e-9f)
        for (int k = 0; k < 3; ++k)
            p[k] = a[k] + d[k] * (most / l);
}
// The player's weight on the held node: the rope from the pinned node down to the held one does not stretch, so the
// held node stays within that many segments of the pin, and the nodes between lie on the line from the pin to it when
// it hangs at full reach, else within a segment of each other (four passes each way, the last from the held node up).
inline void carry(Chain& c, float* nd, float seg) {
    const int g = c.heldNode;
    if (g < 1 || g >= c.nodes || !(seg > 0.0f))
        return;
    const float reach = seg * static_cast<float>(g);
    float* const bob = nd + g * 4;
    clampTo(bob, nd, reach);
    const float d[3] = {bob[0] - nd[0], bob[1] - nd[1], bob[2] - nd[2]};
    if (std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) >= reach * 0.999f) {
        for (int j = 1; j < g; ++j)
            for (int k = 0; k < 3; ++k)
                nd[j * 4 + k] = nd[k] + d[k] * static_cast<float>(j) / static_cast<float>(g);
        return;
    }
    for (int it = 0; it < 4; ++it) {
        for (int j = 1; j < g; ++j)
            clampTo(nd + j * 4, nd + (j - 1) * 4, seg);
        for (int j = g - 1; j >= 1; --j)
            clampTo(nd + j * 4, nd + (j + 1) * 4, seg);
    }
}
// Around the game's constraint, which keeps each node within reach of the one above and so moves a node toward its
// light neighbours as if it weighed the same: the held node is put back where the weight left it, the rope above it
// laid again and the nodes below hung from it again. The speeds come out of the moves as the step's own
// (ClothVelocityIntegrate), so the held node swings as a weight on a rope does.
inline void carryAfter(Chain& c, float* nd, float seg, const float* bob) {
    const int g = c.heldNode;
    if (g < 1 || g >= c.nodes)
        return;
    for (int k = 0; k < 3; ++k)
        nd[g * 4 + k] = bob[k];
    carry(c, nd, seg);
    for (int j = g + 1; j < c.nodes; ++j)
        clampTo(nd + j * 4, nd + (j - 1) * 4, seg);
}

// One cylinder of minotaurClothConstraint's set (its 0x90 record) for the capsule from point o toward c, radius r,
// lengthened by r past both ends; false for a degenerate one.
inline bool segment(::gamecore::ClothCylinderCollider& e, const float* oIn, const float* c, float r) {
    float z[3] = {oIn[0] - c[0], oIn[1] - c[1], oIn[2] - c[2]};
    const float len = std::sqrt(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    if (len < 1e-4f || !(r > 0.0f))
        return false;
    for (float& k : z)
        k /= len;
    const float o[3] = {oIn[0] + r * z[0], oIn[1] + r * z[1], oIn[2] + r * z[2]};
    float x[3] = {std::fabs(z[0]) < 0.9f ? 1.0f : 0.0f, std::fabs(z[0]) < 0.9f ? 0.0f : 1.0f, 0.0f};
    const float d = x[0] * z[0] + x[1] * z[1] + x[2] * z[2];
    for (int k = 0; k < 3; ++k)
        x[k] -= d * z[k];
    const float xl = std::sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
    for (float& k : x)
        k /= xl;
    const float y[3] = {z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0]};
    const float* axes[3] = {x, y, z};
    std::memset(&e, 0, sizeof e);
    for (int a = 0; a < 3; ++a) {
        for (int k = 0; k < 3; ++k) {
            e.toWorld[a][k] = axes[a][k];
            e.toLocal[k][a] = axes[a][k];
        }
        e.toLocal[3][a] = -(o[0] * axes[a][0] + o[1] * axes[a][1] + o[2] * axes[a][2]);
    }
    e.toWorld[3][0] = o[0];
    e.toWorld[3][1] = o[1];
    e.toWorld[3][2] = o[2];
    e.toWorld[3][3] = 1.0f;
    e.toLocal[3][3] = 1.0f;
    e.radiusSq = r * r;
    e.zLimit = -(len + 2.0f * r);
    return true;
}

// ---------------------------------------------------------------- contacts

// A PS2 block for the push-alone copy, kept and grown as needed.
inline std::uint32_t contactScratch(std::uint32_t bytes) {
    static std::uint32_t at = 0, size = 0;
    if (bytes > size) {
        if (at != 0)
            ::kernel::iosFree(ps2ptr<void>(at));
        void* const m = ::kernel::iosMallocAlign(::kernel::rootPtn, bytes, 0x10);
        at = m != nullptr ? addrOf(m) : 0;
        size = m != nullptr ? bytes : 0;
    }
    return at;
}
// The head of contactScratch's push-alone copy: the chain, its definition and the anchor row the call reads; the
// strand records follow it, then the nodes.
struct ContactChainCopy {
    ::manager::ClothChain chain;
    ::manager::ClothChainDef def;
    std::uint8_t padC4[0xC];
    ::manager::ClothStrandAnchorDef anchor;
    std::uint8_t padF4[0xC];
};
static_assert(offsetof(ContactChainCopy, chain) == 0x0);
static_assert(offsetof(ContactChainCopy, def) == 0x90);
static_assert(offsetof(ContactChainCopy, anchor) == 0xD0);
static_assert(sizeof(ContactChainCopy) == 0x100);
// Before a minotaurClothConstraint call on chain record raw: its nodes, and where the call's push alone puts them. The
// push alone is minotaurClothConstraint itself on a copy of the nodes whose strand limit (+8 of the strand table's
// first entry, the inverse rest length the call compares against) is 0, so its rest-length pull never fires; each
// node's push reads only that node, so the copy's pushes are the call's own, before its pull.
inline bool contactsBefore(std::uint8_t* raw, const ::gamecore::ClothColliderSet* set, ContactRun& r) {
    const auto* ch = reinterpret_cast<const ::manager::ClothChain*>(raw);
    const auto* d = ps2ptr<const ::manager::ClothChainDef>(static_cast<std::uint32_t>(ch->clothDef));
    r.chain = addrOf(raw);
    r.strands = d->strandCount;
    r.nodes = d->nodeCount;
    if (r.strands <= 0 || r.nodes <= 1 || r.strands * r.nodes > 4096 || set->count <= 0 || set->count > 2)
        return false;
    const std::size_t per = static_cast<std::size_t>(r.nodes) * 4;
    r.before.assign(per * static_cast<std::size_t>(r.strands), 0.0f);
    const auto* sr = ps2ptr<const ::manager::ClothStrand>(static_cast<std::uint32_t>(ch->strands));
    for (int s = 0; s < r.strands; ++s)
        std::memcpy(&r.before[per * static_cast<std::size_t>(s)],
                    ps2ptr<const float>(static_cast<std::uint32_t>(sr[s].curPositions)), per * sizeof(float));
    const std::uint32_t nodeAt = static_cast<std::uint32_t>(sizeof(ContactChainCopy)) +
                                 ((static_cast<std::uint32_t>(r.strands) * 0x18u + 0xFu) & ~0xFu);
    const std::uint32_t a = contactScratch(nodeAt + static_cast<std::uint32_t>(r.before.size() * sizeof(float)));
    if (a == 0)
        return false;
    std::memset(ps2ptr<void>(a), 0, nodeAt);
    ContactChainCopy* const copy = ps2ptr<ContactChainCopy>(a);
    auto* sc = &copy->chain;
    sc->clothDef = static_cast<std::int32_t>(a + offsetof(ContactChainCopy, def));
    sc->strands = static_cast<std::int32_t>(a + sizeof(ContactChainCopy));
    auto* sd = &copy->def;
    sd->strandCount = r.strands;
    sd->nodeCount = r.nodes;
    sd->strandAnchorTable = static_cast<std::int32_t>(a + offsetof(ContactChainCopy, anchor));
    auto* sa = &copy->anchor;
    sa->segmentLength =
        ps2ptr<const ::manager::ClothStrandAnchorDef>(static_cast<std::uint32_t>(d->strandAnchorTable))->segmentLength;
    sa->invSegmentLength = 0.0f;
    auto* ss = ps2ptr<::manager::ClothStrand>(a + static_cast<std::uint32_t>(sizeof(ContactChainCopy)));
    for (int s = 0; s < r.strands; ++s)
        ss[s].curPositions = static_cast<std::int32_t>(
            a + nodeAt + static_cast<std::uint32_t>(per * sizeof(float)) * static_cast<std::uint32_t>(s));
    std::memcpy(ps2ptr<void>(a + nodeAt), r.before.data(), r.before.size() * sizeof(float));
    ::gamecore::minotaurClothConstraint(ps2ptr<std::uint8_t>(a), nullptr,
                                        const_cast<::gamecore::ClothColliderSet*>(set));
    r.pushed.assign(ps2ptr<const float>(a + nodeAt), ps2ptr<const float>(a + nodeAt) + r.before.size());
    return true;
}
// After the call: each node after a strand's first against each cylinder of the set, when it lies within the
// cylinder's length before or after the call (elsewhere the call does not push it); colliderAt[k] numbers cylinder k.
inline void contactsAfter(const std::uint8_t* raw, const ::gamecore::ClothColliderSet* set, const ContactRun& r,
                          const int* colliderAt, std::vector<Contact>& out) {
    const auto* ch = reinterpret_cast<const ::manager::ClothChain*>(raw);
    const auto* sr = ps2ptr<const ::manager::ClothStrand>(static_cast<std::uint32_t>(ch->strands));
    const std::size_t per = static_cast<std::size_t>(r.nodes) * 4;
    for (int s = 0; s < r.strands; ++s) {
        const float* now = ps2ptr<const float>(static_cast<std::uint32_t>(sr[s].curPositions));
        for (int i = 1; i < r.nodes; ++i) {
            const std::size_t at = per * static_cast<std::size_t>(s) + static_cast<std::size_t>(i) * 4;
            for (int k = 0; k < set->count; ++k) {
                const ::gamecore::ClothCylinderCollider& e = set->colliders[k];
                const auto local = [&e](const float* p) {
                    return ::vu0::mat4_mul_vec4(::vu0::load(e.toLocal[0]), ::vu0::load(e.toLocal[1]),
                                                ::vu0::load(e.toLocal[2]), ::vu0::load(e.toLocal[3]), ::vu0::load(p));
                };
                const ::vu0::vec4f lb = local(&r.before[at]), lp = local(&r.pushed[at]), la = local(now + i * 4);
                const bool inB = e.zLimit < lb.z && lb.z < 0.0f, inA = e.zLimit < la.z && la.z < 0.0f;
                if (!inB && !inA)
                    continue;
                Contact c;
                c.strand = s;
                c.node = i;
                c.collider = colliderAt[k];
                c.along = -lb.z;
                c.alongAfter = -la.z;
                c.length = -e.zLimit;
                c.radius = std::sqrt(e.radiusSq);
                c.before = std::sqrt(lb.x * lb.x + lb.y * lb.y);
                c.pushed = std::sqrt(lp.x * lp.x + lp.y * lp.y);
                c.after = std::sqrt(la.x * la.x + la.y * la.y);
                out.push_back(c);
            }
        }
    }
}
// The watch on the game's own calls (the robes', a converted skirt's legs): host hooks before and after
// minotaurClothConstraint, keeping each chain's last call; a call the host makes itself is passed by.
inline std::uint8_t* hookArg(const Frame& f, int i) {
    return static_cast<std::uint8_t*>(::kernel::platform::modhook::addrToHost(static_cast<std::uint64_t>(f.args[i].i)));
}
inline bool hookContactBefore(Frame& f) {
    State& s = st();
    s.pendingOk = false;
    if (s.contactBusy != 0)
        return false;
    std::uint8_t* const raw = hookArg(f, 0);
    const auto* set = reinterpret_cast<const ::gamecore::ClothColliderSet*>(hookArg(f, 2));
    if (raw == nullptr || set == nullptr)
        return false;
    ++s.contactBusy;
    s.pendingOk = contactsBefore(raw, set, s.pending);
    --s.contactBusy;
    return false;
}
inline bool hookContactAfter(Frame& f) {
    State& s = st();
    if (s.contactBusy != 0 || !s.pendingOk)
        return false;
    s.pendingOk = false;
    const std::uint8_t* const raw = hookArg(f, 0);
    const auto* set = reinterpret_cast<const ::gamecore::ClothColliderSet*>(hookArg(f, 2));
    if (raw == nullptr || set == nullptr || addrOf(raw) != s.pending.chain)
        return false;
    GameContacts& g = s.games[s.pending.chain];
    ++g.steps;
    g.contacts.clear();
    static const int kAt[2] = {0, 1};
    contactsAfter(raw, set, s.pending, kAt, g.contacts);
    return false;
}
inline void contactWatch() {
    if (st().contactWatch)
        return;
    st().contactWatch = ::kernel::platform::modHooksSetHost("minotaurClothConstraint", &hookContactBefore) &&
                        ::kernel::platform::modHooksSetHostAfter("minotaurClothConstraint", &hookContactAfter);
}
inline void contactsOut(const std::vector<Contact>& cs, std::size_t most, std::vector<double>& out) {
    const std::size_t n = std::min(cs.size(), most);
    out.push_back(static_cast<double>(n));
    for (std::size_t i = 0; i < n; ++i) {
        const Contact& c = cs[i];
        out.insert(out.end(),
                   {static_cast<double>(c.strand), static_cast<double>(c.node), static_cast<double>(c.collider),
                    c.along, c.alongAfter, c.length, c.radius, c.before, c.pushed, c.after});
    }
}

// The first step: the def, strand def and anchors written, the record built by InitClothChains, its nodes laid along
// the motion's pose (InitClothChains leaves them gathered on node 0).
inline bool build(Slot& s, Chain& c, ::manager::LayoutClass* lc) {
    const int last = c.bones.back();
    const int child = firstChild(s, last);
    float tipW[3], j0[3];
    posePos(last, j0);
    if (child >= 0) {
        posePos(child, tipW);
    } else {
        float pj[3];
        posePos(c.bones[c.bones.size() - 2], pj);
        for (int k = 0; k < 3; ++k)
            tipW[k] = j0[k] + (j0[k] - pj[k]);
    }
    if (dist3(tipW, j0) < 1e-4f)
        return false;
    toLocal(last, tipW, c.tipLocal);
    std::vector<float> j;
    poseJoints(c, j);
    float total = 0;
    for (std::size_t i = 0; i + 3 < j.size(); i += 3)
        total += dist3(&j[i], &j[i + 3]);
    if (!(total > 1e-4f))
        return false;
    void* const mem = ::kernel::iosMallocAlign(::kernel::rootPtn, kBlockBytes, 0x10);
    if (mem == nullptr)
        return false;
    c.block = addrOf(mem);
    std::memset(mem, 0, kBlockBytes);
    auto* def = ps2ptr<::manager::ClothChainDef>(c.block + kDefOff);
    def->chainType = 1;
    def->chainSubType = 1;  // no child objects (InitClothChains' type-1 arm returns 0 for it)
    def->strandCount = 1;
    def->nodeCount = c.nodes;
    def->strandAnchorTable = static_cast<std::int32_t>(c.block + kRowOff);
    wr(c.block + kDefOff + 0x24u, 0xFFFFFFFFu);
    writeDef(c);
    auto* row = ps2ptr<::manager::ClothStrandAnchorDef>(c.block + kRowOff);
    row->segmentLength = total / static_cast<float>(c.nodes - 1);
    row->invSegmentLength = 1.0f / row->segmentLength;
    row->rootAnchorCount = 1;
    row->rootAnchors = static_cast<std::int32_t>(c.block + kRootOff);
    row->pullAnchorCount = 1;
    row->pullAnchors = static_cast<std::int32_t>(c.block + kPullOff);
    auto* root = ps2ptr<::manager::ClothAnchor>(c.block + kRootOff);
    root->node = c.bones.front();
    root->weightedLocalPos[3] = 1.0f;
    auto* pull = ps2ptr<::manager::ClothAnchor>(c.block + kPullOff);
    pull->node = last;
    for (int k = 0; k < 3; ++k)
        pull->weightedLocalPos[k] = c.tipLocal[k];
    pull->weightedLocalPos[3] = 1.0f;

    auto* chain = ps2ptr<::manager::ClothChain>(c.block + kChainOff);
    const std::uint32_t keepPal = lc->nodeMatrices4.addr, keepWind = lc->geoDynamics.addr;
    lc->nodeMatrices4.addr = static_cast<std::uint32_t>(host().pm[0]);
    if (keepWind == 0)
        lc->geoDynamics.addr = c.block + kWindOff;
    ::manager::InitClothChains(chain, ::kernel::rootPtn, ps2ptr<::manager::ClothChainDef>(c.block + kDefOff),
                               static_cast<std::int32_t>(s.obj));
    lc->nodeMatrices4.addr = keepPal;
    lc->geoDynamics.addr = keepWind;
    c.mem = static_cast<std::uint32_t>(chain->strands) - static_cast<std::uint32_t>(c.nodes) * 0x40u;
    // Lay node i at i segment lengths along the motion's joints, in both position buffers.
    const auto* sr = ps2ptr<::manager::ClothStrand>(static_cast<std::uint32_t>(chain->strands));
    for (int i = 0; i < c.nodes; ++i) {
        float want = row->segmentLength * static_cast<float>(i), at = 0;
        float p[3] = {j[j.size() - 3], j[j.size() - 2], j[j.size() - 1]};
        for (std::size_t k = 0; k + 3 < j.size(); k += 3) {
            const float l = dist3(&j[k], &j[k + 3]);
            if (want <= at + l || k + 6 >= j.size()) {
                const float f = l > 1e-6f ? std::fmin(1.0f, (want - at) / l) : 0.0f;
                for (int a = 0; a < 3; ++a)
                    p[a] = j[k + a] + f * (j[k + 3 + a] - j[k + a]);
                break;
            }
            at += l;
        }
        for (std::uint32_t buf : {static_cast<std::uint32_t>(sr->posBufA), static_cast<std::uint32_t>(sr->posBufB)}) {
            float* n = ps2ptr<float>(buf + static_cast<std::uint32_t>(i) * 16u);
            n[0] = p[0];
            n[1] = p[1];
            n[2] = p[2];
            n[3] = 1.0f;
        }
    }
    c.built = true;
    return true;
}

inline void release(Chain& c) {
    if (c.mem != 0)
        ::kernel::iosFree(ps2ptr<void>(c.mem));
    if (c.block != 0)
        ::kernel::iosFree(ps2ptr<void>(c.block));
    c.mem = c.block = 0;
    c.built = false;
}

// One step of a built chain, as GetClothDynamics steps one: the buffers swapped, ClothForceDrive with gravity,
// ClothConstraintSolve, the colliders, ClothVelocityIntegrate. The wind is the body's own record, else a still one; a
// mod's air goes in that still record as GetLayoutClassWindGeometry fills one (+0x70 the wind, +0x84 its speed
// against the body's velocity) and is stepped in place of the body's.
inline void step(Slot& s, Chain& c, ::manager::LayoutClass* lc, float dt, float coef) {
    writeDef(c);
    auto* chain = ps2ptr<::manager::ClothChain>(c.block + kChainOff);
    std::uint8_t* const raw = reinterpret_cast<std::uint8_t*>(chain);
    const std::uint32_t keepPal = lc->nodeMatrices4.addr, keepWind = lc->geoDynamics.addr;
    lc->nodeMatrices4.addr = static_cast<std::uint32_t>(host().pm[0]);
    auto* still = ps2ptr<::manager::GeoDynamics>(c.block + kWindOff);
    if (c.hasAir) {
        float d[3];
        for (int k = 0; k < 3; ++k) {
            still->wind[k] = c.air[k];
            d[k] = c.air[k] - lc->velocity[k];
        }
        still->wind[3] = 0.0f;
        still->windSpeedAgainstVelocity = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    } else {
        std::memset(still, 0, sizeof *still);
    }
    if (keepWind == 0 || c.hasAir)
        lc->geoDynamics.addr = c.block + kWindOff;
    c.ownWind = lc->geoDynamics.addr == keepWind;
    {
        const ::manager::GeoDynamics* const w = lc->geoDynamics.get();
        for (int k = 0; k < 3; ++k)
            c.wind[k] = w->wind[k];
        c.wind[3] = w->windSpeedAgainstVelocity;
    }
    const std::uint8_t flip = static_cast<std::uint8_t>((chain->bufFlip + 1) & 1);
    chain->bufFlip = flip;
    auto* sr = ps2ptr<::manager::ClothStrand>(static_cast<std::uint32_t>(chain->strands));
    sr->curPositions = flip != 0 ? sr->posBufB : sr->posBufA;
    sr->prevPositions = flip != 0 ? sr->posBufA : sr->posBufB;
    ::manager::ClothForceDrive(dt, raw, lc, 1);
    const bool carrying = c.held && c.weight > 0.0f && c.heldNode >= 1 && c.heldNode < c.nodes;
    float* const nd = ps2ptr<float>(static_cast<std::uint32_t>(sr->curPositions));
    const float seg = ps2ptr<const ::manager::ClothStrandAnchorDef>(c.block + kRowOff)->segmentLength;
    float bob[3] = {0, 0, 0};
    if (carrying) {
        carry(c, nd, seg);
        for (int k = 0; k < 3; ++k)
            bob[k] = nd[c.heldNode * 4 + k];
    }
    ::manager::ClothConstraintSolve(raw, reinterpret_cast<const std::uint8_t*>(lc));
    if (carrying)
        carryAfter(c, nd, seg, bob);
    c.capsules.clear();
    c.contacts.clear();
    for (std::size_t i = 0; i < c.cols.size(); i += 2) {
        alignas(16)::gamecore::ClothColliderSet set{};
        int n = 0, at[2] = {0, 0};
        for (std::size_t k = i; k < c.cols.size() && k < i + 2; ++k) {
            const Collider& col = c.cols[k];
            float a[3], b[3];
            posePos(col.a, a);
            posePos(col.b, b);
            c.capsules.insert(c.capsules.end(), {a[0], a[1], a[2], b[0], b[1], b[2], col.r * s.scale});
            at[n] = static_cast<int>(k);
            n += segment(set.colliders[n], a, b, col.r * s.scale) ? 1 : 0;
        }
        set.count = n;
        if (n > 0) {
            ContactRun run;
            ++st().contactBusy;
            const bool measured = contactsBefore(raw, &set, run);
            ::gamecore::minotaurClothConstraint(raw, nullptr, &set);
            --st().contactBusy;
            if (measured)
                contactsAfter(raw, &set, run, at, c.contacts);
        }
    }
    ::manager::ClothVelocityIntegrate(coef, raw);
    lc->nodeMatrices4.addr = keepPal;
    lc->geoDynamics.addr = keepWind;
}

// The turn lay gives bone i of the chain: about `ax` through its joint by `rad` (poseRotate's arguments).
struct LayTurn {
    float ax[3] = {0, 0, 0};
    float rad = 0;
    bool ok = false;
};
// Where bone i's child joint should go: `want` along the nodes' line (run: each node's distance along it).
inline void layTarget(const Chain& c, float want, float t[3]) {
    const std::vector<float>& run = c.layRun;
    t[0] = c.simNodes[c.simNodes.size() - 3];
    t[1] = c.simNodes[c.simNodes.size() - 2];
    t[2] = c.simNodes.back();
    for (int n = 1; n < c.nodes; ++n) {
        if (want <= run[static_cast<std::size_t>(n)] || n == c.nodes - 1) {
            const float l = run[static_cast<std::size_t>(n)] - run[static_cast<std::size_t>(n - 1)];
            const float f = l > 1e-6f ? std::fmin(1.0f, (want - run[static_cast<std::size_t>(n - 1)]) / l) : 0.0f;
            for (int a = 0; a < 3; ++a)
                t[a] = c.simNodes[(n - 1) * 3 + a] + f * (c.simNodes[n * 3 + a] - c.simNodes[(n - 1) * 3 + a]);
            return;
        }
    }
}
inline LayTurn layTurn(const float o[3], const float cur[3], const float t[3]) {
    LayTurn r;
    const float u[3] = {cur[0] - o[0], cur[1] - o[1], cur[2] - o[2]}, w[3] = {t[0] - o[0], t[1] - o[1], t[2] - o[2]};
    const float lu = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    const float lw = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
    if (lu < 1e-6f || lw < 1e-6f)
        return r;
    r.ax[0] = u[1] * w[2] - u[2] * w[1];
    r.ax[1] = u[2] * w[0] - u[0] * w[2];
    r.ax[2] = u[0] * w[1] - u[1] * w[0];
    r.rad = std::acos(std::fmax(-1.0f, std::fmin(1.0f, (u[0] * w[0] + u[1] * w[1] + u[2] * w[2]) / (lu * lw))));
    r.ok = true;
    return r;
}
// lay's turns worked out on the chain's joints alone and the matrices rebuilt once: each bone's turn carries the
// bones and tip after it about its joint, as the rebuild would (the turn is about a world axis through the joint).
// False, with the pose as the motion left it, when the convention is not known yet or a rebuilt bone misses the frame
// worked out for it (lay then turns the bones one rebuild at a time).
inline bool layOnce(Chain& c, float simLen) {
    if (host().poseConv < 0)
        return false;
    const std::size_t m = c.bones.size();
    c.layPos.resize((m + 1) * 3);
    c.layRows.resize(m);
    c.layQuat.resize(m * 4);
    for (std::size_t i = 0; i < m; ++i) {
        posePos(c.bones[i], &c.layPos[i * 3]);
        c.layRows[i] = rowsOfMatrix(poseMatrix(c.bones[i]));
        std::memcpy(&c.layQuat[i * 4], poseQuat(c.bones[i]), 4 * sizeof(float));
    }
    toWorld(c.bones.back(), c.tipLocal, &c.layPos[m * 3]);
    const std::vector<float>& share = c.layShare;
    for (std::size_t i = 0; i < m; ++i) {
        float t[3];
        layTarget(c, share[i + 1] / share[m] * simLen, t);
        const float* o = &c.layPos[i * 3];
        const LayTurn tr = layTurn(o, &c.layPos[(i + 1) * 3], t);
        if (!tr.ok)
            continue;
        const float l = std::sqrt(tr.ax[0] * tr.ax[0] + tr.ax[1] * tr.ax[1] + tr.ax[2] * tr.ax[2]);
        if (!(l > 1e-6f) || !std::isfinite(tr.rad) || std::fabs(tr.rad) < 1e-7f)
            continue;
        const float x = tr.ax[0] / l, y = tr.ax[1] / l, z = tr.ax[2] / l, co = std::cos(tr.rad), sn = std::sin(tr.rad),
                    k = 1 - co;
        // poseRotate's rotation: Rodrigues for column vectors, transposed for the game's rows.
        const M3 col = {k * x * x + co,     k * x * y - sn * z, k * x * z + sn * y, k * x * y + sn * z, k * y * y + co,
                        k * y * z - sn * x, k * x * z - sn * y, k * y * z + sn * x, k * z * z + co};
        const M3 W = m3t(col);
        const M3& M = c.layRows[i];
        float* const qp = poseQuat(c.bones[i]);
        const float q0[4] = {qp[0], qp[1], qp[2], qp[3]};
        const M3 R = rowsOfQuat(q0);
        const M3 want = m3mul(M, W);
        const M3 R2 = host().poseConv == 0 ? m3mul(m3mul(want, m3t(M)), R) : m3mul(m3mul(R, m3t(M)), want);
        float q[4];
        quatOfRows(R2, q);
        std::memcpy(qp, q, sizeof q);
        // The bones and tip after it turn with it, about its joint.
        const float o0[3] = {o[0], o[1], o[2]};
        for (std::size_t j = i + 1; j <= m; ++j) {
            float* p = &c.layPos[j * 3];
            const float d[3] = {p[0] - o0[0], p[1] - o0[1], p[2] - o0[2]};
            for (int a = 0; a < 3; ++a)
                p[a] = o0[a] + d[0] * W[a] + d[1] * W[3 + a] + d[2] * W[6 + a];
        }
        for (std::size_t j = i; j < m; ++j)
            c.layRows[j] = j == i ? want : m3mul(c.layRows[j], W);
    }
    poseBuild();
    for (std::size_t i = 0; i < m; ++i)
        if (const float miss = m3diff(rowsOfMatrix(poseMatrix(c.bones[i])), c.layRows[i]); miss > 1e-2f) {
            for (std::size_t j = 0; j < m; ++j)
                std::memcpy(poseQuat(c.bones[j]), &c.layQuat[j * 4], 4 * sizeof(float));
            poseBuild();
            static int s_missed = 0;
            if ((++s_missed & (s_missed - 1)) == 0)
                std::fprintf(stderr,
                             "[cloth] chain %d: the turned bones rebuilt once miss bone %d by %.4f; turned one "
                             "rebuild at a time (%d times)\n",
                             c.id, c.bones[i], static_cast<double>(miss), s_missed);
            return false;
        }
    return true;
}

// Each bone of the chain turned (base first) so that its child joint lies on the nodes' line at the same share of
// the length as in the motion.
inline void lay(Chain& c) {
    auto* chain = ps2ptr<::manager::ClothChain>(c.block + kChainOff);
    const auto* sr = ps2ptr<::manager::ClothStrand>(static_cast<std::uint32_t>(chain->strands));
    const float* nd = ps2ptr<float>(static_cast<std::uint32_t>(sr->curPositions));
    c.simNodes.assign(static_cast<std::size_t>(c.nodes) * 3, 0.0f);
    for (int i = 0; i < c.nodes; ++i)
        for (int k = 0; k < 3; ++k)
            c.simNodes[static_cast<std::size_t>(i) * 3 + k] = nd[i * 4 + k];
    poseJoints(c, c.motion);
    const std::vector<float>& j = c.motion;
    const std::size_t m = c.bones.size();
    std::vector<float>& share = c.layShare;
    share.assign(m + 1, 0.0f);
    for (std::size_t i = 0; i < m; ++i)
        share[i + 1] = share[i] + dist3(&j[i * 3], &j[i * 3 + 3]);
    std::vector<float>& run = c.layRun;
    run.assign(static_cast<std::size_t>(c.nodes), 0.0f);
    for (int i = 1; i < c.nodes; ++i)
        run[static_cast<std::size_t>(i)] =
            run[static_cast<std::size_t>(i - 1)] + dist3(&c.simNodes[(i - 1) * 3], &c.simNodes[i * 3]);
    const float simLen = run.back();
    for (int k = 0; k < 3; ++k)
        c.target[k] = j[m * 3 + k];
    if (!(share[m] > 1e-6f) || !(simLen > 1e-6f))
        return;
    if (layOnce(c, simLen)) {
        poseJoints(c, c.joints);
        return;
    }
    for (std::size_t i = 0; i < m; ++i) {
        const float want = share[i + 1] / share[m] * simLen;
        float t[3] = {c.simNodes[c.simNodes.size() - 3], c.simNodes[c.simNodes.size() - 2], c.simNodes.back()};
        for (int n = 1; n < c.nodes; ++n) {
            if (want <= run[static_cast<std::size_t>(n)] || n == c.nodes - 1) {
                const float l = run[static_cast<std::size_t>(n)] - run[static_cast<std::size_t>(n - 1)];
                const float f = l > 1e-6f ? std::fmin(1.0f, (want - run[static_cast<std::size_t>(n - 1)]) / l) : 0.0f;
                for (int a = 0; a < 3; ++a)
                    t[a] = c.simNodes[(n - 1) * 3 + a] + f * (c.simNodes[n * 3 + a] - c.simNodes[(n - 1) * 3 + a]);
                break;
            }
        }
        float o[3], cur[3];
        posePos(c.bones[i], o);
        if (i + 1 < m)
            posePos(c.bones[i + 1], cur);
        else
            toWorld(c.bones[i], c.tipLocal, cur);
        float u[3] = {cur[0] - o[0], cur[1] - o[1], cur[2] - o[2]}, w[3] = {t[0] - o[0], t[1] - o[1], t[2] - o[2]};
        const float lu = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
        const float lw = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
        if (lu < 1e-6f || lw < 1e-6f)
            continue;
        const float ax[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]};
        const float cosA = std::fmax(-1.0f, std::fmin(1.0f, (u[0] * w[0] + u[1] * w[1] + u[2] * w[2]) / (lu * lw)));
        poseRotate(c.bones[i], ax, std::acos(cosA));
    }
    poseJoints(c, c.joints);
}

// Whether a chain the player's weight swings (a rope) exists: the control walk's hook is then on for
// ropeBeforeWalk.
inline bool ropeHoldWanted() {
    for (const auto& kv : st().chains)
        if (kv.second.weight > 0.0f)
            return true;
    return false;
}
// Before the player's control walk (collisionSubtaskDispatch, the rest spots' host hook): while he is catching or
// holding a chain his weight swings, the stick the walk reads (its +0x80 input block and the turn toward the stick) is
// still, so the GRIP and HANG rows that climb along a surface or swing the body under the hands do not run; and while
// he holds it, his geometry pointer is put back where the grab left it (its triangle of the rope's collision, which the
// bones carry), so the catch's height revise and the hang's start do not slide his hands along the rope. He only holds
// on and lets go.
inline void ropeBeforeWalk(::manager::CharacterClass* cc) {
    const std::uint32_t p = playerObj();
    if (cc == nullptr || p == 0 || cc != ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p)))
        return;
    for (auto& kv : st().chains) {
        Chain& c = kv.second;
        if (c.weight > 0.0f && (c.catching || c.held)) {
            cc->controlDef.stickLengthSq = 0.0f;
            cc->controlDef.stickX = 0.0f;
            cc->controlDef.stickY = 0.0f;
            // The stick's direction (+0x90) and the turn toward it (computeSecureParentLinkInfo's, worked out before
            // this hook) as a tick with the stick let go leaves them: the default block's direction, no turn.
            std::memcpy(cc->controlDef.pad90,
                        ps2ptr<const std::uint8_t>(::cell::manager::playableCtrlStatusDefault + 0x10u),
                        sizeof cc->controlDef.pad90);
            cc->controlDef.turnYAngleValid = 0;
            cc->controlDef.turnYAngle = 0.0f;
            ::manager::LayoutClass* const plc = lcOf(p);
            if (c.held && c.pinned && plc != nullptr) {
                const ::manager::GeometryPointer& now = plc->geometryPointer;
                if (now.object == c.pin.object && now.state >= ::manager::kGeoPtrCollisionNodeLocal &&
                    now.state <= ::manager::kGeoPtrCollisionZNormal)
                    plc->geometryPointer = c.pin;
            }
            if (c.held) {
                // The rope hangs free: he takes the game's own free hang, the one under an overhang (GRIP2 and
                // GRIP2_Y_REVISE row 9 to HANG2_GRIP2_START, HANG2_GRIP2 row 3 keeping it: the held surface's slope
                // in 135..270, grab held, the left hand gripping), not the wall grip a tube's sides give (row 2 of
                // HANG2_GRIP2 sends a slope under 135 back to GRIP2, and the rope's tube reads 35..160 as it swings).
                // With a wall in reach of his body (the bank on the swing back) HANG2_GRIP2 row 5 puts his feet on it
                // (hang3_to_hang, GRIP2): the rope then reads as a wall, so GRIP2 keeps them there instead of row 9
                // starting the hang again every few ticks.
                // A rope is no wall: his body's wall search finding the rope he holds (its end below his hands) is let
                // go, as the game lets a find go, or row 5 would plant his feet on it.
                if (cc->hColFindInfo.linked != 0 && cc->hColFindInfo.geometryPointer.object == c.pin.object)
                    ::manager::UnlinkSecureParentInfo(static_cast<std::int32_t>(addrOf(&cc->hColFindInfo)));
                c.wallFor = cc->hColFindInfo.linked != 0 ? kWallHold : std::max(0.0f, c.wallFor - c.dt);
                const bool wall = c.wallFor > 0.0f;
                cc->parentPlaneSlopeDegree = wall ? kWallSlope : kFreeHangSlope;
                if (const std::uint32_t lh = recordOf("ScriptCtrlDef_SCRPlayerLHandGrip"); lh != 0 && !wall)
                    ::manager::CharaCtrlSetScriptCtrlStatus(ps2ptr<void>(p), rd(lh + 4u));
            }
            return;
        }
    }
}

}  // namespace cl

inline void chainsPose(Slot& s) {
    ::manager::LayoutClass* const lc = lcOf(s.obj);
    ::manager::CharacterClass* const cc = cl::ccOf(s);
    if (lc == nullptr || cc == nullptr)
        return;
    for (auto& kv : cl::st().chains) {
        cl::Chain& c = kv.second;
        if (c.handle != s.handle)
            continue;
        if (!c.built && !cl::build(s, c, lc)) {
            std::fprintf(stderr, "[cloth] chain %d on colossus %d: could not be built\n", c.id, s.handle);
            c.bones.clear();
            continue;
        }
        if (c.bones.empty())
            continue;
        const float dt = cc->preprocessDeltaTime, coef = cc->preprocessInvDeltaTime;
        c.dt = dt;
        c.coef = coef;
        if (dt != 0.0f) {
            cl::holdRead(s, c, coef);
            cl::step(s, c, lc, dt, coef);
            ++c.steps;
        }
        cl::lay(c);
    }
}

inline void chainsDrop(Slot& s) {
    for (auto it = cl::st().chains.begin(); it != cl::st().chains.end();) {
        if (it->second.handle == s.handle) {
            cl::release(it->second);
            it = cl::st().chains.erase(it);
        } else {
            ++it;
        }
    }
    s.chains = false;
}

// A new chain on colossus s from first bone `from` to last bone `to`; "" when it is made, else why not.
inline std::string chainAdd(Slot& s, const std::string& owner, int from, int to, int nodes, const float v[5],
                            const std::vector<cl::Collider>& cols, int& id) {
    const std::vector<int> par = cl::parents(s);
    const int n = static_cast<int>(par.size());
    if (n == 0)
        return "the colossus has no skeleton yet";
    if (from < 0 || from >= n || to < 0 || to >= n)
        return "no skeleton node " + std::to_string(from < 0 || from >= n ? from : to);
    std::vector<int> bones;
    for (int b = to; b >= 0; b = par[static_cast<std::size_t>(b)]) {
        bones.insert(bones.begin(), b);
        if (b == from)
            break;
    }
    if (bones.empty() || bones.front() != from)
        return "node " + std::to_string(from) + " is not an ancestor of node " + std::to_string(to);
    if (bones.size() < 2 && cl::firstChild(s, to) < 0)
        return "a chain of one node needs a node below it";
    for (const cl::Collider& c : cols)
        if (c.a < 0 || c.a >= n || c.b < 0 || c.b >= n || !(c.r > 0.0f))
            return "a collider needs two skeleton nodes and a radius above 0";
    for (const auto& kv : cl::st().chains)
        if (kv.second.handle == s.handle)
            for (int b : kv.second.bones)
                for (int x : bones)
                    if (b == x)
                        return "node " + std::to_string(b) + " is already in chain " + std::to_string(kv.first);
    cl::Chain c;
    c.id = cl::st().nextId++;
    c.owner = owner;
    c.handle = s.handle;
    c.bones = bones;
    c.nodes = nodes > 0 ? std::max(2, std::min(64, nodes)) : static_cast<int>(bones.size()) + 1;
    for (int k = 0; k < 5; ++k)
        c.v[k] = std::isnan(v[k]) ? cl::kDefaults[k] : v[k];
    c.cols = cols;
    id = c.id;
    cl::st().chains[c.id] = c;
    s.chains = true;
    setPoseHooks();
    return "";
}

inline void chainsFromGroup(Slot& s) {
    std::vector<::kernel::platform::ModChainSpec> specs;
    if (!::kernel::platform::modGroupChains(s.object, specs))
        return;
    for (const auto& sp : specs) {
        std::vector<cl::Collider> cols;
        for (const auto& c : sp.colliders)
            cols.push_back({c.from, c.to, c.radius});
        int id = 0;
        const std::string why = chainAdd(s, "", sp.from, sp.to, sp.nodes, sp.v, cols, id);
        std::fprintf(stderr, "[cloth] %s: group chain %d -> %d: %s\n", s.object.c_str(), sp.from, sp.to,
                     why.empty() ? ("chain " + std::to_string(id)).c_str() : why.c_str());
    }
}

inline void chainRemove(std::map<int, cl::Chain>::iterator it) {
    const int handle = it->second.handle;
    cl::release(it->second);
    cl::st().chains.erase(it);
    bool any = false;
    for (const auto& kv : cl::st().chains)
        any = any || kv.second.handle == handle;
    if (Slot* const s = slotOf(handle); s != nullptr && !any) {
        s->chains = false;
        setPoseHooks();
    }
}

inline void clothWatch() {
    cl::hook();
}

inline bool clothOp(ColossusCall& c) {
    cl::State& s = cl::st();
    const std::vector<std::string> parts = cl::split(c.str);
    const std::string& owner = parts[0];
    cl::hook();
    if (c.op == "cl_list") {
        // per chain: obj, index, type, strands, nodes, segment, the five values, custom, tuned; names in outStr
        for (std::uint32_t obj : cl::liveObjects()) {
            ::manager::ClothWork* const w = lcOf(obj)->clothWork.get();
            for (int i = 0; i < w->chainCount; ++i) {
                const std::uint32_t def = static_cast<std::uint32_t>(w->chains.get()[i].clothDef);
                const auto* d = ps2ptr<const ::manager::ClothChainDef>(def);
                const auto* row =
                    ps2ptr<const ::manager::ClothStrandAnchorDef>(static_cast<std::uint32_t>(d->strandAnchorTable));
                c.out.insert(c.out.end(), {static_cast<double>(obj), static_cast<double>(i),
                                           static_cast<double>(d->chainType), static_cast<double>(d->strandCount),
                                           static_cast<double>(d->nodeCount), row->segmentLength});
                for (int k = 0; k < 5; ++k)
                    c.out.push_back(rdf(def + cl::kOffs[k]));
                c.out.push_back(w->customExecFunc != 0 ? 1 : 0);
                c.out.push_back(s.tunes.count(def) != 0 ? 1 : 0);
                const std::uint32_t name = rd(def + 0x30u);
                std::string nm;
                if (name >= 0x10000u)
                    for (const char* p = ps2ptr<const char>(name); *p != 0 && nm.size() < 48; ++p)
                        nm += (*p >= 32 && *p < 127 && *p != '\x1f') ? *p : '?';
                c.outStr += (c.outStr.empty() ? "" : "\x1f") + nm;
            }
        }
        return true;
    }
    if (c.op == "cl_tune") {
        const std::uint32_t obj = static_cast<std::uint32_t>(c.num.size() > 0 ? c.num[0] : 0);
        const int i = static_cast<int>(num(c, 1, -1));
        const ::manager::ClothChain* const ch = cl::gameChain(obj, i);
        if (ch == nullptr) {
            c.err = "no cloth chain " + std::to_string(i) + " on that object";
            return false;
        }
        const std::uint32_t def = static_cast<std::uint32_t>(ch->clothDef);
        auto t = s.tunes.find(def);
        if (t != s.tunes.end() && t->second.owner != owner) {
            c.err = "that chain is tuned by " + t->second.owner;
            return false;
        }
        if (t == s.tunes.end()) {
            cl::Tune nt{owner, obj, def, i, {}};
            for (int k = 0; k < 5; ++k)
                nt.orig[k] = rdf(def + cl::kOffs[k]);
            t = s.tunes.emplace(def, nt).first;
        }
        for (int k = 0; k < 5; ++k) {
            const float v = num(c, static_cast<std::size_t>(2 + k), cl::kNaN);
            if (!std::isnan(v))
                wrf(def + cl::kOffs[k], v);
        }
        return true;
    }
    if (c.op == "cl_reset" || c.op == "cl_forget") {
        const bool all = c.op == "cl_forget" || num(c, 0, -1) < 0;
        const std::uint32_t obj = static_cast<std::uint32_t>(c.num.size() > 0 && c.num[0] > 0 ? c.num[0] : 0);
        const int i = static_cast<int>(num(c, 1, -1));
        int n = 0;
        for (auto it = s.tunes.begin(); it != s.tunes.end();) {
            if (it->second.owner == owner && (all || (it->second.obj == obj && (i < 0 || it->second.chain == i)))) {
                cl::restore(it->second);
                it = s.tunes.erase(it);
                ++n;
            } else {
                ++it;
            }
        }
        if (c.op == "cl_forget")
            for (auto it = s.chains.begin(); it != s.chains.end();) {
                auto next = std::next(it);
                if (it->second.owner == owner && !owner.empty())
                    chainRemove(it);
                it = next;
            }
        c.out.push_back(n);
        return true;
    }
    if (c.op == "cl_nodes") {
        const ::manager::ClothChain* const ch =
            cl::gameChain(static_cast<std::uint32_t>(c.num.size() > 0 ? c.num[0] : 0), static_cast<int>(num(c, 1, -1)));
        if (ch == nullptr) {
            c.err = "no cloth chain on that object";
            return false;
        }
        const auto* d = ps2ptr<const ::manager::ClothChainDef>(static_cast<std::uint32_t>(ch->clothDef));
        const int strand = static_cast<int>(num(c, 2, 0));
        if (strand < 0 || strand >= d->strandCount) {
            c.err = "no strand " + std::to_string(strand + 1);
            return false;
        }
        const auto* sr = ps2ptr<const ::manager::ClothStrand>(static_cast<std::uint32_t>(ch->strands)) + strand;
        const float* nd = ps2ptr<const float>(static_cast<std::uint32_t>(sr->curPositions));
        for (int k = 0; k < d->nodeCount && k < 300; ++k)
            c.out.insert(c.out.end(), {nd[k * 4], nd[k * 4 + 1], nd[k * 4 + 2]});
        return true;
    }
    if (c.op == "cl_contacts") {
        // the constrained calls measured, then the contacts (a count, then 10 each, at most 100)
        cl::contactWatch();
        const ::manager::ClothChain* const ch =
            cl::gameChain(static_cast<std::uint32_t>(c.num.size() > 0 ? c.num[0] : 0), static_cast<int>(num(c, 1, -1)));
        if (ch == nullptr) {
            c.err = "no cloth chain on that object";
            return false;
        }
        const auto it = s.games.find(addrOf(ch));
        c.out.push_back(it != s.games.end() ? it->second.steps : 0);
        cl::contactsOut(it != s.games.end() ? it->second.contacts : std::vector<cl::Contact>{}, 100, c.out);
        return true;
    }
    if (c.op == "cl_chain" || c.op == "cl_skeleton" || c.op == "cl_chains") {
        Slot* const sl = slotOf(c.handle);
        if (sl == nullptr || sl->state != State::Ready || sl->obj == 0) {
            c.err = "colossus " + std::to_string(c.handle) + " is not ready";
            return false;
        }
        if (c.op == "cl_skeleton") {
            for (int p : cl::parents(*sl))
                c.out.push_back(p);
            return true;
        }
        if (c.op == "cl_chains") {
            for (const auto& kv : s.chains)
                if (kv.second.handle == c.handle)
                    c.out.push_back(kv.first);
            return true;
        }
        // nums: from, to, nodes, the five values (NaN: default), collider count, then from, to, radius each
        float v[5];
        for (int k = 0; k < 5; ++k)
            v[k] = num(c, static_cast<std::size_t>(3 + k), cl::kNaN);
        std::vector<cl::Collider> cols;
        const int nc = static_cast<int>(num(c, 8, 0));
        for (int k = 0; k < nc; ++k)
            cols.push_back({static_cast<int>(num(c, static_cast<std::size_t>(9 + k * 3), -1)),
                            static_cast<int>(num(c, static_cast<std::size_t>(10 + k * 3), -1)),
                            num(c, static_cast<std::size_t>(11 + k * 3), 0)});
        int id = 0;
        c.err = chainAdd(*sl, owner, static_cast<int>(num(c, 0, -1)), static_cast<int>(num(c, 1, -1)),
                         static_cast<int>(num(c, 2, 0)), v, cols, id);
        if (!c.err.empty())
            return false;
        cl::setAir(s.chains[id], c, static_cast<std::size_t>(9 + nc * 3));
        cl::setWeight(s.chains[id], c, static_cast<std::size_t>(9 + nc * 3));
        c.out.push_back(id);
        return true;
    }
    const auto it = s.chains.find(static_cast<int>(num(c, 0, -1)));
    if (it == s.chains.end()) {
        c.err = "no chain " + std::to_string(static_cast<int>(num(c, 0, -1)));
        return false;
    }
    cl::Chain& ch = it->second;
    if (c.op == "cl_set") {
        for (int k = 0; k < 5; ++k) {
            const float v = num(c, static_cast<std::size_t>(1 + k), cl::kNaN);
            if (!std::isnan(v))
                ch.v[k] = v;
        }
        cl::setAir(ch, c, 6);
        cl::setWeight(ch, c, 6);
        return true;
    }
    if (c.op == "cl_remove") {
        if (ch.owner != owner) {
            c.err = ch.owner.empty() ? "the chain is the group's" : "the chain is " + ch.owner + "'s";
            return false;
        }
        chainRemove(it);
        return true;
    }
    if (c.op == "cl_state") {
        // built, steps, handle, nodes, bones, the five values, target, dt, coef, own wind, the wind x3 and its speed,
        // air set, air x3, colliders, the hold (weight, held, held node, grabs, grip x3, its two distances, its place
        // along, its slip, push x3, the player's speed x3), then per collider its last step's joints x3 x2 and radius
        // (or none before the first step), then the contacts (a count, then 10 each, at most 40), then nodes x3, then
        // the bones' joints and tip x3
        c.out.insert(c.out.end(), {ch.built ? 1.0 : 0.0, static_cast<double>(ch.steps), static_cast<double>(ch.handle),
                                   static_cast<double>(ch.simNodes.size() / 3), static_cast<double>(ch.bones.size())});
        for (float x : ch.v)
            c.out.push_back(x);
        c.out.insert(c.out.end(), ch.target, ch.target + 3);
        c.out.insert(c.out.end(), {ch.dt, ch.coef, ch.ownWind ? 1.0 : 0.0});
        c.out.insert(c.out.end(), ch.wind, ch.wind + 4);
        c.out.push_back(ch.hasAir ? 1.0 : 0.0);
        c.out.insert(c.out.end(), ch.air, ch.air + 3);
        c.out.push_back(static_cast<double>(ch.cols.size()));
        c.out.insert(c.out.end(),
                     {ch.weight, ch.held ? 1.0 : 0.0, static_cast<double>(ch.heldNode), static_cast<double>(ch.grabs)});
        c.out.insert(c.out.end(), ch.grip, ch.grip + 3);
        c.out.insert(c.out.end(), {ch.gripRope, ch.gripMotion, ch.gripAlong, ch.gripSlip});
        c.out.insert(c.out.end(), ch.push, ch.push + 3);
        c.out.insert(c.out.end(), ch.pushFrom, ch.pushFrom + 3);
        c.out.push_back(static_cast<double>(ch.capsules.size() / 7));
        c.out.insert(c.out.end(), ch.capsules.begin(), ch.capsules.end());
        cl::contactsOut(ch.contacts, 40, c.out);
        c.out.insert(c.out.end(), ch.simNodes.begin(), ch.simNodes.end());
        if (ch.joints.size() == (ch.bones.size() + 1) * 3)
            c.out.insert(c.out.end(), ch.joints.begin(), ch.joints.end());
        return true;
    }
    c.err = "no cloth operation " + c.op;
    return false;
}

}  // namespace mod_colossus
}  // namespace gamecore
