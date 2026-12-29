#pragma once
// Online co-op (setting online, or dev AOM_NET_HOST / AOM_NET_JOIN with AOM_COOP=1; no PS2 equivalent): this machine's
// player and horse go out as snapshots, and every other player and horse is a co-op pair of its own (spawnRemote), a
// puppet: its control step skipped and their pose written from the interpolated snapshots.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "../../kernel/platform/net_online_backend.h"

namespace gamecore {
namespace net_puppet {

using ::kernel::ps2mem::ps2ptr;
namespace net = ::kernel::net;

// A character's motions: the _MotionKind sheets it uses sorted by name, each with its first MotionId.
struct MotionTable {
    std::int32_t stage = -1;
    std::uint32_t cc = 0, list = 0;
    struct Sheet {
        std::uint32_t header, first, count, stride;
    };
    std::vector<Sheet> sheets;
};

struct State {
    bool checked = false;
    bool on = false;
    bool measure = false;       // the measurement lines: the dev entry, or AOM_NET_MEASURE
    MotionTable playerMotions;  // this machine's player; both machines load the same player stages
    // By co-op slot: a player from the P2 pack, whose sheets are the pack's under the same names and a suffix.
    MotionTable packMotions[::kernel::platform::coop::kMaxPlayers];
    MotionTable horseMotions[::kernel::platform::coop::kMaxPlayers];  // by co-op slot: a horse's coat has its own stage
    std::uint32_t controlModes[25] = {};  // where they are now: another character's stages can move them
    std::uint32_t lastLogMs = 0, lastTraceMs = 0;
    bool started[::kernel::platform::coop::kMaxPlayers] = {};  // a puppet's motion has changed since a colossus asked
    std::uint32_t onBody[::kernel::platform::coop::kMaxPlayers] = {};  // by co-op slot: a puppet placed on a colossus
    // By co-op slot: out of this machine's view, so its cloth is not worked out.
    bool unseen[::kernel::platform::coop::kMaxPlayers] = {};
    int motionMisses = 0, motionHits = 0;
    int poses = 0, horsePoses = 0, unparents = 0, frames = 0;
    float yMin = 1e30f, yMax = -1e30f;
    std::uint32_t freeMin = 0xFFFFFFFFu;
    bool worldLogged = false;
};

inline State& state() {
    static State s;
    return s;
}

inline bool on() {
    return state().on;
}

inline std::uint32_t rd(std::uint32_t a) {
    return *ps2ptr<std::uint32_t>(a);
}

// Milliseconds from `then` to `now`; 0 when `then` is ahead, as a time kept as now | 1 is by one.
inline std::uint32_t elapsed(std::uint32_t now, std::uint32_t then) {
    const std::int32_t d = static_cast<std::int32_t>(now - then);
    return d > 0 ? static_cast<std::uint32_t>(d) : 0u;
}

inline std::uint64_t wallMs() {
    using namespace std::chrono;
    return static_cast<std::uint64_t>(duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count());
}

inline std::uint32_t symbolValue(const char* name) {
    std::int32_t v = 0;
    return ::kernel::isysSearchSymbol(&v, ::kernel::MakeStrHashValue(name)) == 1 ? static_cast<std::uint32_t>(v) : 0u;
}

// The A-row word a reference field reads its sheet through, or 0 (the BackRef decode).
inline std::uint32_t sheetOfRef(std::uint32_t ref) {
    using ::kernel::ps2mem::isMapped;
    if (!isMapped(ref, 4))
        return 0;
    const std::uint32_t back = rd(ref) & ::kernel::ps2mem::kBackRefOffsetMask;
    if (back == 0 || !isMapped(ref - back, 4))
        return 0;
    const std::uint32_t sh = rd(ref - back);
    return sh != 0 && sh != static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) && isMapped(sh, 0x14) ? sh : 0u;
}

inline const char* sheetName(std::uint32_t sh) {
    const std::uint32_t n = ps2ptr<::kernel::SheetHeader>(sh)->name;
    return ::kernel::ps2mem::isMapped(n, 1) ? ps2ptr<const char>(n) : "";
}

// A character's motion sheets: those the transition list's rows (from, kind, to) and the control-mode list's rows
// reference, kept when their type is _MotionKind or _PHMotionKind.
inline void buildMotionTable(MotionTable& t, const char* who, const ::manager::CharacterClass* cc, std::int32_t stage) {
    t.sheets.clear();
    t.stage = stage;
    t.cc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cc));
    t.list = sheetOfRef(static_cast<std::uint32_t>(cc->crossfadeMotionListRef));
    const std::uint32_t kinds[2] = {symbolValue("_MotionKind"), symbolValue("_PHMotionKind")};
    std::vector<std::uint32_t> found;
    auto addRow = [&](std::uint32_t row, std::uint32_t words) {
        for (std::uint32_t w = 0; w < words; ++w) {
            const std::uint32_t sh = sheetOfRef(row + 4u * w);
            if (sh == 0 || std::find(found.begin(), found.end(), sh) != found.end())
                continue;
            const std::uint32_t type = ps2ptr<::kernel::SheetHeader>(sh)->type.addr;
            if (type != 0 && (type == kinds[0] || type == kinds[1]))
                found.push_back(sh);
        }
    };
    auto walk = [&](std::uint32_t listRef, std::uint32_t stride, std::uint32_t words, std::uint32_t cap) {
        const std::uint32_t list = sheetOfRef(listRef);
        if (list == 0)
            return;
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(list);
        for (std::uint32_t i = 0; i < h->count && i < cap; ++i)
            addRow(h->dataAdrs + i * stride, words);
    };
    walk(static_cast<std::uint32_t>(cc->crossfadeMotionListRef), sizeof(::manager::MotionOrient), 3, 8192);
    walk(cc->controlMode, 16u, 4, 1024);
    std::sort(found.begin(), found.end(),
              [](std::uint32_t a, std::uint32_t b) { return std::strcmp(sheetName(a), sheetName(b)) < 0; });
    std::uint32_t first = 0;
    for (const std::uint32_t sh : found) {
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(sh);
        t.sheets.push_back({sh, first, h->count, h->type->recordSize});
        first += h->count;
    }
    SDL_Log("[net] %s motion table: stage %d, %zu sheet(s), %u motion(s)", who, stage, t.sheets.size(), first);
}

