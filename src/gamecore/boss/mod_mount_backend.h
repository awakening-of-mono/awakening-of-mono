#pragma once
// Mods: a game character as the mount in Agro's place, the game side of
// agro.mount / agro.unmount. Included at the end of mod_wildlife_backend.h. No ported body
// changes: the mount is Agro's own GameObject made again from her own def, so it is a horse in every table (her start
// function nico_horseRStart, her HorseWork, her scripts and control tables, gcGlobalVar.horseGroup). What changes is
// data, in the player's own loaded copy, and is put back by agro.unmount or when the mod is turned off:
//  - her def's skeleton, model and shadow references (def +0x0C, +0x14, +0x1C) are pointed at another character's
//    (the A-row word each reference reads through), and her mane cloth (+0x18) and skeleton blur (+0x10) are
//    dropped: both are bound to the horse's own nodes. Her collision (+0x20) stays: the mount rows of the player's
//    control tables test its attribute classes;
//  - control = "motions": each of the horse's records of her animation sheet (HORSE_COMMON, def +0xE0; the rider's
//    riding motions in it stay his) takes the loaded animation of the character's motion the mod maps it to, so each
//    horse motion the riding controller picks plays that motion. control = "colossus": the sheet stays hers, she is
//    held standing under the rider, and the body moves as the character moves in its fight, on its own motions by its
//    motion orient table, the pad asking for the keys its AI sends (mod_mount_body_backend.h);
//  - the rider sits on the mount's option node 0 (the seat the mount motions parent him to), which a host hook on
//    optionNodeParentChainAccum puts on a named node of the new skeleton plus an offset;
//  - with a speed other than 1, a host hook on GetCharaRootDynamics scales the mount's travel for that call (its
//    rootDynamicsMove, the motion's root travel the root dynamics mode moves the object by), and puts it back after.
// The character is a game character (object + stage + motion_stage) or a mod's asset group (group: an imported model
// whose motions carry their root travel, tools/import_gltf.py "root_motion").
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "../../kernel/pad/pad_backend.h"

namespace gamecore {
namespace mod_colossus {}  // namespace mod_colossus
}  // namespace gamecore
extern "C" std::int32_t CheckControlDef(std::int32_t obj, std::int32_t cc, std::int32_t def,
                                        std::int32_t childRef);  // character/check_control_def.h
namespace gamecore {
namespace mod_colossus {

struct MountPatch {
    std::uint32_t addr;
    std::uint32_t old;
};

struct Mount {
    enum class St { Off, Loading, Ready, Failed };
    St st = St::Off;
    std::string owner, object, seatNode, fallback, fallbackAdd, reason, group;
    int modelStage = -1, animStage = -1;
    float speed = 1.0f;  // the travel scale
    bool heldModel = false, heldAnim = false;
    float seatOff[3] = {0, 0, 0};
    float scale = 1.0f;
    bool autoScale = true;  // scale = the horse's root height / the character's
    bool seat = true;
    bool fallbackAddSet = false;
    int bridle = -1;  // the horse's bridle on the mount: 1 on, 0 off, -1 when its skeleton carries the horse's nodes
    bool bridleOn = false;
    bool drive = false;              // control = "colossus": the character's own motions, by its motion orient table
    float bridleFit[3] = {0, 0, 0};  // the bit's place on the mount's head node (its frame, model units, right side)
    bool bridleFitSet = false;
    std::vector<std::uint32_t> sigils;  // the character's weak-point textures, hidden while it is the mount
    std::vector<std::uint32_t> sigilsBefore;
    std::map<std::string, std::string> map;    // horse animation name -> the character's
    std::map<std::string, std::string> gaits;  // gait name -> the character's (expands to the horse names below)
    // control = "colossus" (mod_mount_body_backend.h): its motion orient sheets, the motions that stand for its
    // speeds, the orient keys by what they ask, each motion's play speed in its fight, the charge
    std::string orient, idleName, walkName, runName, backName, chargeName;
    std::map<std::string, std::string> keyNames;
    std::map<std::string, float> speeds;
    float chargeSpeed = 1.0f, chargeTime = 0.0f, blowRadius = 2.0f;
    int chargeBit = 9;  // the charge's pad button (the button context's bit numbering): L3 by default
    std::vector<std::string> blowNodes;
    std::uint32_t bridleLc = 0;  // the bridle's layout class while its reins are fitted to the mount
    float reinRest = 0.0f;       // a rein piece's length as its model is drawn (the chain's segment length on Agro)
    int reinFrameNode[2] = {-1, -1};  // the mount's nodes of the names of the horse's nodes 1 and 22
    int reinHead = -1;                // the mount's head node, while its reins lie on its model
    std::vector<MountPatch> patches;
    std::uint32_t gameObj = 0, def = 0, obj = 0;
    int seatIdx = -1, mapped = 0, fellBack = 0, animCount = 0, charAnims = 0;
    int seatLogs = 0;
    std::uint32_t geo = 0;
};
inline Mount& mount() {
    static Mount m;
    return m;
}

inline void mountPatch(std::uint32_t addr, std::uint32_t val) {
    Mount& m = mount();
    bool seen = false;
    for (const MountPatch& p : m.patches)
        seen = seen || p.addr == addr;
    if (!seen)
        m.patches.push_back({addr, rd(addr)});
    wr(addr, val);
}
inline void mountUnpatch() {
    Mount& m = mount();
    for (auto it = m.patches.rbegin(); it != m.patches.rend(); ++it)
        wr(it->addr, it->old);
    m.patches.clear();
}

// The A-row word a self-relative reference field reads its sheet through, or 0.
inline std::uint32_t refSlot(std::uint32_t field) {
    using ::kernel::ps2mem::isMapped;
    if (!isMapped(field, 4))
        return 0;
    const std::uint32_t back = rd(field) & ::kernel::ps2mem::kBackRefOffsetMask;
    return back != 0 && isMapped(field - back, 4) ? field - back : 0u;
}
inline const char* cstrAt(std::uint32_t a) {
    return a >= 0x10000u && ::kernel::ps2mem::isMapped(a, 1)
               ? reinterpret_cast<const char*>(static_cast<std::uintptr_t>(a))
               : "";
}
// "anim/horse_A_uma_walk.anb" -> "horse_A_uma_walk".
inline std::string animStem(const char* path) {
    std::string s(path);
    const std::size_t slash = s.rfind('/');
    if (slash != std::string::npos)
        s = s.substr(slash + 1);
    if (s.size() > 4 && s.compare(s.size() - 4, 4, ".anb") == 0)
        s.resize(s.size() - 4);
    return s;
}
// "horse_A_uma_walk" -> "horse_A_" (empty when the stem has no "_A_").
inline std::string animPrefix(const std::string& stem) {
    const std::size_t a = stem.find("_A_");
    return a != std::string::npos ? stem.substr(0, a + 3) : std::string();
}
// "anim/horse_A_uma_walk.anb" -> "uma_walk".
inline std::string animTail(const char* path) {
    const std::string s = animStem(path);
    return s.substr(animPrefix(s).size());
}
// The gait families agro.mount's `gaits` names, each the horse animations (HORSE_COMMON, without "horse_A_") the
// riding controller plays for it. A gait left out: `back`
// takes walk's, `stop` idle's; the others hold the fallback. `map` names single horse animations and wins.
struct MountGait {
    const char* gait;
    const char* inherit;  // the gait it takes when left out, or nullptr
    std::vector<const char*> horse;
};
inline const std::vector<MountGait>& mountGaits() {
    static const std::vector<MountGait> g = {
        {"idle",
         nullptr,
         {"uma_stand1", "uma_stand2", "uma_stand3", "uma_stand4", "uma_stand5", "uma_stand1_active1",
          "uma_stand1_active2", "uma_stand1_player", "uma_standing", "uma_standing_loop", "uma_stand_arrow_shoot",
          "uma_neigh", "uma_neigh_end", "uma_restive", "uma_surprise", "uma_dislike"}},
        {"walk", nullptr, {"uma_walk_start", "uma_walk"}},
        {"canter", nullptr, {"uma_run_n_start", "uma_run_n", "uma_run_n_from_walk"}},
        {"gallop",
         nullptr,
         {"uma_run_start", "uma_run", "uma_run2", "uma_run_from_run_n", "uma_run_dash_1", "uma_run_dash_2",
          "uma_run_dash_r1", "uma_run_dash_r2", "uma_run_dash_l1", "uma_run_dash_l2", "uma_run_wall_r",
          "uma_run_wall_l"}},
        {"stop",
         "idle",
         {"uma_walk_stop", "uma_run_n_stop", "uma_run_stop1", "uma_run_stop2", "uma_run_stop3", "uma_run_stop_r",
          "uma_run_stop_l", "uma_run_stop_wall_r", "uma_run_stop_wall_l"}},
        {"turn_l",
         nullptr,
         {"uma_turn_l_start", "uma_turn_l", "uma_turn_l_acute", "uma_turn_l_single_start", "uma_turn_l_single",
          "uma_turn_l_single_end", "uma_turn_l_walk", "uma_turn_l_walk_single"}},
        {"turn_r",
         nullptr,
         {"uma_turn_r_start", "uma_turn_r", "uma_turn_r_acute", "uma_turn_r_single_start", "uma_turn_r_single",
          "uma_turn_r_single_end", "uma_turn_r_walk", "uma_turn_r_walk_single", "uma_run_turn"}},
        {"back", "walk", {"uma_back_start", "uma_back", "uma_back_stop"}},
        {"jump", nullptr, {"uma_jump_over_start", "uma_jump_over", "uma_jump_over_fall", "uma_jump_land"}},
        {"fall", nullptr, {"uma_fall", "uma_down", "uma_down_fall", "uma_down_land"}},
    };
    return g;
}
inline bool isMountGait(const std::string& name) {
    for (const MountGait& g : mountGaits())
        if (name == g.gait)
            return true;
    return false;
}
// The gaits written into the horse-animation map, under the map's own entries.
inline void expandMountGaits(std::map<std::string, std::string>& map, const std::map<std::string, std::string>& gaits) {
    for (const MountGait& g : mountGaits()) {
        auto it = gaits.find(g.gait);
        if (it == gaits.end() && g.inherit != nullptr)
            it = gaits.find(g.inherit);
        if (it == gaits.end())
            continue;
        for (const char* h : g.horse)
            map.emplace(h, it->second);
    }
}

inline int skelNode(std::uint32_t skel, const std::string& name) {
    if (skel == 0)
        return -1;
    const int n = static_cast<int>(rd(skel + 4u));
    for (int i = 0; i < n && i < 256; ++i)
        if (name == cstrAt(rd(rd(skel + 8u) + static_cast<std::uint32_t>(i) * 64u)))
            return i;
    return -1;
}

// The rows GetCharacterClassOptionNodeGeo turns a root-parented option node by (quat_matrix_rows of the root quat):
// world = r0 * p.x + r1 * p.y + r2 * p.z + root. rootToWorld applies them, worldToRoot is the inverse (the rows are
// orthonormal).
inline void rootRows(const float q[4], float r[3][3]) {
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    r[0][0] = 1 - 2 * (y * y + z * z), r[0][1] = 2 * (x * y - z * w), r[0][2] = 2 * (z * x + y * w);
    r[1][0] = 2 * (x * y + z * w), r[1][1] = 1 - 2 * (x * x + z * z), r[1][2] = 2 * (y * z - x * w);
    r[2][0] = 2 * (z * x - y * w), r[2][1] = 2 * (y * z + x * w), r[2][2] = 1 - 2 * (x * x + y * y);
}
inline void rootToWorld(const float q[4], const float p[3], float o[3]) {
    float r[3][3];
    rootRows(q, r);
    for (int i = 0; i < 3; ++i)
        o[i] = r[0][i] * p[0] + r[1][i] * p[1] + r[2][i] * p[2];
}
inline void worldToRoot(const float q[4], const float v[3], float o[3]) {
    float r[3][3];
    rootRows(q, r);
    for (int j = 0; j < 3; ++j)
        o[j] = r[j][0] * v[0] + r[j][1] * v[1] + r[j][2] * v[2];
}
// The rein pieces as hookMountReins last scaled them (the bridle trace).
struct MountReinTrace {
    int pieces = 0;
    float rest = 0.0f, span[16] = {}, scale[16] = {};
};
inline MountReinTrace& mountReinTrace() {
    static MountReinTrace t;
    return t;
}
}  // namespace mod_colossus
}  // namespace gamecore
#include "mod_mount_body_backend.h"
namespace gamecore {
namespace mod_colossus {

// The game's weak-point textures (the sigils: weak_point_icon_*): their texture objects, in the order the texture
// list holds them. A colossus's boss pass scales their CLUT alpha by its weak points' glow; a mount has no boss pass.
inline std::vector<std::uint32_t> weakPointTextures() {
    std::vector<std::uint32_t> out;
    for (std::uint32_t node = static_cast<std::uint32_t>(::texObjListHead), n = 0; node != 0 && n < 8192; ++n) {
        const ::manager::TexListNode* const link = ps2ptr<const ::manager::TexListNode>(node);
        const ::manager::TexClutRecord* const rec = ps2ptr<const ::manager::TexClutRecord>(link->clutRecord);
        const ::manager::TexObject* const obj = ps2ptr<const ::manager::TexObject>(rec->texObject);
        const ::manager::NtoHeader* const hdr = ps2ptr<const ::manager::NtoHeader>(obj->ntoHeader);
        const std::uint32_t psm = hdr->format & ::manager::kNtoFormatPsmMask;
        const std::int32_t clutBytes =
            psm == ::manager::kGsPsmT8 || psm == ::manager::kGsPsmT8H                                    ? 1024
            : psm == ::manager::kGsPsmT4 || psm == ::manager::kGsPsmT4HL || psm == ::manager::kGsPsmT4HH ? 64
                                                                                                         : -1;
        if (clutBytes > 0 &&
            std::strncmp(reinterpret_cast<const char*>(hdr) + hdr->clutOffset + static_cast<std::uint32_t>(clutBytes),
                         "weak_point_icon", 15) == 0)
            out.push_back(rec->texObject);
        node = link->next;
    }
    return out;
}

// AOM_MOUNT_SEAT_TRACE=1: one "[mod-mount] seat-tick" line per frame while the player rides (Agro or the mount),
// written once both have run their geometry pass that frame: which ran first, the rider's root against the point his
// geometry pointer gives from the mount's pose of this frame (err) and of the frame before (prev), in the mount's
// root frame, the mount's motion, gait, controller speed and ground travel, and option node 0 in her root frame.
struct SeatTrace {
    std::uint32_t riderTick = ~0u, horseTick = ~0u, logged = ~0u;
    float target[3] = {0, 0, 0}, prevTarget[3] = {0, 0, 0}, root[3] = {0, 0, 0}, prevRoot[3] = {0, 0, 0};
    float rider[3] = {0, 0, 0}, rq[4] = {0, 0, 0, 1}, opt[3] = {0, 0, 0};
    bool riderFirst = false;
};
inline SeatTrace& seatTrace() {
    static SeatTrace t;
    return t;
}
inline bool seatTraceOn() {
    static const bool on = std::getenv("AOM_MOUNT_SEAT_TRACE") != nullptr;
    return on;
}
inline void seatTraceLog(std::uint32_t horse, bool mine) {
    SeatTrace& t = seatTrace();
    const std::uint32_t tick = ::kernel::pad_backend_detail::tickCount();
    if (t.logged == tick || t.riderTick != tick || t.horseTick != tick)
        return;
    t.logged = tick;
    float e[3], ev[3], pv[3], pe[3];
    for (int i = 0; i < 3; ++i)
        e[i] = t.rider[i] - t.target[i], pe[i] = t.rider[i] - t.prevTarget[i];
    worldToRoot(t.rq, e, ev);
    worldToRoot(t.rq, pe, pv);
    const float travel = std::sqrt((t.root[0] - t.prevRoot[0]) * (t.root[0] - t.prevRoot[0]) +
                                   (t.root[2] - t.prevRoot[2]) * (t.root[2] - t.prevRoot[2]));
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse));
    ::manager::AnimationClass* const an = ::manager::GetAnimationClass(ps2ptr<std::uint8_t>(horse));
    std::fprintf(stderr,
                 "[mod-mount] seat-tick %s %u %s: %s gait %.3f speed %.3f travel %.4f | err %.4f (%.3f %.3f %.3f) "
                 "prev %.4f (%.3f %.3f %.3f) | option0 (%.3f %.3f %.3f)\n",
                 mine ? "mount" : "agro", tick, t.riderFirst ? "rider-first" : "mount-first",
                 an != nullptr ? motionName(an->curAnimation.addr) : "?", cc ? cc->animation.motionSpeed : 0.0f,
                 ::gamecore::getHorseInterpSpeed(ps2ptr<std::uint8_t>(horse)), travel,
                 std::sqrt(ev[0] * ev[0] + ev[1] * ev[1] + ev[2] * ev[2]), ev[0], ev[1], ev[2],
                 std::sqrt(pv[0] * pv[0] + pv[1] * pv[1] + pv[2] * pv[2]), pv[0], pv[1], pv[2], t.opt[0], t.opt[1],
                 t.opt[2]);
}
// Called at the end of each character's geometry pass (after the seat is written for the mount).
inline void seatTraceStep(::manager::CharacterClass* cc, std::uint32_t horse, bool mine) {
    if (!seatTraceOn() || horse == 0 || cc == nullptr)
        return;
    const std::uint32_t p = playerObj();
    if (p == 0 || static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(p)) != horse)
        return;
    SeatTrace& t = seatTrace();
    const std::uint32_t tick = ::kernel::pad_backend_detail::tickCount();
    ::manager::LayoutClass* const pl = lcOf(p);
    if (cc == ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p))) {
        posOf(p, t.rider);
        t.riderFirst = t.horseTick != tick;
        t.riderTick = tick;
    } else if (cc == ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse))) {
        ::manager::LayoutClass* const lc = lcOf(horse);
        if (lc == nullptr || lc->posPtr.addr == 0 || lc->quatPtr.addr == 0 || pl == nullptr ||
            pl->hasGeometryPointer == 0)
            return;
        alignas(16) float gp[4] = {0, 0, 0, 0};
        ::manager::GetGeometryPointerPosition(gp, &pl->geometryPointer);
        std::memcpy(t.prevTarget, t.target, sizeof t.target);
        std::memcpy(t.target, gp, sizeof t.target);
        std::memcpy(t.prevRoot, t.root, sizeof t.root);
        std::memcpy(t.root, ps2ptr<const float>(lc->posPtr.addr), sizeof t.root);
        std::memcpy(t.rq, ps2ptr<const float>(lc->quatPtr.addr), sizeof t.rq);
        if (cc->motionInterpNodePositions != 0)
            std::memcpy(t.opt, ps2ptr<const float>(static_cast<std::uint32_t>(cc->motionInterpNodePositions)),
                        sizeof t.opt);
        t.horseTick = tick;
    } else {
        return;
    }
    seatTraceLog(horse, mine);
}

