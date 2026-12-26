// Big head (PC easter egg, no setting): R1 R2 L1 Cross Left Down Right Up Left Down Right Up during play grows the
// player's head, R1 R2 L1 Cross Left Up Right Down Left Up Right Down shrinks it back; per player in co-op, off again at
// the title, never stored. The palette entries of KAO and every bone under it (a converted character's hair), and every
// entry of the head object hung on KAO (the face), are scaled about KAO's joint after each palette build; the cloth
// grids on them draw scaled the same way. Nothing else is touched: not the rigid inverses at lc+0x164, not the cloth's
// nodes. The skinning undoes the scale on those entries' normals (manager/asset/big_head_backend.h).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <utility>
#include <vector>
#include <SDL.h>
#include "../../gamecore/ui/achievements_backend.h"
#include "../../gamecore/ui/boss_rush_backend.h"
#include "../../gamecore/ui/colossus_records_backend.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/pad/ios_pad_data_struct.h"
#include "../../kernel/pad/pad.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/asset/big_head_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/geometry/geometry_pointer/cloth_work_struct.h"
#include "../../manager/motion/motion_ik_struct.h"

namespace manager {
inline int32_t sePlaySystemSound(int32_t seId);  // audio/se_bd_file.h
}
namespace gamecore {
inline std::int32_t GAMEUTIL_get_player_obj();  // game_util/gameutil_queries.h
}