inline net::MotionId motionIdOf(const MotionTable& t, std::uint32_t rec) {
    for (const MotionTable::Sheet& sh : t.sheets) {
        const std::uint32_t data = ps2ptr<::kernel::SheetHeader>(sh.header)->dataAdrs;
        if (rec >= data && rec < data + sh.count * sh.stride && (rec - data) % sh.stride == 0) {
            const std::uint32_t id = sh.first + (rec - data) / sh.stride;
            return id < net::kNoMotion ? static_cast<net::MotionId>(id) : net::kNoMotion;
        }
    }
    return net::kNoMotion;
}

inline std::uint32_t motionRecordOf(const MotionTable& t, net::MotionId id) {
    for (const MotionTable::Sheet& sh : t.sheets)
        if (id >= sh.first && id < sh.first + sh.count)
            return ps2ptr<::kernel::SheetHeader>(sh.header)->dataAdrs + (id - sh.first) * sh.stride;
    return 0;
}

inline void refreshMotionTable(MotionTable& t, const char* who, const ::manager::CharacterClass* cc,
                               std::int32_t stage) {
    if (stage != t.stage || static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cc)) != t.cc ||
        sheetOfRef(static_cast<std::uint32_t>(cc->crossfadeMotionListRef)) != t.list)
        buildMotionTable(t, who, cc, stage);
}

inline std::uint8_t controlModeIndex(std::uint32_t mode) {
    State& s = state();
    const auto now = [](const char* name) -> std::uint32_t {
        const std::uint32_t e = ::kernel::xff_import::resolveImport(name);
        return e != 0 ? ::kernel::xff_import::rd32(e) : 0u;
    };
    const std::uint32_t first = now("ControlMode_PLAYER_DEFAULT"), last = now("ControlMode_PLAYER_RIDING_HANG");
    if (first != s.controlModes[0] || last != s.controlModes[24]) {
        static const char* const kNames[25] = {"ControlMode_PLAYER_DEFAULT",
                                               "ControlMode_PLAYER_FALL",
                                               "ControlMode_PLAYER_GRIP1",
                                               "ControlMode_PLAYER_GRIP2",
                                               "ControlMode_PLAYER_GRIP2_Y_REVISE",
                                               "ControlMode_PLAYER_GRIP2_Y_REVISE_START",
                                               "ControlMode_PLAYER_HANG_AFTER_FALL",
                                               "ControlMode_PLAYER_JUMP",
                                               "ControlMode_PLAYER_JUMP_ATTACK",
                                               "ControlMode_PLAYER_JUMP_WATER",
                                               "ControlMode_PLAYER_RUN_FALL",
                                               "ControlMode_PLAYER_TUMBLE_FALL",
                                               "ControlMode_PLAYER_FAINT",
                                               "ControlMode_PLAYER_DUMMY",
                                               "ControlMode_PLAYER_SWIM",
                                               "ControlMode_PLAYER_RIDING",
                                               "ControlMode_PLAYER_GRIP1_ATTACK",
                                               "ControlMode_PLAYER_GRIP1_ATTACK2",
                                               "ControlMode_PLAYER_GRIP2_ATTACK",
                                               "ControlMode_PLAYER_GRIP2_ATTACK2",
                                               "ControlMode_PLAYER_DEATH",
                                               "ControlMode_PLAYER_PRAY",
                                               "ControlMode_PLAYER_SWIM_DASH",
                                               "ControlMode_PLAYER_SWIM_MOVE",
                                               "ControlMode_PLAYER_RIDING_HANG"};
        for (int i = 0; i < 25; ++i)
            s.controlModes[i] = now(kNames[i]);
    }
    for (int i = 0; i < 25; ++i)
        if (s.controlModes[i] != 0 && s.controlModes[i] == mode)
            return static_cast<std::uint8_t>(i);
    return 63;
}