inline std::vector<std::string> skelNames(std::uint32_t skel);
// AOM_MOUNT_SEAT_TRACE: the rider's pose while he rides (every 5 ticks), from his node matrices of this frame, in the
// horse's root frame about his own root: how far his nodes reach up and forward, his head, his root node's up and
// forward axes, and the motion his riding sync adds (the horse motion his sync table pairs with hers).
inline void riderPoseTrace(::manager::CharacterClass* pcc, std::uint32_t p, std::uint32_t horse, bool mine) {
    static int n = 0;
    if (n++ % 5 != 0)
        return;
    ::manager::LayoutClass* const pl = lcOf(p);
    ::manager::LayoutClass* const hl = lcOf(horse);
    if (pl == nullptr || hl == nullptr || pl->nodeMatrices4.addr == 0 || pl->posPtr.addr == 0 || hl->quatPtr.addr == 0)
        return;
    const float* hq = ps2ptr<const float>(hl->quatPtr.addr);
    const float* root = ps2ptr<const float>(pl->posPtr.addr);
    const std::uint32_t skel = static_cast<std::uint32_t>(pcc->skeleton);
    const int nodes = pl->nbNodes;
    static int head = -2;
    if (head == -2) {
        head = skelNode(skel, "Bone_HEAD");
        std::string names;
        for (const std::string& s : skelNames(skel))
            names += " " + s;
        std::fprintf(stderr, "[mod-mount] rider nodes (%d):%s\n", nodes, names.c_str());
    }
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, hp[3] = {0, 0, 0};
    for (int i = 0; i < nodes && i < 128; ++i) {
        const float* mx = &pl->nodeMatrices4.get()[i].m[0][0];
        const float d[3] = {mx[12] - root[0], mx[13] - root[1], mx[14] - root[2]};
        float l[3];
        worldToRoot(hq, d, l);
        for (int c = 0; c < 3; ++c)
            lo[c] = std::fmin(lo[c], l[c]), hi[c] = std::fmax(hi[c], l[c]);
        if (i == head)
            std::memcpy(hp, l, sizeof hp);
    }
    const float* m0 = &pl->nodeMatrices4.get()[0].m[0][0];
    float up[3], fw[3];
    worldToRoot(hq, m0 + 4, up);
    worldToRoot(hq, m0 + 8, fw);
    const std::uint32_t srow = static_cast<std::uint32_t>(pcc->syncAddAnimation.curAnimation.addr);
    const std::uint32_t sres = srow != 0 ? refEntry(srow + 0x50u) : 0u;
    const std::uint32_t mrow = static_cast<std::uint32_t>(pcc->animation.curAnimation.addr);
    // The camera: its place against the rider's root in the horse's root frame, and its direction there.
    const ::manager::CameraContext* const cam = ::manager::iosgluGetCameraContext();
    float camAt[3] = {0, 0, 0}, camDir[3] = {0, 0, 0};
    if (cam != nullptr) {
        const float d[3] = {cam->position[0] - root[0], cam->position[1] - root[1], cam->position[2] - root[2]};
        worldToRoot(hq, d, camAt);
        worldToRoot(hq, cam->direction, camDir);
    }
    std::fprintf(stderr,
                 "[mod-mount] rider-pose %s %u: up %.2f..%.2f fwd %.2f..%.2f side %.2f..%.2f | head (%.2f %.2f %.2f) | "
                 "root node y-axis (%.2f %.2f %.2f) z-axis (%.2f %.2f %.2f) | motion %s | sync %s (%s) xf %.2f | cam "
                 "(%.2f %.2f %.2f) dir (%.2f %.2f %.2f)\n",
                 mine ? "mount" : "agro", ::kernel::pad_backend_detail::tickCount(), lo[1], hi[1], lo[2], hi[2], lo[0],
                 hi[0], hp[0], hp[1], hp[2], up[0], up[1], up[2], fw[0], fw[1], fw[2], motionName(mrow),
                 srow != 0 ? motionName(srow) : "-", sres != 0 ? cstrAt(rd(sres)) : "-", pcc->syncCrossfadeRatio,
                 camAt[0], camAt[1], camAt[2], camDir[0], camDir[1], camDir[2]);
}
// AOM_MOUNT_SEAT_TRACE: the horse's feet each tick (their nodes' heights over the root's ground and their ground
// speed), against the horse's own ground speed: a planted foot moves 0.
inline void footTrace(std::uint32_t horse, bool mine) {
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse));
    ::manager::LayoutClass* const lc = lcOf(horse);
    if (cc == nullptr || lc == nullptr || lc->nodeMatrices4.addr == 0 || lc->posPtr.addr == 0)
        return;
    static std::uint32_t skel = 0;
    static int feet[4] = {-1, -1, -1, -1};
    static float prev[4][3], prevRoot[3];
    static std::uint32_t prevTick = 0;
    const std::uint32_t s = static_cast<std::uint32_t>(cc->skeleton);
    if (s != skel) {
        skel = s;
        const char* const tips[4] = {"Bone_F_TUMESAKI_L", "Bone_F_TUMESAKI_R", "Bone_B_TUMESAKI_L",
                                     "Bone_B_TUMESAKI_R"};
        const char* const hooves[4] = {"Bone_F_TUME_L", "Bone_F_TUME_R", "Bone_B_TUME_L", "Bone_B_TUME_R"};
        for (int k = 0; k < 4; ++k) {
            feet[k] = skelNode(s, tips[k]);
            if (feet[k] < 0)
                feet[k] = skelNode(s, hooves[k]);
        }
        prevTick = 0;
    }
    const std::uint32_t tick = ::kernel::pad_backend_detail::tickCount();
    const float* root = ps2ptr<const float>(lc->posPtr.addr);
    float y[4] = {0, 0, 0, 0}, sp[4] = {-1, -1, -1, -1};
    float cur[4][3];
    for (int k = 0; k < 4; ++k) {
        if (feet[k] < 0 || feet[k] >= lc->nbNodes)
            return;
        const float* mx = &lc->nodeMatrices4.get()[feet[k]].m[0][0];
        cur[k][0] = mx[12], cur[k][1] = mx[13], cur[k][2] = mx[14];
        y[k] = mx[13] - root[1];
        if (prevTick + 1 == tick)
            sp[k] = std::sqrt((cur[k][0] - prev[k][0]) * (cur[k][0] - prev[k][0]) +
                              (cur[k][2] - prev[k][2]) * (cur[k][2] - prev[k][2]));
    }
    const float body = prevTick + 1 == tick ? std::sqrt((root[0] - prevRoot[0]) * (root[0] - prevRoot[0]) +
                                                        (root[2] - prevRoot[2]) * (root[2] - prevRoot[2]))
                                            : -1.0f;
    std::memcpy(prev, cur, sizeof prev);
    std::memcpy(prevRoot, root, sizeof prevRoot);
    prevTick = tick;
    // Headings (degrees): the object's, and the drawn root's (the motion's root direction times the object's).
    const float objYaw = lc->quatPtr.addr != 0 ? yawOfQuat(ps2ptr<const float>(lc->quatPtr.addr)) * 57.2958f : 0.0f;
    std::fprintf(stderr,
                 "[mod-mount] feet %s %u: y %.3f %.3f %.3f %.3f speed %.4f %.4f %.4f %.4f body %.4f %s yaw %.2f drawn "
                 "%.2f\n",
                 mine ? "mount" : "agro", tick, y[0], y[1], y[2], y[3], sp[0], sp[1], sp[2], sp[3], body,
                 motionName(static_cast<std::uint32_t>(cc->animation.curAnimation.addr)), objYaw,
                 yawOfQuat(cc->rootQuaternion) * 57.2958f);
}

// AOM_MOUNT_SEAT_TRACE: a colossus in its own fight (the boss group's first object), each tick: its motion, the poses it
// played this tick against its row's frame rate and the play multipliers, and the ground its root covered. What the
// mount's gaits are measured against.
inline void bossTrace(::manager::CharacterClass* cc, std::uint32_t obj) {
    static float prev[3] = {0, 0, 0};
    static std::uint32_t prevTick = 0;
    ::manager::LayoutClass* const lc = lcOf(obj);
    if (lc == nullptr || lc->posPtr.addr == 0)
        return;
    const std::uint32_t tick = ::kernel::pad_backend_detail::tickCount();
    const float* p = ps2ptr<const float>(lc->posPtr.addr);
    const float ground = prevTick + 1 == tick
                             ? std::sqrt((p[0] - prev[0]) * (p[0] - prev[0]) + (p[2] - prev[2]) * (p[2] - prev[2]))
                             : -1.0f;
    std::memcpy(prev, p, sizeof prev);
    prevTick = tick;
    const std::uint32_t row = static_cast<std::uint32_t>(cc->animation.curAnimation.addr);
    const ::manager::AnimationClass& an = cc->animation;
    std::fprintf(stderr,
                 "[mod-mount] boss-tick %u: %s frame %.3f step %.4f of %d | rate %d speed %.3f scale %.3f play %.3f "
                 "stretch %.3f | ground %.4f obj-scale %.3f yaw %.2f\n",
                 tick, motionName(row), an.animationFrame, an.animationFrame - an.pastAnimationFrame,
                 row != 0 ? ::manager::GetMotionResourceOriginalFrames(static_cast<std::int32_t>(row + 0x50u)) : 0,
                 row != 0 ? ps2ptr<::manager::MotionKind>(row)->frameRate : 0, an.motionSpeed, cc->motionSpeedScale,
                 cc->motionPlaySpeedRatio, an.motionStretchRatio, ground, cc->layout.scale[0],
                 lc->quatPtr.addr != 0 ? yawOfQuat(ps2ptr<const float>(lc->quatPtr.addr)) * 57.2958f : 0.0f);
}

// The seat: after the game's own option-node pass, the mount's option node 0 is put on the seat node plus the offset
// (the mount's root frame, the character's model units, so scaled with it). Option node 0 is root-parented on both
// skeletons, so GetCharacterClassOptionNodeGeo places the rider at rows(rootQuat) * p + rootPos, unscaled: p is
// written as the inverse of that.
inline void mountBridleLog(std::uint32_t horse, bool mine);
inline void riderStateTrace(::manager::CharacterClass* pcc, std::uint32_t horse);
inline bool hookMountSeat(Frame& f) {
    using ::kernel::platform::modhook::load;
    ::manager::CharacterClass* const cc = load<::manager::CharacterClass*>(f.args[0]);
    ::kernel::platform::modhook::g_consume[::aom_mod_id::optionNodeParentChainAccum] = 1;
    ::manager::optionNodeParentChainAccum(cc);
    Mount& m = mount();
    const std::uint32_t horse = wildHorse();
    if (horse == 0 || cc == nullptr || ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse)) != cc) {
        seatTraceStep(cc, horse, m.st == Mount::St::Ready && horse == m.obj);
        if (seatTraceOn() && cc != nullptr) {
            const std::uint32_t boss = bossGroupFirst();
            if (boss != 0 && cc == ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(boss)))
                bossTrace(cc, boss);
        }
        if (seatTraceOn() && horse != 0 && cc != nullptr) {
            const std::uint32_t pl = playerObj();
            if (pl != 0 && cc == ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(pl)) &&
                static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(pl)) == horse) {
                riderPoseTrace(cc, pl, horse, m.st == Mount::St::Ready && horse == m.obj);
                riderStateTrace(cc, horse);
            }
        }
        return true;
    }
    ::manager::LayoutClass* const lc = lcOf(horse);
    if (lc == nullptr || lc->posPtr.addr == 0 || lc->quatPtr.addr == 0 || lc->nodeMatrices4.addr == 0 ||
        cc->optionNodeQuaternions == 0 || cc->motionInterpNodePositions == 0)
        return true;
    float* const oq = ps2ptr<float>(static_cast<std::uint32_t>(cc->optionNodeQuaternions));
    float* const op = ps2ptr<float>(static_cast<std::uint32_t>(cc->motionInterpNodePositions));
    const float* const root = cc->layout.rootPos;
    const float* const rq = cc->layout.rootQuat;
    const bool mine = m.st == Mount::St::Ready && horse == m.obj;
    const int node = mine ? m.seatIdx : skelNode(static_cast<std::uint32_t>(cc->skeleton), "Bone_KOSI");
    const float s = mine && m.scale > 0 ? m.scale : 1.0f;
    float nw[3] = {0, 0, 0}, loc[3] = {0, 0, 0};
    if (node >= 0 && node < lc->nbNodes) {
        const float* mx = &lc->nodeMatrices4.get()[node].m[0][0];
        const float off[3] = {mine ? m.seatOff[0] * s : 0.0f, mine ? m.seatOff[1] * s : 0.0f,
                              mine ? m.seatOff[2] * s : 0.0f};
        float offW[3];
        rootToWorld(rq, off, offW);
        nw[0] = mx[12] + offW[0], nw[1] = mx[13] + offW[1], nw[2] = mx[14] + offW[2];
        const float rel[3] = {nw[0] - root[0], nw[1] - root[1], nw[2] - root[2]};
        worldToRoot(rq, rel, loc);
    }
    const std::uint32_t p = playerObj();
    const bool ridden = p != 0 && static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(p)) == horse;
    float pp[3] = {0, 0, 0};
    posOf(p, pp);
    if (seatTraceOn() && ridden)
        footTrace(horse, mine);
    ::manager::AnimationClass* const an = ::manager::GetAnimationClass(ps2ptr<std::uint8_t>(horse));
    if (m.seatLogs % (ridden ? 15 : 60) == 0) {
        // The rider against the mount's object root (posPtr / quatPtr, what agro.state reports), in that frame: x
        // side, y up, z forward. The gait is the motion play speed the riding rows ramp (cc+0x1DC).
        const float* const r0 = ps2ptr<const float>(lc->posPtr.addr);
        const float rr[3] = {pp[0] - r0[0], pp[1] - r0[1], pp[2] - r0[2]};
        float rl[3];
        worldToRoot(ps2ptr<const float>(lc->quatPtr.addr), rr, rl);
        std::fprintf(stderr,
                     "[mod-mount] band %s %s: %s gait %.3f (min %.3f max %.3f) speed %.3f root (%.2f %.2f %.2f) "
                     "rider-in-root (%.3f %.3f %.3f)\n",
                     mine ? "mount" : "agro", ridden ? "riding" : "afoot",
                     an != nullptr ? motionName(an->curAnimation.addr) : "?", cc->animation.motionSpeed,
                     cc->motionMinimumSpeed, cc->motionMaximumSpeed,
                     ::gamecore::getHorseInterpSpeed(ps2ptr<std::uint8_t>(horse)), r0[0], r0[1], r0[2], rl[0], rl[1],
                     rl[2]);
        // What places the rider: his geometry pointer (state, parent object and node, local offset, the point it
        // samples) against his own position and root, and his sync mode.
        ::manager::LayoutClass* const pl = ridden ? lcOf(p) : nullptr;
        ::manager::CharacterClass* const pcc = ridden ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p)) : nullptr;
        if (pl != nullptr && pcc != nullptr) {
            ::manager::GeometryPointer* const g = &pl->geometryPointer;
            alignas(16) float gp[4] = {0, 0, 0, 0};
            if (pl->hasGeometryPointer != 0)
                ::manager::GetGeometryPointerPosition(gp, g);
            const float d[3] = {gp[0] - r0[0], gp[1] - r0[1], gp[2] - r0[2]};
            float dl[3];
            worldToRoot(ps2ptr<const float>(lc->quatPtr.addr), d, dl);
            std::fprintf(
                stderr,
                "[mod-mount] rider parent: has %d state %d obj 0x%08x node 0x%x offset (%.3f %.3f %.3f) "
                "sample-in-root (%.3f %.3f %.3f) | rider pos (%.2f %.2f %.2f) rootPos (%.2f %.2f %.2f) sync %d "
                "syncAddRootPosDelta (%.3f %.3f %.3f)\n",
                pl->hasGeometryPointer, static_cast<int>(g->state), static_cast<std::uint32_t>(g->object),
                static_cast<std::uint32_t>(g->parentNodeId), g->localOffset[0], g->localOffset[1], g->localOffset[2],
                dl[0], dl[1], dl[2], pp[0], pp[1], pp[2], pcc->layout.rootPos[0], pcc->layout.rootPos[1],
                pcc->layout.rootPos[2], static_cast<int>(pcc->syncMode), pcc->syncAddRootPosDelta[0],
                pcc->syncAddRootPosDelta[1], pcc->syncAddRootPosDelta[2]);
        }
    }
    if (m.seatLogs % 120 == 0)
        mountBridleLog(horse, mine);
    if (m.seatLogs < 12 || m.seatLogs % 60 == 0) {
        // The player's forward vertical-collision ray: what the standing-mount rows test (hit, attribute class
        // 0x20000000 / 0x1C000000, distance <= 1).
        ::manager::CharacterClass* const pc = p != 0 ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p)) : nullptr;
        std::fprintf(
            stderr,
            "[mod-mount] motion %s: %s, speed %.3f | player vcol linked %d attr 0x%08x class 0x%08x distance "
            "%.3f probe height %.3f\n",
            mine ? "mount" : "agro", an != nullptr ? motionName(an->curAnimation.addr) : "?",
            ::gamecore::getHorseInterpSpeed(ps2ptr<std::uint8_t>(horse)), pc != nullptr ? pc->vColFindInfo.linked : -1,
            pc != nullptr ? static_cast<std::uint32_t>(pc->vColPlaneAttr) : 0u,
            pc != nullptr ? static_cast<std::uint32_t>(pc->vColPlaneAttr & ::manager::kCollisionAttrActionMask) : 0u,
            pc != nullptr ? pc->vColDistance : -1.0f, pc != nullptr ? pc->vColProbeHeight : -1.0f);
        std::fprintf(stderr,
                     "[mod-mount] seat %s: option0 pos (%.3f %.3f %.3f) quat (%.3f %.3f %.3f %.3f) | rootPos (%.2f "
                     "%.2f %.2f) | node %d seat (%.2f %.2f %.2f) root-local (%.3f %.3f %.3f) | rider %s (%.2f %.2f "
                     "%.2f), %.3f from the seat\n",
                     mine ? "mount" : "agro", op[0], op[1], op[2], oq[0], oq[1], oq[2], oq[3], root[0], root[1],
                     root[2], node, nw[0], nw[1], nw[2], loc[0], loc[1], loc[2], ridden ? "riding" : "afoot", pp[0],
                     pp[1], pp[2],
                     std::sqrt((pp[0] - nw[0]) * (pp[0] - nw[0]) + (pp[1] - nw[1]) * (pp[1] - nw[1]) +
                               (pp[2] - nw[2]) * (pp[2] - nw[2])));
    }
    ++m.seatLogs;
    if (mine)
        mountDrive().headSeat = yawOfQuat(ps2ptr<const float>(lc->quatPtr.addr));
    if (mine && m.seat && node >= 0) {
        op[0] = loc[0];
        op[1] = loc[1];
        op[2] = loc[2];
        op[3] = 1.0f;
        std::memcpy(oq, rq, 16);
    }
    seatTraceStep(cc, horse, mine);
    return true;
}
// The mount's travel: GetCharaRootDynamics hands the motion's root travel (rootDynamicsMove, read from the motion's
// root track and scaled by the object's scale in processAnimation) to the root dynamics mode, which moves the object by
// it (xzfit: `move * dt`). With a speed, the mount's x and z travel are scaled for that call and put back after, so
// what reads it later this frame reads the game's own.
inline bool hookMountTravel(Frame& f) {
    using ::kernel::platform::modhook::load;
    Mount& m = mount();
    const std::uint32_t obj = static_cast<std::uint32_t>(load<std::int64_t>(f.args[4]));
    const bool scaled = m.st == Mount::St::Ready && obj != 0 && obj == m.obj && m.speed != 1.0f && !m.drive;
    const std::uint32_t p = seatTraceOn() && obj != 0 && obj == wildHorse() ? playerObj() : 0u;
    const bool trace = p != 0 && static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(p)) == obj;
    MountDrive& D = mountDrive();
    const bool drive = D.on && D.yawSet && obj != 0 && obj == wildHorse();
    if (!scaled && !trace && !drive)
        return false;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(obj));
    std::uint8_t* const t1 = load<std::uint8_t*>(f.args[9]);
    if (cc == nullptr || t1 != reinterpret_cast<std::uint8_t*>(&cc->rootDynamicsMove[0]))
        return false;
    float* const mv = cc->rootDynamicsMove;
    const float x = mv[0], z = mv[2];
    if (scaled) {
        mv[0] = x * m.speed;
        mv[2] = z * m.speed;
    }
    const float sx = mv[0], sz = mv[2];
    float before[3] = {0, 0, 0}, after[3] = {0, 0, 0};
    posOf(obj, before);
    ::manager::LayoutClass* const olc = lcOf(obj);
    float* const oq = olc != nullptr && olc->quatPtr.addr != 0 ? ps2ptr<float>(olc->quatPtr.addr) : nullptr;
    if (drive && oq != nullptr)
        D.headDyn0 = yawOfQuat(oq);
    ::kernel::platform::modhook::g_consume[::aom_mod_id::GetCharaRootDynamics] = 1;
    ::manager::GetCharaRootDynamics(
        load<std::uint32_t>(f.args[0]), load<std::uint32_t>(f.args[1]), load<std::uint32_t>(f.args[2]),
        load<std::uint32_t>(f.args[3]), load<std::int64_t>(f.args[4]), load<std::int32_t>(f.args[5]),
        load<std::int32_t>(f.args[6]), load<std::int32_t>(f.args[7]), load<void*>(f.args[8]), t1);
    posOf(obj, after);
    if (drive && oq != nullptr) {
        // The drive holds the heading: the root dynamics' own turn of the horse (Agro's) is not the body's.
        D.headDyn1 = yawOfQuat(oq);
        driveSetHeading(D, olc);
    }
    if (trace) {
        // AOM_MOUNT_SEAT_TRACE: the horse's travel this frame against its motion: the frame step the animation took,
        // the root track's travel over that step (its whole travel over its frames), the move this call was handed
        // (rootDynamicsMove) and the ground the call moved it, with the call's four float arguments.
        static int n = 0;
        if (n++ % 4 == 0) {
            const ::manager::AnimationClass& an = cc->animation;
            const std::uint32_t res = static_cast<std::uint32_t>(an.curAnimation.addr) + 0x50u;
            const std::int32_t frames = an.curAnimation.addr != 0
                                            ? ::manager::GetMotionResourceOriginalFrames(static_cast<std::int32_t>(res))
                                            : 0;
            alignas(16) float r0[4] = {0, 0, 0, 0}, r1[4] = {0, 0, 0, 0};
            if (frames > 1) {
                ::manager::GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(r0), res, 0);
                ::manager::GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(r1), res, frames - 1);
            }
            const float whole = std::sqrt((r1[0] - r0[0]) * (r1[0] - r0[0]) + (r1[2] - r0[2]) * (r1[2] - r0[2]));
            const float ground = std::sqrt((after[0] - before[0]) * (after[0] - before[0]) +
                                           (after[2] - before[2]) * (after[2] - before[2]));
            const float move = std::sqrt(sx * sx + sz * sz);
            float a[4];
            for (int i = 0; i < 4; ++i) {
                const std::uint32_t bits = load<std::uint32_t>(f.args[i]);
                std::memcpy(&a[i], &bits, 4);
            }
            std::fprintf(
                stderr,
                "[mod-mount] travel-tick %s: %s frame %.3f past %.3f of %d, track %.4f (%.4f a frame) | "
                "scale %.3f gait %.3f play %.3f stretch %.3f | move %.4f ground %.4f | args %.4f %.4f %.4f %.4f | kind 0x%08x\n",
                obj == m.obj && m.st == Mount::St::Ready ? "mount" : "agro", motionName(an.curAnimation.addr),
                an.animationFrame, an.pastAnimationFrame, frames, whole,
                frames > 1 ? whole / static_cast<float>(frames - 1) : 0.0f, cc->layout.scale[0], an.motionSpeed,
                an.play, an.motionStretchRatio, move, ground, a[0], a[1], a[2], a[3],
                static_cast<std::uint32_t>(cc->motRootDyn));
        }
    }
    if (scaled && mv[0] == sx && mv[2] == sz)
        mv[0] = x, mv[2] = z;
    return true;
}

