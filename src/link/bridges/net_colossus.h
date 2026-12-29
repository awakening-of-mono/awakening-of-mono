#pragma once
// Online co-op (setting online; no PS2 equivalent): one colossus for every player. One machine controls it, the owner:
// its game runs the brain as ever and sends the body's place, motion, mode, target and damage. On every other machine
// the body is a mirror: the game's own control step and brain run, but the motion, the mode and the target are the
// owner's, and only the owner takes life off it. A strike on a mirror goes to the owner, which replays the letter.
//
// Who owns it needs no vote. Each player's snapshot names the colossus its machine has in play and whether it controls
// it. A machine takes a colossus nobody controls, keeps it until it is gone, and gives way to a lower slot that took it
// at the same time. When the owner leaves the fight, the next slot goes on from the mirror it has.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>

#include "net_puppet.h"

void aom_netStartAddedMotion(std::int32_t obj, std::int32_t at, std::int32_t motion,
                             float dt);  // link/bridges/charactrl_wire_bridge.cpp

namespace gamecore {

inline void addPlayerMaxHp(float delta);     // player/attack_power_decay.h
inline void addPlayerMaxGrip(float amount);  // player/grip.h

inline bool aom_netMenuHolds();                                      // net_pause.h
inline bool aom_netShrineCalls(int boss, std::uint32_t heardSince);  // net_scenes.h

namespace net_colossus {

namespace np = net_puppet;
namespace coop = ::kernel::platform::coop;
namespace net = ::kernel::net;
using ::kernel::ps2mem::isMapped;
using ::kernel::ps2mem::ps2ptr;
using np::rd;

// HOST CHOICE: the share of a mirror's distance from its owner's body that is closed each tick, so a step between two
// snapshots does not jolt a player holding on; past kSnapDistance it is placed at once.
inline constexpr float kFollow = 0.4f;
inline constexpr float kSnapDistance = 4.0f;
// HOST CHOICE: this near to the body is at the fight, whether or not the game's battle area says so.
inline constexpr float kFightDistance = 150.0f;
// HOST CHOICE: the same for a fight in which the player was in no battle area yet. Five colossi have none, and Phalanx
// flies hundreds of units off.
inline constexpr float kOpenDistance = 1200.0f;
// HOST CHOICE: how long a machine waits for a lower slot that has the same colossus to take it.
inline constexpr std::uint32_t kClaimWaitMs = 500;
// HOST CHOICE: an owner not heard of for this long has lost the colossus to the next slot, for whom it would stand
// still. Its game can load for longer; when it is back, the lower of the two slots goes on.
inline constexpr std::uint32_t kSilentMs = 1500;
// HOST CHOICE: a replayed letter the colossus has not scored within this many ticks still takes its damage.
inline constexpr int kStrikeTicks = 20;
// The ticks in which the colossus has certainly worked out a letter.
inline constexpr int kLetterTicks = 6;

struct State {
    // The colossus in play here.
    std::uint8_t boss = net::kNoBoss;
    std::uint32_t obj = 0, work = 0;
    SCRDataCtrlWork* ctrl = nullptr;
    bool away = false;          // its body is up here, but this machine's player is away from the fight
    int areaOf = -1;            // the colossus in whose battle area this machine's player has been
    std::uint32_t upSince = 0;  // in play here without a break since: a scene is a break
    int owner = -1;  // the network slot that controls it: this machine's own, another's (a mirror), -1 nobody yet
    std::uint32_t unclaimedSince = 0;
    // Owner: what the snapshot needs from one tick to the next.
    std::uint32_t lastMode = 0, lastMotion = 0;
    float lastOrientTime = 0.0f, blendFrames = 0.0f;
    std::uint8_t modeCount = 0;
    struct Replay {
        int ticks = -1;  // >= 0: a strike's letter is on its way to the colossus
        int part = -1;
        float damage = 0.0f;
    } replay;
    // Mirror.
    int appliedModeCount = -1;
    std::uint32_t toldDead = 0;  // owner: the body whose death the others have been told of
    std::uint32_t ownHits = 0;   // owner: this machine's player's letters so far (coop::ColossusState)
    int ownTicks = 0;            // and the ticks to go until the last of them is surely worked out
    // Owner: which players have the extra sigils' places from here, and mirror: when they were last taken.
    std::vector<std::vector<std::uint32_t>> toldSigils[net::kMaxPlayers];
    // Owner: the motions added to the body last tick, and how often one has started in each place. Mirror: the owner's
    // that were started here, and for how long the owner's colossus has been broken and this one not.
    struct Place {
        std::uint32_t motion = 0;
        float frame = 0.0f;
        std::uint8_t count = 0;
    };
    std::vector<Place> added;
    std::vector<net::ColossusState::Added> addedHere;
    int brokenFor = 0;
    std::uint32_t felled = 0;  // mirror: the walls told to fall, as in ColossusState::arena
    int bodyNode = -1;         // the node this machine's player was last placed by
    int struckPart = -1;
    float struckDamage = 0.0f;
    std::uint32_t lastLogMs = 0;
};

inline State& state() {
    static State s;
    return s;
}

// ---- Records by name, so both machines mean the same one ----

inline std::uint32_t nameHashOf(const ::kernel::SheetHeader* h) {
    return h->nameHash != 0 ? h->nameHash
                            : static_cast<std::uint32_t>(
                                  net::fnv1a64(std::string(isMapped(h->name, 1) ? ps2ptr<const char>(h->name) : "")));
}

// Calls fn(header) for every loaded sheet of `type` (its descriptor lists them: +0x40 the first node, +0x38 a node's
// header, +0x54 the next) until fn returns true.
template <class Fn> inline void eachSheet(const char* type, Fn fn) {
    const std::uint32_t t = ::kernel::xff_import::resolveImport(type);
    if (t == 0 || !isMapped(t, sizeof(::kernel::SheetType)))
        return;
    const std::uint32_t desc = ps2ptr<::kernel::SheetType>(t)->typeDescriptor;
    if (desc == 0 || !isMapped(desc + 0x40u, 4))
        return;
    std::uint32_t node = rd(desc + 0x40u);
    for (int n = 0; node != 0 && n < 4096 && isMapped(node, 0x58); ++n, node = rd(node + 0x54u)) {
        const std::uint32_t hdr = rd(node + 0x38u);
        if (hdr == 0 || !isMapped(hdr, sizeof(::kernel::SheetHeader)))
            continue;
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(hdr);
        if (h->type.addr == t && h->dataAdrs != 0 && fn(h, ps2ptr<::kernel::SheetType>(t)->recordSize))
            return;
    }
}

inline constexpr const char* kMotionTypes[] = {"_MotionKind", "_PHMotionKind"};
inline constexpr const char* kModeTypes[] = {"_SCRModeStatus"};
inline constexpr const char* kControlTypes[] = {"_ControlMode"};

template <std::size_t N> inline net::RecordKey keyOf(const char* const (&types)[N], std::uint32_t rec) {
    net::RecordKey k;
    for (const char* type : types)
        if (rec != 0 && k.sheet == 0)
            eachSheet(type, [&](const ::kernel::SheetHeader* h, std::uint32_t stride) {
                if (rec < h->dataAdrs || rec >= h->dataAdrs + h->count * stride)
                    return false;
                k = {nameHashOf(h), static_cast<std::uint16_t>((rec - h->dataAdrs) / stride)};
                return true;
            });
    return k;
}

template <std::size_t N> inline std::uint32_t recordOf(const char* const (&types)[N], net::RecordKey k) {
    std::uint32_t rec = 0;
    for (const char* type : types)
        if (k.sheet != 0 && rec == 0)
            eachSheet(type, [&](const ::kernel::SheetHeader* h, std::uint32_t stride) {
                if (nameHashOf(h) != k.sheet || k.row >= h->count)
                    return false;
                rec = h->dataAdrs + k.row * stride;
                return true;
            });
    return rec;
}

// ---- The colossus in play here ----

inline ::manager::CharacterClass* ccOf(std::uint32_t obj) {
    return np::ccOf(obj);
}

// The story's active colossus when its body is up and plays: not one a mod spawned, and not while a cutscene runs here.
// Its entrance and its death are scenes each machine plays for its own player (its brain starts them on a mode change),
// so a colossus is shared from the end of the first until its life is gone. A scene in the fight, as when Dirge hits a
// wall, changes nothing: the brain goes on under it. Nor does the pause menu, which stops the game for everyone. Nor while this machine's player is away from
// the fight: its own brain then ends it and the game unloads it, as with one player. Nor while its game stands still, in
// a menu or a game over: the next player then goes on with the colossus.
inline bool find(State& s) {
    const bool inPlay = s.obj != 0 && s.obj == coop::groupFirst(coop::kBossGroup);
    s.obj = 0;
    s.boss = net::kNoBoss;
    s.away = false;
    const std::int32_t idx = _gameWorkChk(8);
    const std::uint32_t sheet = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_bossStatusBase));
    if (((::__gameMode() & 1) != 0 && !inPlay) || (gcGlobal()->pauseGame != 0 && !(inPlay && aom_netMenuHolds())) ||
        ::gameflowState() != 0 || idx < 0 || idx >= net::kNoBoss || sheet == 0 ||
        sheet == static_cast<std::uint32_t>(DldSysUndefSymbol) ||
        static_cast<std::uint32_t>(bossStatGetActiveBoss()) !=
            ps2ptr<::kernel::SheetHeader>(sheet)->dataAdrs + static_cast<std::uint32_t>(idx) * sizeof(BossStatus))
        return false;
    const std::uint32_t obj = coop::groupFirst(coop::kBossGroup);
    ::manager::CharacterClass* const cc = ccOf(obj);
    if (cc == nullptr || cc->characterType != ::manager::kCharacterTypeColossus || cc->demoMotionMode == 1 ||
        CheckSCRCharaAIWorkPtr(ps2ptr<void>(obj)) == 0)
        return false;
    s.work = static_cast<std::uint32_t>(SCRGetBossWork(ps2ptr<const char>(obj)));
    s.ctrl = getSCRDataCtrlWork(ps2ptr<void>(obj));
    if (s.work == 0 || s.ctrl == nullptr || s.ctrl->nowMode.addr == 0 || !(ps2ptr<BossWork>(s.work)->life > 0.0f))
        return false;
    const ::manager::CharacterClass* const player = ccOf(coop::groupFirst(coop::kPlayerGroup));
    if (player == nullptr)
        return false;
    const float* const at = ps2ptr<float>(player->layout.posPtr.addr);
    const float* const body = ps2ptr<float>(cc->layout.posPtr.addr);
    const float dx = at[0] - body[0], dz = at[2] - body[2];
    const bool inArea = GAMEUTIL_is_boss_battle_area(at) != 0;
    if (s.areaOf != idx)
        s.areaOf = -1;
    if (inArea)
        s.areaOf = idx;
    const float reach = s.areaOf == idx ? kFightDistance : kOpenDistance;
    s.away = dx * dx + dz * dz > reach * reach && !inArea;
    if (s.away)
        return false;
    s.obj = obj;
    s.boss = static_cast<std::uint8_t>(idx);
    return true;
}