// A network slot's co-op slot on this machine: its own is 0, the others follow in order.
inline int coopSlotOf(int netSlot) {
    const int me = net::onlineLocalSlot();
    if (me >= net::kMaxPlayers || netSlot < 0 || netSlot >= net::kMaxPlayers)
        return -1;
    if (netSlot == me)
        return 0;
    return netSlot < me ? netSlot + 1 : netSlot;
}

inline int netSlotOf(int coopSlot) {
    const int me = net::onlineLocalSlot();
    if (me >= net::kMaxPlayers || coopSlot <= 0 || coopSlot >= net::kMaxPlayers)
        return -1;
    return coopSlot - 1 < me ? coopSlot - 1 : coopSlot;
}

inline ::manager::CharacterClass* ccOf(std::uint32_t obj) {
    return obj != 0 ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(obj)) : nullptr;
}

inline void captureHorse(std::uint32_t player, net::PlayerState& out) {
    const std::uint32_t obj = static_cast<std::uint32_t>(GAMEUTIL_get_horse_obj());
    ::manager::CharacterClass* const cc = ccOf(obj);
    if (cc == nullptr)
        return;
    MotionTable& t = state().horseMotions[0];
    refreshMotionTable(t, "horse", cc, 0);
    const float* const pos = ps2ptr<float>(cc->layout.posPtr.addr);
    const float* const quat = ps2ptr<float>(cc->layout.quatPtr.addr);
    for (int i = 0; i < 3; ++i)
        out.horsePos[i] = pos[i];
    for (int i = 0; i < 4; ++i)
        out.horseQuat[i] = quat[i];
    const std::uint32_t rec = cc->animation.curAnimation.addr;
    out.horseMotion = rec != 0 ? motionIdOf(t, rec) : net::kNoMotion;
    out.horseFrame = cc->animation.animationFrame;
    out.horseSpeed = cc->animation.motionSpeed;
    out.flags |= net::kPlayerHasHorse;
    const std::uint32_t ridden = static_cast<std::uint32_t>(nico_GetPlayerCharacterRidingHorseObject(player));
    if (ridden == obj)
        out.ridingSlot = net::onlineLocalSlot();
    for (int p = 1; p < ::kernel::platform::coop::kMaxPlayers; ++p)
        if (ridden != 0 && ridden == ::kernel::platform::coop::state().horseObj[p] && netSlotOf(p) >= 0)
            out.ridingSlot = static_cast<std::uint8_t>(netSlotOf(p));
}

// The masks and cloaks this machine's player wears, as net::PlayerState::wear: the omake SELECT flags 1 to 7.
inline std::uint8_t ownWear() {
    return static_cast<std::uint8_t>(*ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(kCoopSelect)) >> 1);
}

inline bool capture(net::PlayerState& out) {
    const std::uint32_t obj = static_cast<std::uint32_t>(GAMEUTIL_get_player_obj());
    ::manager::CharacterClass* const cc = ccOf(obj);
    if (cc == nullptr)
        return false;
    const MotionTable& t = state().playerMotions;
    refreshMotionTable(state().playerMotions, "player", cc,
                       static_cast<std::int32_t>(rd(cell::gamecore::playerCharaStage)));
    const float* const pos = ps2ptr<float>(cc->layout.posPtr.addr);
    const float* const quat = ps2ptr<float>(cc->layout.quatPtr.addr);
    for (int i = 0; i < 3; ++i)
        out.pos[i] = pos[i];
    for (int i = 0; i < 4; ++i)
        out.quat[i] = quat[i];
    const std::uint32_t rec = cc->animation.curAnimation.addr;
    out.motion = rec != 0 ? motionIdOf(t, rec) : net::kNoMotion;
    if (rec != 0)
        ++(out.motion == net::kNoMotion ? state().motionMisses : state().motionHits);
    out.frame = cc->animation.animationFrame;
    out.speed = cc->animation.motionSpeed;
    out.controlMode = controlModeIndex(cc->controlMode);
    out.hp = player_initstate_hp_cur;
    out.grip = player_initstate_grip_cur;
    out.flags = cc->visible != 0 ? net::kPlayerVisible : 0u;
    out.wear = ownWear();
    out.horseColour = net::onlineLook().horseColour;
    out.character = titleChar::current() == "mono" ? 1 : 0;
    if (cc->waterIn != 0)
        out.flags |= net::kPlayerInWater;
    captureHorse(obj, out);
    if (const PlayerWork* const work = static_cast<const PlayerWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(obj)));
        work != nullptr) {
        if (work->parachuteObj.addr != 0)
            out.flags |= net::kPlayerGlides;
        out.weaponType = static_cast<std::uint8_t>(work->weaponType);
        if (work->weaponType == kWeaponTorch && work->torchLit != 0)
            out.flags |= net::kPlayerTorchLit;
    }
    namespace coop = ::kernel::platform::coop;
    const bool plays = ::gameflowState() == 0 && coopDown::played();
    if (const coop::DownState& d = coop::down().p[0]; coop::isDown(0) && !d.expired && ::gameflowState() == 0) {
        out.down = net::kDownWaits;
        out.bleed = d.bleed;
        out.reviveHold = d.hold;
    } else if (plays && coopDown::grabHeld(0)) {
        out.flags |= net::kPlayerHoldsGrab;
    }
    return true;
}