// control = "colossus": the drive after the game's animation pass on the mount (processAnimationIK, run after its body).
inline bool hookMountBody(Frame& f) {
    using ::kernel::platform::modhook::load;
    Mount& m = mount();
    MountDrive& D = mountDrive();
    if (!D.on || f.ret.i == 0)
        return false;
    // The horse group's object: the mount from its first frame, while it is being made too.
    std::uint8_t* const base = load<std::uint8_t*>(f.args[0]);
    const std::uint32_t horse = wildHorse();
    if (base == nullptr || static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(base)) != horse)
        return false;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(base);
    const std::uint32_t p = playerObj();
    D.ridden = p != 0 && static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(p)) == horse;
    const float dt = load<float>(f.args[1]), rms = load<float>(f.args[2]);
    driveTick(D, cc, horse, dt, rms, m.speed);
    if (seatTraceOn() && D.cur >= 0) {
        const DriveMotion& dm = D.motions[static_cast<std::size_t>(D.cur)];
        std::fprintf(
            stderr,
            "[mod-mount] drive %u: %s frame %.3f of %d speed %.3f step %.4f blend %.2f | key %s row %d tier "
            "%d want %d turn %d back %d charge %d hit %d | ground %.4f turn %.3f yaw %.2f | pad %.2f %.2f %s | "
            "agro %s %.2f | heading in %.2f dyn %.2f>%.2f seat %.2f\n",
            ::kernel::pad_backend_detail::tickCount(), dm.name.c_str(), D.frame, dm.frames, D.speedNow, D.step, D.blend,
            driveKeyName(D.key), D.rowTaken, D.tier, D.want, D.turnAsk, D.backing ? 1 : 0, D.charging ? 1 : 0,
            D.hit ? 1 : 0, D.ground, D.turnTick * 57.2958f, D.yaw * 57.2958f, D.padX, D.padY,
            D.ridden ? "ridden" : "afoot", bodyHorseTail(cc->animation.curAnimation.addr).c_str(),
            cc->animation.animationFrame, D.headIn * 57.2958f, D.headDyn0 * 57.2958f, D.headDyn1 * 57.2958f,
            D.headSeat * 57.2958f);
    }
    return false;
}
inline void driveInputAtRest(::manager::CharaControlInput* in);
// While the player rides the drive, the pad is the drive's: the rider's control input Agro's controller gets (its
// stick and kick, charaAIActionDecision's `work`) is taken for the drive and left at rest for her; the charge's button
// (L3 by default: no riding row of the rider or of Agro reads it)
// is the charge.
inline bool hookMountRiderInput(Frame& f) {
    using ::kernel::platform::modhook::load;
    MountDrive& D = mountDrive();
    if (!D.on)
        return false;
    const std::uint32_t obj = static_cast<std::uint32_t>(load<std::int32_t>(f.args[0]));
    const std::uint32_t work = load<std::uint32_t>(f.args[1]);
    const std::uint32_t p = playerObj();
    if (obj == 0 || obj != wildHorse() || work == 0 || p == 0 ||
        static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(p)) != obj)
        return false;
    ::manager::CharaControlInput* const in = ps2ptr<::manager::CharaControlInput>(work);
    D.padX = in->stickX;
    D.padY = in->stickY;
    D.padKick = D.padKick || in->horseCallPressed != 0;
    D.padCharge = D.padCharge || (::manager::padManagerData()->state.pressed &
                                  (1u << (static_cast<std::uint32_t>(mount().chargeBit) & 31u))) != 0;
    D.padTick = ::kernel::pad_backend_detail::tickCount();
    driveInputAtRest(in);
    return false;
}
// Agro's control rows (CheckControlDef, the rows of her control modes and her bypass callback) read the rider's
// input record: while the drive is ridden they read it at rest, so the kicks do not raise her speed (she still takes
// the first kick to a walk).
inline void driveInputAtRest(::manager::CharaControlInput* in) {
    in->stickX = in->stickY = in->stickLengthSq = 0.0f;
    in->padStickX = in->padStickY = in->padStickLengthSq = 0.0f;
    in->horseCallPressed = in->horseCallHeld = in->padHorseCallPressed = in->padHorseCallHeld = 0;
    in->horseCallHeldTime = in->padHorseCallHeldTime = 0.0f;
    in->buttonFlags = 0;
    in->padButtonFlags = 0;
    // The script keys the rider's buttons set for her (the kick's acceleration): only what her controller keeps
    // with nobody riding (charaAIActionDecision's own mask) stays.
    static const std::uint64_t keep = [] {
        std::uint64_t k = 0;
        for (const char* n : {"ScriptCtrlDef_SCRPlayerBreakDown", "ScriptCtrlDef_SCRPlayerLifeEmpty",
                              "ScriptCtrlDef_SCRPlayerWeaponChangeExec"})
            k |= std::uint64_t(1) << (::kernel::xff_import::importedRecordField(
                                          n, offsetof(::gamecore::ScriptCtrlDef, statusBit)) &
                                      63u);
        return k;
    }();
    in->scriptCtrlStatus = static_cast<std::int64_t>(static_cast<std::uint64_t>(in->scriptCtrlStatus) & keep);
    in->outsideScriptCtrlStatus =
        static_cast<std::int64_t>(static_cast<std::uint64_t>(in->outsideScriptCtrlStatus) & keep);
}
inline bool hookMountRiderControl(Frame& f) {
    using ::kernel::platform::modhook::load;
    const MountDrive& D = mountDrive();
    if (!D.on)
        return false;
    const std::uint32_t obj = static_cast<std::uint32_t>(load<std::int32_t>(f.args[0]));
    const std::uint32_t cc = static_cast<std::uint32_t>(load<std::int32_t>(f.args[1]));
    const std::uint32_t def = static_cast<std::uint32_t>(load<std::int32_t>(f.args[2]));
    const std::uint32_t horse = wildHorse(), p = playerObj();
    const std::uint32_t hcc = horse != 0 ? static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                                               ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse))))
                                         : 0u;
    // Her rows by her object or her character class (a row walk may hand the rider's object with her class).
    if (horse == 0 || (obj != horse && cc != hcc) || def == 0 || p == 0 ||
        static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(p)) != horse)
        return false;
    static const std::uint32_t rest =
        static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(sizeof(::manager::CharaControlInput), 0x10));
    std::memcpy(ps2ptr<void>(rest), ps2ptr<const void>(def), sizeof(::manager::CharaControlInput));
    driveInputAtRest(ps2ptr<::manager::CharaControlInput>(rest));
    ::kernel::platform::modhook::g_consume[::aom_mod_id::CheckControlDef] = 1;
    f.ret.i = ::CheckControlDef(static_cast<std::int32_t>(obj), load<std::int32_t>(f.args[1]),
                                static_cast<std::int32_t>(rest), load<std::int32_t>(f.args[3]));
    return true;
}
// The rider's riding motion is paired by his sync table with the mount's motion (resolveAndCopyMotionSlot reads the
// partner's row and frames): for the call, the partner shows Agro's row of the drive's speed (walk, run, backing up)
// at the place in its cycle her stride has reached, so his walk and run poses follow her.
inline bool hookMountRiderSync(Frame& f) {
    using ::kernel::platform::modhook::load;
    const MountDrive& D = mountDrive();
    if (!D.on || D.cur < 0)
        return false;
    std::int32_t* const slot = load<std::int32_t*>(f.args[0]);
    const std::int32_t ccRaw = load<std::int32_t>(f.args[1]);
    const std::uint32_t horse = wildHorse(), p = playerObj();
    ::manager::CharacterClass* const pc = ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    if (slot == nullptr || pc == nullptr || horse == 0 || p == 0 ||
        pc != ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p)) ||
        static_cast<std::uint32_t>(pc->syncPartner) != horse)
        return false;
    const int tier = driveTier(D, D.cur);
    const std::uint32_t row = tier == 2 ? D.agroRun : tier == 1 ? D.agroWalk : tier == -1 ? D.agroBack : D.agroStand;
    ::manager::CharacterClass* const hc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse));
    if (row == 0 || hc == nullptr)
        return false;
    const int frames = ::manager::GetMotionResourceOriginalFrames(static_cast<std::int32_t>(row + 0x50u));
    ::manager::AnimationClass keep;
    std::memcpy(&keep, &hc->animation, sizeof keep);
    const float at = D.gaitPhase * static_cast<float>(frames > 1 ? frames - 1 : 1);
    hc->animation.curAnimation.addr = row;
    hc->animation.animationFrame = at;
    hc->animation.pastAnimationFrame = at;
    hc->animation.play = at;
    hc->animation.motionEnd = 0;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::resolveAndCopyMotionSlot] = 1;
    f.ret.i = ::manager::resolveAndCopyMotionSlot(slot, ccRaw);
    std::memcpy(&hc->animation, &keep, sizeof keep);
    return true;
}
// The rider's kick reaches the horse as a forced script key (SCRHorseKick's motion shift, setHorseForceKeyIfRiding:
// ScriptCtrlDef_SCRHorseKicked), which Agro's controller ORs into her row's keys after the input record is read:
// while the drive is ridden the kick is the drive's (the rider's input record), so Agro under her does not take it.
inline bool hookMountRiderKick(Frame& f) {
    using ::kernel::platform::modhook::load;
    const MountDrive& D = mountDrive();
    const std::uint32_t horse = wildHorse(), p = playerObj();
    const std::uint32_t obj = static_cast<std::uint32_t>(load<std::uint64_t>(f.args[0]));
    const bool mine = D.on && horse != 0 && obj == p && p != 0 &&
                      static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(p)) == horse;
    if (seatTraceOn())
        std::fprintf(stderr, "[mod-mount] rider kick %u: %s\n", ::kernel::pad_backend_detail::tickCount(),
                     mine ? "the drive's (Agro does not take it)" : "the horse's");
    return mine;
}
inline bool riderCondWatch();
// The rider's rest is the horse's: her script counts down while she stands (SCRFuncConditionStillnessTimerSet: while
// its condition holds its function runs, SCRFuncFromHorceToPlayerSendKey, which runs the count down and at its end sends
// the rider his rest key each tick; else the count starts again), so under the drive it counted Agro, who stands under
// the mount while it moves. While the drive is ridden the count is the mount's: it runs while the mount plays its idle
// motion and starts again whenever it plays another.
inline bool hookMountStillness(Frame& f) {
    using ::kernel::platform::modhook::load;
    const MountDrive& D = mountDrive();
    void* const obj = load<void*>(f.args[1]);
    const std::uint32_t horse = wildHorse();
    if (horse == 0 || static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj)) != horse)
        return false;
    const bool mine = D.on && D.ridden && D.cur >= 0;
    const bool trace = riderCondWatch();
    if (!mine && !trace)
        return false;
    const float timerValue = load<float>(f.args[0]);
    const std::uint64_t condRef = load<std::uint64_t>(f.args[2]), funcRef = load<std::uint64_t>(f.args[3]);
    ::gamecore::HorseWork* const hw = static_cast<::gamecore::HorseWork*>(::gamecore::GetSCRCharaAIWorkPtr(obj));
    const bool still =
        mine ? D.cur == D.idle : ::gamecore::execCondition(reinterpret_cast<std::uint64_t>(obj), condRef) != 0;
    if (trace) {
        static int last = -1;
        const int now = (still ? 1 : 0) | (mine ? 2 : 0) | (hw->stillnessTimer <= 0.0f ? 4 : 0);
        if (now != last) {
            last = now;
            std::fprintf(stderr, "[mod-mount] stillness %u: %s %s, count %.2f of %.2f\n",
                         ::kernel::pad_backend_detail::tickCount(), mine ? "the mount's" : "the horse's",
                         still ? "still" : "moving", hw->stillnessTimer, timerValue);
        }
    }
    if (still)
        ::gamecore::execSCRBaseFunc(obj, reinterpret_cast<void*>(static_cast<std::uintptr_t>(funcRef)));
    else
        hw->stillnessTimer = timerValue;
    return true;
}
// AOM_MOUNT_SEAT_TRACE: a control mode's import name (the horse's and the rider's riding modes), for the trace.
inline const char* controlModeName(std::uint32_t mode) {
    static const char* const names[] = {"ControlMode_HORSE_DEFAULT",
                                        "ControlMode_HORSE_WALK",
                                        "ControlMode_HORSE_RUN_N",
                                        "ControlMode_HORSE_RUN",
                                        "ControlMode_HORSE_TURN",
                                        "ControlMode_HORSE_TURN_WALK",
                                        "ControlMode_HORSE_TURN_RUN_N",
                                        "ControlMode_HORSE_TURN_RUN",
                                        "ControlMode_HORSE_QUICK_TURN",
                                        "ControlMode_HORSE_RUN_STOP",
                                        "ControlMode_HORSE_RUN_STOP_TURN",
                                        "ControlMode_HORSE_JUMP",
                                        "ControlMode_PLAYER_RIDING",
                                        "ControlMode_PLAYER_RIDING_STAND",
                                        "ControlMode_PLAYER_RIDING_STAND_END",
                                        "ControlMode_PLAYER_RIDING_ATTACK",
                                        "ControlMode_PLAYER_RIDING_HANG",
                                        "ControlMode_PLAYER_RIDINGSTAND_WEAPON",
                                        "ControlMode_PLAYER_RIDING_STD_BOW"};
    for (const char* n : names) {
        const std::uint32_t c = ::kernel::xff_import::resolveImport(n);
        if (c != 0 && ::kernel::xff_import::rd32(c) == mode)
            return n + 12;
    }
    return "?";
}
// AOM_MOUNT_SEAT_TRACE: while the player rides.
inline bool riderCondWatch() {
    if (!seatTraceOn())
        return false;
    const std::uint32_t horse = wildHorse(), p = playerObj();
    return horse != 0 && p != 0 && static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(p)) == horse;
}
// AOM_MOUNT_SEAT_TRACE: the rider's and the horse's motion and mode, when either changes while he rides.
inline void riderStateTrace(::manager::CharacterClass* pcc, std::uint32_t horse) {
    static std::uint32_t last[4] = {0, 0, 0, 0};
    const ::manager::CharacterClass* const hc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse));
    if (hc == nullptr)
        return;
    const std::uint32_t now[4] = {static_cast<std::uint32_t>(pcc->animation.curAnimation.addr), pcc->controlMode,
                                  static_cast<std::uint32_t>(hc->animation.curAnimation.addr), hc->controlMode};
    if (std::memcmp(now, last, sizeof now) == 0)
        return;
    std::memcpy(last, now, sizeof last);
    const ::gamecore::HorseWork* const hw =
        reinterpret_cast<const ::gamecore::HorseWork*>(::gamecore::GetSCRCharaAIWorkPtr(ps2ptr<std::uint8_t>(horse)));
    std::fprintf(
        stderr, "[mod-mount] rider-state %u: rider %s %s | horse %s %s speed %.3f neutral %.2f | drive tier %d\n",
        ::kernel::pad_backend_detail::tickCount(), motionName(now[0]), controlModeName(now[1]), motionName(now[2]),
        controlModeName(now[3]), ::gamecore::getHorseInterpSpeed(ps2ptr<std::uint8_t>(horse)),
        hw != nullptr ? hw->padNeutralTime : -1.0f, mountDrive().on ? mountDrive().tier : -9);
}
// The horse's bridle layout class (her HorseWork's bridle object), or 0.
inline std::uint32_t horseBridleLc(std::uint32_t horse) {
    const ::gamecore::HorseWork* const hw = horse != 0
                                                ? reinterpret_cast<const ::gamecore::HorseWork*>(
                                                      ::gamecore::GetSCRCharaAIWorkPtr(ps2ptr<std::uint8_t>(horse)))
                                                : nullptr;
    const std::uint32_t b = hw != nullptr ? static_cast<std::uint32_t>(hw->bridleObj.addr) : 0u;
    ::manager::LayoutClass* const bl = b != 0 ? lcOf(b) : nullptr;
    return bl != nullptr ? static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bl)) : 0u;
}
inline float dist3(const float* a, const float* b) {
    return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}