inline BossWork* workOf(const State& s) {
    return ps2ptr<BossWork>(s.work);
}
inline BossPartSaveRow* rowsOf(const State& s) {
    return ps2ptr<BossSaveArea>(workOf(s)->saveArea)->parts;
}

// This machine's colossus is another's mirror.
inline bool mirrored(std::uint32_t obj) {
    const State& s = state();
    return obj != 0 && obj == s.obj && s.owner >= 0 && s.owner != net::onlineLocalSlot();
}

// ---- Damage ----

// A colossus that dies before its entrance here is over leaves this machine's player without a brain for good: the news
// of its death waits until it has been in play this long.
inline constexpr std::uint32_t kUpMs = 3000;
inline bool justUp(const State& s) {
    return np::elapsed(SDL_GetTicks(), s.upSince) < kUpMs;
}

// Life follows the parts' damage, a dead colossus stays dead, and at 0 the colossus dies: updateAttackPowerDecay's end.
inline void settleLife(State& s) {
    BossWork* const w = workOf(s);
    if (!(w->life > 0.0f))
        return;
    float sum = 0.0f;
    for (std::int32_t i = 0; i < w->partCount; ++i)
        sum += rowsOf(s)[i].damage;
    if (!(w->maxLife - sum > 0.0f) && mirrored(s.obj) && justUp(s))
        return;  // hearKills ends it
    w->life = std::max(w->maxLife - sum, 0.0f);
    if (w->life > 0.0f)
        return;
    ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(s.obj))->cameraCondMode = 1;
    *ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(cell::gamecore::playerEnableDeath)) = 0;
    const std::uint32_t dead = ::kernel::xff_import::resolveImport("ScrIntrDef_DEAD_BOSS");
    ::manager::scriptIntrSignal(dead != 0 ? ::kernel::xff_import::rd32(dead) : 0u);
    SDL_Log("[net-boss] colossus %d is dead", s.boss + 1);
}

inline void takeDamage(State& s, int part, float damage) {
    if (part < 0 || part >= workOf(s)->partCount || !(damage > 0.0f) || !(workOf(s)->life > 0.0f))
        return;
    BossPartSaveRow& row = rowsOf(s)[part];
    row.damage = std::min(row.damage + damage, ps2ptr<BossPartsDamage>(workOf(s)->partDefs.addr)[part].maxLife);
    settleLife(s);
}

// ---- Places on the body ----

inline bool surfaceOf(const ::manager::GeometryPointer& gp, std::uint32_t obj, net::SurfacePoint& out) {
    if (static_cast<std::uint32_t>(gp.object) != obj || gp.state < ::manager::kGeoPtrCollisionNodeLocal ||
        gp.state > ::manager::kGeoPtrCollisionZNormal)
        return false;
    out.state = static_cast<std::uint8_t>(gp.state);
    std::memcpy(out.words, reinterpret_cast<const std::uint8_t*>(&gp) + 4, sizeof out.words);
    return true;
}

inline ::manager::GeometryPointer* pointOn(const net::SurfacePoint& p, std::uint32_t obj) {
    static const std::uintptr_t mem = ::kernel::ps2mem::createPartition(sizeof(::manager::GeometryPointer), 0x10);
    ::manager::GeometryPointer* const gp = reinterpret_cast<::manager::GeometryPointer*>(mem);
    std::memset(gp, 0, sizeof *gp);
    std::memcpy(reinterpret_cast<std::uint8_t*>(gp) + 4, p.words, sizeof p.words);
    gp->object = static_cast<std::int32_t>(obj);
    gp->state = p.state;
    return gp;
}