namespace aom_big_head {

namespace PadButton = ::kernel::PadButton;
constexpr int kCodeLength = 12;
constexpr std::uint16_t kOn[kCodeLength] = {PadButton::R1,   PadButton::R2,   PadButton::L1,    PadButton::CROSS,
                                            PadButton::LEFT, PadButton::DOWN, PadButton::RIGHT, PadButton::UP,
                                            PadButton::LEFT, PadButton::DOWN, PadButton::RIGHT, PadButton::UP};
constexpr std::uint16_t kOff[kCodeLength] = {PadButton::R1,   PadButton::R2, PadButton::L1,    PadButton::CROSS,
                                             PadButton::LEFT, PadButton::UP, PadButton::RIGHT, PadButton::DOWN,
                                             PadButton::LEFT, PadButton::UP, PadButton::RIGHT, PadButton::DOWN};
constexpr float kGapSeconds = 1.5f;   // a longer pause between two presses starts the code over
constexpr float kGrowSeconds = 1.5f;  // of game time, from 1 to the full scale
constexpr float kDefaultScale = 2.0f;

// AOM_BIG_HEAD_SCALE=2.5 compares another size.
inline float fullScale() {
    static const float s = [] {
        const char* e = std::getenv("AOM_BIG_HEAD_SCALE");
        const float v = e ? static_cast<float>(std::atof(e)) : 0.0f;
        return v > 0.1f && v < 10.0f ? v : kDefaultScale;
    }();
    return s;
}

struct Player {
    std::uint32_t obj = 0;
    bool on = false;
    float u = 0.0f;  // the growth, 0..1 of kGrowSeconds
    std::uint16_t press[kCodeLength] = {};
    int count = 0;
    std::uint32_t lastTick = 0;
    std::uint16_t held = 0;  // the last tick's buttons, PadButton bits
    std::uint32_t skel = 0;  // the character's skeleton, and its print (skeletonPrint)
    std::uint64_t print = 0;
    std::uint32_t steppedTick = 0;
};

struct Rig {
    int head = -1;
    std::vector<int> bones;  // KAO, then every bone whose parent chain reaches it
    std::uint64_t print = 0;
    bool logged = false;
};

struct State {
    Player player[::kernel::platform::coop::kMaxPlayers];
    std::map<std::pair<const std::uint8_t*, std::uint32_t>, Rig> rigs;  // by cc and skeleton
};
inline State& state() {
    static State s;
    return s;
}

inline bool anyHead() {
    for (const Player& p : state().player)
        if (p.on || p.u > 0.0f)
            return true;
    return false;
}

inline void dropScaled(std::uint32_t palette) {
    std::vector<::manager::big_head::Scaled>& v = ::manager::big_head::scaled();
    for (std::size_t i = 0; i < v.size();)
        if (v[i].palette == palette)
            v.erase(v.begin() + static_cast<std::ptrdiff_t>(i));
        else
            ++i;
}

inline void resetAll() {
    State& s = state();
    for (Player& p : s.player) {
        const std::uint32_t obj = p.obj;
        p = Player{};
        p.obj = obj;
    }
    s.rigs.clear();
    ::manager::big_head::scaled().clear();
}

// The SKB's records (+0 name, +0x38 parent), as skirt_bones.h reads them; the head is Bone_KAO.
inline Rig findRig(std::uint32_t skel, int nb) {
    Rig r;
    const std::int32_t n = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(skel)->nodeCount;
    const std::uint32_t rec = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(skel)->nodes;
    if (n <= 0 || n > 128 || rec < 0x10000u)
        return r;
    const int count = n < nb ? n : nb;
    for (int b = 0; b < count && r.head < 0; ++b) {
        const std::uint32_t nm = *::kernel::ps2mem::ps2ptr<std::uint32_t>(rec + static_cast<std::uint32_t>(b) * 0x40u);
        if (nm >= 0x10000u && std::strcmp(::kernel::ps2mem::ps2ptr<char>(nm), "Bone_KAO") == 0)
            r.head = b;
    }
    if (r.head < 0)
        return r;
    for (int b = 0; b < count; ++b) {
        int at = b;
        for (int depth = 0; depth < count && at >= 0 && at < count && at != r.head; ++depth)
            at = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonNode>(rec)[at].parent;
        if (at == r.head)
            r.bones.push_back(b);
    }
    return r;
}

// A skeleton's records, names and parents included (FNV-1a); 0 for none. A cutscene's stand-in for the player loads
// the player's own SKB, so it prints the same, whatever growth-level body it wears.
inline std::uint64_t skeletonPrint(std::uint32_t skel) {
    if (skel < 0x10000u)
        return 0;
    const std::int32_t n = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(skel)->nodeCount;
    const std::uint32_t rec = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(skel)->nodes;
    if (n <= 0 || n > 128 || rec < 0x10000u)
        return 0;
    std::uint64_t h = 1469598103934665603ull ^ static_cast<std::uint32_t>(n);
    const auto mix = [&h](const std::uint8_t* p, std::size_t len) {
        for (std::size_t i = 0; i < len; ++i)
            h = (h ^ p[i]) * 1099511628211ull;
    };
    for (std::int32_t b = 0; b < n; ++b) {
        const std::uint32_t r = rec + static_cast<std::uint32_t>(b) * 0x40u;
        mix(::kernel::ps2mem::ps2ptr<const std::uint8_t>(r + 4u), 0x3Cu);
        const std::uint32_t nm = *::kernel::ps2mem::ps2ptr<std::uint32_t>(r);
        if (nm >= 0x10000u) {
            const char* const name = ::kernel::ps2mem::ps2ptr<const char>(nm);
            mix(reinterpret_cast<const std::uint8_t*>(name), std::strlen(name));
        }
    }
    return h;
}

inline float ease(float u) {
    return u * u * (3.0f - 2.0f * u);
}

// A character class's rig, found once per skeleton; nullptr when it has no palette.
inline Rig* rigOf(std::uint8_t* cc) {
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    const std::uint32_t skel = static_cast<std::uint32_t>(ccObj->skeleton);
    const int nb = ccObj->layout.nbNodes;
    if ((ccObj->layout.matrixFlags & ::manager::kLayoutNodeSkin) == 0 || skel < 0x10000u ||
        ccObj->layout.nodeMatrices4.addr < 0x10000u || ccObj->layout.nodeMatrices8.addr < 0x10000u || nb <= 0 ||
        nb > 128)
        return nullptr;
    State& s = state();
    auto it = s.rigs.find({cc, skel});
    if (it == s.rigs.end()) {
        it = s.rigs.emplace(std::make_pair(cc, skel), findRig(skel, nb)).first;
        it->second.print = skeletonPrint(skel);
    }
    return &it->second;
}

// The player a character object is: its own object, else a cutscene's stand-in (the player whose skeleton it prints,
// player 1 first); -1 for none.
inline int playerOf(std::uint32_t obj, const Rig& rig, bool& standIn) {
    const State& s = state();
    int who = -1;
    for (int p = 0; p < ::kernel::platform::coop::kMaxPlayers; ++p)
        if (s.player[p].obj != 0 && s.player[p].obj == obj)
            who = p;
    standIn = who < 0;
    for (int p = ::kernel::platform::coop::kMaxPlayers - 1; p >= 0 && standIn; --p)
        if (rig.print != 0 && s.player[p].print == rig.print)
            who = p;
    return who;
}

inline bool holds(const std::vector<int>& bones, int b) {
    for (const int x : bones)
        if (x == b)
            return true;
    return false;
}

// The cloth grids of a layout class that grow with the head, by mesh object: all of a head object's, else those whose
// every anchor is a scaled bone.
inline std::vector<std::int32_t> headCloth(const ::manager::LayoutClass& lc, bool whole,
                                           const std::vector<int>& bones) {
    using ::kernel::ps2mem::ps2ptr;
    std::vector<std::int32_t> out;
    // clothDefs says whether there is cloth: without it the set-up leaves clothWork as the memory was.
    if (lc.clothDefs.addr == 0)
        return out;
    const ::manager::ClothWork* const w = lc.clothWork.get();
    if (w->chains.addr < 0x10000u || w->chainCount <= 0 || w->chainCount > 256)
        return out;
    for (int c = 0; c < w->chainCount; ++c) {
        const ::manager::ClothChain& ch = w->chains.get()[c];
        const std::uint32_t def = static_cast<std::uint32_t>(ch.clothDef);
        if (static_cast<std::uint32_t>(ch.meshObject) < 0x10000u || def < 0x10000u)
            continue;
        int anchors = 0, off = 0;
        const std::int32_t rows = ps2ptr<const ::manager::ClothChainDef>(def)->strandCount;
        const std::uint32_t rowTab =
            static_cast<std::uint32_t>(ps2ptr<const ::manager::ClothChainDef>(def)->strandAnchorTable);
        for (std::int32_t r = 0; !whole && rowTab >= 0x10000u && r < rows && r < 64; ++r) {
            const ::manager::ClothStrandAnchorDef* const row =
                ps2ptr<::manager::ClothStrandAnchorDef>(rowTab + static_cast<std::uint32_t>(r) * 0x24u);
            const std::int32_t lists[2][2] = {{row->rootAnchorCount, row->rootAnchors},
                                              {row->pullAnchorCount, row->pullAnchors}};
            for (const auto& l : lists)
                for (std::int32_t a = 0; static_cast<std::uint32_t>(l[1]) >= 0x10000u && a < l[0] && a < 64; ++a) {
                    ++anchors;
                    off += holds(bones, ps2ptr<::manager::ClothAnchor>(static_cast<std::uint32_t>(l[1]) +
                                                                       static_cast<std::uint32_t>(a) * 0x20u)
                                            ->node)
                               ? 0
                               : 1;
                }
        }
        if (whole || (anchors > 0 && off == 0))
            out.push_back(ch.meshObject);
    }
    return out;
}

inline void apply(std::uint8_t* cc, bool step) {
    if (cc == nullptr || !anyHead())
        return;
    State& s = state();
    const std::uint32_t obj = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cc)) - 0x90u;
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    const std::uint32_t palette = ccObj->layout.nodeMatrices8.addr;
    std::uint32_t fk = ccObj->layout.nodeMatrices4.addr;
    const int nb = ccObj->layout.nbNodes;
    Rig* const rigP = rigOf(cc);
    if (rigP == nullptr)
        return;
    Rig& rig = *rigP;
    bool standIn = false;
    int who = playerOf(obj, rig, standIn);
    // A head object (PLAYER_HEAD_A: the face, its hair cloth) hangs on a player's KAO by an object-node geometry
    // pointer: all of it grows, about that KAO.
    const ::manager::GeometryPointer& gp = ccObj->layout.geometryPointer;
    const Rig* parent = nullptr;
    const std::uint32_t pobj = static_cast<std::uint32_t>(gp.object);
    if (who < 0 && ccObj->layout.hasGeometryPointer != 0 && gp.state == 1 && pobj >= 0x10000u &&
        ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(pobj)->type == ::kernel::kScriptCharObj) {
        std::uint8_t* const pcc = reinterpret_cast<std::uint8_t*>(
            &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(pobj)->scriptCharacter20.character70);
        const Rig* const pr = rigOf(pcc);
        if (pr != nullptr && pr->head >= 0 && holds(pr->bones, gp.parentNodeId)) {
            who = playerOf(pobj, *pr, standIn);
            parent = pr;
            fk = reinterpret_cast<::manager::CharacterClass*>(pcc)->layout.nodeMatrices4.addr;
        }
    }
    if (who < 0)
        return;
    if (parent != nullptr && (rig.head != 0 || rig.bones.size() != static_cast<std::size_t>(nb))) {
        rig.head = 0;
        rig.bones.clear();
        for (int b = 0; b < nb; ++b)
            rig.bones.push_back(b);
    }
    if (!rig.logged) {
        rig.logged = true;
        SDL_Log("[big-head] player %d%s%s cc=%p: KAO is bone %d, %zu bone(s) scaled", who + 1,
                standIn ? " (a cutscene's stand-in)" : "", parent != nullptr ? ", head object" : "",
                static_cast<const void*>(cc), parent != nullptr ? parent->head : rig.head, rig.bones.size());
    }
    Player& pl = s.player[who];
    const std::uint32_t tick = ::kernel::pad_backend_detail::tickCount();
    if (step && tick != pl.steppedTick) {
        pl.steppedTick = tick;
        const float dt = std::fmin(std::fmax(ccObj->preprocessDeltaTime, 0.0f), 0.1f);
        const float d = dt / kGrowSeconds;
        pl.u = pl.on ? std::fmin(pl.u + d, 1.0f) : std::fmax(pl.u - d, 0.0f);
    }
    if (pl.u <= 0.0f) {
        dropScaled(palette);
        return;
    }
    if (rig.head < 0)
        return;
    const float k = 1.0f + (fullScale() - 1.0f) * ease(pl.u);
    const int jointBone = parent != nullptr ? parent->head : rig.head;
    const float* const joint =
        ::kernel::ps2mem::ps2ptr<const float>(fk + static_cast<std::uint32_t>(jointBone) * 0x40u);
    const float px = joint[12], py = joint[13], pz = joint[14];
    for (const int b : rig.bones) {
        float* const m = ::kernel::ps2mem::ps2ptr<float>(palette + static_cast<std::uint32_t>(b) * 0x40u);
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c)
                m[r * 4 + c] *= k;
        m[12] = (m[12] - px) * k + px;
        m[13] = (m[13] - py) * k + py;
        m[14] = (m[14] - pz) * k + pz;
    }
    dropScaled(palette);
    ::manager::big_head::Scaled sc;
    sc.palette = palette;
    sc.head = rig.head;
    std::memcpy(sc.headMat,
                ::kernel::ps2mem::ps2ptr<const float>(palette + static_cast<std::uint32_t>(rig.head) * 0x40u),
                sizeof sc.headMat);
    sc.normal.assign(static_cast<std::size_t>(nb), 1.0f);
    for (const int b : rig.bones)
        sc.normal[static_cast<std::size_t>(b)] = 1.0f / k;
    sc.k = k;
    sc.joint[0] = px;
    sc.joint[1] = py;
    sc.joint[2] = pz;
    sc.cloth = headCloth(ccObj->layout, parent != nullptr, rig.bones);
    ::manager::big_head::scaled().push_back(std::move(sc));
}