// One of nico_execHorseBriddle's two clamp frames (a bone's matrix moved y up its own axis and turned rotX about its x,
// with the rigid inverse after it), built on another bone.
inline void reinClampFrame(float* frame, std::uint32_t bone, float y, std::int16_t rotX) {
    ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(frame), *ps2ptr<const ::kernel::Mat4>(bone), 0.0f, y,
                              0.0f);
    ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(frame),
                                    *reinterpret_cast<const ::kernel::Mat4*>(frame), rotX);
    float* const inv = frame + 16;
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c)
            inv[r * 4 + c] = frame[c * 4 + r];
        inv[r * 4 + 3] = 0.0f;
    }
    for (int c = 0; c < 3; ++c)
        inv[12 + c] = -(frame[12] * inv[c] + frame[13] * inv[4 + c] + frame[14] * inv[8 + c]);
    inv[15] = 1.0f;
}
}  // namespace mod_colossus
}  // namespace gamecore
#include "mod_mount_reins_backend.h"
namespace gamecore {
namespace mod_colossus {
// The mount's reins as one strap from the bit to the rider's hands.
// The bridle's constraint (transformArrayPointsZClip) pins the chain's point `last - leaf offset` to its leaf
// geometry pointer, which riding puts on the rider's left hand (nico_setHorseRidingStatusForHorse), and tensions the
// points between it and the bit, held out of two frames built on the horse's chest and neck. On the mount's bridle the
// leaf offset is 0, so the whole chain runs from the bit to his hand and none of it hangs past his hand, and in place
// of that constraint the strap is laid over her body as it is drawn this tick (reinLay): the bit and the pin kept, its
// points between them on her, as long as that path. Without her model (no skin matrices) the constraint runs, its
// segment length the span from the bit to his hand over the pieces (taut) and its two frames built again on the
// mount's nodes of the horse's names (the horse's 1 and 22, by number).
inline bool hookMountReinPin(Frame& f) {
    using ::kernel::platform::modhook::load;
    const Mount& m = mount();
    if (m.bridleLc == 0)
        return false;
    ::manager::ClothChain* const ch = reinterpret_cast<::manager::ClothChain*>(load<std::uintptr_t>(f.args[0]));
    if (ch == nullptr || ch->layoutClass.addr != m.bridleLc || ch->clothDef == 0 || ch->strands == 0)
        return false;
    const ::manager::ClothChainDef* const def =
        ps2ptr<const ::manager::ClothChainDef>(static_cast<std::uint32_t>(ch->clothDef));
    if (def->chainType != 1 || def->strandAnchorTable == 0 || def->nodeCount < 2)
        return false;
    ch->leafFixNodeOffset = 0;
    float* const p0 = ps2ptr<float>(static_cast<std::uint32_t>(
        ps2ptr<const ::manager::ClothStrand>(static_cast<std::uint32_t>(ch->strands))->curPositions));
    alignas(16) float hand[4] = {0, 0, 0, 0};
    ::manager::GetGeometryPointerPosition(hand, &ch->leafFixGeometryPointer);
    ::manager::ClothStrandAnchorDef* const ad =
        ps2ptr<::manager::ClothStrandAnchorDef>(static_cast<std::uint32_t>(def->strandAnchorTable));
    const int n = def->nodeCount;
    const std::uint32_t horse = wildHorse();
    const ::manager::LayoutClass* const hl = lcOf(horse);
    const auto t0 = std::chrono::steady_clock::now();
    if (n <= 16 && m.reinHead >= 0 && hl != nullptr && hl->posPtr.addr != 0 && hl->quatPtr.addr != 0 &&
        m.reinHead < hl->nbNodes && hl->nodeMatrices4.addr != 0 && mountBodySkin(horse)) {
        const ::manager::LayoutClass* const blc = ps2ptr<const ::manager::LayoutClass>(m.bridleLc);
        const ::manager::ClothWork* const cw = blc->clothWork.addr != 0 ? blc->clothWork.get() : nullptr;
        const int c = cw != nullptr && cw->chains.addr != 0
                          ? static_cast<int>((reinterpret_cast<std::uintptr_t>(ch) -
                                              reinterpret_cast<std::uintptr_t>(cw->chains.get())) /
                                             sizeof(::manager::ClothChain)) &
                                3
                          : 0;
        const float* const root = ps2ptr<const float>(hl->posPtr.addr);
        const float* const rq = ps2ptr<const float>(hl->quatPtr.addr);
        float rows[3][3];
        rootRows(rq, rows);
        // The first lay picks the part of her skin about the strap: within reach of the line from the bit to her seat.
        if (!mountBody().region && m.seatIdx >= 0 && m.seatIdx < hl->nbNodes) {
            const float s = m.scale > 0.0f ? m.scale : 1.0f;
            const float off[3] = {m.seatOff[0] * s, m.seatOff[1] * s, m.seatOff[2] * s};
            float seat[3];
            rootToWorld(rq, off, seat);
            for (int k = 0; k < 3; ++k)
                seat[k] += hl->nodeMatrices4.get()[m.seatIdx].m[3][k];
            mountBodyRegion(p0, seat, kReinRegion);
        }
        // Up, and toward this rein's side of her head (its bit against her head node, along her right).
        const float* const head = &hl->nodeMatrices4.get()[m.reinHead].m[3][0];
        const float lateral =
            (p0[0] - head[0]) * rows[0][0] + (p0[1] - head[1]) * rows[0][1] + (p0[2] - head[2]) * rows[0][2];
        float u[3];
        for (int k = 0; k < 3; ++k)
            u[k] = (k == 1 ? 1.0f : 0.0f) + (lateral < 0.0f ? -kReinSide : kReinSide) * rows[0][k];
        const float ul = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
        for (float& x : u)
            x /= ul;
        float q[16][3];
        ReinLay& lay = reinLays()[c];
        const std::uint32_t tick = ::kernel::pad_backend_detail::tickCount();
        const bool warm = lay.valid && tick - lay.tick <= 2;
        for (int i = 0; i < n; ++i) {
            if (warm) {
                rootToWorld(rq, lay.pts[i], q[i]);
                for (int k = 0; k < 3; ++k)
                    q[i][k] += root[k];
            } else {
                for (int k = 0; k < 3; ++k)
                    q[i][k] = p0[k] + (hand[k] - p0[k]) * static_cast<float>(i) / static_cast<float>(n - 1);
            }
        }
        std::memcpy(q[0], p0, sizeof q[0]);
        std::memcpy(q[n - 1], hand, sizeof q[0]);
        // Her triangles about the strap: close about its points, one grid a tick about every rein's last lay (made again
        // when this one's points are not in it); about its ends and further for a cold lay's way out of her.
        const bool tryCold = warm && (tick + static_cast<std::uint32_t>(c) * 4u) % kReinColdEvery == 0;
        for (int g = 0; g < 2; ++g) {
            if (g == 1 && warm && !tryCold)
                break;
            const float reach = g == 0 ? kReinReach + 0.2f : kReinGrid;
            float lo[3], hi[3];
            for (int k = 0; k < 3; ++k) {
                lo[k] = std::fmin(p0[k], hand[k]), hi[k] = std::fmax(p0[k], hand[k]);
                for (int i = 1; i < n - 1 && warm; ++i)
                    lo[k] = std::fmin(lo[k], q[i][k]), hi[k] = std::fmax(hi[k], q[i][k]);
                lo[k] -= reach, hi[k] += reach;
            }
            const MountBody::Grid& G = mountBody().grid[g == 0 ? 0 : 2];
            bool inGrid = G.tick == tick;
            for (int k = 0; k < 3 && inGrid; ++k)
                inGrid = lo[k] >= G.lo[k] && hi[k] <= G.hi[k];
            if (inGrid)
                continue;
            for (int o = 0; o < 4 && g == 0; ++o) {
                const ReinLay& other = reinLays()[o];
                if (o == c || !other.valid || tick - other.tick > 2)
                    continue;
                for (int i = 0; i < n; ++i) {
                    float w[3];
                    rootToWorld(rq, other.pts[i], w);
                    for (int k = 0; k < 3; ++k)
                        lo[k] = std::fmin(lo[k], w[k] + root[k] - reach),
                        hi[k] = std::fmax(hi[k], w[k] + root[k] + reach);
                }
            }
            mountBodyGrid(g == 0 ? 0 : 2, lo, hi);
        }
        ReinLayStat& st = reinLayStats()[c];
        reinLay(q, n, u, warm, tryCold, st);
        for (int i = 0; i < n; ++i) {
            std::memcpy(p0 + i * 4, q[i], sizeof q[i]);
            const float d[3] = {q[i][0] - root[0], q[i][1] - root[1], q[i][2] - root[2]};
            worldToRoot(rq, d, lay.pts[i]);
        }
        lay.tick = tick;
        lay.valid = true;
        const float seg = std::fmax(st.length / static_cast<float>(n - 1), 0.001f);
        ad->segmentLength = seg;
        ad->invSegmentLength = 1.0f / seg;
        st.us = std::chrono::duration<float, std::micro>(std::chrono::steady_clock::now() - t0).count();
        return true;
    }
    const float seg = std::fmax(dist3(p0, hand) / static_cast<float>(n - 1), 0.001f);
    ad->segmentLength = seg;
    ad->invSegmentLength = 1.0f / seg;
    float* const frame = reinterpret_cast<float*>(load<std::uintptr_t>(f.args[1]));
    const ::manager::LayoutClass* const bl = ps2ptr<const ::manager::LayoutClass>(m.bridleLc);
    const std::uint32_t bones = static_cast<std::uint32_t>(bl->nodeMatrices2.addr);
    // nico_execHorseBriddle's two frames: node 1 at y 0.23 turned -2048, node 22 at y -0.02 turned 3840.
    const int horseNode[2] = {1, 22};
    const float y[2] = {0x1.d70a3cp-3f, __builtin_bit_cast(float, 0xBCA3D710u)};
    const std::int16_t rot[2] = {-2048, 3840};
    for (int k = 0; k < 2 && frame != nullptr && bones != 0; ++k) {
        const int j = m.reinFrameNode[k];
        if (j >= 0 && j != horseNode[k] && j < bl->nbNodes)
            reinClampFrame(frame + k * 32, bones + static_cast<std::uint32_t>(j) * 64u, y[k], rot[k]);
    }
    return false;
}
// AOM_MOUNT_SEAT_TRACE: each rein chain while the player rides, every tick, after its pieces are placed: the leaf pin
// (fixed, offset), the segment length, the span from the bit to the pin, the largest gap between one piece's end and
// the next piece's start, the first piece's start against the bit (its root anchors), the last piece's end against the
// pin and the pin against the rider's node it hangs on, the sag (the farthest point off the straight line from the bit
// to the pin), the pieces' scales, and whether the rider's and the horse's geometry passes ran before it this tick.
inline void reinTrace(::manager::ClothChain* ch, const ::manager::ClothChainDef* def, float rest, bool mine) {
    const std::uint32_t horse = wildHorse(), p = playerObj();
    if (horse == 0 || p == 0 || static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(p)) != horse)
        return;
    const ::manager::ClothWork* const cw = ps2ptr<const ::manager::LayoutClass>(ch->layoutClass.addr)->clothWork.get();
    const int c = cw != nullptr && cw->chains.addr != 0
                      ? static_cast<int>((reinterpret_cast<std::uintptr_t>(ch) -
                                          reinterpret_cast<std::uintptr_t>(cw->chains.get())) /
                                         sizeof(::manager::ClothChain))
                      : -1;
    const ::manager::ClothStrandAnchorDef* const ad =
        ps2ptr<const ::manager::ClothStrandAnchorDef>(static_cast<std::uint32_t>(def->strandAnchorTable));
    const ::manager::LayoutClass* const bl = ps2ptr<const ::manager::LayoutClass>(ch->layoutClass.addr);
    const std::uint32_t cur = static_cast<std::uint32_t>(
        ps2ptr<const ::manager::ClothStrand>(static_cast<std::uint32_t>(ch->strands))->curPositions);
    const int n = def->nodeCount;
    // The bit: the root anchors' weighted sum on the bridle's node matrices (ClothForceDrive's).
    float mouth[3] = {0, 0, 0};
    for (int k = 0; k < ad->rootAnchorCount && k < 8 && bl->nodeMatrices4.addr != 0; ++k) {
        const ::manager::ClothAnchor* const a =
            ps2ptr<const ::manager::ClothAnchor>(static_cast<std::uint32_t>(ad->rootAnchors) +
                                                 static_cast<std::uint32_t>(k * sizeof(::manager::ClothAnchor)));
        const float* mx = &bl->nodeMatrices4.get()[a->node].m[0][0];
        const float* w = a->weightedLocalPos;
        for (int i = 0; i < 3; ++i)
            mouth[i] += mx[i] * w[0] + mx[4 + i] * w[1] + mx[8 + i] * w[2] + mx[12 + i] * w[3];
    }
    alignas(16) float pin[4] = {0, 0, 0, 0};
    ::manager::GetGeometryPointerPosition(pin, &ch->leafFixGeometryPointer);
    const ::manager::GeometryPointer& g = ch->leafFixGeometryPointer;
    float handNode = -1.0f;
    ::manager::LayoutClass* const gl =
        g.object != 0 ? lcOf(static_cast<std::uint32_t>(g.object)) : static_cast<::manager::LayoutClass*>(nullptr);
    if (gl != nullptr && gl->nodeMatrices4.addr != 0 && g.parentNodeId >= 0 && g.parentNodeId < gl->nbNodes)
        handNode = dist3(&gl->nodeMatrices4.get()[g.parentNodeId].m[3][0], pin);
    // The pieces as drawn: piece i's start is its world matrix's place, its end that place less its scaled z axis
    // times the rest length (a piece's model runs down its -z).
    float gap = 0.0f, startMouth = -1.0f, endPin = -1.0f, smin = 1e9f, smax = 0.0f;
    int gapAt = -1, pieces = 0;
    float prevEnd[3] = {0, 0, 0};
    float drawn[16][2][3];
    int drawnN = 0;
    std::int32_t node = ::kernel::isysGroupForFirst(
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&ch->childGroup))));
    std::int32_t lastNode = 0;
    for (int i = 0; node != 0 && i + 1 < n; ++i) {
        lastNode = node;
        const ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(node)));
        if (lc->nodeMatrices4.addr != 0) {
            const float* mx = &lc->nodeMatrices4.get()[0].m[0][0];
            const float start[3] = {mx[12], mx[13], mx[14]};
            const float end[3] = {mx[12] - mx[8] * rest, mx[13] - mx[9] * rest, mx[14] - mx[10] * rest};
            if (drawnN < 16) {
                std::memcpy(drawn[drawnN][0], start, sizeof start);
                std::memcpy(drawn[drawnN][1], end, sizeof end);
                ++drawnN;
            }
            if (i == 0)
                startMouth = dist3(start, mouth);
            else if (dist3(start, prevEnd) > gap)
                gap = dist3(start, prevEnd), gapAt = i;
            std::memcpy(prevEnd, end, sizeof prevEnd);
            endPin = dist3(end, pin);
        }
        smin = std::fmin(smin, lc->scale[2]);
        smax = std::fmax(smax, lc->scale[2]);
        ++pieces;
        node = ::kernel::isysGroupForNext(node);
    }
    if (lastNode != 0)
        ::kernel::isysGroupForExit(lastNode);
    // The sag: the farthest strand point from the line from the first point to the pinned one.
    const float* const pts = ps2ptr<const float>(cur);
    const int pinIdx = n - 1 - static_cast<int>(ch->leafFixNodeOffset);
    float sag = 0.0f;
    if (pinIdx > 0) {
        const float* a = pts;
        const float* b = pts + pinIdx * 4;
        const float ab[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const float len2 = std::fmax(ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2], 1e-9f);
        for (int i = 1; i < pinIdx; ++i) {
            const float* q = pts + i * 4;
            const float aq[3] = {q[0] - a[0], q[1] - a[1], q[2] - a[2]};
            const float t = std::fmin(std::fmax((aq[0] * ab[0] + aq[1] * ab[1] + aq[2] * ab[2]) / len2, 0.0f), 1.0f);
            const float off[3] = {aq[0] - ab[0] * t, aq[1] - ab[1] * t, aq[2] - ab[2] * t};
            sag = std::fmax(sag, std::sqrt(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]));
        }
    }
    const SeatTrace& st = seatTrace();
    const std::uint32_t tick = ::kernel::pad_backend_detail::tickCount();
    // Her body against the strap as drawn (her skin skinned this tick): each piece at its ends and three points between,
    // in her when a ray straight up crosses out of her skin more often than into it (not the lay's own test), its depth
    // then the distance to her nearest skin; else that distance is how far it floats off her.
    char body[256] = "";
    if (mine && mountBody().skinned == tick && drawnN > 0) {
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        for (int i = 0; i < drawnN; ++i)
            for (int e = 0; e < 2; ++e)
                for (int k = 0; k < 3; ++k)
                    lo[k] = std::fmin(lo[k], drawn[i][e][k] - 1.0f), hi[k] = std::fmax(hi[k], drawn[i][e][k] + 1.0f);
        mountBodyGrid(1, lo, hi);
        float depthMax = 0.0f, floatMax = 0.0f, ends[2] = {0, 0}, s[3], nrm[3];
        std::vector<float> floats;
        int inside = 0, samples = 0, deepAt = -1;
        for (int i = 0; i < drawnN; ++i)
            for (int k4 = 0; k4 <= 4; ++k4) {
                float x[3];
                for (int k = 0; k < 3; ++k)
                    x[k] = drawn[i][0][k] + (drawn[i][1][k] - drawn[i][0][k]) * 0.25f * static_cast<float>(k4);
                const float up[3] = {0.0f, 1.0f, 0.0f};
                const float far = std::fabs(mountBodyNearest(1, x, 0.8f, s, nrm));
                const float d = mountBodyRayExit(1, x, up) > 0.0f ? -far : far;
                const bool end = (i == 0 && k4 == 0) || (i == drawnN - 1 && k4 == 4);
                if (i == 0 && k4 == 0)
                    ends[0] = d;
                if (i == drawnN - 1 && k4 == 4)
                    ends[1] = d;
                if (end)
                    continue;
                ++samples;
                if (d < 0.0f) {
                    ++inside;
                    if (-d > depthMax)
                        depthMax = -d, deepAt = i;
                } else {
                    floatMax = std::fmax(floatMax, d);
                    floats.push_back(d);
                }
            }
        float med = 0.0f;
        if (!floats.empty()) {
            std::nth_element(floats.begin(), floats.begin() + static_cast<std::ptrdiff_t>(floats.size() / 2),
                             floats.end());
            med = floats[floats.size() / 2];
        }
        const ReinLayStat& ls = reinLayStats()[c & 3];
        std::snprintf(body, sizeof body,
                      " | body in %d of %d, depth %.4f@%d, float max %.4f med %.4f, bit %+.4f hand %+.4f | lay %.3f "
                      "lifted %d %.0f us q %d%s",
                      inside, samples, depthMax, deepAt, floatMax, med, ends[0], ends[1], ls.length, ls.lifted, ls.us,
                      ls.queries, ls.cold ? " cold" : "");
    }
    std::fprintf(stderr,
                 "[mod-mount] rein %s %u c%d: fixed %d k %d seg %.4f rest %.4f span %.3f | pieces %d gap %.4f@%d | "
                 "mouth %.4f hand %.4f pin-node %.3f (obj 0x%08x node %d) | sag %.3f | scale %.2f..%.2f | before: "
                 "rider %d horse %d%s\n",
                 mine ? "mount" : "agro", tick, c, static_cast<int>(ch->leafFixed),
                 static_cast<int>(ch->leafFixNodeOffset), ad->segmentLength, rest, dist3(mouth, pin), pieces, gap,
                 gapAt, startMouth, endPin, handNode, static_cast<std::uint32_t>(g.object), g.parentNodeId, sag, smin,
                 smax, st.riderTick == tick ? 1 : 0, st.horseTick == tick ? 1 : 0, body);
}
// AOM_MOUNT_REIN_DUMP=n (with AOM_MOUNT_SEAT_TRACE): every n ticks while the player rides the mount, each rein
// chain's points with its bit and its pin, and once a tick the mount's node matrices (nodeMatrices8, the skin matrices
// her model is drawn with, and nodeMatrices4), world, 3 x 4 each: what tools measure her reins against her mesh with.
inline void reinDump(::manager::ClothChain* ch, const ::manager::ClothChainDef* def) {
    static const int every = std::getenv("AOM_MOUNT_REIN_DUMP") ? std::atoi(std::getenv("AOM_MOUNT_REIN_DUMP")) : 0;
    const std::uint32_t tick = ::kernel::pad_backend_detail::tickCount();
    if (every <= 0 || tick % static_cast<std::uint32_t>(every) != 0)
        return;
    const std::uint32_t horse = wildHorse();
    const ::manager::LayoutClass* const hl = lcOf(horse);
    const ::manager::LayoutClass* const bl = ps2ptr<const ::manager::LayoutClass>(ch->layoutClass.addr);
    if (hl == nullptr || hl->posPtr.addr == 0 || hl->quatPtr.addr == 0)
        return;
    static std::uint32_t matsTick = ~0u;
    std::string s;
    char buf[160];
    if (matsTick != tick) {
        matsTick = tick;
        const float* r = ps2ptr<const float>(hl->posPtr.addr);
        const float* q = ps2ptr<const float>(hl->quatPtr.addr);
        std::snprintf(buf, sizeof buf, "root %.4f %.4f %.4f quat %.5f %.5f %.5f %.5f", r[0], r[1], r[2], q[0], q[1],
                      q[2], q[3]);
        s = buf;
        for (int set = 0; set < 2; ++set) {
            const ::kernel::Mat4* const mats = set == 0
                                                   ? (hl->nodeMatrices8.addr != 0 ? hl->nodeMatrices8.get() : nullptr)
                                                   : (hl->nodeMatrices4.addr != 0 ? hl->nodeMatrices4.get() : nullptr);
            s += set == 0 ? " | m8" : " | m4";
            for (int i = 0; mats != nullptr && i < hl->nbNodes; ++i)
                for (int rr = 0; rr < 4; ++rr) {
                    std::snprintf(buf, sizeof buf, " %.5f %.5f %.5f", mats[i].m[rr][0], mats[i].m[rr][1],
                                  mats[i].m[rr][2]);
                    s += buf;
                }
        }
        std::fprintf(stderr, "[mod-mount] rein-pose %u: %d nodes %s\n", tick, static_cast<int>(hl->nbNodes), s.c_str());
    }
    const ::manager::ClothWork* const cw = bl->clothWork.get();
    const int c = cw != nullptr ? static_cast<int>((reinterpret_cast<std::uintptr_t>(ch) -
                                                    reinterpret_cast<std::uintptr_t>(cw->chains.get())) /
                                                   sizeof(::manager::ClothChain))
                                : -1;
    const ::manager::ClothStrandAnchorDef* const ad =
        ps2ptr<const ::manager::ClothStrandAnchorDef>(static_cast<std::uint32_t>(def->strandAnchorTable));
    float mouth[3] = {0, 0, 0};
    for (int k = 0; k < ad->rootAnchorCount && k < 8 && bl->nodeMatrices4.addr != 0; ++k) {
        const ::manager::ClothAnchor* const a =
            ps2ptr<const ::manager::ClothAnchor>(static_cast<std::uint32_t>(ad->rootAnchors) +
                                                 static_cast<std::uint32_t>(k * sizeof(::manager::ClothAnchor)));
        const float* mx = &bl->nodeMatrices4.get()[a->node].m[0][0];
        const float* w = a->weightedLocalPos;
        for (int i = 0; i < 3; ++i)
            mouth[i] += mx[i] * w[0] + mx[4 + i] * w[1] + mx[8 + i] * w[2] + mx[12 + i] * w[3];
    }
    alignas(16) float pin[4] = {0, 0, 0, 0};
    ::manager::GetGeometryPointerPosition(pin, &ch->leafFixGeometryPointer);
    std::snprintf(buf, sizeof buf, "mouth %.4f %.4f %.4f pin %.4f %.4f %.4f pts", mouth[0], mouth[1], mouth[2], pin[0],
                  pin[1], pin[2]);
    s = buf;
    const float* pts = ps2ptr<const float>(static_cast<std::uint32_t>(
        ps2ptr<const ::manager::ClothStrand>(static_cast<std::uint32_t>(ch->strands))->curPositions));
    for (int i = 0; i < def->nodeCount && i < 32; ++i) {
        std::snprintf(buf, sizeof buf, " %.4f %.4f %.4f", pts[i * 4], pts[i * 4 + 1], pts[i * 4 + 2]);
        s += buf;
    }
    std::fprintf(stderr, "[mod-mount] rein-pts %u c%d: %s\n", tick, c, s.c_str());
}
// Each piece of the mount's rein chains (a type-1 chain's child objects, placed at its points and pointed at the next
// by ClothVelocityIntegrate) is scaled along its length to its span, as the game itself scales the first piece of a
// fixed chain (lc +0x98), so each piece's end meets the next piece.
inline bool hookMountReins(Frame& f) {
    using ::kernel::platform::modhook::load;
    const Mount& m = mount();
    ::manager::ClothChain* const ch = load<::manager::ClothChain*>(f.args[1]);
    if (ch == nullptr || ch->clothDef == 0 || ch->strands == 0)
        return false;
    const bool mine = m.bridleLc != 0 && ch->layoutClass.addr == m.bridleLc;
    const bool trace = seatTraceOn() && ch->layoutClass.addr == horseBridleLc(wildHorse());
    if (!mine && !trace)
        return false;
    const ::manager::ClothChainDef* const def =
        ps2ptr<const ::manager::ClothChainDef>(static_cast<std::uint32_t>(ch->clothDef));
    if (def->chainType != 1 || def->strandAnchorTable == 0)
        return false;
    const float rest =
        mine ? m.reinRest
             : ps2ptr<const ::manager::ClothStrandAnchorDef>(static_cast<std::uint32_t>(def->strandAnchorTable))
                   ->segmentLength;
    if (mine) {
        const std::uint32_t cur = static_cast<std::uint32_t>(
            ps2ptr<const ::manager::ClothStrand>(static_cast<std::uint32_t>(ch->strands))->curPositions);
        std::int32_t node = ::kernel::isysGroupForFirst(
            static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&ch->childGroup))));
        std::int32_t last = 0;
        MountReinTrace& t = mountReinTrace();
        t.pieces = 0;
        for (int i = 0; node != 0 && i + 1 < def->nodeCount && rest > 1e-6f; ++i) {
            last = node;
            ::manager::LayoutClass* const lc =
                ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(node)));
            const float* a = ps2ptr<const float>(cur + static_cast<std::uint32_t>(i) * 16u);
            const float span = dist3(a, a + 4);
            lc->scale[2] = span / rest;
            ::manager::UpdateLayoutClassSimpleGeometry(reinterpret_cast<std::uint8_t*>(lc), 0.0f);
            if (t.pieces < 16)
                t.span[t.pieces] = span, t.scale[t.pieces] = lc->scale[2];
            ++t.pieces;
            node = ::kernel::isysGroupForNext(node);
        }
        if (last != 0)
            ::kernel::isysGroupForExit(last);
        t.rest = rest;
    }
    if (trace)
        reinTrace(ch, def, rest, mine);
    if (trace && mine)
        reinDump(ch, def);
    return false;
}
// Agro's motions sampled on the mount's skeleton (the game's own pass, the motion-change turn): sampled on Agro's
// skeleton instead, so the root node the controller and the turn read is hers and nothing reads past her tracks.
inline bool hookMountSample(Frame& f) {
    using ::kernel::platform::modhook::load;
    const MountDrive& D = mountDrive();
    if (!D.sampleOn)
        return false;
    const std::uint32_t chain = load<std::uint32_t>(f.args[2]);
    if (D.horseSkel == 0 || (D.skel != 0 ? chain != D.skel : (chain == D.horseSkel || chain == D.playerSkel)))
        return false;
    const std::uint32_t res = load<std::uint32_t>(f.args[1]);
    const std::uint32_t rec = refEntry(res);
    if (rec < D.animLo || rec >= D.animHi)
        return false;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::GetMotionFloatFrame] = 1;
    ::manager::GetMotionFloatFrame(load<std::uint32_t>(f.args[0]), res, D.horseSkel, load<float>(f.args[3]));
    return true;
}
inline bool hookMountSampleLimit(Frame& f) {
    using ::kernel::platform::modhook::load;
    const MountDrive& D = mountDrive();
    if (!D.sampleOn)
        return false;
    const std::uint32_t chain = static_cast<std::uint32_t>(load<std::int32_t>(f.args[3]));
    if (D.horseSkel == 0 || (D.skel != 0 ? chain != D.skel : (chain == D.horseSkel || chain == D.playerSkel)))
        return false;
    const std::uint32_t res = static_cast<std::uint32_t>(load<std::int32_t>(f.args[2]));
    const std::uint32_t rec = refEntry(res);
    if (rec < D.animLo || rec >= D.animHi)
        return false;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::GetMotionFloatFrameWithLimitCaribration] = 1;
    ::manager::GetMotionFloatFrameWithLimitCaribration(load<std::int32_t>(f.args[0]), load<std::int32_t>(f.args[1]),
                                                       static_cast<std::int32_t>(res),
                                                       static_cast<std::int32_t>(D.horseSkel));
    return true;
}
// The horse's additive layers (the lean while steering, the kicks, the rein pulls) are Agro's motions, drawn by node
// number: on the mount's body they are left out.
// The same for the gaze layers (her head turned to what she looks at: Agro's gaze motions, decoded by node number)
// and for the additive layers of the option nodes and of the node matrices.
inline bool isMountBodyClass(const void* cc) {
    const MountDrive& D = mountDrive();
    if (!(D.on || D.sampleOn) || cc == nullptr)
        return false;
    const std::uint32_t horse = wildHorse();
    return horse != 0 && cc == static_cast<const void*>(::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse)));
}
inline bool hookMountNoAdditive(Frame& f) {
    using ::kernel::platform::modhook::load;
    return isMountBodyClass(load<::manager::CharacterClass*>(f.args[3]));
}
inline bool hookMountNoGaze(Frame& f) {
    using ::kernel::platform::modhook::load;
    return isMountBodyClass(load<::manager::CharacterClass*>(f.args[1]));
}
inline bool hookMountNoAddMatrix(Frame& f) {
    using ::kernel::platform::modhook::load;
    return isMountBodyClass(load<::manager::CharacterClass*>(f.args[3]));
}
inline bool hookMountNoAddOption(Frame& f) {
    using ::kernel::platform::modhook::load;
    return isMountBodyClass(load<std::uint8_t*>(f.args[2]));
}