// A node's turn (its three axes, unscaled) and place in the world.
struct Node {
    float axis[3][3], pos[3];
};
inline bool nodeOf(std::uint32_t obj, int i, Node& n) {
    const ::manager::LayoutClass& l = ccOf(obj)->layout;
    if (l.nodeMatrices4.addr == 0 || i < 0 || i >= l.nbNodes)
        return false;
    const ::kernel::Mat4& m = l.nodeMatrices4.get()[i];
    for (int a = 0; a < 3; ++a) {
        const float len = std::sqrt(m.m[a][0] * m.m[a][0] + m.m[a][1] * m.m[a][1] + m.m[a][2] * m.m[a][2]);
        if (!(len > 1e-6f))
            return false;
        for (int c = 0; c < 3; ++c)
            n.axis[a][c] = m.m[a][c] / len;
    }
    std::memcpy(n.pos, m.m[3], sizeof n.pos);
    return true;
}

inline void axesOf(const float* quat, float (&axis)[3][3]) {
    vu0::vec4f r[3];
    vu0::quat_matrix_rows(vu0::load(quat), r[0], r[1], r[2]);
    for (int a = 0; a < 3; ++a) {
        axis[a][0] = r[a].x;
        axis[a][1] = r[a].y;
        axis[a][2] = r[a].z;
    }
}
inline void quatOf(const float (&axis)[3][3], float (&quat)[4]) {
    alignas(16) float m[16] = {axis[0][0], axis[0][1], axis[0][2], 0, axis[1][0], axis[1][1], axis[1][2], 0,
                               axis[2][0], axis[2][1], axis[2][2], 0, 0,          0,          0,          1};
    alignas(16) float q[4];
    ::kernel::GetQuaternionFromMatrix(q, m);
    std::memcpy(quat, q, sizeof q);
}

// This machine's player on the colossus in play: the triangle it stands on or holds, and its place by the node nearest
// to it. The node changes only for one clearly nearer.
inline void captureOnBody(State& s, net::PlayerState& own) {
    const ::manager::CharacterClass* const cc = ccOf(coop::groupFirst(coop::kPlayerGroup));
    if (cc == nullptr || cc->layout.hasGeometryPointer == 0 ||
        static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(
            const_cast<::manager::GeometryPointer*>(&cc->layout.geometryPointer))) != s.obj) {
        s.bodyNode = -1;
        return;
    }
    const float* const pos = ps2ptr<float>(cc->layout.posPtr.addr);
    const auto distance = [&](int i) {
        Node n;
        if (!nodeOf(s.obj, i, n))
            return 1e30f;
        float d = 0.0f;
        for (int c = 0; c < 3; ++c)
            d += (pos[c] - n.pos[c]) * (pos[c] - n.pos[c]);
        return d;
    };
    int best = -1;
    float bestD = 1e30f;
    for (int i = 0; i < ccOf(s.obj)->layout.nbNodes && i < 256; ++i)
        if (const float d = distance(i); d < bestD) {
            bestD = d;
            best = i;
        }
    if (s.bodyNode < 0 || bestD < 0.5f * distance(s.bodyNode))
        s.bodyNode = best;
    Node n;
    if (!nodeOf(s.obj, s.bodyNode, n))
        return;
    float me[3][3], rel[3][3];
    axesOf(ps2ptr<float>(cc->layout.quatPtr.addr), me);
    for (int a = 0; a < 3; ++a) {
        own.bodyPos[a] = 0.0f;
        for (int c = 0; c < 3; ++c)
            own.bodyPos[a] += (pos[c] - n.pos[c]) * n.axis[a][c];
        for (int b = 0; b < 3; ++b)
            rel[a][b] = me[a][0] * n.axis[b][0] + me[a][1] * n.axis[b][1] + me[a][2] * n.axis[b][2];
    }
    quatOf(rel, own.bodyQuat);
    own.bodyNode = static_cast<std::uint8_t>(s.bodyNode);
    own.flags |= net::kPlayerOnColossus;
    surfaceOf(cc->layout.geometryPointer, s.obj, own.attached);
}

// ---- The ground under a player ----

// A colossus goes by what its player stands on (SCRConditionPlayerParentColAttr): Avion dives only at one on its
// platforms, Phaedra bows only to one in the tunnels. A puppet stands on nothing here, so its player's machine says it.
inline constexpr const char* kGroundTypes[] = {"_GameObject"};
inline void captureGround(net::PlayerState& own) {
    const PlayerWork* const work =
        static_cast<const PlayerWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(coop::groupFirst(coop::kPlayerGroup))));
    if (work == nullptr)
        return;
    const ColCont2& c = work->colCont2DD0;
    own.ground = c.colStatus;
    const ::manager::LayoutClass* const l =
        c.linkActive != 0 && c.parentObj != 0 ? ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(c.parentObj)) : nullptr;
    if (l != nullptr)
        own.groundObject = keyOf(kGroundTypes, l->ownerObj.addr);
}

// Looked up anew each tick: the sheet goes with its stage.
inline std::uint32_t groundObjectOf(net::RecordKey key) {
    const std::uint32_t record = recordOf(kGroundTypes, key);
    const std::uint32_t obj = record != 0 ? ps2ptr<const GameObject>(record)->loadedObj : 0u;
    return obj != 0 && ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(obj)) != nullptr ? obj : 0u;
}

// ---- What breaks for good ----

// Celosia's and Cenobia's armour, the armour on Gaius's arm and neck, and the weapon Argus drops. Cenobia keeps no word
// of it: `cenobia` is the armour that has been broken here, by the first of its objects.
inline std::uint32_t& cenobia() {
    static std::uint32_t armour = 0;
    return armour;
}
inline constexpr int kGaius = 2, kCelosia = 10, kCenobia = 13, kArgus = 14;
inline constexpr int kBrokenTicks = 90;  // a mirror that sees it happen breaks by itself in this time
inline std::uint32_t gaiusArm() {
    return ::kernel::xff_import::importedRecordField("GameObject_KNIGHT_ARM_BREAK", offsetof(GameObject, loadedObj));
}
inline bool broken(const State& s) {
    void* const work = GetSCRCharaAIWorkPtr(ps2ptr<void>(s.obj));
    if (work == nullptr)
        return false;
    switch (s.boss) {
    case kGaius:
        return gaiusArm() != 0 && chkGameFlagForGameObj(gaiusArm()) != 0;
    case kCelosia:
        return static_cast<const LeoWork*>(work)->armorBroken != 0;
    case kCenobia:
        return cenobia() != 0 && cenobia() == static_cast<const CerberusWork*>(work)->armorLws[0];
    case kArgus:
        return _gameFlagChk(319) != 0;
    }
    return false;
}
inline void breakIt(const State& s) {
    SDL_Log("[net-boss] colossus %d is broken elsewhere", s.boss + 1);
    switch (s.boss) {
    case kGaius:
        breakKnightArmAndNeckParts();
        break;
    case kCelosia:
        startPairedLWSResources(s.obj);
        break;
    case kCenobia:
        SCRCerberusArmorBroken(static_cast<std::int32_t>(s.obj));
        break;
    case kArgus:
        minoCRequestWeaponDrop(ps2ptr<void>(s.obj));
        setGameFlag78IfClear();
        break;
    }
}

// ---- The arena: Barba's walls and Basaran's geysers ----

inline constexpr int kBarba = 5, kBasaran = 8, kWalls = 18;
// The geysers are one animation that starts over and over from when its area was loaded: this many of its frames apart
// (a tenth of one goes by in a tick) a mirror takes the owner's.
inline constexpr float kGeyserSlack = 2.0f;