// What a puppet holds: weaponSwordShift's change, without the pad's choice, which is this machine's player's. Its torch
// burns as long as its player's does: the puppet's own time never runs out, and lit is what a colossus asks for
// (SCRConditionPlayerTorch).
inline void puppetWeapon(std::uint32_t obj, std::uint8_t weapon, bool lit) {
    PlayerWork* const work = static_cast<PlayerWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(obj)));
    if (work == nullptr || weapon < kWeaponSword || weapon > kWeaponTorch)
        return;
    if (work->weaponType != weapon) {
        const std::int32_t old = work->weaponType;
        work->weaponSet = weapon;
        work->weaponType = weapon;
        clearLWSAndSetupWeapon(static_cast<std::int32_t>(obj), old);
    }
    if (weapon != kWeaponTorch)
        return;
    if (lit) {
        work->torchDuration = 1e6f;
        work->torchStartTime = 1.0f;
    } else if (work->torchLit != 0 && work->torchExtinguished == 0) {
        torchExtinguished(ps2ptr<void>(obj));
    }
}

// The control mode of a player who prays, at a shrine or beside a downed one. A puppet does not take it: the shrine's
// check object would open the save menu here for a player whose pad is elsewhere.
inline constexpr std::uint8_t kPrayMode = 21;

// HOST CHOICE: a longer way than this in one tick is a jump, not a step.
inline constexpr float kJumpDistance = 10.0f;

// Before the body goes to `to`: where it was. The game collects the triangles between the collision centres of two
// ticks into a list of 512, and where a jump from another place fills it, GetCollisionDB's rollback leaves entryCount
// -1 and the next entry lands before the list. A jump therefore starts where it ends.
inline void leaveFrom(::manager::CharacterClass* cc, const float (&to)[3]) {
    float* const pos = ps2ptr<float>(cc->layout.posPtr.addr);
    const float d[3] = {to[0] - pos[0], to[1] - pos[1], to[2] - pos[2]};
    if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > kJumpDistance * kJumpDistance)
        for (float* v : {pos, cc->prevPrevPos, cc->collisionFinderPos, cc->prevCollisionFinderPos})
            for (int i = 0; i < 3; ++i)
                v[i] += d[i];
    for (int i = 0; i < 3; ++i)
        cc->layout.prevPos[i] = pos[i];
}

// A character standing on a collision object is parented to it and its position is rebuilt from the parent each
// frame; the puppet's world position is the snapshot's, so it stands unparented.
inline void placePuppet(std::uint32_t obj, ::manager::CharacterClass* cc, const float (&toPos)[3],
                        const float (&toQuat)[4]) {
    ::manager::LayoutClass& l = cc->layout;
    if (l.hasGeometryPointer != 0) {
        ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(obj));
        ++state().unparents;
    }
    float* const pos = ps2ptr<float>(l.posPtr.addr);
    float* const quat = ps2ptr<float>(l.quatPtr.addr);
    leaveFrom(cc, toPos);
    for (int i = 0; i < 3; ++i)
        pos[i] = toPos[i];
    for (int i = 0; i < 4; ++i)
        quat[i] = toQuat[i];
}

inline void animatePuppet(::manager::CharacterClass* cc, const MotionTable& t, net::MotionId motion, float frame,
                          float speed) {
    const std::uint32_t rec = motion != net::kNoMotion ? motionRecordOf(t, motion) : 0u;
    if (rec == 0)
        return;
    ::manager::AnimationClass& a = cc->animation;
    if (a.curAnimation.addr != rec) {
        a.curAnimation.addr = rec;
        a.pastAnimationFrame = frame;
    } else {
        a.pastAnimationFrame = a.animationFrame;
    }
    a.animationFrame = frame;
    a.motionSpeed = speed;
    a.motionEnd = 0;
    cc->motInterpRatio = 1.0f;
}

// Whoever rides or stands on a character enters itself in the character's relations each tick, and the character's own
// control step empties them. A puppet has none: left alone, the entries fill the game's table of 14000 group links, and
// from then on nothing new is loaded or shown.
inline void forgetRelations(::manager::CharacterClass* cc) {
    ::manager::ResetCharacterClassCtrlRelationInfos(reinterpret_cast<std::uint8_t*>(cc));
}