// The horse's bridle object (HorseWork bridleObj, set by nico_setHorseBridleObjToHorseWork) and where it hangs: its
// object root against the horse's root, in the horse's root frame, and what it is parented to.
inline void mountBridleLog(std::uint32_t horse, bool mine) {
    const ::gamecore::HorseWork* const hw =
        reinterpret_cast<const ::gamecore::HorseWork*>(::gamecore::GetSCRCharaAIWorkPtr(ps2ptr<std::uint8_t>(horse)));
    const std::uint32_t b = hw != nullptr ? static_cast<std::uint32_t>(hw->bridleObj.addr) : 0u;
    ::manager::LayoutClass* const lc = lcOf(horse);
    ::manager::LayoutClass* const bl = b != 0 ? lcOf(b) : nullptr;
    if (b == 0 || bl == nullptr || lc == nullptr || lc->posPtr.addr == 0 || lc->quatPtr.addr == 0 ||
        bl->posPtr.addr == 0) {
        std::fprintf(stderr, "[mod-mount] bridle %s: none (bridle object 0x%08x)\n", mine ? "mount" : "agro", b);
        return;
    }
    const float* const r = ps2ptr<const float>(lc->posPtr.addr);
    const float* const bp = ps2ptr<const float>(bl->posPtr.addr);
    const float d[3] = {bp[0] - r[0], bp[1] - r[1], bp[2] - r[2]};
    float loc[3];
    worldToRoot(ps2ptr<const float>(lc->quatPtr.addr), d, loc);
    const ::manager::GeometryPointer* const g = &bl->geometryPointer;
    std::fprintf(stderr,
                 "[mod-mount] bridle %s: obj 0x%08x at (%.3f %.3f %.3f) in the horse's root frame, parented %d to obj "
                 "0x%08x node 0x%x (the horse 0x%08x), cloth %s\n",
                 mine ? "mount" : "agro", b, loc[0], loc[1], loc[2], static_cast<int>(bl->hasGeometryPointer),
                 bl->hasGeometryPointer != 0 ? static_cast<std::uint32_t>(g->object) : 0u,
                 bl->hasGeometryPointer != 0 ? static_cast<std::uint32_t>(g->parentNodeId) : 0u, horse,
                 bl->clothWork.addr != 0 ? "yes" : "no");
    // The horse's head node and where the bit sits on it (its frame), in the horse's root frame.
    ::manager::CharacterClass* const hcc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse));
    const int headIdx = hcc != nullptr ? skelNode(static_cast<std::uint32_t>(hcc->skeleton), "Bone_HEAD") : -1;
    if (headIdx >= 0 && headIdx < lc->nbNodes && lc->nodeMatrices4.addr != 0) {
        const float* hm = &lc->nodeMatrices4.get()[headIdx].m[0][0];
        const float hd[3] = {hm[12] - r[0], hm[13] - r[1], hm[14] - r[2]};
        float hl[3];
        worldToRoot(ps2ptr<const float>(lc->quatPtr.addr), hd, hl);
        std::fprintf(stderr, "[mod-mount] bridle %s: head node %d at (%.3f %.3f %.3f) in the horse's root frame\n",
                     mine ? "mount" : "agro", headIdx, hl[0], hl[1], hl[2]);
    }
    // Each rein chain: the nodes its root and pull anchors are skinned to, and where its first and last points hang
    // (the horse's root frame).
    const ::manager::ClothWork* const cw = bl->clothWork.addr != 0 ? bl->clothWork.get() : nullptr;
    for (int i = 0; cw != nullptr && i < cw->chainCount && i < 8; ++i) {
        const ::manager::ClothChain* const ch = ps2ptr<const ::manager::ClothChain>(
            cw->chains.addr + static_cast<std::uint32_t>(i * sizeof(::manager::ClothChain)));
        const ::manager::ClothChainDef* const def =
            ps2ptr<const ::manager::ClothChainDef>(static_cast<std::uint32_t>(ch->clothDef));
        std::string anchors;
        char buf[96];
        if (ch->clothDef != 0 && def->strandAnchorTable != 0) {
            const ::manager::ClothStrandAnchorDef* const ad =
                ps2ptr<const ::manager::ClothStrandAnchorDef>(static_cast<std::uint32_t>(def->strandAnchorTable));
            for (int k = 0; k < ad->rootAnchorCount && k < 4; ++k) {
                const ::manager::ClothAnchor* const a = ps2ptr<const ::manager::ClothAnchor>(
                    static_cast<std::uint32_t>(ad->rootAnchors) +
                    static_cast<std::uint32_t>(k * sizeof(::manager::ClothAnchor)));
                std::snprintf(buf, sizeof buf, " root n%d (%.3f %.3f %.3f %.2f)", a->node, a->weightedLocalPos[0],
                              a->weightedLocalPos[1], a->weightedLocalPos[2], a->weightedLocalPos[3]);
                anchors += buf;
            }
            for (int k = 0; k < ad->pullAnchorCount && k < 4; ++k) {
                const ::manager::ClothAnchor* const a = ps2ptr<const ::manager::ClothAnchor>(
                    static_cast<std::uint32_t>(ad->pullAnchors) +
                    static_cast<std::uint32_t>(k * sizeof(::manager::ClothAnchor)));
                std::snprintf(buf, sizeof buf, " pull n%d (%.3f %.3f %.3f %.2f)", a->node, a->weightedLocalPos[0],
                              a->weightedLocalPos[1], a->weightedLocalPos[2], a->weightedLocalPos[3]);
                anchors += buf;
            }
        }
        float first[3] = {0, 0, 0}, last[3] = {0, 0, 0};
        if (ch->strands != 0 && ch->clothDef != 0 && def->nodeCount > 0) {
            const ::manager::ClothStrand* const st =
                ps2ptr<const ::manager::ClothStrand>(static_cast<std::uint32_t>(ch->strands));
            const float* p0 = ps2ptr<const float>(static_cast<std::uint32_t>(st->curPositions));
            const float* p1 = ps2ptr<const float>(static_cast<std::uint32_t>(st->curPositions) +
                                                  static_cast<std::uint32_t>(def->nodeCount - 1) * 16u);
            const float d0[3] = {p0[0] - r[0], p0[1] - r[1], p0[2] - r[2]},
                        d1[3] = {p1[0] - r[0], p1[1] - r[1], p1[2] - r[2]};
            worldToRoot(ps2ptr<const float>(lc->quatPtr.addr), d0, first);
            worldToRoot(ps2ptr<const float>(lc->quatPtr.addr), d1, last);
        }
        std::fprintf(
            stderr,
            "[mod-mount] bridle %s chain %d: type %d, %d points, disp %d, leaf node %d | first (%.3f %.3f %.3f) "
            "last (%.3f %.3f %.3f) |%s\n",
            mine ? "mount" : "agro", i, ch->clothDef != 0 ? def->chainType : -1, ch->clothDef != 0 ? def->nodeCount : 0,
            ch->dispFlag, ch->leafFixNodeOffset, first[0], first[1], first[2], last[0], last[1], last[2],
            anchors.c_str());
    }
    const MountReinTrace& t = mountReinTrace();
    if (mine && t.pieces > 0) {
        std::string pieces;
        char buf[48];
        for (int k = 0; k < t.pieces && k < 16; ++k) {
            std::snprintf(buf, sizeof buf, " %.3f/x%.2f", t.span[k], t.scale[k]);
            pieces += buf;
        }
        std::fprintf(stderr, "[mod-mount] reins: %d pieces of rest %.3f, span/scale:%s\n", t.pieces, t.rest,
                     pieces.c_str());
    }
}