inline std::uint32_t wallOf(int i) {
    char name[32];
    std::snprintf(name, sizeof name, "GameObject_CANOSSA_WALL%d", i);
    return ::kernel::xff_import::importedRecordField(name, offsetof(GameObject, loadedObj));
}
inline std::uint32_t& geysers() {
    static std::uint32_t gameObject = 0;
    return gameObject;
}
inline ::manager::ScriptAnimationClass* geyserClock() {
    const std::uint32_t obj = geysers() != 0 ? ps2ptr<const GameObject>(geysers())->loadedObj : 0u;
    return obj != 0 && ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptAnimationObj
               ? ::manager::GetScriptAnimationClass(ps2ptr<std::uint8_t>(obj))
               : nullptr;
}
inline std::uint32_t arenaOf(const State& s) {
    std::uint32_t arena = 0;
    if (s.boss == kBarba) {
        for (int i = 1; i <= kWalls; ++i)
            if (const std::uint32_t wall = wallOf(i); wall != 0 && chkGameFlagForGameObj(wall) != 0)
                arena |= 1u << (i - 1);
    } else if (s.boss == kBasaran) {
        if (const auto* const clock = geyserClock())
            arena = 1u + static_cast<std::uint32_t>(std::max(clock->animation2E0.animationFrame, 0.0f));
    }
    return arena;
}
inline void followArena(State& s, const net::ColossusState& c) {
    if (s.boss == kBarba) {
        const std::uint32_t fall = c.arena & ~arenaOf(s) & ~s.felled;
        for (int i = 1; i <= kWalls; ++i) {
            const std::uint32_t wall = (fall & (1u << (i - 1))) != 0 ? wallOf(i) : 0u;
            if (wall == 0)
                continue;
            const std::uint32_t ctrl =
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRCanossaWallBreak"));
            ::manager::CharaCtrlSetScriptCtrlStatus(ps2ptr<void>(wall), ps2ptr<ScriptCtrlDef>(ctrl)->statusBit);
            ++static_cast<MinotaurBWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(s.obj)))->canossaWallBreak;
            s.felled |= 1u << (i - 1);
            SDL_Log("[net-boss] wall %d falls", i);
        }
    } else if (s.boss == kBasaran && c.arena != 0) {
        auto* const clock = geyserClock();
        if (clock == nullptr)
            return;
        const float owners = static_cast<float>(c.arena) - 0.5f;
        const float all = static_cast<float>(
            ps2ptr<const ::manager::AnimObjResource>(static_cast<std::uint32_t>(clock->resource))->frameCount);
        const float apart = std::fabs(clock->animation2E0.animationFrame - owners);
        if (std::min(apart, std::fabs(all - apart)) < kGeyserSlack || owners >= all - 1.0f)
            return;
        SDL_Log("[net-boss] geysers at %.1f, the owner's at %.1f", clock->animation2E0.animationFrame, owners);
        clock->animation2E0.animationFrame = owners;
        clock->animation2E0.pastAnimationFrame = owners;
    }
}

// ---- The motions a body adds to its first: Phalanx's sacs that empty, a limb that is hit ----

inline std::vector<::manager::AdditionMotion*> placesOf(std::uint32_t obj) {
    const ::manager::CharacterClass* const cc = ccOf(obj);
    std::vector<::manager::AdditionMotion*> all;
    for (std::int32_t i = 0; cc->additionMotions != 0 && i < cc->additionMotionCount && all.size() < net::kMaxAdded;
         ++i)
        all.push_back(ps2ptr<::manager::AdditionMotion>(static_cast<std::uint32_t>(cc->additionMotions)) + i);
    return all;
}
inline void captureAdded(State& s, net::ColossusState& c) {
    const std::vector<::manager::AdditionMotion*> places = placesOf(s.obj);
    s.added.resize(places.size());
    for (std::size_t i = 0; i < places.size(); ++i) {
        State::Place& was = s.added[i];
        const std::uint32_t now = places[i]->state == ::manager::kAdditionMotionFree
                                      ? 0u
                                      : static_cast<std::uint32_t>(places[i]->curAnimation);
        if (now != 0 && (now != was.motion || places[i]->animationFrame < was.frame))
            ++was.count;
        was.motion = now;
        was.frame = places[i]->animationFrame;
        c.added.push_back({now != 0 ? keyOf(kMotionTypes, now) : net::RecordKey{}, was.count});
    }
}
inline void followAdded(State& s, const net::ColossusState& c) {
    s.addedHere.resize(c.added.size());
    const std::vector<::manager::AdditionMotion*> places = placesOf(s.obj);
    const auto placeOf = [&](std::uint32_t motion) {
        for (std::size_t i = 0; i < places.size(); ++i)
            if (places[i]->state != ::manager::kAdditionMotionFree &&
                static_cast<std::uint32_t>(places[i]->curAnimation) == motion)
                return static_cast<int>(i);
        return -1;
    };
    for (std::size_t i = 0; i < c.added.size(); ++i) {
        net::ColossusState::Added& here = s.addedHere[i];
        if (here == c.added[i])
            continue;
        const std::uint32_t old = recordOf(kMotionTypes, here.motion), next = recordOf(kMotionTypes, c.added[i].motion);
        here = c.added[i];
        if (old != 0 && old != next)
            if (const int at = placeOf(old); at >= 0)
                places[static_cast<std::size_t>(at)]->state = ::manager::kAdditionMotionEnded;
        if (next == 0)
            continue;
        int at = placeOf(next);
        for (std::size_t k = 0; at < 0 && k < places.size(); ++k)
            if (places[k]->state == ::manager::kAdditionMotionFree)
                at = static_cast<int>(k);
        if (at < 0)
            continue;
        aom_netStartAddedMotion(static_cast<std::int32_t>(s.obj), at, static_cast<std::int32_t>(next),
                                gcGlobal()->gameDelta);
    }
}

// ---- The owner ----

inline void capture(State& s, net::ColossusState& c) {
    const ::manager::CharacterClass* const cc = ccOf(s.obj);
    c.boss = s.boss;
    std::memcpy(c.pos, ps2ptr<float>(cc->layout.posPtr.addr), sizeof c.pos);
    std::memcpy(c.quat, ps2ptr<float>(cc->layout.quatPtr.addr), sizeof c.quat);
    const std::uint32_t motion = cc->animation.curAnimation.addr;
    if (motion != s.lastMotion) {
        s.lastMotion = motion;
        s.blendFrames = cc->motInterpFrames * cc->animation.invMotionStretchRatio;
    }
    c.motion = keyOf(kMotionTypes, motion);
    c.frame = cc->animation.animationFrame;
    c.speed = cc->animation.motionSpeed;
    c.blendFrames = s.blendFrames;
    c.controlMode = keyOf(kControlTypes, cc->controlMode);
    // orientLapsedTime starts again at each entry, also into the mode the brain is in.
    const std::uint32_t mode = s.ctrl->nowMode.addr;
    if (mode != s.lastMode || s.ctrl->orientLapsedTime < s.lastOrientTime)
        ++s.modeCount;
    s.lastMode = mode;
    s.lastOrientTime = s.ctrl->orientLapsedTime;
    c.mode = keyOf(kModeTypes, mode);
    c.modeCount = s.modeCount;
    c.flags = s.ctrl->modeMotionStarted != 0 ? net::kColossusModeStarted : 0;
    for (int p = 0; p < coop::kMaxPlayers; ++p) {
        const std::uint32_t player = p == 0 ? coop::groupFirst(coop::kPlayerGroup) : coop::playerObject(p);
        if (player != 0 && player == s.ctrl->playerObj.addr)
            c.target = static_cast<std::uint8_t>(p == 0 ? net::onlineLocalSlot() : np::netSlotOf(p));
    }
    for (std::int32_t i = 0; i < workOf(s)->partCount && i < static_cast<std::int32_t>(net::kMaxParts); ++i)
        c.partDamage.push_back(rowsOf(s)[i].damage);
    if (broken(s))
        c.flags |= net::kColossusBroken;
    captureAdded(s, c);
    c.arena = arenaOf(s);
}