inline bool matches(const Player& p, const std::uint16_t (&code)[kCodeLength]) {
    if (p.count < kCodeLength)
        return false;
    for (int i = 0; i < kCodeLength; ++i)
        if (p.press[(p.count - kCodeLength + i) % kCodeLength] != code[i])
            return false;
    return true;
}

inline void cue() {
    namespace xi = ::kernel::xff_import;
    ::manager::sePlaySystemSound(static_cast<std::int32_t>(xi::rd32(xi::resolveImport("SeList_hp_max"))));
}

inline void pressed(int who, std::uint16_t bit) {
    Player& p = state().player[who];
    p.press[p.count % kCodeLength] = bit;
    ++p.count;
    namespace ach = ::gamecore::achievements;
    if (!p.on && matches(p, kOn)) {
        p.on = true;
        cue();
        ach::unlock(ach::kEatMe);
        SDL_Log("[big-head] player %d: on (scale %.2f)", who + 1, static_cast<double>(fullScale()));
    } else if (p.on && matches(p, kOff)) {
        p.on = false;
        cue();
        ach::unlock(ach::kDrinkMe);
        SDL_Log("[big-head] player %d: off", who + 1);
    }
}

// runtime::padRead, after the ports are fed (P1's context is live): port k is player k's pad.
inline void padTick() {
    namespace coop = ::kernel::platform::coop;
    State& s = state();
    s.player[0].obj = static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_player_obj());
    s.player[1].obj = ::kernel::platform::coopOn() ? coop::playerObject(1) : 0u;
    for (Player& p : s.player) {
        if (p.obj < 0x10000u || ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(p.obj)->type != ::kernel::kScriptCharObj)
            continue;
        const std::uint32_t skel = static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(p.obj)->scriptCharacter20.character70.skeleton);
        if (skel >= 0x10000u && skel != p.skel) {
            p.skel = skel;
            p.print = skeletonPrint(skel);
        }
    }
    // AOM_BIG_HEAD_ANY_STATE=1 (hidden-window tests): a --boss warp leaves the title cell, gameflow state 6 and the
    // hold set in play.
    static const bool s_anyState = std::getenv("AOM_BIG_HEAD_ANY_STATE") != nullptr;
    if (::titleMenuOpen() != 0 && !s_anyState) {
        if (anyHead() || !::manager::big_head::scaled().empty())
            SDL_Log("[big-head] the title: off");
        resetAll();
        return;
    }
    const bool play = s_anyState ? ::gamecore::bossRush::playerPresent()
                                 : ::gameflowState() == 0 && !::gamecore::records::playHeld() &&
                                       ::gamecore::bossRush::playerPresent() && ::gamecore::bossRush::stageIdle() &&
                                       coop::activePlayer() == 0;
    const std::uint32_t now = ::kernel::pad_backend_detail::tickCount();
    const std::uint32_t gap = static_cast<std::uint32_t>(kGapSeconds * ::gamecore::records::playTimeRate());
    const ::kernel::IosPadData* const pads =
        ::kernel::ps2mem::ps2ptr<const ::kernel::IosPadData>(cell::kernel::iosDefaultPadData);
    for (int who = 0; who < coop::kLocalPlayers; ++who) {  // the pad code is typed on this machine's pads
        Player& p = s.player[who];
        // The game's held word: the driver record's bytes 0x104 / 0x105, high / low, so the PadButton bytes swap.
        const std::uint32_t word = pads[who].held;
        const std::uint16_t held = static_cast<std::uint16_t>(((word >> 8) & 0xFFu) | ((word & 0xFFu) << 8));
        const std::uint16_t bits = static_cast<std::uint16_t>(held & ~p.held);
        p.held = held;
        if (!play || p.obj == 0) {
            p.count = 0;
            continue;
        }
        if (bits == 0)
            continue;
        if (now - p.lastTick > gap)
            p.count = 0;
        p.lastTick = now;
        for (int b = 0; b < 16; ++b)
            if ((bits >> b) & 1u)
                pressed(who, static_cast<std::uint16_t>(1u << b));
    }
}

}  // namespace aom_big_head

// After each palette build of a character class (ExecCharaGeometry steps the growth; the other builders only apply it).
extern "C" void aomcc_big_head_apply(std::uint8_t* cc, int step) {
    aom_big_head::apply(cc, step != 0);
}

namespace gamecore {
inline void aom_bigHeadPadTick() {
    aom_big_head::padTick();
}
}  // namespace gamecore