// Agro's bridle on a mount whose skeleton is not the horse's. Its reins are cloth chains whose root and pull anchors
// are skinned to the horse's nodes by number (both to HEAD, horse node 27, at the bit: head-local (+-0.088, -0.110,
// -0.457)): each anchor takes the mount's node of the same name, and with bridle_fit its root anchor moves to the bit's
// place on the mount's head (the left rein mirrored), its pull anchor keeping its offset from the root in world units,
// and the reins' segments are lengthened by its fourth number (their span from the mouth to the rider's hands).
// The bit itself is a rigid model drawn on the mount's node matrices by the horse's numbers: hidden on the mount.
inline void fitBridle(std::uint32_t horse, std::uint32_t horseSkel, std::uint32_t skel) {
    Mount& m = mount();
    const ::gamecore::HorseWork* const hw =
        reinterpret_cast<const ::gamecore::HorseWork*>(::gamecore::GetSCRCharaAIWorkPtr(ps2ptr<std::uint8_t>(horse)));
    const std::uint32_t b = hw != nullptr ? static_cast<std::uint32_t>(hw->bridleObj.addr) : 0u;
    ::manager::LayoutClass* const bl = b != 0 ? lcOf(b) : nullptr;
    if (bl == nullptr || horseSkel == 0 || skel == 0) {
        std::fprintf(stderr, "[mod-mount] %s: bridle fit: no bridle object\n", m.owner.c_str());
        return;
    }
    if (bl->dispBlock.addr != 0)
        bl->dispBlock->dispFlags |= ::manager::kDispModelHideModel;
    const float s = m.scale > 0.0f ? m.scale : 1.0f;
    const auto bits = [](float f) {
        std::uint32_t u;
        std::memcpy(&u, &f, 4);
        return u;
    };
    std::vector<std::uint32_t> done;
    int anchors = 0;
    const ::manager::ClothWork* const cw = bl->clothWork.addr != 0 ? bl->clothWork.get() : nullptr;
    for (int i = 0; cw != nullptr && i < cw->chainCount && i < 8; ++i) {
        const ::manager::ClothChain* const ch = ps2ptr<const ::manager::ClothChain>(
            cw->chains.addr + static_cast<std::uint32_t>(i * sizeof(::manager::ClothChain)));
        if (ch->clothDef == 0)
            continue;
        const ::manager::ClothChainDef* const def =
            ps2ptr<const ::manager::ClothChainDef>(static_cast<std::uint32_t>(ch->clothDef));
        for (int r = 0; r < def->strandCount && r < 16 && def->strandAnchorTable != 0; ++r) {
            const std::uint32_t adAt = static_cast<std::uint32_t>(def->strandAnchorTable) +
                                       static_cast<std::uint32_t>(r * sizeof(::manager::ClothStrandAnchorDef));
            if (std::find(done.begin(), done.end(), adAt) != done.end())
                continue;
            done.push_back(adAt);
            const ::manager::ClothStrandAnchorDef* const ad = ps2ptr<const ::manager::ClothStrandAnchorDef>(adAt);
            // The segment length is set each tick to the bit's span to the rider's hands (hookMountReinPin); the
            // game's own comes back at agro.unmount, and stays the pieces' drawn length.
            if (m.reinRest <= 0.0f)
                m.reinRest = ad->segmentLength;
            for (const std::size_t off : {offsetof(::manager::ClothStrandAnchorDef, segmentLength),
                                          offsetof(::manager::ClothStrandAnchorDef, invSegmentLength)})
                mountPatch(adAt + static_cast<std::uint32_t>(off), rd(adAt + static_cast<std::uint32_t>(off)));
            float root0[3] = {0, 0, 0}, root1[3] = {0, 0, 0};
            for (int pass = 0; pass < 2; ++pass) {
                const std::uint32_t list = static_cast<std::uint32_t>(pass == 0 ? ad->rootAnchors : ad->pullAnchors);
                const int count = pass == 0 ? ad->rootAnchorCount : ad->pullAnchorCount;
                for (int k = 0; k < count && k < 8 && list != 0; ++k) {
                    const std::uint32_t at = list + static_cast<std::uint32_t>(k * sizeof(::manager::ClothAnchor));
                    const ::manager::ClothAnchor* const a = ps2ptr<const ::manager::ClothAnchor>(at);
                    const std::string name =
                        a->node >= 0 && a->node < 256
                            ? cstrAt(rd(rd(horseSkel + 8u) + static_cast<std::uint32_t>(a->node) * 64u))
                            : std::string();
                    int j = skelNode(skel, name);
                    if (j < 0)
                        j = skelNode(skel, "Bone_HEAD");
                    if (j < 0)
                        continue;
                    const float w = a->weightedLocalPos[3];
                    const float old[3] = {a->weightedLocalPos[0], a->weightedLocalPos[1], a->weightedLocalPos[2]};
                    float nw[3] = {old[0], old[1], old[2]};
                    if (m.bridleFitSet && name == "Bone_HEAD") {
                        if (pass == 0) {
                            if (k == 0)
                                std::memcpy(root0, old, sizeof root0);
                            nw[0] = (old[0] < 0.0f ? -m.bridleFit[0] : m.bridleFit[0]) * w;
                            nw[1] = m.bridleFit[1] * w;
                            nw[2] = m.bridleFit[2] * w;
                            if (k == 0)
                                std::memcpy(root1, nw, sizeof root1);
                        } else {
                            for (int c = 0; c < 3; ++c)
                                nw[c] = root1[c] + (old[c] - root0[c]) / s;
                        }
                    }
                    mountPatch(at + static_cast<std::uint32_t>(offsetof(::manager::ClothAnchor, node)),
                               static_cast<std::uint32_t>(j));
                    for (int c = 0; c < 3; ++c)
                        mountPatch(at + static_cast<std::uint32_t>(offsetof(::manager::ClothAnchor, weightedLocalPos)) +
                                       static_cast<std::uint32_t>(c * 4),
                                   bits(nw[c]));
                    ++anchors;
                }
            }
        }
    }
    for (int k = 0; k < 2; ++k)
        m.reinFrameNode[k] = skelNode(skel, cstrAt(rd(rd(horseSkel + 8u) + (k == 0 ? 1u : 22u) * 64u)));
    // The reins lie on the mount's model (mod_mount_reins_backend.h): its vertices, skinned each tick.
    const int bodyTris = mountBodyLoad(horse);
    const ::manager::LayoutClass* const hlc = lcOf(horse);
    m.reinHead = bodyTris > 0 && hlc != nullptr && hlc->nodeMatrices8.addr != 0 ? skelNode(skel, "Bone_HEAD") : -1;
    std::fprintf(stderr,
                 "[mod-mount] %s: reins on the mount's model: its skin %d triangles (%d vertices at %d places, %d "
                 "edges), %d fur sheets of %d triangles left out, head node %d%s\n",
                 m.owner.c_str(), bodyTris, static_cast<int>(mountBody().rest.size() / 3), mountBody().welded,
                 mountBody().edgeCount, mountBody().sheets, mountBody().sheetTris, m.reinHead,
                 m.reinHead >= 0 ? "" : " (not laid: the strap runs taut, the horse's frames on its nodes)");
    m.bridleLc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bl));
    std::fprintf(
        stderr,
        "[mod-mount] %s: bridle fit: %d rein anchor(s) on the mount's nodes by name%s, pieces %.3f long, clamp "
        "frames on nodes %d and %d (the horse's 1 and 22), bit hidden; bridle node matrices 0x%08x (%d), the "
        "mount's 0x%08x / 0x%08x (%d)\n",
        m.owner.c_str(), anchors, m.bridleFitSet ? ", root anchors at bridle_fit" : "", m.reinRest, m.reinFrameNode[0],
        m.reinFrameNode[1], static_cast<std::uint32_t>(bl->nodeMatrices2.addr), static_cast<int>(bl->nbNodes),
        lcOf(horse) ? static_cast<std::uint32_t>(lcOf(horse)->nodeMatrices2.addr) : 0u,
        lcOf(horse) ? static_cast<std::uint32_t>(lcOf(horse)->nodeMatrices4.addr) : 0u,
        lcOf(horse) ? static_cast<int>(lcOf(horse)->nbNodes) : 0);
}

inline void mountSeatHook(bool on) {
    ::kernel::platform::modHooksSetHost("optionNodeParentChainAccum", on ? &hookMountSeat : nullptr);
    ::kernel::platform::modHooksSetHost("GetCharaRootDynamics", on ? &hookMountTravel : nullptr);
    ::kernel::platform::modHooksSetHostAfter("processAnimationIK", on ? &hookMountBody : nullptr);
    ::kernel::platform::modHooksSetHost("charaAIActionDecision", on ? &hookMountRiderInput : nullptr);
    ::kernel::platform::modHooksSetHost("CheckControlDef", on ? &hookMountRiderControl : nullptr);
    ::kernel::platform::modHooksSetHost("resolveAndCopyMotionSlot", on ? &hookMountRiderSync : nullptr);
    ::kernel::platform::modHooksSetHost("setHorseForceKeyIfRiding", on ? &hookMountRiderKick : nullptr);
    ::kernel::platform::modHooksSetHost("SCRFuncConditionStillnessTimerSet", on ? &hookMountStillness : nullptr);
    ::kernel::platform::modHooksSetHost("transformArrayPointsZClip", on ? &hookMountReinPin : nullptr);
    ::kernel::platform::modHooksSetHostAfter("ClothVelocityIntegrate", on ? &hookMountReins : nullptr);
    ::kernel::platform::modHooksSetHost("GetMotionFloatFrame", on ? &hookMountSample : nullptr);
    ::kernel::platform::modHooksSetHost("GetMotionFloatFrameWithLimitCaribration",
                                        on ? &hookMountSampleLimit : nullptr);
    ::kernel::platform::modHooksSetHost("AddCharacterClassSubGeometries", on ? &hookMountNoAdditive : nullptr);
    ::kernel::platform::modHooksSetHost("GetCharacterClassGazeAddMotions", on ? &hookMountNoGaze : nullptr);
    ::kernel::platform::modHooksSetHost("AddCharacterClassSubGeometriesOfMatrix", on ? &hookMountNoAddMatrix : nullptr);
    ::kernel::platform::modHooksSetHost("AddCharacterClassOptionNodeSubGeometries",
                                        on ? &hookMountNoAddOption : nullptr);
}

// The mount's collision across its flank: rays from one side to the other at heights about the root, and one down.
inline void mountColProfile(std::uint32_t obj, const char* label) {
    ::manager::LayoutClass* const lc = lcOf(obj);
    if (lc == nullptr || lc->posPtr.addr == 0 || lc->quatPtr.addr == 0)
        return;
    const float* r = ps2ptr<const float>(lc->posPtr.addr);
    const float yaw = yawOfQuat(ps2ptr<const float>(lc->quatPtr.addr));
    const float sx = std::cos(yaw), sz = -std::sin(yaw);
    std::string line;
    char buf[64];
    for (int k = -12; k <= 10; ++k) {
        const float dy = 0.2f * static_cast<float>(k);
        const float a[3] = {r[0] + 3 * sx, r[1] + dy, r[2] + 3 * sz}, b[3] = {r[0] - 3 * sx, r[1] + dy, r[2] - 3 * sz};
        float hit[3];
        int group = -1;
        if (bodyRay(obj, a, b, hit, &group)) {
            std::snprintf(buf, sizeof buf, " %+.1f:%.2f/g%d", dy,
                          std::sqrt((hit[0] - r[0]) * (hit[0] - r[0]) + (hit[2] - r[2]) * (hit[2] - r[2])), group);
            line += buf;
        }
    }
    const float a[3] = {r[0], r[1] + 3, r[2]}, b[3] = {r[0], r[1] - 3, r[2]};
    float hit[3] = {0, 0, 0};
    int group = -1;
    const bool down = bodyRay(obj, a, b, hit, &group);
    std::fprintf(stderr,
                 "[mod-mount] collision %s: root y %.2f; side hits (height: distance/group):%s; down %s %.2f g%d\n",
                 label, r[1], line.empty() ? " none" : line.c_str(), down ? "hit" : "miss", hit[1] - r[1], group);
}

inline void mountFail(const std::string& why) {
    Mount& m = mount();
    MountDrive& B = mountDrive();
    B.on = B.sampleOn = false;
    B.skel = 0;
    m.bridleLc = 0;
    mountUnpatch();
    if (m.heldModel)
        ::gamecore::mod_stage::release(m.modelStage);
    if (m.heldAnim)
        ::gamecore::mod_stage::release(m.animStage);
    m.heldModel = m.heldAnim = false;
    m.st = Mount::St::Failed;
    m.reason = why;
    std::fprintf(stderr, "[mod-mount] %s: failed: %s\n", m.owner.c_str(), why.c_str());
}

// The horse stage's layout rows that depend on the horse's GameObject (stage 186: her bridle, HORSE_A_BRIDLE, an
// alias layout object whose start st_nico_horseBridle hands it to her HorseWork). initlayout makes them in its second
// sweep, loadStageObjectVisible(pool, row, ZeroPoint, 1, visFlag), once her GameObject holds her object.
struct HorseDependent {
    std::uint32_t elem, cell;  // the layout row and its GameObject inner +8 (the made object)
};
inline std::vector<HorseDependent> horseDependents(std::uint32_t horseGameObj) {
    std::vector<HorseDependent> out;
    const auto base = [](std::uint32_t ref) -> std::uint32_t {
        if (!::kernel::ps2mem::isMapped(ref, 4))
            return 0;
        const std::uint32_t tag = rd(ref);
        const std::uint32_t b = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                                    ? rd(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                                    : 0u;
        return b == static_cast<std::uint32_t>(DldSysUndefSymbol) || !::kernel::ps2mem::isMapped(b, 0x14) ? 0u : b;
    };
    const std::int32_t stage = static_cast<std::int32_t>(rd(cell::gamecore::currentHorseCharaId));
    const std::uint32_t sd = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(gcGetStageData(stage)));
    if (stage <= 0 || sd == 0 || horseGameObj == 0)
        return out;
    const std::uint32_t layoutData = refEntry(sd + offsetof(StageData, layoutRef));
    const std::uint32_t node = layoutData != 0 ? base(layoutData) : 0u;
    const std::uint32_t first = layoutData != 0 ? refEntry(layoutData) : 0u;
    const std::uint32_t count = node != 0 ? rd(node + 0xCu) : 0u;
    for (std::uint32_t i = 0; i < count && i < 64 && first != 0; ++i) {
        const std::uint32_t elem = first + i * static_cast<std::uint32_t>(sizeof(StageLayout));
        const std::uint32_t dep = base(elem + offsetof(StageLayout, dependencyRef));
        const std::uint32_t gobj = base(elem + offsetof(StageLayout, gameObjectRef));
        if (dep == 0 || gobj == 0 || ps2ptr<::kernel::SheetHeader>(dep)->dataAdrs != horseGameObj ||
            static_cast<std::int32_t>(rd(gobj + 8u)) != loadObjClassValue("_GameObject") || rd(gobj + 0x10u) == 0)
            continue;
        out.push_back({elem, rd(gobj + 0x10u) + static_cast<std::uint32_t>(offsetof(GameObject, loadedObj))});
    }
    return out;
}

// The mount's skeleton carries the horse's nodes, by number and name (what the bridle, an alias drawn on its target's
// node matrices, is bound to).
inline bool hasHorseNodes(std::uint32_t skel, const std::vector<std::string>& horse) {
    if (skel == 0 || horse.empty() || static_cast<std::size_t>(rd(skel + 4u)) < horse.size())
        return false;
    for (std::size_t i = 0; i < horse.size(); ++i)
        if (horse[i] != cstrAt(rd(rd(skel + 8u) + static_cast<std::uint32_t>(i) * 64u)))
            return false;
    return true;
}
inline std::vector<std::string> skelNames(std::uint32_t skel) {
    std::vector<std::string> out;
    const int n = skel != 0 ? static_cast<int>(rd(skel + 4u)) : 0;
    for (int i = 0; i < n && i < 256; ++i)
        out.push_back(cstrAt(rd(rd(skel + 8u) + static_cast<std::uint32_t>(i) * 64u)));
    return out;
}

inline void makeHorseDependents(const std::vector<HorseDependent>& deps) {
    for (const HorseDependent& d : deps)
        if (rd(d.cell) == 0)
            loadStageObjectVisible(static_cast<std::uint32_t>(::kernel::rootPtn), d.elem, cell::kernel::ZeroPoint, 1u,
                                   0u);
}

// Agro made again from her own GameObject at her place: her def is what changed. Her dependents (the bridle) are
// unloaded after her, as initlayout's teardown pass unloads the stage's rows in order, and made again after her by
// the call of its second sweep, when `dependents` (Agro herself always; a mount by its bridle option).
inline std::uint32_t remakeHorse(std::uint32_t old, bool dependents) {
    Mount& m = mount();
    float pos[4] = {0, 0, 0, 1}, quat[4] = {0, 0, 0, 1};
    if (::manager::LayoutClass* const lc = lcOf(old); lc != nullptr && lc->posPtr.addr && lc->quatPtr.addr) {
        std::memcpy(pos, ps2ptr<const float>(lc->posPtr.addr), 12);
        std::memcpy(quat, ps2ptr<const float>(lc->quatPtr.addr), 16);
    }
    pos[3] = 1.0f;
    const std::vector<HorseDependent> deps = horseDependents(m.gameObj);
    ::gamecore::unloadObj(static_cast<int>(old));
    for (const HorseDependent& d : deps) {
        if (const std::uint32_t b = rd(d.cell); b != 0)
            ::gamecore::unloadObj(static_cast<int>(b));
        wr(d.cell, 0);
        ps2ptr<StageLayout>(d.elem)->loadedObj = 0;
    }
    waitFrames(5);
    if (m.geo == 0)
        m.geo = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x30, 0x10));
    float* const g = ps2ptr<float>(m.geo);
    const float scale[4] = {m.scale, m.scale, m.scale, 1.0f};
    std::memcpy(g, pos, 16);
    std::memcpy(g + 4, quat, 16);
    std::memcpy(g + 8, scale, 16);
    std::uint32_t info[15] = {};
    info[0] = cell::kernel::ZeroPoint;
    info[1] = m.geo;
    info[2] = m.geo + 16u;
    info[3] = m.geo + 32u;
    info[7] = 1;
    info[11] = 1;
    const std::int32_t obj = loadObj_linkimpl(m.gameObj, info, static_cast<std::uint32_t>(::kernel::rootPtn), 0, 0, 4);
    if (obj != 0)
        wr(m.gameObj + 8u, static_cast<std::uint32_t>(obj));
    // The horse stage loads through stagemanager_loadstagecore(rootPtn, stage, -1, 0) (gStatLoadHorseChara), so
    // initlayout ran with pool rootPtn and visFlag 0.
    if (obj != 0 && dependents)
        makeHorseDependents(deps);
    waitFrames(2);
    std::fprintf(stderr, "[mod-mount] remade obj 0x%08x: %zu dependent row(s) of stage %d, %s\n",
                 static_cast<std::uint32_t>(obj), deps.size(),
                 static_cast<int>(rd(cell::gamecore::currentHorseCharaId)), dependents ? "made again" : "left out");
    return static_cast<std::uint32_t>(obj);
}

inline std::uint32_t horseGameObj(std::uint32_t horse) {
    for (const char* n : {"GameObject_HORSE_A", "GameObject_UMA", "GameObject_HORSE"}) {
        const std::uint32_t g = recordOf(n);
        if (g == 0)
            continue;
        const std::uint32_t d = refEntry(g);
        std::fprintf(stderr, "[mod-mount] %s: record 0x%08x def 0x%08x class 0x%08x obj 0x%08x (Agro 0x%08x)\n", n, g,
                     d, d ? rd(d + 8u) : 0u, rd(g + 8u), horse);
        if (d != 0 && rd(d + 8u) == 0x00030003u)
            return g;
    }
    return 0;
}