// Strikes from the other machines, one at a time: the letter goes to the colossus as the striking player's puppet would
// send it, and its damage is the one that player's own game worked out (aom_netColossusStrike).
inline void replayStrikes(State& s) {
    if (s.replay.ticks >= 0) {
        if (++s.replay.ticks <= kStrikeTicks)
            return;
        takeDamage(s, s.replay.part, s.replay.damage);
        s.replay = {};
    }
    // A letter is worked out with the charge of whoever sent the last one, so another player's waits until that of this
    // machine's player is done.
    if (const std::uint32_t own = coop::colossus().ownHits; own != s.ownHits) {
        s.ownHits = own;
        s.ownTicks = kLetterTicks;
    }
    if (s.ownTicks > 0) {
        --s.ownTicks;
        return;
    }
    net::HitMsg hit;
    if (!net::onlineNextStrike(hit) || hit.boss != s.boss || workOf(s)->life <= 0.0f)
        return;
    const int slot = np::coopSlotOf(hit.attacker);
    const std::uint32_t attacker =
        slot > 0 && coop::playerObject(slot) != 0 ? coop::playerObject(slot) : coop::groupFirst(coop::kPlayerGroup);
    if (attacker == 0)
        return;
    if (hit.killing != 0)
        workOf(s)->absoluteDeath = 1;
    if (hit.part != net::kNoPart)
        s.replay = {0, hit.part, hit.damage};
    ::manager::GeometryPointer* const gp =
        hit.point.state != 0
            ? pointOn(hit.point, s.obj)
            : ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(cell::manager::InitialGeometryPointer));
    ::manager::SendCharaAttackMsg(hit.attackParam, static_cast<std::int32_t>(attacker),
                                  static_cast<std::int32_t>(s.obj), gp, static_cast<std::int8_t>(hit.weapon));
    SDL_Log("[net-boss] player %d's strike: part %d damage %.2f weapon %d", hit.attacker + 1, hit.part, hit.damage,
            static_cast<std::int8_t>(hit.weapon));
}

// ---- The mirror ----

inline bool drawn(net::ColossusState& c) {
    const State& s = state();
    return net::onlineRemoteColossus(s.owner, c) && c.boss == s.boss;
}

inline void takeOwnersDamage(State& s) {
    net::ColossusState c;
    BossWork* const w = workOf(s);
    if (!(w->life > 0.0f) || !net::onlineNewestColossus(s.owner, c) || c.boss != s.boss ||
        c.partDamage.size() != static_cast<std::size_t>(std::min<std::int32_t>(w->partCount, net::kMaxParts)))
        return;
    bool changed = false;
    for (std::size_t i = 0; i < c.partDamage.size(); ++i) {
        changed = changed || rowsOf(s)[i].damage != c.partDamage[i];
        rowsOf(s)[i].damage = c.partDamage[i];
    }
    if (changed)
        settleLife(s);
}

// The letter this tick's control step took, sent on with the damage SCRExecBossPreProcess worked out for it.
inline void sendStrike(State& s) {
    const ::manager::DamageClass& d = ccOf(s.obj)->damage;
    if (d.damageType == ::manager::kDamageTypeLetter) {
        net::HitMsg hit;
        hit.attacker = net::onlineLocalSlot();
        hit.boss = s.boss;
        hit.part = s.struckPart >= 0 ? static_cast<std::uint8_t>(s.struckPart) : net::kNoPart;
        hit.damage = s.struckDamage;
        hit.weapon = static_cast<std::uint8_t>(static_cast<std::int8_t>(d.weaponType));
        hit.killing = workOf(s)->absoluteDeath != 0 ? 1 : 0;
        hit.attackParam = d.attackParam;
        surfaceOf(d.hitGeometryPointer, s.obj, hit.point);
        net::onlineSendStrike(s.owner, hit);
        SDL_Log("[net-boss] strike sent: part %d damage %.2f weapon %d", s.struckPart, s.struckDamage, d.weaponType);
        workOf(s)->absoluteDeath = 0;
    }
    s.struckPart = -1;
    s.struckDamage = 0.0f;
}

// How far the remote player in co-op slot `slot` is from its place on this machine's body; -1 when it is not on it.
inline float offBody(const State& s, int slot) {
    net::PlayerState st;
    Node n;
    const ::manager::CharacterClass* const cc = ccOf(coop::playerObject(slot));
    if (cc == nullptr || !net::onlineRemoteState(np::netSlotOf(slot), st) || (st.flags & net::kPlayerOnColossus) == 0 ||
        !nodeOf(s.obj, st.bodyNode, n))
        return -1.0f;
    float d2 = 0.0f;
    for (int c = 0; c < 3; ++c) {
        float d = ps2ptr<float>(cc->layout.posPtr.addr)[c] - n.pos[c];
        for (int a = 0; a < 3; ++a)
            d -= st.bodyPos[a] * n.axis[a][c];
        d2 += d * d;
    }
    return std::sqrt(d2);
}

inline void logStrike(const State& s, int part, float damage) {
    if (!np::state().measure)
        return;
    net::SurfacePoint p;
    surfaceOf(ccOf(s.obj)->damage.hitGeometryPointer, s.obj, p);
    const std::uint32_t* const w = p.words;
    SDL_Log("[net-boss] strike here: part %d damage %.2f at %u:%x:%x:%x:%x:%x:%x:%x:%x:%x:%x:%x", part, damage, p.state,
            w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10]);
}

#if AOM_DEBUG_TOOLS
// AOM_NET_STRIKE=<tick>:<words>[,...]: at that tick of the colossus's life here this machine's player strikes it at a
// surface point, given as the words a "[net-boss] strike here" line names it by. AOM_NET_KILL=<tick>: a strike that
// ends each part, sent to the owner as any other.
inline void debugStrike(State& s) {
    static const char* const env = std::getenv("AOM_NET_STRIKE");
    static const char* const kill = std::getenv("AOM_NET_KILL");
    static long tick = 0;
    ++tick;
    if (kill != nullptr && std::atol(kill) == tick)
        for (int i = 0; i < workOf(s)->partCount; ++i) {
            const float all = ps2ptr<BossPartsDamage>(workOf(s)->partDefs.addr)[i].maxLife;
            if (!mirrored(s.obj)) {
                takeDamage(s, i, all);
                continue;
            }
            net::HitMsg hit;
            hit.attacker = net::onlineLocalSlot();
            hit.boss = s.boss;
            hit.part = static_cast<std::uint8_t>(i);
            hit.damage = all;
            net::onlineSendStrike(s.owner, hit);
        }
    if (env == nullptr)
        return;
    for (const char* p = env; p != nullptr && *p; p = std::strchr(p, ','), p = p ? p + 1 : nullptr) {
        net::SurfacePoint pt;
        long at = 0;
        unsigned state = 0;
        unsigned* const w = pt.words;
        if (std::sscanf(p, "%ld:%u:%x:%x:%x:%x:%x:%x:%x:%x:%x:%x:%x", &at, &state, &w[0], &w[1], &w[2], &w[3], &w[4],
                        &w[5], &w[6], &w[7], &w[8], &w[9], &w[10]) != 13 ||
            at != tick)
            continue;
        pt.state = static_cast<std::uint8_t>(state);
        gPlayerAttackPowerAccum = 100.0f;
        ::manager::SendCharaAttackMsg(1.0f, static_cast<std::int32_t>(coop::groupFirst(coop::kPlayerGroup)),
                                      static_cast<std::int32_t>(s.obj), pointOn(pt, s.obj),
                                      ::manager::kDamageWeaponSword);
    }
}
#endif