// The row a packed reference field names, or 0.
inline std::uint32_t rowOfRef(std::uint32_t ref) {
    const std::uint32_t sh = sheetOfRef(ref);
    if (sh == 0)
        return 0;
    const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(sh);
    return h->dataAdrs + ((rd(ref) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                             h->type->recordSize;
}

inline const MotionTable& motionsOf(int coopSlot, const ::manager::CharacterClass* cc) {
    if (!coop_detail::pair(coopSlot).fromPack)
        return state().playerMotions;
    MotionTable& t = state().packMotions[coopSlot];
    refreshMotionTable(t, "partner's player", cc, coop_detail::kPackStage);
    return t;
}

// In a riding motion the game places a rider from its horse's node and the motion's root, so the puppet rider is linked
// to the horse it rides (its own, or this machine's as a passenger) as nico_setPlayerHorseBridle's callers link one: its snapshot position already holds that root, and
// would add it twice. False when the motion places the player itself (climbing on, jumping off).
inline bool seatPuppet(std::uint32_t obj, int coopSlot, ::manager::CharacterClass* cc, const net::PlayerState& st) {
    const int horseSlot = coopSlotOf(st.ridingSlot);
    if (horseSlot < 0 || (st.flags & net::kPlayerHasHorse) == 0)
        return false;
    std::uint32_t horse = ::kernel::platform::coop::state().horseObj[horseSlot];
    if (horseSlot == 0) {
        // st_controltarget runs a puppet in its own player's context, where the horse is the puppet's.
        const ::kernel::platform::coop::Scope scope(0);
        horse = static_cast<std::uint32_t>(GAMEUTIL_get_horse_obj());
    }
    if (horse == 0)
        return false;
    const std::uint32_t rec = st.motion != net::kNoMotion ? motionRecordOf(motionsOf(coopSlot, cc), st.motion) : 0u;
    if (rec == 0 || rowOfRef(rec + static_cast<std::uint32_t>(offsetof(::manager::MotionKind, rootDynamics))) !=
                        ::manager::MotRootDyn_CHARNODE_PARENT)
        return false;
    ::manager::LayoutClass& l = cc->layout;
    leaveFrom(cc, st.pos);
    if (l.hasGeometryPointer == 0 ||
        static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(&l.geometryPointer)) != horse)
        ::manager::SendCharaNodeParentSetMsg(static_cast<std::int32_t>(obj), static_cast<std::int32_t>(horse), 0x10000);
    return true;
}

// The reins go to the puppet rider's hands when it mounts, as nico_setPlayerHorseBridle puts them, and back when it
// dismounts. The bridle's own link says which it is, so a horse made again starts right.
inline void puppetReins(std::uint32_t horse, int coopSlot, bool ridden) {
    const std::uint32_t player = ::kernel::platform::coop::playerObject(coopSlot);
    const HorseWork* const work = static_cast<const HorseWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(horse)));
    if (player == 0 || work == nullptr || work->bridleObj.addr == 0)
        return;
    ::manager::LayoutClass* const bridle = ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(work->bridleObj.addr));
    const bool held =
        bridle->hasGeometryPointer != 0 &&
        static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(&bridle->geometryPointer)) == player;
    if (ridden && !held)
        nico_setHorseRidingStatusForHorse(
            0x1.1eb85p-5f, horse, player,
            ::kernel::xff_import::importedRecordField("SkelFocusDef_PLAYER_HAND_A_L",
                                                      offsetof(::manager::SkelFocusDef, focusNode)),
            static_cast<std::uint32_t>(cell::gamecore::playerBridleHandOfs));
    else if (!ridden && held)
        nico_resetHorseRidingStatusForHorse(ps2ptr<void>(horse));
}

// HOST CHOICE: a player counts as seen nearer than this to the camera (its shadow can reach into view), or with this
// cosine to where it looks: wider than any view of the game's, so its cloth moves again before it comes into view.
inline constexpr float kSeenNear = 20.0f, kSeenCosine = 0.3f;

inline bool seen(const ::manager::CameraObj* camera, std::uint32_t obj) {
    const ::manager::CharacterClass* const cc = ccOf(obj);
    if (cc == nullptr)
        return false;
    const float* const pos = ps2ptr<float>(cc->layout.posPtr.addr);
    float along = 0.0f, d2 = 0.0f, look = 0.0f;
    for (int i = 0; i < 3; ++i) {
        const float d = pos[i] - camera->position[i];
        along += d * camera->direction[i];
        d2 += d * d;
        look += camera->direction[i] * camera->direction[i];
    }
    return d2 < kSeenNear * kSeenNear || along > kSeenCosine * std::sqrt(d2 * look);
}

// Cloth hangs in the world, not on its player, so once in view again it starts anew where the player is by then.
inline void lookForPuppets() {
    const auto* const camera = reinterpret_cast<const ::manager::CameraObj*>(get_main_cameraman_camera_obj());
    const bool scene = (::__gameMode() & 1) != 0;
    for (int p = 1; p < ::kernel::platform::coop::kMaxPlayers; ++p) {
        const std::uint32_t player = ::kernel::platform::coop::playerObject(p);
        const std::uint32_t horse = ::kernel::platform::coop::state().horseObj[p];
        const bool was = state().unseen[p];
        state().unseen[p] = player != 0 && camera != nullptr && !scene && !seen(camera, player) && !seen(camera, horse);
        if (was && !state().unseen[p])
            for (const std::uint32_t obj : {player, horse})
                if (::manager::CharacterClass* const cc = ccOf(obj); cc != nullptr)
                    cc->clothResetSteps = 5;  // as InitLayoutCharObj
    }
}

// The cloth over a gliding player, which the game makes and takes away in the motion that a puppet does not run.
inline void puppetGlider(std::uint32_t obj, bool open) {
    const PlayerWork* const work = static_cast<const PlayerWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(obj)));
    if (work == nullptr || open == (work->parachuteObj.addr != 0))
        return;
    if (open)
        nico_createPlayerParachute(static_cast<std::int32_t>(obj));
    else
        nico_deletePlayerParachute(obj);
}