inline void doMount() {
    Mount& m = mount();
    const std::uint32_t horse = wildHorse();
    if (horse == 0)
        return mountFail("Agro is not in the world");
    mountColProfile(horse, "Agro");
    m.sigilsBefore = weakPointTextures();
    // The motions' stage first: the character's motion table links its animation sheet when it loads.
    if (!holdStage(m.animStage))
        return mountFail("stage " + std::to_string(m.animStage) + "'s sheets did not load");
    m.heldAnim = true;
    if (m.modelStage != m.animStage) {
        if (!holdStage(m.modelStage))
            return mountFail("stage " + std::to_string(m.modelStage) + "'s sheets did not load");
        m.heldModel = true;
    }
    waitFrames(30);
    const std::uint32_t cGo = recordOf(("GameObject_" + m.object).c_str());
    const std::uint32_t cDef = cGo != 0 ? refEntry(cGo) : 0u;
    if (cDef == 0)
        return mountFail("GameObject_" + m.object + " is not in stage " + std::to_string(m.modelStage));
    m.gameObj = horseGameObj(horse);
    m.def = m.gameObj != 0 ? refEntry(m.gameObj) : 0u;
    if (m.def == 0)
        return mountFail("Agro's GameObject was not found");

    // Skeleton and model are required; a character without a shadow model (an imported one: Dormin's form has none)
    // makes the mount without the horse's, which is bound to the horse's nodes.
    const auto hasRef = [](std::uint32_t slot) {
        return slot != 0 && rd(slot) != 0 && rd(slot) != static_cast<std::uint32_t>(DldSysUndefSymbol);
    };
    for (std::uint32_t off : {0x0Cu, 0x14u})
        if (refSlot(m.def + off) == 0 || !hasRef(refSlot(cDef + off)))
            return mountFail("def +0x" + std::to_string(off) + " has no reference to swap");
    const bool shadow = refSlot(m.def + 0x1Cu) != 0 && hasRef(refSlot(cDef + 0x1Cu));
    // A game character keeps Agro's collision: the player's mount rows test its attribute classes. An imported
    // mount's own collision follows its own body (its triangles, skinned to its nodes), and the import gives it the
    // horse's body attribute (tools/new_mount.py), so it takes that in place of hers, bound to the horse's nodes.
    const bool ownCollision = !m.group.empty() && refSlot(m.def + 0x20u) != 0 && hasRef(refSlot(cDef + 0x20u));
    // The character's loaded animations by file stem, from every row of its motion table, and by the row's own motion
    // name (+0x00; an import names each row by its motion). A name in the map is the stem without the character's own
    // "<model>_A_" prefix (the prefix most of its animations carry; Cenobia's table also plays Celosia's leo_A_ turns),
    // a whole stem, or a row's motion name.
    std::map<std::string, std::uint32_t> anims, rowNames, animRows, tails;  // animRows: stem or row name -> its row
    std::map<std::string, int> prefixes;
    const std::uint32_t mtSlot = refSlot(cDef + 0xDCu);
    const std::uint32_t mt = mtSlot != 0 ? rd(mtSlot) : 0u;
    if (mt != 0 && ::kernel::ps2mem::isMapped(mt, 0x14)) {
        const std::uint32_t n = rd(mt + 12u), data = rd(mt + 16u), stride = rd(rd(mt + 8u) + 12u);
        for (std::uint32_t i = 0; i < n && i < 4096 && stride != 0; ++i) {
            const std::uint32_t res = refEntry(data + i * stride + 0x50u);
            if (res == 0 || rd(res + 0x0Cu) == 0)
                continue;
            const std::string stem = animStem(cstrAt(rd(res)));
            if (anims.emplace(stem, res).second)
                ++prefixes[animPrefix(stem)];
            tails.emplace(stem.substr(animPrefix(stem).size()), res);
            animRows.emplace(stem, data + i * stride);
            const char* const row = cstrAt(rd(data + i * stride));
            if (row[0] != 0) {
                rowNames.emplace(row, res);
                animRows.emplace(row, data + i * stride);
            }
        }
    }
    std::string own;
    int best = 0;
    for (const auto& kv : prefixes)
        if (kv.second > best)
            best = kv.second, own = kv.first;
    const auto findAnim = [&](const std::string& name) -> std::uint32_t {
        auto a = anims.find(own + name);
        if (a == anims.end())
            a = anims.find(name);
        if (a != anims.end())
            return a->second;
        a = tails.find(name);
        if (a != tails.end())
            return a->second;
        a = rowNames.find(name);
        return a != rowNames.end() ? a->second : 0u;
    };
    m.charAnims = static_cast<int>(anims.size());
    // The additive hold: the mod's, else Celosia's dummy, else the import's additive slot (its rest pose).
    if (findAnim(m.fallbackAdd) == 0 && !m.fallbackAddSet)
        for (const char* alt : {"add_insight_dummy", "add_common_reaction"})
            if (findAnim(alt) != 0) {
                m.fallbackAdd = alt;
                break;
            }
    if (!m.drive)
        expandMountGaits(m.map, m.gaits);
    const std::uint32_t fb = findAnim(m.fallback), fbAdd = findAnim(m.fallbackAdd);
    if (!m.drive && (fb == 0 || fbAdd == 0))
        return mountFail("the character has no loaded motion named '" + (fb == 0 ? m.fallback : m.fallbackAdd) + "' (" +
                         std::to_string(anims.size()) + " loaded)");

    // Her animation sheet: each record takes the mapped animation's loaded resource.
    const std::uint32_t hcSlot = refSlot(m.def + 0xE0u);
    const std::uint32_t hc = hcSlot != 0 ? rd(hcSlot) : 0u;
    if (hc == 0 || !::kernel::ps2mem::isMapped(hc, 0x14))
        return mountFail("Agro's animation sheet is not loaded");
    const std::uint32_t n = rd(hc + 12u), data = rd(hc + 16u), stride = rd(rd(hc + 8u) + 12u);
    m.animCount = static_cast<int>(n);
    m.mapped = m.fellBack = 0;
    MountDrive& B = mountDrive();
    const std::uint32_t keepBuf = B.buf;
    B = MountDrive{};
    B.buf = keepBuf;
    if (m.drive) {
        // control = "colossus": Agro's animation sheet stays hers. The drive's motions are the character's whole
        // motion table, its transitions the rows of its motion orient sheets.
        if (mt == 0 || !::kernel::ps2mem::isMapped(mt, 0x14))
            return mountFail("the character's motion table is not loaded");
        const std::uint32_t mn = rd(mt + 12u), mdata = rd(mt + 16u), mstride = rd(rd(mt + 8u) + 12u);
        for (std::uint32_t i = 0; i < mn && i < 1024 && mstride >= 0xDCu; ++i) {
            DriveMotion dm;
            dm.row = mdata + i * mstride;
            const std::uint32_t res = refEntry(dm.row + 0x50u);
            if (res != 0 && rd(res + 0x0Cu) != 0) {
                dm.name = animTail(cstrAt(rd(res)));
                dm.frames = ::manager::GetMotionResourceOriginalFrames(static_cast<std::int32_t>(dm.row + 0x50u));
                dm.rate = static_cast<float>(ps2ptr<::manager::MotionKind>(dm.row)->frameRate);
                dm.stretch = ::manager::GetMotionStretchRatio(static_cast<std::int32_t>(dm.row + 0x50u));
                dm.turns = ps2ptr<::manager::MotionKind>(dm.row)->changeRootTurnDeg == 1000;
                dm.rotLimit = static_cast<float>(ps2ptr<::manager::MotionKind>(dm.row)->rotationLimit);
                dm.rotInterp = ps2ptr<::manager::MotionKind>(dm.row)->rotationInterpTime;
                alignas(16) float r0[4] = {0, 0, 0, 0}, r1[4] = {0, 0, 0, 0};
                if (dm.frames > 1) {
                    ::manager::GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(r0), dm.row + 0x50u, 0);
                    ::manager::GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(r1), dm.row + 0x50u,
                                                     dm.frames - 1);
                }
                for (int c = 0; c < 3; ++c)
                    dm.travel[c] = r1[c] - r0[c];
                dm.stride = std::sqrt(dm.travel[0] * dm.travel[0] + dm.travel[2] * dm.travel[2]);
                if (const auto sp = m.speeds.find(dm.name); sp != m.speeds.end())
                    dm.speed = sp->second;
            } else {
                dm.row = 0;
            }
            if (dm.row != 0)
                B.byRow[dm.row] = static_cast<int>(B.motions.size());
            B.motions.push_back(dm);
        }
        const auto motionNamed = [&](const std::string& name) -> int {
            for (std::size_t i = 0; i < B.motions.size(); ++i)
                if (B.motions[i].ok() && B.motions[i].name == name)
                    return static_cast<int>(i);
            return -1;
        };
        // Its motion orient sheets (SH_MotionOrient<name>, `orient` names them, comma between).
        const std::uint32_t elseKind =
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("MotOriKind_ELSE"));
        const std::uint32_t elseType = ::kernel::xff_import::resolveImport("_ElseOriKind");
        std::uint32_t keySheet = 0;
        for (std::size_t at = 0; at <= m.orient.size();) {
            std::size_t comma = m.orient.find(',', at);
            if (comma == std::string::npos)
                comma = m.orient.size();
            const std::string name = m.orient.substr(at, comma - at);
            at = comma + 1;
            if (name.empty())
                continue;
            std::int32_t v = 0;
            const std::string sym = "SH_MotionOrient" + name;
            if (::kernel::isysSearchSymbol(&v, ::kernel::MakeStrHashValue(sym.c_str())) != 1 || v == 0 ||
                !::kernel::ps2mem::isMapped(static_cast<std::uint32_t>(v), 0x14))
                return mountFail("orient: no motion orient sheet " + sym + " is loaded");
            const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(v));
            const std::uint32_t rs = h->type->recordSize;
            int kept = 0;
            for (std::uint32_t i = 0; i < h->count && i < 4096 && rs >= sizeof(::manager::MotionOrient); ++i) {
                const std::uint32_t e = h->dataAdrs + i * rs;
                const std::uint32_t from = refEntry(e), key = refEntry(e + 4u), to = refEntry(e + 8u);
                const std::uint32_t kslot = refSlot(e + 4u);
                const std::uint32_t ksheet = kslot != 0 ? rd(kslot) : 0u;
                DriveRow r;
                r.from = B.byRow.count(from) != 0 ? B.byRow[from] : -2;
                r.to = B.byRow.count(to) != 0 ? B.byRow[to] : -1;
                r.key = key;
                r.at = ps2ptr<::manager::MotionOrient>(e)->shiftFrame;
                r.interp = ps2ptr<::manager::MotionOrient>(e)->interpFrames;
                r.otherwise = key == elseKind || (ksheet != 0 && ::kernel::ps2mem::isMapped(ksheet, 0x14) &&
                                                  ps2ptr<::kernel::SheetHeader>(ksheet)->type.addr == elseType);
                if (!r.otherwise && keySheet == 0 && ksheet != 0)
                    keySheet = ksheet;
                if (r.to < 0)
                    continue;
                B.rows.push_back(r);
                ++kept;
            }
            std::fprintf(stderr, "[mod-mount] %s: orient %s: %u rows, %d to the character's motions\n", m.owner.c_str(),
                         sym.c_str(), h->count, kept);
        }
        // The keys, by what they ask: "#n" is row n of the orient keys' sheet, else an exported key's name.
        for (const auto& kv : m.keyNames) {
            const int k = driveKeyOf(kv.first);
            std::uint32_t rec = 0;
            if (!kv.second.empty() && kv.second[0] == '#' && keySheet != 0) {
                const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(keySheet);
                const std::uint32_t n = static_cast<std::uint32_t>(std::atoi(kv.second.c_str() + 1));
                rec = n < h->count ? h->dataAdrs + n * h->type->recordSize : 0u;
            } else if (const std::uint32_t imp = ::kernel::xff_import::resolveImport(kv.second.c_str()); imp != 0) {
                rec = ::kernel::xff_import::rd32(imp);
            }
            if (k < 0 || rec == 0)
                return mountFail("keys." + kv.first + ": no orient key '" + kv.second + "'");
            B.keys[k] = rec;
        }
        // Every key her rows use, with the row it is in its sheet and its label: what the mod names (`keys`).
        {
            std::map<std::uint32_t, int> used;
            for (const DriveRow& r : B.rows)
                if (!r.otherwise)
                    ++used[r.key];
            for (const auto& kv : used) {
                int row = -1;
                if (keySheet != 0) {
                    const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(keySheet);
                    const std::uint32_t rs = h->type->recordSize;
                    if (kv.first >= h->dataAdrs && rs != 0 && (kv.first - h->dataAdrs) % rs == 0)
                        row = static_cast<int>((kv.first - h->dataAdrs) / rs);
                }
                std::string label;
                for (const char* c = cstrAt(rd(kv.first)); *c != 0 && label.size() < 96; ++c) {
                    char hx[4];
                    std::snprintf(hx, sizeof hx, "%02x", static_cast<unsigned char>(*c));
                    label += static_cast<unsigned char>(*c) < 0x80 && *c >= 0x20 ? std::string(1, *c) : hx;
                }
                std::string asked;
                for (int k = 0; k < kDriveKeys; ++k)
                    if (B.keys[k] == kv.first)
                        asked += std::string(" ") + driveKeyName(k);
                std::fprintf(stderr, "[mod-mount] %s: orient key #%d in %d rows, label '%s'%s\n", m.owner.c_str(), row,
                             kv.second, label.c_str(), asked.c_str());
            }
        }
        B.idle = motionNamed(m.idleName);
        B.walk = motionNamed(m.walkName);
        B.run = motionNamed(m.runName);
        B.back = m.backName.empty() ? -1 : motionNamed(m.backName);
        B.charge = m.chargeName.empty() ? -1 : motionNamed(m.chargeName);
        B.chargeSpeed = m.chargeSpeed;
        B.chargeTime = m.chargeTime;
        B.blowRadius = m.blowRadius;
        if (B.idle < 0 || B.walk < 0 || B.run < 0)
            return mountFail("control = \"colossus\" needs idle, walk and run, motions of the character (idle '" +
                             m.idleName + "', walk '" + m.walkName + "', run '" + m.runName + "')");
        for (int k : {kKeyGo, kKeyStop})
            if (B.keys[k] == 0)
                return mountFail(std::string("control = \"colossus\" needs keys.") + driveKeyName(k));
        for (std::size_t i = 0; i < B.motions.size(); ++i) {
            const DriveMotion& dm = B.motions[i];
            if (!dm.ok())
                continue;
            int out = 0;
            for (const DriveRow& r : B.rows)
                out += r.from == static_cast<int>(i) ? 1 : 0;
            std::fprintf(stderr,
                         "[mod-mount] %s: drive motion %zu %s: %d poses, rate %.0f, stretch %.3f, speed %.2f, %s, "
                         "turn rate %.0f over %.2f s, travel (%.3f %.3f %.3f), %d rows from it\n",
                         m.owner.c_str(), i, dm.name.c_str(), dm.frames, dm.rate, dm.stretch, dm.speed,
                         dm.turns ? "turns the root" : "keeps the root", dm.rotLimit, dm.rotInterp, dm.travel[0],
                         dm.travel[1], dm.travel[2], out);
        }
        // Agro's rows the rider's riding motions are paired with, and her own pad-neutral slow-down time.
        {
            const std::uint32_t pmS = refSlot(m.def + 0xDCu);
            const std::uint32_t pmT = pmS != 0 ? rd(pmS) : 0u;
            if (pmT != 0 && ::kernel::ps2mem::isMapped(pmT, 0x14)) {
                const std::uint32_t rows = rd(pmT + 12u), rdata = rd(pmT + 16u), rstride = rd(rd(pmT + 8u) + 12u);
                for (std::uint32_t i = 0; i < rows && i < 4096 && rstride >= 0xDCu; ++i) {
                    const std::uint32_t row = rdata + i * rstride;
                    const std::string tail = bodyHorseTail(row);
                    std::uint32_t* const cell = tail == "uma_stand1" ? &B.agroStand
                                                : tail == "uma_walk" ? &B.agroWalk
                                                : tail == "uma_run"  ? &B.agroRun
                                                : tail == "uma_back" ? &B.agroBack
                                                                     : nullptr;
                    if (cell != nullptr && *cell == 0)
                        *cell = row;
                    // Her own turns would turn the object at their motion change (changeRootTurnDeg 1000): while the
                    // drive holds the heading, they keep the root.
                    if (ps2ptr<::manager::MotionKind>(row)->changeRootTurnDeg == 1000)
                        mountPatch(row + static_cast<std::uint32_t>(offsetof(::manager::MotionKind, changeRootTurnDeg)),
                                   static_cast<std::uint32_t>(-1000));
                }
            }
            const ::gamecore::HorseWork* const hw = reinterpret_cast<const ::gamecore::HorseWork*>(
                ::gamecore::GetSCRCharaAIWorkPtr(ps2ptr<std::uint8_t>(horse)));
            const ::gamecore::HorseEditWorkInitData* const ed =
                hw != nullptr && hw->editData.addr != 0
                    ? ps2ptr<const ::gamecore::HorseEditWorkInitData>(static_cast<std::uint32_t>(hw->editData.addr))
                    : nullptr;
            B.neutralSlowDown = ed != nullptr ? ed->padNeutralSlowDownTime : 0.0f;
            std::fprintf(stderr,
                         "[mod-mount] %s: rider's rows stand 0x%08x walk 0x%08x run 0x%08x back 0x%08x; Agro's pad-"
                         "neutral slow-down %.2f s\n",
                         m.owner.c_str(), B.agroStand, B.agroWalk, B.agroRun, B.agroBack, B.neutralSlowDown);
        }
        B.animLo = data;
        B.animHi = data + n * stride;
        ::manager::CharacterClass* const hcc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse));
        B.horseSkel = hcc != nullptr ? static_cast<std::uint32_t>(hcc->skeleton) : 0u;
        const std::uint32_t pl = playerObj();
        ::manager::CharacterClass* const pcc =
            pl != 0 ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(pl)) : nullptr;
        B.playerSkel = pcc != nullptr ? static_cast<std::uint32_t>(pcc->skeleton) : 0u;
        if (B.buf == 0)
            B.buf = static_cast<std::uint32_t>(
                ::kernel::ps2mem::createPartition(kDrivePoses * kDrivePoseNodes * 16 + 64, 0x10));
        B.sampleOn = true;
    }
    // The sheet also holds the rider's riding motions (player_A_uma_walk ...: his sync table plays them while he rides):
    // only the records with the horse's own prefix, the sheet's most common, are the horse's.
    std::map<std::string, int> sheetPrefixes;
    for (std::uint32_t i = 0; i < n && i < 4096 && stride >= 0x10u; ++i)
        ++sheetPrefixes[animPrefix(animStem(cstrAt(rd(data + i * stride))))];
    std::string horsePrefix;
    int horseCount = 0;
    for (const auto& kv : sheetPrefixes)
        if (kv.second > horseCount)
            horseCount = kv.second, horsePrefix = kv.first;
    for (std::uint32_t i = 0; i < n && i < 4096 && stride >= 0x10u && !m.drive; ++i) {
        const std::uint32_t rec = data + i * stride;
        if (animPrefix(animStem(cstrAt(rd(rec)))) != horsePrefix)
            continue;
        const std::string tail = animTail(cstrAt(rd(rec)));
        // An additive layer (the horse's "add_" / "adds_" records) holds an additive of the character's own.
        const bool additive = tail.compare(0, 4, "add_") == 0 || tail.compare(0, 5, "adds_") == 0;
        std::uint32_t src = additive ? fbAdd : fb;
        const auto mi = m.map.find(tail);
        const std::uint32_t got = mi != m.map.end() ? findAnim(mi->second) : 0u;
        if (got != 0) {
            src = got;
            ++m.mapped;
        } else {
            if (mi != m.map.end())
                std::fprintf(stderr, "[mod-mount] %s: map %s -> %s: no such loaded motion, holds %s\n", m.owner.c_str(),
                             tail.c_str(), mi->second.c_str(), (additive ? m.fallbackAdd : m.fallback).c_str());
            ++m.fellBack;
        }
        mountPatch(rec + 0x08u, rd(src + 0x08u));
        mountPatch(rec + 0x0Cu, rd(src + 0x0Cu));
    }

    std::fprintf(stderr, "[mod-mount] %s: %d of the sheet's %u records are the horse's (%s), %d the rider's, kept\n",
                 m.owner.c_str(), horseCount, n, horsePrefix.c_str(), static_cast<int>(n) - horseCount);
    // Her motion rows' leg IK chains (+0x30, mot2_ikctrl_def HORSE) name the horse's nodes and feet: cleared, so the
    // mount's feet go where its own motions put them.
    const std::uint32_t pmSlot = refSlot(m.def + 0xDCu);
    const std::uint32_t pm = pmSlot != 0 ? rd(pmSlot) : 0u;
    if (pm == 0 || !::kernel::ps2mem::isMapped(pm, 0x14))
        return mountFail("Agro's motion table is not loaded");
    {
        const std::uint32_t rows = rd(pm + 12u), rdata = rd(pm + 16u), rstride = rd(rd(pm + 8u) + 12u);
        for (std::uint32_t i = 0; i < rows && i < 4096 && rstride >= 0xDCu; ++i)
            if (rd(rdata + i * rstride + 0x30u) != 0)
                mountPatch(rdata + i * rstride + 0x30u, 0);
    }

    // Skeleton, model, shadow: her def reads them through these A rows (its import table). They hold the character's
    // only while she is made again: the sheet manager walks the import tables whenever a stage loads.
    const auto makeMount = [&](std::uint32_t from) -> std::uint32_t {
        std::vector<MountPatch> defPatches;
        const auto defPatch = [&](std::uint32_t addr, std::uint32_t val) {
            defPatches.push_back({addr, rd(addr)});
            wr(addr, val);
        };
        for (std::uint32_t off : {0x0Cu, 0x14u, 0x1Cu, 0x20u}) {
            if ((off == 0x1Cu && !shadow) || (off == 0x20u && !ownCollision))
                continue;
            defPatch(refSlot(m.def + off), rd(refSlot(cDef + off)));
            const std::uint32_t row =
                (rd(cDef + off) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            if (((rd(m.def + off) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) !=
                row)
                defPatch(m.def + off, (rd(m.def + off) & ~(0xFFFu << 18)) | (row << 18));
        }
        defPatch(m.def + 0x10u, 0);  // skeleton blur: the horse's nodes
        defPatch(m.def + 0x18u, 0);  // mane cloth: the horse's nodes
        if (!shadow)
            defPatch(m.def + 0x1Cu, 0);  // the horse's shadow model: the horse's nodes
        const std::uint32_t made = remakeHorse(from, m.bridleOn);
        for (auto it = defPatches.rbegin(); it != defPatches.rend(); ++it)
            wr(it->addr, it->old);
        return made;
    };
    // The skeleton's root height (SkeletonRec +0x14, the rootOfsY InitCharacterObj reads).
    const auto rootHeight = [](std::uint32_t o) -> float {
        ::manager::CharacterClass* const c = o != 0 ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(o)) : nullptr;
        return c != nullptr && c->skeleton != 0
                   ? ps2ptr<::manager::SkeletonRec>(static_cast<std::uint32_t>(c->skeleton))->rootOffset[1]
                   : 0.0f;
    };
    const float horseRoot = rootHeight(horse);
    ::manager::CharacterClass* const horseCc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse));
    const std::uint32_t horseSkel = horseCc != nullptr ? static_cast<std::uint32_t>(horseCc->skeleton) : 0u;
    const std::vector<std::string> horseNodes = skelNames(horseSkel);
    m.bridleOn = m.bridle == 1;
    // CHOICE: an imported mount has only its template's option nodes (Dormin's form: one), and the horse's terrain
    // fit (CalcRootFitting -> terrainFitWorkDispatcher, class def charFlags bit 5) reads the horse's foot option nodes
    // by number: on the box mount it read a wild node matrix (buildNodeLocalMatrix) as the mount was made. So for a
    // group's mount that fit is off while it is the mount; its root still fits the ground (xzfit).
    if (!m.group.empty()) {
        ::manager::CharacterClass* const hc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse));
        const std::uint32_t cd = hc != nullptr ? static_cast<std::uint32_t>(hc->classDef) : 0u;
        if (cd != 0 && ::kernel::ps2mem::isMapped(cd + offsetof(::manager::CharacterClassDef, charFlags), 4)) {
            const std::uint32_t at = cd + static_cast<std::uint32_t>(offsetof(::manager::CharacterClassDef, charFlags));
            mountPatch(at, rd(at) & ~(1u << 5));
        }
    }
    std::uint32_t obj = makeMount(horse);
    if (obj == 0)
        return mountFail("loadObj made no object from Agro's GameObject");
    // control = "colossus": the drive plays from the character's first frame, standing.
    const auto setupBody = [&](std::uint32_t made) -> bool {
        ::manager::CharacterClass* const mcc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(made));
        B.skel = mcc != nullptr ? static_cast<std::uint32_t>(mcc->skeleton) : 0u;
        B.nodes = B.skel != 0 ? static_cast<int>(rd(B.skel + 4u)) : 0;
        if (B.nodes <= 0 || B.nodes > kDrivePoseNodes)
            return false;
        B.roots.clear();
        for (int i = 0; i < B.nodes; ++i)
            if (ps2ptr<::manager::SkeletonNode>(rd(B.skel + 8u) + static_cast<std::uint32_t>(i) * 64u)->parent < 0)
                B.roots.push_back(i);
        B.cur = B.idle;
        B.frame = 0.0f;
        B.blend = 1.0f;
        B.snapOn = B.yawSet = B.charging = B.hit = B.backing = false;
        B.want = B.turnAsk = 0;
        B.turnDone = 0.0f;
        B.speedNow = B.motions[static_cast<std::size_t>(B.idle)].speed;
        B.on = true;
        return true;
    };
    if (m.drive && !setupBody(obj))
        return mountFail("control = \"colossus\": the skeleton has " + std::to_string(B.nodes) + " nodes (at most " +
                         std::to_string(kDrivePoseNodes) + ")");
    const float charRoot = rootHeight(obj);
    if (m.autoScale) {
        // CHOICE: the mount's root at the horse's root height, so the horse's ground, landing and mount-reach data
        // (all made for her root) hold. At scale 1 Celosia stood and fell in turn and could not be mounted.
        const float s = horseRoot > 0.0f && charRoot > 0.0f ? horseRoot / charRoot : 1.0f;
        if (std::fabs(s - m.scale) > 0.01f && s > 0.05f && s < 20.0f) {
            m.scale = s;
            obj = makeMount(obj);
            if (obj == 0)
                return mountFail("loadObj made no object from Agro's GameObject");
        }
    }
    std::fprintf(stderr, "[mod-mount] %s: root height horse %.3f, %s %.3f, scale %.3f (%s)\n", m.owner.c_str(),
                 horseRoot, m.object.c_str(), charRoot, m.scale, m.autoScale ? "horse root / its root" : "the mod's");
    m.obj = obj;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(obj));
    const std::uint32_t skel = cc != nullptr ? static_cast<std::uint32_t>(cc->skeleton) : 0u;
    // CHOICE: the bridle is drawn on the mount's node matrices by the horse's node numbers, so by default it is made
    // only on a skeleton that carries the horse's nodes; the mod's `bridle` decides otherwise.
    if (m.bridle < 0 && hasHorseNodes(skel, horseNodes)) {
        m.bridleOn = true;
        makeHorseDependents(horseDependents(m.gameObj));
        waitFrames(2);
    }
    m.seatIdx = skelNode(skel, m.seatNode);
    if (m.seat && m.seatIdx < 0)
        std::fprintf(stderr, "[mod-mount] %s: seat node %s is not in the skeleton; the rider uses its option node 0\n",
                     m.owner.c_str(), m.seatNode.c_str());
    if (m.drive) {
        if (!setupBody(obj))
            return mountFail("control = \"colossus\": the skeleton has " + std::to_string(B.nodes) +
                             " nodes (at most " + std::to_string(kDrivePoseNodes) + ")");
        // The heading of her root: its local axis kept most level in her idle's first pose.
        if (!B.roots.empty()) {
            ::manager::GetMotionFloatFrame(B.buf, B.motions[static_cast<std::size_t>(B.idle)].row + 0x50u, B.skel,
                                           0.0f);
            const float* q = ps2ptr<const float>(B.buf + static_cast<std::uint32_t>(B.roots[0]) * 16u);
            float best = 2.0f;
            for (int ax = 0; ax < 3; ++ax) {
                float d[3];
                bodyAxis(q, ax, d);
                if (std::fabs(d[1]) < best)
                    best = std::fabs(d[1]), B.axis = ax;
            }
            std::fprintf(stderr,
                         "[mod-mount] %s: drive heading on root node axis %d (tilt %.3f, %.1f degrees in the idle); "
                         "%zu root node(s)\n",
                         m.owner.c_str(), B.axis, best, bodyHeading(q, B.axis) * 57.2958f, B.roots.size());
        }
        B.blowNodes.clear();
        for (const std::string& nm : m.blowNodes)
            if (const int j = skelNode(skel, nm); j >= 0)
                B.blowNodes.push_back(j);
        // Each turn motion's root turn, the turn the drive gives the object (her first root node, the level axis).
        for (const DriveMotion& dm : B.motions)
            if (dm.ok() && dm.turns)
                std::fprintf(stderr, "[mod-mount] %s: drive turn %s: %.1f degrees over its %d poses\n", m.owner.c_str(),
                             dm.name.c_str(),
                             bodyWrap(driveRootHeading(B, dm, dm.last()) - driveRootHeading(B, dm, 0.0f)) * 57.2958f,
                             dm.frames);
        B.on = true;
    }
    // Her weak-point textures: hidden while she is the mount (a colossus's own pass scales their alpha).
    m.sigils.clear();
    if (m.group.empty())
        for (std::uint32_t t : weakPointTextures())
            if (std::find(m.sigilsBefore.begin(), m.sigilsBefore.end(), t) == m.sigilsBefore.end()) {
                m.sigils.push_back(t);
                ::manager::texScaleClutAlpha(ps2ptr<std::uint8_t>(t), 0.0f);
            }
    std::fprintf(stderr, "[mod-mount] %s: %zu weak-point texture(s) of the character hidden (%zu loaded before it)\n",
                 m.owner.c_str(), m.sigils.size(), m.sigilsBefore.size());
    m.st = Mount::St::Ready;
    m.seatLogs = 0;
    waitFrames(20);
    if (m.bridleOn && !hasHorseNodes(skel, horseNodes))
        fitBridle(obj, horseSkel, skel);
    mountColProfile(obj, m.object.c_str());
    std::fprintf(stderr,
                 "[mod-mount] %s: %s is the mount, obj 0x%08x (was 0x%08x), %d nodes, %d option nodes, seat %s = node "
                 "%d; %d of %d horse animations mapped, %d hold %s; %d of the character's motions loaded; horse group "
                 "first 0x%08x; shadow %s, collision %s, speed %.3f, bridle %s\n",
                 m.owner.c_str(), m.object.c_str(), obj, horse, skel ? static_cast<int>(rd(skel + 4u)) : 0,
                 skel ? static_cast<int>(rd(skel + 0x20u)) : 0, m.seatNode.c_str(), m.seatIdx, m.mapped, m.animCount,
                 m.fellBack, m.fallback.c_str(), m.charAnims, wildHorse(), shadow ? "its own" : "none",
                 ownCollision ? "its own" : "Agro's", m.speed, m.bridleOn ? "on" : "off");
    mountBridleLog(obj, true);
}