// The measurement line (aom_netFrame's own go with it).
inline void measure(State& s, std::uint32_t now) {
    if (!np::state().measure || np::elapsed(now, s.lastLogMs) < 200)
        return;
    s.lastLogMs = now;
    const ::manager::CharacterClass* const cc = ccOf(s.obj);
    const float* const p = ps2ptr<float>(cc->layout.posPtr.addr);
    const net::RecordKey motion = keyOf(kMotionTypes, cc->animation.curAnimation.addr);
    const net::RecordKey mode = keyOf(kModeTypes, s.ctrl->nowMode.addr);
    SDL_Log("[net-boss] wall=%llu boss=%d owner=%d pos=%.3f,%.3f,%.3f motion=%08x:%u frame=%.1f mode=%08x:%u life=%.2f "
            "of %.2f parts=%d attached=%d offbody=%.3f",
            static_cast<unsigned long long>(np::wallMs()), s.boss, s.owner, p[0], p[1], p[2], motion.sheet, motion.row,
            cc->animation.animationFrame, mode.sheet, mode.row, workOf(s)->life, workOf(s)->maxLife,
            workOf(s)->partCount, s.bodyNode, offBody(s, 1));
}

// An owner that was not heard of for a while finds that slot `other` has taken over: the harder hit of the two counts on
// each part, so that nothing done meanwhile is undone.
inline void takeOver(State& s, int other) {
    net::ColossusState c;
    if (!net::onlineNewestColossus(other, c) || c.boss != s.boss || !(workOf(s)->life > 0.0f))
        return;
    bool more = false;
    for (std::size_t i = 0; i < c.partDamage.size() && i < static_cast<std::size_t>(workOf(s)->partCount); ++i)
        if (float& mine = rowsOf(s)[i].damage; c.partDamage[i] > mine) {
            mine = c.partDamage[i];
            more = true;
        }
    if (more)
        settleLife(s);
}

// Who controls the colossus in play here, from what every player's snapshot says.
inline void settleOwner(State& s, std::uint32_t now) {
    const int me = net::onlineLocalSlot();
    int claims = -1, lowerInPlay = -1;
    for (int slot = net::kMaxPlayers - 1; slot >= 0; --slot) {
        net::PlayerState st;
        if (slot == me || !net::onlineSlotPresent(slot) || !net::onlineNewestState(slot, st) || st.colossus != s.boss ||
            net::onlineSilence(slot) > kSilentMs)
            continue;
        if ((st.flags & net::kPlayerOwnsColossus) != 0) {
            claims = slot;
            if (s.owner == me && slot > me)
                takeOver(s, slot);
        } else if (slot < me)
            lowerInPlay = slot;
    }
    int owner = s.owner;
    if (owner == me && me < net::kMaxPlayers) {
        if (claims >= 0 && claims < me)
            owner = claims;
    } else if (claims >= 0) {
        owner = claims;
        s.unclaimedSince = 0;
    } else {
        if (s.unclaimedSince == 0)
            s.unclaimedSince = now | 1u;
        if (lowerInPlay < 0 || np::elapsed(now, s.unclaimedSince) > kClaimWaitMs)
            owner = me;
    }
    if (owner == s.owner)
        return;
    SDL_Log("[net-boss] colossus %d: player %d controls it%s", s.boss + 1, owner + 1, owner == me ? " (here)" : "");
    s.owner = owner;
    s.unclaimedSince = 0;
    s.appliedModeCount = -1;
    s.replay = {};
}

}  // namespace net_colossus

// Another player's game controls the story's colossus, and will tell where its weak points are.
// Name invented: not in the binary
inline bool aom_netPointsComing() {
    if (!net_puppet::on())
        return false;
    for (int slot = 0; slot < net::kMaxPlayers; ++slot) {
        net::PlayerState st;
        if (slot != net::onlineLocalSlot() && net::onlineSlotPresent(slot) && net::onlineNewestState(slot, st) &&
            st.colossus == _gameWorkChk(8) && (st.flags & net::kPlayerOwnsColossus) != 0)
            return true;
    }
    return false;
}