// Around this machine's player the world is not all there: what the streaming goes by, for the measurement lines.
inline void logEdge() {
    const ::manager::CharacterClass* const cc = ccOf(static_cast<std::uint32_t>(GAMEUTIL_get_player_obj()));
    if (cc == nullptr || opflowSelector() == 0)
        return;
    const float* const pos = ps2ptr<float>(cc->layout.posPtr.addr);
    static std::uint32_t variation = 0;
    if (segmentVariation() != variation) {
        SDL_Log("[net-area] at %.1f, %.1f the world's variation %u -> %u", pos[0], pos[2], variation,
                segmentVariation());
        variation = segmentVariation();
    }
    int missing = 0;
    for (int i = 0; i < 9; ++i) {
        alignas(16) const float at[4] = {pos[0] + 20.0f * static_cast<float>(i % 3 - 1), pos[1],
                                         pos[2] + 20.0f * static_cast<float>(i / 3 - 1), 1.0f};
        missing |= StageManagerCheckAreaExist(at) == 0 ? 1 << i : 0;
    }
    if (missing == 0)
        return;
    int tasks = 0, last = 0;
    for (int node = ::kernel::isysGroupForFirst(cell::gamecore::stageStreamGroup); node != 0;
         node = ::kernel::isysGroupForNext(node), ++tasks)
        last = node;
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    const float* const eye = gcGlobal()->cameraPos;
    const std::int32_t* const near = ps2ptr<const std::int32_t>(cell::gamecore::stageNearAreaStore);
    SDL_Log("[net-area] at %.1f, %.1f not loaded around: 0x%03x; centre %.1f, %.1f ready %d/%d swap %d variation %d "
            "loading %d near %d %d %d %d",
            pos[0], pos[2], missing, eye[0], eye[2], ::CheckCamFinalizerReady(), segmentStreamReady(),
            segmentVariationSwapBusy(), segmentVariation(), tasks, near[0] >> 15, near[1] >> 15, near[2] >> 15,
            near[3] >> 15);
}

}  // namespace net_puppet

// Name invented: not in the binary
inline bool aom_netHoldsGrab(int coopSlot) {
    net::PlayerState st;
    const int slot = net_puppet::netSlotOf(coopSlot);
    return net::onlineSlotPresent(slot) && net::onlineNewestState(slot, st) && (st.flags & net::kPlayerHoldsGrab) != 0;
}

// The number a player's colour goes by: its co-op slot, online its network slot, so that all see it in one colour.
// Name invented: not in the binary
inline int aom_netInkOf(int coopSlot) {
    const int slot = ::kernel::platform::coop::isRemote(coopSlot) ? net_puppet::netSlotOf(coopSlot) : -1;
    return slot >= 0 ? slot : coopSlot;
}

inline bool aom_netPuppetOnColossus(std::uint32_t obj, const net::PlayerState& st);     // net_colossus.h
inline void aom_netColossusFrame(net::PlayerState& own, bool have, std::uint32_t now);  // net_colossus.h
inline void aom_netPickupFrame();                                                       // net_pickups.h
inline void aom_netVoiceOf(int coopSlot, int character);                                // net_wear.h
inline void aom_netWearFrame();                                                         // net_wear.h
inline void aom_netVoiceFrame(std::uint32_t now);                                       // net_voice.h
inline void aom_netLookFrame();                                                         // net_look.h
inline bool aom_netApart();                                                             // net_world.h
inline void aom_netSceneFrame();                                                        // net_scenes.h
inline void aom_netPauseFrame();                                                        // net_pause.h
inline void aom_netRushFrame();                                                         // net_rush.h
inline void aom_netWorldFrame();                                                        // net_world.h
inline void aom_netTesterFrame(const net::PlayerState* own);                            // net_tester.h

// st_controltarget, in the remote player's context: its pose from the snapshots. Before the
// first snapshot the puppet stays where the spawn placed it.
// Name invented: not in the binary
inline void aom_netPuppetPose(std::uint32_t obj, int coopSlot) {
    namespace np = net_puppet;
    net::PlayerState st;
    ::manager::CharacterClass* const cc = np::ccOf(obj);
    if (cc == nullptr)
        return;
    np::forgetRelations(cc);
    if (!net::onlineRemoteState(np::netSlotOf(coopSlot), st))
        return;
    // The colossus's brain asks what the players it is after are doing (SCRConditionPlayerControlModeCheck).
    const std::uint8_t mode = st.controlMode == np::kPrayMode ? 0 : st.controlMode;
    if (mode < 25 && np::state().controlModes[mode] != 0)
        cc->controlMode = np::state().controlModes[mode];
    const bool onBody = aom_netPuppetOnColossus(obj, st);
    np::state().onBody[coopSlot] = onBody ? obj : 0;
    if (!onBody && !np::seatPuppet(obj, coopSlot, cc, st))
        np::placePuppet(obj, cc, st.pos, st.quat);
    const std::uint32_t before = cc->animation.curAnimation.addr;
    np::animatePuppet(cc, np::motionsOf(coopSlot, cc), st.motion, st.frame, st.speed);
    np::state().started[coopSlot] |= cc->animation.curAnimation.addr != before;
    cc->waterIn = (st.flags & net::kPlayerInWater) != 0 ? 1 : 0;
    np::puppetGlider(obj, (st.flags & net::kPlayerGlides) != 0);
    np::puppetWeapon(obj, st.weaponType, (st.flags & net::kPlayerTorchLit) != 0);
    ++np::state().poses;
}