inline void doUnmount() {
    Mount& m = mount();
    const std::uint32_t horse = wildHorse();
    const std::uint32_t p = playerObj();
    if (horse != 0 && p != 0 && static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(p)) == horse)
        ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(p));
    mountUnpatch();
    MountDrive& B = mountDrive();
    B.on = B.sampleOn = false;
    B.skel = 0;
    m.bridleLc = 0;
    for (std::uint32_t t : m.sigils)
        ::manager::texScaleClutAlpha(ps2ptr<std::uint8_t>(t), 1.0f);
    m.sigils.clear();
    std::uint32_t obj = 0;
    if (horse != 0 && m.gameObj != 0)
        obj = remakeHorse(horse, true);
    if (obj != 0) {
        waitFrames(3);
        mountBridleLog(obj, false);
    }
    if (m.heldModel)
        ::gamecore::mod_stage::release(m.modelStage);
    if (m.heldAnim)
        ::gamecore::mod_stage::release(m.animStage);
    m.heldModel = m.heldAnim = false;
    m.st = Mount::St::Off;
    m.obj = 0;
    mountSeatHook(false);
    std::fprintf(stderr, "[mod-mount] %s: Agro back, obj 0x%08x\n", m.owner.c_str(), obj);
}

// ag_mount (str: owner, then '\x1f' and "key=value" lines), ag_unmount, ag_forget (the mod turned off), ag_mount_state.
inline bool mountOp(ColossusCall& c) {
    Mount& m = mount();
    const std::size_t cut = c.str.find('\x1f');
    const std::string owner = c.str.substr(0, cut);
    if (c.op == "ag_mount_state") {
        if (seatTraceOn() && m.st == Mount::St::Off)
            mountSeatHook(true);  // the trace's Agro control
        c.out = {static_cast<double>(m.st),       static_cast<double>(m.obj),       static_cast<double>(m.mapped),
                 static_cast<double>(m.fellBack), static_cast<double>(m.animCount), static_cast<double>(m.seatIdx),
                 static_cast<double>(m.charAnims)};
        c.outStr = m.st == Mount::St::Failed ? m.reason : m.object;
        return true;
    }
    if (c.op == "ag_unmount" || c.op == "ag_forget") {
        if (m.st == Mount::St::Off || (c.op == "ag_forget" && m.owner != owner))
            return true;
        if (m.st == Mount::St::Loading) {
            c.err = "the mount is still loading";
            return false;
        }
        if (m.st == Mount::St::Failed) {
            m.st = Mount::St::Off;
            return true;
        }
        m.st = Mount::St::Loading;
        host().jobs.push_back([]() { doUnmount(); });
        startService();
        return true;
    }
    if (c.op != "ag_mount")
        return false;
    if (m.st == Mount::St::Loading || m.st == Mount::St::Ready) {
        c.err = m.owner == owner ? "a mount is already set (" + m.object + "); agro.unmount() first"
                                 : "mod " + m.owner + " has its mount set (" + m.object + ")";
        return false;
    }
    const std::uint32_t p = playerObj();
    if (wildHorse() == 0) {
        c.err = "Agro is not in the world";
        return false;
    }
    if (p != 0 && ::gamecore::GAMEUTIL_get_riding_horse_object(p) != 0) {
        c.err = "not while the player rides";
        return false;
    }
    Mount fresh;
    fresh.owner = owner;
    fresh.object = "LEO";
    fresh.seatNode = "Bone_KOSI";
    fresh.fallback = "stand";
    fresh.fallbackAdd = "add_insight_dummy";
    fresh.geo = m.geo;
    const std::string body = cut == std::string::npos ? "" : c.str.substr(cut + 1);
    std::size_t at = 0;
    while (at < body.size()) {
        std::size_t nl = body.find('\n', at);
        if (nl == std::string::npos)
            nl = body.size();
        const std::string line = body.substr(at, nl - at);
        at = nl + 1;
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "object")
            fresh.object = v;
        else if (k == "stage")
            fresh.modelStage = std::atoi(v.c_str());
        else if (k == "motion_stage")
            fresh.animStage = std::atoi(v.c_str());
        else if (k == "seat")
            fresh.seatNode = v;
        else if (k == "no_seat")
            fresh.seat = false;
        else if (k == "hold")
            fresh.fallback = v;
        else if (k == "hold_additive")
            fresh.fallbackAdd = v, fresh.fallbackAddSet = true;
        else if (k == "group")
            fresh.group = v;
        else if (k == "bridle")
            fresh.bridle = std::atoi(v.c_str()) != 0 ? 1 : 0;
        else if (k == "control") {
            if (v != "colossus" && v != "motions") {
                c.err = "control must be \"colossus\" or \"motions\"";
                return false;
            }
            fresh.drive = v == "colossus";
        } else if (k == "orient")
            fresh.orient = v;
        else if (k == "idle")
            fresh.idleName = v;
        else if (k == "walk")
            fresh.walkName = v;
        else if (k == "run")
            fresh.runName = v;
        else if (k == "back")
            fresh.backName = v;
        else if (k == "charge_motion")
            fresh.chargeName = v;
        else if (k == "charge_speed")
            fresh.chargeSpeed = static_cast<float>(std::atof(v.c_str()));
        else if (k == "charge_time")
            fresh.chargeTime = static_cast<float>(std::atof(v.c_str()));
        else if (k == "charge_radius")
            fresh.blowRadius = static_cast<float>(std::atof(v.c_str()));
        else if (k == "charge_nodes") {
            for (std::size_t a = 0; a <= v.size();) {
                std::size_t comma = v.find(',', a);
                if (comma == std::string::npos)
                    comma = v.size();
                if (comma > a)
                    fresh.blowNodes.push_back(v.substr(a, comma - a));
                a = comma + 1;
            }
        } else if (k.compare(0, 2, "k:") == 0)
            fresh.keyNames[k.substr(2)] = v;
        else if (k.compare(0, 2, "s:") == 0)
            fresh.speeds[k.substr(2)] = static_cast<float>(std::atof(v.c_str()));
        else if (k == "speed")
            fresh.speed = static_cast<float>(std::atof(v.c_str()));
        else if (k.compare(0, 2, "g:") == 0)
            fresh.gaits[k.substr(2)] = v;
        else if (k == "scale")
            fresh.scale = static_cast<float>(std::atof(v.c_str())), fresh.autoScale = false;
        else if (k == "seat_offset")
            std::sscanf(v.c_str(), "%f,%f,%f", &fresh.seatOff[0], &fresh.seatOff[1], &fresh.seatOff[2]);
        else if (k == "bridle_fit")
            fresh.bridleFitSet =
                std::sscanf(v.c_str(), "%f,%f,%f", &fresh.bridleFit[0], &fresh.bridleFit[1], &fresh.bridleFit[2]) == 3;
        else if (k == "charge_button")
            fresh.chargeBit = std::atoi(v.c_str());
        else if (k.compare(0, 2, "m:") == 0)
            fresh.map[k.substr(2)] = v;
    }
    if (fresh.modelStage < 0 || fresh.animStage < 0) {
        c.err = "stage and motion_stage are required";
        return false;
    }
    if (!(fresh.scale > 0.05f && fresh.scale < 20.0f)) {
        c.err = "scale must be between 0.05 and 20";
        return false;
    }
    if (!(fresh.speed > 0.05f && fresh.speed <= 10.0f)) {
        c.err = "speed must be over 0.05 and at most 10";
        return false;
    }
    for (const auto& kv : fresh.speeds)
        if (!(kv.second > 0.0f && kv.second < 10.0f)) {
            c.err = "speeds: '" + kv.first + "' must be a play speed over 0 and under 10";
            return false;
        }
    for (const auto& kv : fresh.keyNames)
        if (driveKeyOf(kv.first) < 0) {
            c.err = "keys: no key named '" + kv.first +
                    "' (go, faster, run, slower, stop, turn_l, turn_r, spot_l, spot_r, back, hit)";
            return false;
        }
    if (fresh.drive &&
        (fresh.orient.empty() || fresh.idleName.empty() || fresh.walkName.empty() || fresh.runName.empty())) {
        c.err = "control = \"colossus\" needs orient, idle, walk and run";
        return false;
    }
    if (fresh.chargeBit < 0 || fresh.chargeBit > 15) {
        c.err = "charge: button must be a pad button";
        return false;
    }
    if (fresh.chargeTime < 0.0f || fresh.chargeTime > 30.0f ||
        !(fresh.chargeSpeed > 0.0f && fresh.chargeSpeed < 10.0f)) {
        c.err = "charge: time must be 0 to 30 seconds and speed over 0 and under 10";
        return false;
    }
    for (const auto& kv : fresh.gaits)
        if (!isMountGait(kv.first)) {
            c.err = "gaits: no gait named '" + kv.first +
                    "' (idle, walk, canter, gallop, stop, turn_l, turn_r, back, jump, fall)";
            return false;
        }
    m = fresh;
    m.st = Mount::St::Loading;
    mountSeatHook(true);
    host().jobs.push_back([]() { doMount(); });
    startService();
    std::fprintf(stderr,
                 "[mod-mount] %s: mount %s from stage %d (motions stage %d%s%s), %d mapped names, %d gaits, seat %s, "
                 "speed %.3f\n",
                 owner.c_str(), m.object.c_str(), m.modelStage, m.animStage, m.group.empty() ? "" : ", group ",
                 m.group.c_str(), static_cast<int>(m.map.size()), static_cast<int>(m.gaits.size()), m.seatNode.c_str(),
                 m.speed);
    return true;
}

}  // namespace mod_colossus
}  // namespace gamecore