namespace net_colossus {

// The extra sigils of Co-op Hard are the colossus's triangles near a point as it stands when its fight starts here, and it
// stands otherwise for a player who walks in than for one taken there: everyone uses the owner's. Moved points are drawn by lot,
// by the owner too.
inline void shareSigils(State& s) {
    net::SigilsMsg m;
    while (net::onlineNextSigils(m))
        if (m.slot != net::onlineLocalSlot())
            coopSigilsTake(m.boss, m.triangles);
    const bool mine = s.obj != 0 && s.owner == net::onlineLocalSlot();
    const std::vector<std::vector<std::uint32_t>> here =
        mine ? coopSigilsPlaced(s.obj) : std::vector<std::vector<std::uint32_t>>{};
    for (int slot = 0; slot < net::kMaxPlayers; ++slot) {
        net::PlayerState st;
        const bool with = mine && slot != net::onlineLocalSlot() && net::onlineSlotPresent(slot) &&
                          net::onlineNewestState(slot, st) && st.colossus == s.boss;
        const bool any = std::any_of(here.begin(), here.end(), [](const auto& one) { return !one.empty(); });
        if (with && any && s.toldSigils[slot] != here) {
            net::onlineSendSigils({net::onlineLocalSlot(), s.boss, here}, static_cast<std::uint8_t>(slot));
            SDL_Log("[net-boss] sigils' places sent to player %d", slot + 1);
            s.toldSigils[slot] = here;
        }
        if (!with)
            s.toldSigils[slot].clear();
    }
}

// Its owner tells the others of a colossus's death, once. Before find: the death scene can take it out of play in the
// tick it dies.
inline void tellDeath(State& s) {
    if (s.obj == 0 || s.owner != net::onlineLocalSlot() || s.toldDead == s.obj ||
        coop::groupFirst(coop::kBossGroup) != s.obj || workOf(s)->life > 0.0f)
        return;
    s.toldDead = s.obj;
    net::onlineSendKill(s.boss);
}

// A colossus died on its owner's machine. Here its mirror dies with it, and its death scene and reward are the game's
// own. A player who is not at the fight gets what st_boss_dead ends with, without the scene: the reward, the colossus
// marked dead, and the return to the shrine. Nothing for a story that is at another colossus, or for the last one,
// whose death is the ending.
inline void hearKills(State& s) {
    static int waiting = -1;
    static std::uint32_t since = 0;
    if (std::uint8_t boss = 0; waiting < 0 && net::onlineNextKill(boss)) {
        waiting = boss;
        since = SDL_GetTicks();
    }
    if (waiting < 0)
        return;
    if (_gameWorkChk(8) != waiting) {
        waiting = -1;
        return;
    }
    // It died here too, and st_boss_dead gives the reward.
    if (const std::uint32_t obj = coop::groupFirst(coop::kBossGroup); obj != 0)
        if (const std::intptr_t work = SCRGetBossWork(ps2ptr<const char>(obj));
            work != 0 && !(reinterpret_cast<const BossWork*>(work)->life > 0.0f)) {
            waiting = -1;
            return;
        }
    // A scene, a menu or a game over here: the news waits for its end.
    if ((::__gameMode() & 1) != 0 || gcGlobal()->pauseGame != 0 || ::gameflowState() != 0)
        return;
    if (s.obj != 0 && s.boss == waiting) {
        if (justUp(s))
            return;
        for (std::int32_t i = 0; i < workOf(s)->partCount && workOf(s)->life > 0.0f; ++i)
            takeDamage(s, i, ps2ptr<BossPartsDamage>(workOf(s)->partDefs.addr)[i].maxLife);
        waiting = -1;
        return;
    }
    if (aom_netRush()) {  // net_rush.h takes a player who was not there to the next one
        waiting = -1;
        return;
    }
    if (gstatTimeAttackMode != 0 || coop::groupFirst(coop::kPlayerGroup) == 0 ||
        (coop::groupFirst(coop::kBossGroup) != 0 && !s.away) || !aom_netShrineCalls(waiting, since))
        return;
    SDL_Log("[net-boss] colossus %d fell elsewhere", waiting + 1);
    waiting = -1;
    const std::uint32_t row = static_cast<std::uint32_t>(bossStatGetActiveBoss());
    BossStatus* const status = ps2ptr<BossStatus>(row);
    bossStatSetDeadBoss(static_cast<std::int32_t>(row));
    const std::int32_t next = bossStatSrhSheetAliveBoss();
    if (next == 0)
        return;
    coopForEachPlayer([status](int) {
        addPlayerMaxHp(status->playerMaxHpBonus);
        addPlayerMaxGrip(status->playerMaxGripBonus);
    });
    ::manager::scriptIntrSignal(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_JUMP_HOKORA")));
    bossStatSetActiveBoss(next);
}

}  // namespace net_colossus

// aom_netFrame, once a tick before this machine's player goes out: `own` learns the colossus in play here, and the owner
// sends its colossus and takes the others' strikes.
// Name invented: not in the binary
inline void aom_netColossusFrame(net::PlayerState& own, bool have, std::uint32_t now) {
    namespace nc = net_colossus;
    if (have)
        nc::captureGround(own);
    nc::State& s = nc::state();
    const std::uint32_t before = s.obj;
    nc::tellDeath(s);
    const bool inPlay = nc::find(s);
    if (!inPlay || s.obj != before)
        s.upSince = now;
    nc::hearKills(s);
    nc::shareSigils(s);
    if (!inPlay || !(nc::workOf(s)->life > 0.0f) || net::onlineLocalSlot() >= net::kMaxPlayers) {
        s.owner = -1;
        s.unclaimedSince = 0;
        net::onlineSetColossus(nullptr);
        return;
    }
    if (s.obj != before) {
        s.owner = -1;
        s.added.clear();
        s.addedHere.clear();
        s.brokenFor = 0;
        s.felled = 0;
    }
    nc::settleOwner(s, now);
    nc::measure(s, now);
#if AOM_DEBUG_TOOLS
    nc::debugStrike(s);
#endif
    own.colossus = s.boss;
    if (have)
        nc::captureOnBody(s, own);
    if (s.owner != net::onlineLocalSlot()) {
        net::onlineSetColossus(nullptr);
        return;
    }
    own.flags |= net::kPlayerOwnsColossus;
    // The last player to hit it is its target only while that player is still at the fight.
    if (const int hitter = nc::coop::lastColossusHitter(); hitter > 0) {
        net::PlayerState st;
        if (!net::onlineNewestState(net_puppet::netSlotOf(hitter), st) || st.colossus != s.boss)
            nc::coop::colossus().lastHitter = -1;
    }
    net::ColossusState c;
    nc::capture(s, c);
    net::onlineSetColossus(&c);
    nc::replayStrikes(s);
}

// aom_netPuppetPose: a remote player on the colossus in play here, placed on this machine's body as it stands on its
// own, and linked to the triangle it holds, which is how the brain knows it is there (ColCont2_Update).
// Name invented: not in the binary
inline bool aom_netPuppetOnColossus(std::uint32_t obj, const net::PlayerState& st) {
    namespace nc = net_colossus;
    const nc::State& s = nc::state();
    nc::Node n;
    if ((st.flags & net::kPlayerOnColossus) == 0 || s.obj == 0 || st.colossus != s.boss || nc::ccOf(s.obj) == nullptr ||
        !nc::nodeOf(s.obj, st.bodyNode, n))
        return false;
    float rel[3][3], turn[3][3], pos[3], quat[4];
    nc::axesOf(st.bodyQuat, rel);
    for (int c = 0; c < 3; ++c) {
        pos[c] = n.pos[c];
        for (int a = 0; a < 3; ++a) {
            pos[c] += st.bodyPos[a] * n.axis[a][c];
            turn[a][c] = rel[a][0] * n.axis[0][c] + rel[a][1] * n.axis[1][c] + rel[a][2] * n.axis[2][c];
        }
    }
    nc::quatOf(turn, quat);
    net_puppet::placePuppet(obj, nc::ccOf(obj), pos, quat);
    if (st.attached.state != 0)
        ::manager::ForceParentLayoutObj(static_cast<std::int32_t>(obj), nc::pointOn(st.attached, s.obj));
    return true;
}

// ColCont2_Update of a puppet that is not on a colossus here: its ground is the one its own machine sees.
// Name invented: not in the binary
inline bool aom_netPuppetGround(ColCont2* work, std::uint32_t obj) {
    namespace coop = ::kernel::platform::coop;
    int slot = 0;
    for (int p = 1; p < coop::kMaxPlayers; ++p)
        if (coop::isRemote(p) && obj == coop::playerObject(p))
            slot = p;
    net::PlayerState st;
    if (slot == 0 || net_puppet::state().onBody[slot] == obj ||
        !net::onlineRemoteState(net_puppet::netSlotOf(slot), st))
        return false;
    work->colStatus = st.ground;
    const std::uint32_t on = net_colossus::groundObjectOf(st.groundObject);
    if (on != work->parentObj || (on != 0 && work->linkActive == 0)) {
        if (work->linkActive != 0)
            ::manager::DeleteTwoWayLink(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(work->twoWayLink)));
        work->linkActive = 0;
        work->parentObj = on;
        if (on != 0) {
            ::manager::LayoutClass* const l = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(on));
            ::manager::AddTwoWayLinkNext(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&l->vColLinks)),
                                         static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(work->twoWayLink)));
            work->linkActive = 1;
        }
    }
    work->colStatusTime = (work->colStatus & 1u) != 0 ? work->colStatusTime + gcGlobal()->gameDelta : 0.0f;
    return true;
}

// coopColossusTarget: the player in co-op slot `slot` is at the fight, not in a menu, a scene or away from it.
// Name invented: not in the binary
inline bool aom_netAtFight(int slot) {
    net::PlayerState st;
    return !net_puppet::on() || !::kernel::platform::coop::isRemote(slot) ||
           (net::onlineNewestState(net_puppet::netSlotOf(slot), st) && st.colossus == net_colossus::state().boss);
}