// st_controltarget, for the remote player's horse. False when no snapshot holds one: the horse's own control step runs.
// Name invented: not in the binary
inline bool aom_netPuppetHorse(std::uint32_t obj, int coopSlot) {
    namespace np = net_puppet;
    if (obj == 0 || obj != ::kernel::platform::coop::state().horseObj[coopSlot])
        return false;
    const int netSlot = np::netSlotOf(coopSlot);
    net::PlayerState st;
    if (!net::onlineRemoteState(netSlot, st) || (st.flags & net::kPlayerHasHorse) == 0)
        return false;
    ::manager::CharacterClass* const cc = np::ccOf(obj);
    if (cc == nullptr)
        return false;
    np::forgetRelations(cc);
    np::MotionTable& t = np::state().horseMotions[coopSlot];
    np::refreshMotionTable(t, "partner's horse", cc, 0);
    np::placePuppet(obj, cc, st.horsePos, st.horseQuat);
    np::animatePuppet(cc, t, st.horseMotion, st.horseFrame, st.horseSpeed);
    np::puppetReins(obj, coopSlot, st.ridingSlot == netSlot);
    ++np::state().horsePoses;
    return true;
}

// processAnimationIK: a puppet and its horse stand where the snapshots put them, and a step of their own against the
// ground would only move them off it: MODECHANGE has none in GetCharaRootDynamics. A rider goes with its horse.
// Name invented: not in the binary
std::uint32_t aom_netPuppetRootDynamics(std::uint32_t obj, std::uint32_t kind) {
    namespace coop = ::kernel::platform::coop;
    if (!net_puppet::on() || obj == 0)
        return kind;
    for (int p = 1; p < coop::kMaxPlayers; ++p)
        if (obj == net_puppet::state().onBody[p] ||
            ((obj == coop::playerObject(p) || obj == coop::state().horseObj[p]) &&
             kind != ::manager::MotRootDyn_CHARNODE_PARENT))
            return ::manager::MotRootDyn_MODECHANGE;
    return kind;
}

// GetClothDynamics: something of another player's, out of view.
// Name invented: not in the binary
bool aom_netUnseen(std::uint32_t obj) {
    for (int p = 1; p < ::kernel::platform::coop::kMaxPlayers; ++p)
        if (net_puppet::state().unseen[p]) {
            const std::vector<std::int32_t>& objects = coop_detail::pair(p).objects;
            if (std::find(objects.begin(), objects.end(), static_cast<std::int32_t>(obj)) != objects.end())
                return true;
        }
    return false;
}

// runtime::frameBegin: with online on, gives every other player slot to the network, and sends this machine's player.
// The window starts the connection (kernel/platform/net_window_backend.h), or here the dev entry, which also logs the
// measurement lines.
// Name invented: not in the binary
inline void aom_netFrame() {
    namespace np = net_puppet;
    np::State& s = np::state();
    if (!s.checked) {
        s.checked = true;
        net::OnlineConfig cfg;
        const bool dev = net::onlineConfigFromEnv(cfg);
        if (!dev && !::kernel::platform::onlineOn())
            return;
        s.measure = dev || std::getenv("AOM_NET_MEASURE") != nullptr;
        if (!::kernel::platform::coopOn()) {
            SDL_Log("[net] online needs AOM_COOP=1; staying off");
            return;
        }
        if (dev) {
            cfg.buildHash = net::buildHashOf(AOM_VERSION_STRING);
            net::onlineStart(cfg);
        }
        for (int p = 1; p < ::kernel::platform::coop::kMaxPlayers; ++p)
            ::kernel::platform::coop::state().owner[p] = ::kernel::platform::coop::Owner::Remote;
        s.on = true;
    }
    if (!s.on)
        return;
    // The extra weak points and the tougher colossi of split screen's Hard are for a game on Hard here too.
    if (!::kernel::platform::coopSession())
        ::kernel::platform::coopHardDifficulty() = getGameHardMode() != 0;
    const std::uint32_t now = SDL_GetTicks();
    ++s.frames;
    net::PlayerState own;
    const bool away = aom_netApart() || opflowSelector() == 0;
    const bool captured = np::capture(own), have = captured && !away;
    aom_netColossusFrame(own, have, now);
    net::onlineTick(now, have ? &own : nullptr, away);
    for (int p = 1; p < ::kernel::platform::coop::kMaxPlayers; ++p) {
        net::PlayerState st;
        const int slot = np::netSlotOf(p);
        const bool here = slot >= 0 && net::onlineSlotPresent(slot) && net::onlineRemoteState(slot, st);
        aom_netVoiceOf(p, here ? st.character : -1);
        aom_coopRemotePlayer(p, here, st.pos, st.quat, static_cast<std::uint8_t>(st.wear | st.character << 7));
        const bool newest = here && net::onlineNewestState(slot, st);
        aom_coopRemoteDown(p, newest && (st.down & net::kDownWaits) != 0, st.bleed, st.reviveHold);
        // What a colossus does to a puppet does not count: its player's machine decides that, and its death.
        if (newest && ::kernel::platform::coop::playerObject(p) != 0)
            coopRecords()[p].hp = std::max(st.hp, 1.0f);
    }
    np::lookForPuppets();
    aom_netVoiceFrame(now);
    aom_netWearFrame();
    aom_netLookFrame();
    aom_netPickupFrame();
    aom_netSceneFrame();
    aom_netWorldFrame();
    aom_netRushFrame();
    aom_netPauseFrame();
    aom_netTesterFrame(have ? &own : nullptr);
    if (!s.measure)
        return;

    if (!s.worldLogged && g_stageManagerState != 0u) {
        const StageLayoutInfo* const w = reinterpret_cast<const StageLayoutInfo*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(g_stageManagerState)));
        if (w->areasPerRow > 0 && w->totalRows > 0) {
            s.worldLogged = true;
            SDL_Log("[net] world: %d x %d areas of %.1f x %.1f units: x +-%.1f, z +-%.1f", w->areasPerRow, w->totalRows,
                    w->cellW, w->cellH, w->areasPerRow * w->cellW * 0.5f, w->totalRows * w->cellH * 0.5f);
        }
    }
    if (!captured)
        return;
    s.yMin = std::min(s.yMin, own.pos[1]);
    s.yMax = std::max(s.yMax, own.pos[1]);
    const std::uint32_t puppetObj = ::kernel::platform::coop::playerObject(1);
    const ::manager::CharacterClass* const pcc = np::ccOf(puppetObj);
    const ::manager::CharacterClass* const phc = np::ccOf(::kernel::platform::coop::state().horseObj[1]);
    float pp[3] = {0, 0, 0}, ph[3] = {0, 0, 0};
    for (int i = 0; i < 3; ++i) {
        if (pcc != nullptr)
            pp[i] = ::kernel::ps2mem::ps2ptr<float>(pcc->layout.posPtr.addr)[i];
        if (phc != nullptr)
            ph[i] = ::kernel::ps2mem::ps2ptr<float>(phc->layout.posPtr.addr)[i];
    }
    if (now - s.lastTraceMs >= 100) {
        s.lastTraceMs = now;
        char others[160] = "";  // every other player as it stands here, by network slot
        int used = 0;
        for (int p = 1; p < ::kernel::platform::coop::kMaxPlayers; ++p)
            if (const ::manager::CharacterClass* const c = np::ccOf(::kernel::platform::coop::playerObject(p));
                c != nullptr)
                if (const float* const at = ::kernel::ps2mem::ps2ptr<float>(c->layout.posPtr.addr); used < 110)
                    used += std::snprintf(others + used, sizeof others - static_cast<std::size_t>(used),
                                          " at%d=%.3f,%.3f,%.3f", np::netSlotOf(p), at[0], at[1], at[2]);
        SDL_Log("[net-trace] wall=%llu slot=%d own=%.3f,%.3f,%.3f puppet=%.3f,%.3f,%.3f motion=%u "
                "horse=%.3f,%.3f,%.3f puppethorse=%.3f,%.3f,%.3f horsemotion=%u riding=%u hp=%.1f down=%u%s",
                static_cast<unsigned long long>(np::wallMs()), static_cast<int>(net::onlineLocalSlot()), own.pos[0],
                own.pos[1], own.pos[2], pp[0], pp[1], pp[2], static_cast<unsigned>(own.motion), own.horsePos[0],
                own.horsePos[1], own.horsePos[2], ph[0], ph[1], ph[2], static_cast<unsigned>(own.horseMotion),
                static_cast<unsigned>(own.ridingSlot), own.hp, static_cast<unsigned>(own.down), others);
    }
    if (now - s.lastLogMs >= 1000) {
        s.lastLogMs = now;
        np::logEdge();
        s.freeMin = std::min(s.freeMin, coop_detail::rootFree());
        const int frames = s.frames;
        s.frames = 0;
        const net::OnlineStats st = net::onlineStats();
        SDL_Log(
            "[net-sec] slot=%d fps=%d rate=%d sent=%d rtt=%.1f delay=%.0f in=%d out=%d motions hit=%d miss=%d y=%.1f..%.1f "
            "rootFree min=%u now=%u links=%d poses=%d horseposes=%d unparents=%d",
            static_cast<int>(net::onlineLocalSlot()), frames, st.snapshotsPerSecond, st.sentPerSecond, st.rttMs,
            st.delayMs, st.bytesInPerSecond, st.bytesOutPerSecond, s.motionHits, s.motionMisses, s.yMin, s.yMax,
            s.freeMin, coop_detail::rootFree(), ::kernel::isysGetLinkNum(), s.poses, s.horsePoses, s.unparents);
    }
}

}  // namespace gamecore