// coopColossusTarget, as the brain begins its step after that player: a motion it has started since the last step counts
// as started now. A puppet's motion is set from outside, which its own control step does not see.
// Name invented: not in the binary
inline void aom_netTargetMoves(int slot) {
    if (!net_puppet::on() || !::kernel::platform::coop::isRemote(slot))
        return;
    if (::manager::CharacterClass* const cc = net_puppet::ccOf(::kernel::platform::coop::playerObject(slot));
        cc != nullptr)
        cc->motionShifted = net_puppet::state().started[slot] ? 1 : 0;
    net_puppet::state().started[slot] = false;
}

// updateScriptDataSystem, before the brain looks for its next mode. True for a mirror: the mode is the owner's, entered
// when the owner entered it, and the brain's own search is skipped.
// Name invented: not in the binary
inline bool aom_netColossusBrain(std::uint32_t obj, SCRDataCtrlWork* ctrl, bool* reenter) {
    namespace nc = net_colossus;
    if (!nc::mirrored(obj))
        return false;
    nc::State& s = nc::state();
    nc::sendStrike(s);
    nc::takeOwnersDamage(s);
    net::ColossusState c;
    const std::uint32_t mode = nc::drawn(c) ? nc::recordOf(nc::kModeTypes, c.mode) : 0u;
    if (mode != 0) {
        ctrl->nextMode.addr = mode;
        *reenter = s.appliedModeCount >= 0 && s.appliedModeCount != c.modeCount;
        s.appliedModeCount = c.modeCount;
        ctrl->modeMotionStarted = (c.flags & net::kColossusModeStarted) != 0 ? 1 : 0;
    }
    if (nc::drawn(c)) {
        nc::followAdded(s, c);
        nc::followArena(s, c);
        s.brokenFor = (c.flags & net::kColossusBroken) != 0 && !nc::broken(s) ? s.brokenFor + 1 : 0;
        if (s.brokenFor == nc::kBrokenTicks)
            nc::breakIt(s);
    }
    return true;
}

// coopColossusTarget: the player a mirror is after, which is the owner's choice, and this machine's own player for a
// colossus that is not shared; 0 for one this machine controls, or with online off.
// Name invented: not in the binary
inline std::uint32_t aom_netColossusTarget(std::uint32_t obj) {
    namespace nc = net_colossus;
    if (!net_puppet::on())
        return 0;
    if (obj != nc::state().obj)
        return nc::coop::groupFirst(nc::coop::kPlayerGroup);
    net::ColossusState c;
    if (!nc::mirrored(obj) || !nc::drawn(c))
        return 0;
    const int slot = net_puppet::coopSlotOf(c.target);
    return slot > 0 ? nc::coop::playerObject(slot) : slot == 0 ? nc::coop::groupFirst(nc::coop::kPlayerGroup) : 0u;
}

// SCRFuncTortoiseGeyserDamagedMain.
// Name invented: not in the binary
inline void aom_netGeysers(std::uint32_t gameObject) {
    net_colossus::geysers() = gameObject;
}

// SCRFuncMinoBCanossaWallBreak: another player's game controls this colossus.
// Name invented: not in the binary
inline bool aom_netColossusMirrored(std::uint32_t obj) {
    return net_colossus::mirrored(obj);
}

// SCRCerberusArmorBroken.
// Name invented: not in the binary
inline void aom_netCenobiaBroken(std::int32_t obj) {
    if (const auto* const work = static_cast<const CerberusWork*>(
            GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)))))
        net_colossus::cenobia() = work->armorLws[0];
}

// updateAttackPowerDecay, with a strike's damage worked out. On a mirror (true) nothing is taken off here: the strike
// goes to the owner. On the owner a replayed strike does the damage the striking player's game worked out.
// Name invented: not in the binary
inline bool aom_netColossusStrike(std::uint32_t obj, std::uint32_t part, float* hit) {
    namespace nc = net_colossus;
    nc::State& s = nc::state();
    if (obj == 0 || obj != s.obj)
        return false;
    const int index = static_cast<int>((part - nc::workOf(s)->partDefs.addr) / sizeof(BossPartsDamage));
    if (nc::mirrored(obj)) {
        nc::logStrike(s, index, *hit);
        s.struckPart = index;
        s.struckDamage = *hit;
        return true;
    }
    if (s.replay.ticks >= 0 && s.replay.part == index && nc::coop::lastColossusHitter() != 0) {
        *hit = s.replay.damage;
        s.replay = {};
    }
    nc::logStrike(s, index, *hit);
    return false;
}

// st_controltarget, before a mirror's own control step: the body follows the owner's.
// Name invented: not in the binary
inline void aom_netColossusPlace(std::uint32_t obj) {
    namespace nc = net_colossus;
    net::ColossusState c;
    if (!nc::mirrored(obj) || !nc::drawn(c))
        return;
    ::manager::CharacterClass* const cc = nc::ccOf(obj);
    const float* const pos = nc::ps2ptr<float>(cc->layout.posPtr.addr);
    const float* const quat = nc::ps2ptr<float>(cc->layout.quatPtr.addr);
    float d2 = 0.0f, dot = 0.0f;
    for (int i = 0; i < 3; ++i)
        d2 += (c.pos[i] - pos[i]) * (c.pos[i] - pos[i]);
    for (int i = 0; i < 4; ++i)
        dot += c.quat[i] * quat[i];
    const float k = d2 > nc::kSnapDistance * nc::kSnapDistance ? 1.0f : nc::kFollow;
    float toPos[3], toQuat[4], len = 0.0f;
    for (int i = 0; i < 3; ++i)
        toPos[i] = pos[i] + (c.pos[i] - pos[i]) * k;
    for (int i = 0; i < 4; ++i) {
        toQuat[i] = quat[i] + ((dot < 0.0f ? -c.quat[i] : c.quat[i]) - quat[i]) * k;
        len += toQuat[i] * toQuat[i];
    }
    len = std::sqrt(len);
    for (float& q : toQuat)
        q = len > 0.0f ? q / len : q;
    net_puppet::placePuppet(obj, cc, toPos, toQuat);
}

// setupAnimationSlot, with this tick's frame worked out into `snapshot`. True for a mirror: the frame is the owner's,
// and the only motion change is to the owner's motion, blended in as the owner blended it.
// Name invented: not in the binary
bool aom_netColossusShift(std::uint32_t obj, ::manager::AnimationClass* snapshot,
                          ::manager::MotionChangeState* change) {
    namespace nc = net_colossus;
    net::ColossusState c;
    if (!nc::mirrored(obj) || !nc::drawn(c))
        return false;
    ::manager::CharacterClass* const cc = nc::ccOf(obj);
    change->requestedMotion = 0;
    change->shiftFound = 0;
    const std::uint32_t motion = nc::recordOf(nc::kMotionTypes, c.motion);
    if (motion == 0)
        return true;
    const std::uint32_t control = nc::recordOf(nc::kControlTypes, c.controlMode);
    if (motion == snapshot->curAnimation.addr) {
        snapshot->animationFrame = c.frame;
        snapshot->motionSpeed = c.speed;
        if (control != 0)
            cc->controlMode = control;
        return true;
    }
    change->shiftFound = 1;
    change->shiftTime = 0.0f;
    change->shiftFrame = snapshot->animationFrame;
    change->nextMotion = motion;
    change->shiftKind = control != 0 ? 1u : 0u;
    change->controlMode = control;
    std::memcpy(&change->interpFrames, &c.blendFrames, 4);
    change->shiftCallback = 0;
    change->shiftCallbackArg = 0;
    change->shiftByFrame = 0;
    return true;
}

}  // namespace gamecore
