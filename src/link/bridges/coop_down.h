// Co-op down / revive / bleed-out (PC upgrade, setting coop; no PS2 equivalent). The game decides a
// player's death in processCharacterActionDamage: HP <= 0 latches the character work's dead flag and
// calls gameflowGameOver (st_gameflow state 1: the game-over BGM, the menu, the checkpoint restart), and
// every frame of HP <= 0 sets SCRPlayerLifeEmpty, which takes the player into ControlMode_PLAYER_DEATH.
// With two players in play the call is taken as a down; the game over comes when every player in play is
// down or a bleed-out runs out.
#pragma once
#include "../../gamecore/boot/gc_global_var_struct.h"
#include "../../gamecore/ui/achievements_backend.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <SDL.h>
#include "../../debug/harness/pad_script.h"
#include "../../gamecore/boss/coop_colossus_target_backend.h"
#include "../../gamecore/player/coop_player_backend.h"
#include "../../manager/input/pad_manager_channel_struct.h"
#include "../../gamecore/ui/pause_save_ui_backend.h"
#include "../../kernel/platform/coop_down_backend.h"
#include "../../kernel/platform/coop_view_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../gamecore/script/character_work_struct.h"
#include "../../gamecore/script/scr_mode_status_struct.h"

namespace gamecore {

inline float getPlayerHp();
inline float getPlayerMaxHp();
inline void setPlayerHp(float hp);
inline void gameflowGameOver();
inline bool aom_netHoldsGrab(int coopSlot);  // link/bridges/net_puppet.h
inline int aom_netInkOf(int coopSlot);       // link/bridges/net_puppet.h

inline bool aom_netRush();             // link/bridges/net_rush.h
inline bool aom_netRushOthersStand();  // same
inline bool aom_netRushComesBack();    // same
inline bool aom_netRushWon();          // same

namespace coopDown {

namespace coop = ::kernel::platform::coop;

// The grab button: the player control button table's seventh slot (gcGlobalVar+0x32C, the button
// nico_player1 holds the avoid timer on), padManagerData bit 3 (R1) in the default table.
inline constexpr std::uint32_t kGrabSlot = 6;

inline std::uint32_t grabBit() {
    return *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(
               cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, playerControlButtonContext) +
               4u * kGrabSlot)) &
           31u;
}

// The grab button is held on `player`'s pad: word 0 of its padManagerData block. A remote player has no pad here:
// its machine says so.
inline bool grabHeld(int player) {
    if (coop::isRemote(player))
        return aom_netHoldsGrab(player);
    if (player < 0 || player >= coop::kLocalPlayers || !coop::isLocal(player))
        return false;
    const std::uint32_t held =
        ::kernel::ps2mem::ps2ptr<const ::manager::PadManagerChannel>(cell::manager::padManagerData)[player].state.held;
    return (held & (1u << grabBit())) != 0;
}

inline float distance(std::uint32_t a, std::uint32_t b) {
    float pa[3], pb[3];
    if (!coopObjPos(a, pa) || !coopObjPos(b, pb))
        return -1.0f;
    const float dx = pa[0] - pb[0], dy = pa[1] - pb[1], dz = pa[2] - pb[2];
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

inline bool inPlay() {
    if (!::kernel::platform::coopOn())
        return false;
    for (int p = 1; p < coop::kMaxPlayers; ++p)
        if (coop::playerObject(p) != 0)
            return true;
    return false;
}

// Another player than `p` with an object in play, the first in slot order; with none, the other of the first two
// slots.
inline int firstOther(int p) {
    for (int k = 0; k < coop::kMaxPlayers; ++k)
        if (k != p && coop::downPlayerObject(k) != 0)
            return k;
    return p == 0 ? 1 : 0;
}

// The other player in play nearest `obj` that is down (`down`) or up (`!down`); firstOther(p) when there is none.
inline int nearestOther(int p, std::uint32_t obj, bool down) {
    int best = -1;
    float bestDist = 0.0f;
    for (int k = 0; k < coop::kMaxPlayers; ++k) {
        if (k == p || coop::downPlayerObject(k) == 0 || coop::isDown(k) != down)
            continue;
        const float d = distance(obj, coop::downPlayerObject(k));
        if (best < 0 || (d >= 0.0f && (bestDist < 0.0f || d < bestDist))) {
            best = k;
            bestDist = d;
        }
    }
    return best >= 0 ? best : firstOther(p);
}

// Who revives the downed player `p`: a standing player in reach who holds the grab button, else the nearest standing one.
inline int reviverOf(int p, std::uint32_t obj) {
    for (int k = 0; k < coop::kMaxPlayers; ++k) {
        const std::uint32_t other = coop::downPlayerObject(k);
        if (k == p || other == 0 || coop::isDown(k) || !grabHeld(k))
            continue;
        if (const float d = distance(obj, other); d >= 0.0f && d <= coop::kReviveRadius)
            return k;
    }
    return nearestOther(p, obj, false);
}

// partnerNear[k]: some downed player has k beside it (DownState::nearBy).
inline void refreshPartnerNear() {
    coop::Down& all = coop::down();
    for (int k = 0; k < coop::kMaxPlayers; ++k) {
        all.partnerNear[k] = false;
        for (int p = 0; p < coop::kMaxPlayers; ++p)
            all.partnerNear[k] = all.partnerNear[k] || all.p[p].nearBy == k;
    }
}

inline bool allDown() {
    for (int p = 0; p < coop::kMaxPlayers; ++p)
        if (coop::downPlayerObject(p) != 0 && !coop::isDown(p))
            return false;
    return true;
}

inline std::int32_t gameflowState() {
    return ::gameflowState();
}

// The game is being played: no pause (gcGlobalVar+0x1AC) and no demo (__gameMode bit 0), so a cutscene or a
// menu stops the bleed-out.
inline bool played() {
    const std::int32_t paused = gcGlobal()->pauseGame;
    const std::int32_t gameMode = ::__gameMode();
    return paused == 0 && (gameMode & 1) == 0;
}

inline std::uint32_t controlMode(std::uint32_t obj) {
    const ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
    return cc != nullptr ? cc->controlMode : 0u;
}

// A packed data reference (the tag word at `at`) resolved to its element, the walk every mode-table reader
// in MANAGER applies.
inline std::uint32_t resolveRef(std::uint32_t addr) {
    using ::kernel::ps2mem::isMapped;
    if (addr < 0x10000u || !isMapped(addr, 4))
        return 0;
    const std::uint32_t tag = *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(addr));
    const std::uint32_t back = tag & ::kernel::ps2mem::kBackRefOffsetMask;
    if (back == 0 || !isMapped(addr - back, 4))
        return 0;
    const std::uint32_t c = *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(addr - back));
    if (c < 0x10000u || c == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) || !isMapped(c + 8u, 12))
        return 0;
    const std::uint32_t type = *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(c + 8u));
    if (!isMapped(type + 12u, 4))
        return 0;
    return *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(c + 16u)) +
           ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
               *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(type + 12u));
}

inline std::uint32_t rowCount(std::uint32_t mode) {
    using ::kernel::ps2mem::isMapped;
    if (mode < 0x10000u || !isMapped(mode, 4))
        return 0;
    const std::uint32_t tag = *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(mode));
    const std::uint32_t back = tag & ::kernel::ps2mem::kBackRefOffsetMask;
    if (back == 0 || !isMapped(mode - back, 4))
        return 0;
    const std::uint32_t c = *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(mode - back));
    if (c < 0x10000u || c == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) || !isMapped(c + 12u, 4))
        return 0;
    return *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(c + 12u));
}

inline std::uint32_t controlModeOf(const char* name) {
    const std::uint32_t e = ::kernel::xff_import::resolveImport(name);
    return e != 0 ? ::kernel::xff_import::rd32(e) : 0u;
}

// A control mode's row (collisionSubtaskDispatch, RETAIL MANAGER 0x4024F628): +0 its condition list,
// +4 a script status, +8 an anime-table node (or a MotOriKind), +12 the mode the motion change takes the
// character to.
struct ModeRow {
    std::uint32_t conds = 0, status = 0, node = 0, next = 0;
};

inline ModeRow modeRow(std::uint32_t mode, std::uint32_t i) {
    const std::uint32_t r = resolveRef(mode) + i * 16u;
    return {resolveRef(r), resolveRef(r + 4u), resolveRef(r + 8u), resolveRef(r + 12u)};
}

// The motion record's resource name (record +0x50).
inline const char* motionNameOf(std::uint32_t mot) {
    using ::kernel::ps2mem::isMapped;
    if (mot < 0x10000u)
        return "";
    const std::uint32_t res = resolveRef(mot + 0x50u);
    if (res == 0 || !isMapped(res, 4))
        return "";
    const std::uint32_t name = *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(res));
    return isMapped(name, 1) ? reinterpret_cast<const char*>(static_cast<std::uintptr_t>(name)) : "";
}

// The player's motion records lie in one array of 0xDC-byte records (cc+0x1C0 steps by 0xDC between
// neighbouring motions; ForceAcceptMotion reads +0x50 the animation, +0x60 the orientation record, and the
// transition runs the five callbacks at +0x94). The record whose animation name holds `part` and which runs
// no callback, searched outwards from the class's default motion (cc +0x2A8).
inline constexpr std::uint32_t kMotionStride = 0xDCu;

inline bool quietMotion(std::uint32_t rec) {
    for (std::uint32_t k = 0; k < 5; ++k)
        if (*reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(rec + 0x94u + 4u * k)) != 0)
            return false;
    return true;
}

// The altar's pray_start record runs the time attack (time_attack_search) on a callback; a record running
// the time attack or the save is never taken.
inline bool shrineAction(std::uint32_t rec) {
    namespace fn = ::kernel::name_registry::fn::gamecore;
    for (std::uint32_t k = 0; k < 5; ++k) {
        const std::int32_t f = ::kernel::name_registry::functionOf(
            *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(rec + 0x94u + 4u * k)));
        if (f == fn::time_attack_search || f == fn::time_attack_begin || f == fn::mc_save_scr_begin)
            return true;
    }
    return false;
}

// `quiet`: no callback at all; else none of the shrine's actions.
inline std::uint32_t findMotion(const ::manager::CharacterClass* cc, const char* part, bool quiet = true) {
    const std::uint32_t base = static_cast<const std::uint32_t>(cc->defaultMotion);
    if (base < 0x10000u)
        return 0;
    for (std::int32_t k = 0; k < 1024; ++k)
        for (const std::int32_t sign : {1, -1}) {
            const std::uint32_t rec = base + static_cast<std::uint32_t>(sign * k) * kMotionStride;
            if (!::kernel::ps2mem::isMapped(rec, kMotionStride))
                continue;
            if (std::strstr(motionNameOf(rec), part) != nullptr && (quiet ? quietMotion(rec) : !shrineAction(rec)))
                return rec;
        }
    return 0;
}

// The revived player gets up through the game's own knock-down recovery: ControlMode_PLAYER_FAINT, the
// mode a colossus's blow leaves Wander lying in. Its row 1 holds player_A_faint_loop while SCRPlayerFaintLoop
// is raised (updatePlayerStruggle raises it while the struggle time plus presses is under edit work
// +0x48); when it stops, the loop runs out into player_A_faint_end and DEFAULT. ControlMode_PLAYER_DEATH has
// no way out (its row 0 requests its own node every frame), so the character is put on the faint_loop
// record and FAINT at once, the pair initLayoutCharObj applies, with the struggle time at the limit so
// the get-up starts at once.
inline bool getUp(std::uint32_t obj, std::uint32_t workRaw) {
    ::gamecore::PlayerWork* const work = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(workRaw);
    ::manager::CharacterClass* const ccObj = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
    std::uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    if (cc == nullptr)
        return false;
    const std::uint32_t mot = findMotion(ccObj, "_faint_loop.");
    const std::uint32_t faint = controlModeOf("ControlMode_PLAYER_FAINT");
    if (mot == 0 || faint == 0) {
        SDL_Log("[coop-down] no faint_loop motion: default motion and mode");
        ::manager::ForceAcceptMotion(0.0f, cc, ccObj->defaultMotion);
        ::manager::forceAcceptMotionControlChange(ccObj, ccObj->defaultControlMode);
        return false;
    }
    ::manager::ForceAcceptMotion(0.0f, cc, static_cast<std::int32_t>(mot));
    ::manager::forceAcceptMotionControlChange(ccObj, static_cast<std::int32_t>(faint));
    ::gamecore::PlayerEditWorkInitData* pd = work->editWorkInitData.get();
    work->struggleAccum = pd->playerFaintTime;
    SDL_Log("[coop-down] get-up: motion 0x%08x '%s', mode FAINT 0x%08x", static_cast<unsigned>(mot), motionNameOf(mot),
            static_cast<unsigned>(faint));
    return true;
}

// The reviver prays beside the downed partner: the game's own pray at a shrine (ControlMode_PLAYER_PRAY:
// player_A_pray_start, pray_loop until SCRPlayerPrayEnd, pray_end back to DEFAULT), started from the
// table's own row into PRAY when the grab button goes down within reach, and ended the way the save
// screen ends it (memory_card_save_script: CharaCtrlSetOutsideScriptCtrlStatus SCRPlayerPrayEnd) when the
// button is released, the reviver leaves reach or the partner is up.
struct Reviver {
    std::uint32_t obj = 0;
    bool praying = false;
    bool ending = false;
};

inline Reviver& reviver(int player) {
    static Reviver r[coop::kMaxPlayers];
    return r[player];
}

inline bool modeIs(const std::uint8_t* ccRaw, const char* name) {
    const ::manager::CharacterClass* const cc = reinterpret_cast<const ::manager::CharacterClass*>(ccRaw);
    const std::uint32_t m = controlModeOf(name);
    return m != 0 && cc->controlMode == m;
}

inline bool motionIs(const ::manager::CharacterClass* cc, const char* part) {
    return std::strstr(motionNameOf(cc->animation.curAnimation.addr), part) != nullptr;
}

inline void endPray(std::uint32_t obj, Reviver& r, const char* why) {
    if (!r.praying)
        return;
    r.praying = false;
    r.ending = true;
    SDL_Log("[coop-down] reviver's pray ends (%s)", why);
}

// In player `p`'s own context, each frame: the pray beside its downed partner.
#if AOM_DEBUG_TOOLS
inline void dumpMotions(std::uint32_t obj);
#endif
inline void columnLower(int p, const char* why);

inline void reviverTick(int p, std::uint32_t obj) {
    Reviver& r = reviver(p);
    if (r.obj != obj) {
        r = {};
        r.obj = obj;
    }
    const int q = nearestOther(p, obj, true);  // the downed partner this player revives
    ::manager::CharacterClass* const ccObj = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
    std::uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    if (cc == nullptr)
        return;
    if (r.ending) {
        if (modeIs(cc, "ControlMode_PLAYER_PRAY"))
            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                ::kernel::ps2mem::ps2ptr<std::uint8_t>(obj),
                static_cast<int>(::kernel::xff_import::importedRecordField(
                    "ScriptCtrlDef_SCRPlayerPrayEnd", offsetof(::gamecore::ScriptCtrlDef, statusBit))));
        else
            r.ending = false;
    }
    if (!inPlay() || coop::isDown(p) || !coop::isDown(q) || gameflowState() != 0 || !played()) {
        endPray(obj, r,
                !coop::isDown(q)       ? "partner up"
                : !inPlay()            ? "partner left"
                : coop::isDown(p)      ? "reviver down"
                : gameflowState() != 0 ? "game over"
                                       : "game not played (pause or demo)");
        return;
    }
    const float dist = distance(obj, coop::downPlayerObject(q));
    const bool near = dist >= 0.0f && dist <= coop::kReviveRadius;
    const bool held = grabHeld(p);
    if (r.praying && (!near || !held)) {
        endPray(obj, r, near ? "button released" : "out of reach");
        return;
    }
    if (!r.praying && !r.ending && near && held &&
        (modeIs(cc, "ControlMode_PLAYER_DEFAULT") || modeIs(cc, "ControlMode_PLAYER_RUN"))) {
        // DEFAULT's own rows into PRAY (grab button, kind 0x65, beside a shrine's check object or on the
        // altar) need a shrine; the altar's pray_start record runs time_attack_search. The pray here takes
        // the shrine's pray_start record and runs its callbacks as a transition into it would.
#if AOM_DEBUG_TOOLS
        dumpMotions(obj);
#endif
        const std::uint32_t mot = findMotion(ccObj, "_pray_start.", false);
        const std::uint32_t pray = controlModeOf("ControlMode_PLAYER_PRAY");
        if (mot != 0 && pray != 0) {
            // The shrine's save event takes a pray beside a check object as a pray at that shrine and opens
            // the save menu (measured with the marker in place); the marker goes out while the partner prays.
            columnLower(q, "partner prays");
            ::manager::ForceAcceptMotion(0.0f, cc, static_cast<std::int32_t>(mot));
            ::manager::forceAcceptMotionControlChange(ccObj, static_cast<std::int32_t>(pray));
            // The record's own callbacks, as a transition into it runs them (startMotionTransition):
            // the sword sheathed (SCRPlayerNonCombatMode), the pause held off until pray_end.
            for (std::uint32_t k = 0; k < 5; ++k)
                if (const std::uint32_t f =
                        *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(mot + 0x94u + 4u * k)))
                    aomcc_motion_execCallback(f, obj, 0);
            r.praying = true;
            SDL_Log("[coop-down] player %d prays beside player %d: motion 0x%08x '%s', mode PRAY 0x%08x", p + 1, q + 1,
                    static_cast<unsigned>(mot), motionNameOf(mot), static_cast<unsigned>(pray));
        }
    }
    if (r.praying && motionIs(ccObj, "_pray_start.")) {
        // Facing the partner: the motion direction request the mode table's TURN rows make.
        float a[3], b[3];
        if (coopObjPos(obj, a) && coopObjPos(coop::downPlayerObject(q), b)) {
            alignas(16) float dir[4] = {b[0] - a[0], 0.0f, b[2] - a[2], 0.0f};
            const float len = std::sqrt(dir[0] * dir[0] + dir[2] * dir[2]);
            if (len > 1e-3f) {
                dir[0] /= len;
                dir[2] /= len;
                ::manager::RequestCharacterClassMotionDirection(
                    static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(cc)), dir);
            }
        }
    }
}

// The downed body's marker: the save shrine's own check object (CHECK_NML, the _ScriptLwsorientObjDef a
// SAVE_xx GameObject places at every shrine: its light column and aura), created by loadObj at the body
// from the resident definition and unloaded when the down ends.
struct Column {
    std::uint32_t handle = 0;
    std::uint32_t container = 0;  // the definition it was made from
    bool missing = false;         // logged once: no definition resident
};

inline Column& column(int player) {
    static Column c[coop::kMaxPlayers];
    return c[player];
}

inline std::uint32_t checkContainer() {
    const std::uint32_t c = ::kernel::xff_import::resolveImport("SH_ScriptLwsorientObjDefCHECK_NML");
    return (c == 0 || c == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol)) ? 0u : c;
}

inline void columnRaise(int p, std::uint32_t obj) {
    Column& c = column(p);
    if (c.handle != 0)
        return;
    const std::uint32_t container = checkContainer();
    float pos[3];
    if (container == 0 || !coopObjPos(obj, pos)) {
        if (!c.missing)
            SDL_Log("[coop-down] player %d: no shrine check object resident, no marker", p + 1);
        c.missing = true;
        return;
    }
    // A packed reference to element 0 of the definition (its container one word back), then the init
    // info's position, rotation and scale.
    static const std::uintptr_t block = ::kernel::ps2mem::createPartition(coop::kMaxPlayers * 0x40, 0x10);
    std::uint32_t* const w = reinterpret_cast<std::uint32_t*>(block + static_cast<std::uintptr_t>(p) * 0x40u);
    float* const f = reinterpret_cast<float*>(w);
    const std::uint32_t at = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(w));
    w[0] = container;
    w[1] = 4u;
    f[4] = pos[0], f[5] = pos[1], f[6] = pos[2], f[7] = 1.0f;
    f[8] = 0.0f, f[9] = 0.0f, f[10] = 0.0f, f[11] = 1.0f;
    f[12] = 1.0f, f[13] = 1.0f, f[14] = 1.0f, f[15] = 1.0f;
    std::uint32_t info[16] = {};
    info[1] = at + 16u;
    info[2] = at + 32u;
    info[3] = at + 48u;
    info[7] = 1;
    info[11] = 1;
    c.handle = static_cast<std::uint32_t>(
        ::gamecore::loadObj_linkimpl(at + 4u, info, static_cast<std::uint32_t>(::kernel::rootPtn), 0u, 0u, 4u));
    c.container = container;
    float at3[3] = {0.0f, 0.0f, 0.0f};
    coopObjPos(c.handle, at3);
    SDL_Log("[coop-down] player %d: shrine check object 0x%08x raised at the body (%.2f, %.2f, %.2f), object at "
            "(%.2f, %.2f, %.2f)",
            p + 1, static_cast<unsigned>(c.handle), pos[0], pos[1], pos[2], at3[0], at3[1], at3[2]);
}

inline void columnLower(int p, const char* why) {
    Column& c = column(p);
    if (c.handle == 0)
        return;
    if (checkContainer() == c.container)
        ::gamecore::unloadObj(static_cast<int>(c.handle));
    SDL_Log("[coop-down] player %d: shrine check object 0x%08x removed (%s)", p + 1, static_cast<unsigned>(c.handle),
            why);
    c = {};
}

// Each frame of a down: the marker at the body, but not while `reviver` prays there.
inline void columnKeep(int p, std::uint32_t obj, const Reviver& reviver) {
    // The body can still slide or fall after the collapse: the light follows it.
    if (const Column& col = column(p); col.handle != 0) {
        float a[3], b[3];
        if (coopObjPos(obj, a) && coopObjPos(col.handle, b) &&
            (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]) > 1.0f)
            columnLower(p, "body moved");
    }
    if (!reviver.praying && !reviver.ending)
        columnRaise(p, obj);
}

inline const char* modeNameOf(std::uint32_t mode) {
    static const char* const kNames[] = {"DEFAULT",
                                         "RUN",
                                         "WEAPON",
                                         "WEAPON_RUN",
                                         "ATTACK",
                                         "ATTACK_FINISH",
                                         "DAMAGE",
                                         "DAMAGE_FLY",
                                         "DAMAGE_FLY_NO_HANG",
                                         "LAND_DAMAGE",
                                         "FAINT",
                                         "TUMBLE_DOWN",
                                         "TUMBLE_FALL",
                                         "DEATH",
                                         "PRAY",
                                         "SLEEP",
                                         "BATTLE_END",
                                         "FALL",
                                         "RUN_FALL",
                                         "ABSOLUTE_FALL",
                                         "DANGER",
                                         "DANGER_FALL",
                                         "JUMP",
                                         "BACK_JUMP",
                                         "CROUCH",
                                         "CROUCH_ATTACK",
                                         "CROUCH_ATTACK2",
                                         "GRIP1",
                                         "GRIP2",
                                         "HANG",
                                         "HANGUP",
                                         "SWIM",
                                         "SWIM_DASH",
                                         "SWIM_MOVE",
                                         "SWIM_DAMAGE",
                                         "SWIM_TIRED",
                                         "SWIM_DIVE",
                                         "SLOPE",
                                         "WIND_LOW",
                                         "WIND_LOW_MOVE",
                                         "HOIST_SWORD",
                                         "BOW",
                                         "BOW_AFTER",
                                         "HARPOON",
                                         "HARPOON_AFTER",
                                         "HORSE_CALL",
                                         "RUN_CALL",
                                         "HORSE_GETOFF",
                                         "JUMP_HORSE",
                                         "RIDING",
                                         "RIDING_START",
                                         "RIDING_DOWN",
                                         "RIDING_DOWN_FALL",
                                         "FLY",
                                         "FLOAT",
                                         "HANG_FLOAT",
                                         "PARACHUTE",
                                         "DUMMY",
                                         "HANG_AFTER_FALL",
                                         "DIVE_LAND",
                                         "DIVE_ATTACK",
                                         "DIVE_ATTACK_AFTER",
                                         "JUMP_ATTACK",
                                         "JUMP_WATER",
                                         "GRIP_JUMP",
                                         "GRIP_JUMP_BEFORE",
                                         "EDGE_JUMP_BEFORE",
                                         "WEAPON_EDGE",
                                         "WEAPON_GRIP1",
                                         "WEAPON_GRIP2"};
    static char buf[64];
    for (const char* n : kNames) {
        std::snprintf(buf, sizeof buf, "ControlMode_PLAYER_%s", n);
        if (mode != 0 && controlModeOf(buf) == mode)
            return n;
    }
    std::snprintf(buf, sizeof buf, "0x%08x", static_cast<unsigned>(mode));
    return buf;
}

#if AOM_DEBUG_TOOLS
inline const char* statusNameOf(std::uint32_t bit) {
    static const char* const kNames[] = {"SCRPlayerLifeEmpty",
                                         "SCRPlayerFaintLoop",
                                         "SCRPlayerForceStand",
                                         "SCRPlayerPickUp",
                                         "SCRPlayerFruitPickUp",
                                         "SCRPlayerItemPickUp",
                                         "SCRPlayerPrayEnd",
                                         "SCRPlayerBreakDown",
                                         "SCRPlayerSleepStart",
                                         "SCRPlayerSleepEnd",
                                         "SCRPlayerWhistle",
                                         "SCRPlayerJump",
                                         "SCRPlayerAvoid",
                                         "SCRPlayerWeaponChangeExec",
                                         "SCRPlayerBreathless",
                                         "SCRPlayerBreathlessEndStop",
                                         "SCRPlayerFinishAttack",
                                         "SCRPlayerHorsePat",
                                         "SCRPlayerForceHorseRide",
                                         "SCRPlayerAnimalLandHit",
                                         "SCRPlayerParachute",
                                         "SCRPlayerDive",
                                         "SCRDeath",
                                         "SCRDebugDeath",
                                         "SCRShock",
                                         "SCRFall",
                                         "SCRLand",
                                         "SCRReFall",
                                         "SCRDeathFall",
                                         "SCRHitByArrow",
                                         "SCRPlayerFallDanger",
                                         "SCRPlayerHellDanger",
                                         "SCRPlayerNoWeaponchange",
                                         "SCRPlayerBossNear",
                                         "SCRPlayerBossExist"};
    static char buf[64];
    for (const char* n : kNames) {
        std::snprintf(buf, sizeof buf, "ScriptCtrlDef_%s", n);
        if (::kernel::xff_import::resolveImport(buf) != 0 &&
            ::kernel::xff_import::importedRecordField(buf, offsetof(::gamecore::ScriptCtrlDef, statusBit)) == bit)
            return n;
    }
    std::snprintf(buf, sizeof buf, "bit%u", static_cast<unsigned>(bit));
    return buf;
}

// AOM_COOP_MOTION_DUMP=1: the player's motion records around the default one whose animation names a
// down, faint, pray or get-up, with their callbacks, once.
inline void dumpMotions(std::uint32_t obj) {
    static const bool on = std::getenv("AOM_COOP_MOTION_DUMP") != nullptr;
    static bool done = false;
    const ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
    if (!on || done || cc == nullptr)
        return;
    done = true;
    const std::uint32_t base = static_cast<const std::uint32_t>(cc->defaultMotion);
    for (std::int32_t k = -1024; k < 1024; ++k) {
        const std::uint32_t rec = base + static_cast<std::uint32_t>(k) * kMotionStride;
        if (!::kernel::ps2mem::isMapped(rec, kMotionStride))
            continue;
        const char* n = motionNameOf(rec);
        std::string cbs;
        for (std::uint32_t j = 0; j < 5; ++j) {
            const std::uint32_t fn =
                *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(rec + 0x94u + 4u * j));
            if (fn == 0)
                continue;
            const std::int32_t f = ::kernel::name_registry::functionOf(fn);
            char hex[16];
            std::snprintf(hex, sizeof hex, "0x%08x", static_cast<unsigned>(fn));
            cbs += " " +
                   (f >= 0 ? ::kernel::name_registry::functionLabel(static_cast<std::uint32_t>(f)) : std::string(hex));
        }
        const bool named = std::strstr(n, "pray") != nullptr || std::strstr(n, "faint") != nullptr ||
                           std::strstr(n, "death") != nullptr || std::strstr(n, "fly_end") != nullptr ||
                           std::strstr(n, "pickup") != nullptr;
        const bool shrine = cbs.find("save") != std::string::npos || cbs.find("time_attack") != std::string::npos ||
                            cbs.find("ray") != std::string::npos;
        if (!named && !shrine)
            continue;
        SDL_Log("[coop-motrec] %+d 0x%08x '%s' callbacks:%s", static_cast<int>(k), static_cast<unsigned>(rec), n,
                cbs.empty() ? " none" : cbs.c_str());
    }
}

// AOM_COOP_MODE_DUMP=1: the player mode table's rows that lead into or out of the down, faint, damage and
// pray modes, once.
inline void dumpModes() {
    static const bool on = std::getenv("AOM_COOP_MODE_DUMP") != nullptr;
    static bool done = false;
    if (!on || done)
        return;
    done = true;
    static const char* const kModes[] = {"DEFAULT",     "DAMAGE", "DAMAGE_FLY", "DAMAGE_FLY_NO_HANG",
                                         "LAND_DAMAGE", "FAINT",  "DEATH",      "PRAY",
                                         "TUMBLE_DOWN", "SLEEP",  "RUN",        "ATTACK"};
    static const char* const kWatch[] = {"FAINT",      "DEATH",       "PRAY",  "DAMAGE",
                                         "DAMAGE_FLY", "LAND_DAMAGE", "SLEEP", "TUMBLE_DOWN"};
    using ::kernel::ps2mem::isMapped;
    for (const char* m : kModes) {
        char name[64];
        std::snprintf(name, sizeof name, "ControlMode_PLAYER_%s", m);
        const std::uint32_t mode = controlModeOf(name);
        const std::uint32_t n = rowCount(mode);
        SDL_Log("[coop-mode] mode %s = 0x%08x, %u rows", m, static_cast<unsigned>(mode), static_cast<unsigned>(n));
        for (std::uint32_t i = 0; i < n && i < 512; ++i) {
            const ModeRow row = modeRow(mode, i);
            const char* nextName = modeNameOf(row.next);
            bool watch = false;
            for (const char* w : kWatch)
                watch = watch || std::strcmp(nextName, w) == 0 || std::strcmp(m, w) == 0;
            const char* mot = motionNameOf(row.node);
            if (!watch && std::strstr(mot, "pray") == nullptr && std::strstr(mot, "faint") == nullptr)
                continue;
            std::string conds;
            for (std::uint32_t c = row.conds, k = 0; c != 0 && isMapped(c, 48) && k < 12; c += 48u, ++k) {
                const std::uint32_t kind = *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(c));
                if (kind == 1)
                    break;
                char b[96];
                const std::uint32_t aux = resolveRef(c + 0x14u);
                const float lo = *reinterpret_cast<const float*>(static_cast<std::uintptr_t>(c + 4u));
                const float hi = *reinterpret_cast<const float*>(static_cast<std::uintptr_t>(c + 12u));
                const std::uint32_t inv =
                    *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(c + 0x28u));
                if ((kind == 0x38 || kind == 0x39) && aux != 0)
                    std::snprintf(
                        b, sizeof b, " %s0x%x(%s)", inv ? "!" : "", static_cast<unsigned>(kind),
                        statusNameOf(*reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(aux + 4u))));
                else
                    std::snprintf(b, sizeof b, " %s0x%x[%.2f,%.2f]", inv ? "!" : "", static_cast<unsigned>(kind), lo,
                                  hi);
                conds += b;
            }
            const std::uint32_t bit =
                row.status != 0 ? *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(row.status + 4u))
                                : 0u;
            SDL_Log("[coop-mode]   %s row %u: conds{%s } status=%s motion=0x%08x '%s' -> %s", m,
                    static_cast<unsigned>(i), conds.c_str(), row.status != 0 ? statusNameOf(bit) : "-",
                    static_cast<unsigned>(row.node), mot, nextName);
        }
    }
}

// AOM_COOP_MOTION_LOG=1: each player's control mode and motion, a line on every change.
inline void motionLog(int p, std::uint32_t obj) {
    static const bool on = std::getenv("AOM_COOP_MOTION_LOG") != nullptr;
    if (!on)
        return;
    static std::uint32_t last[coop::kMaxPlayers][2] = {};
    const ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
    if (cc == nullptr)
        return;
    const std::uint32_t mode = cc->controlMode;
    const std::uint32_t mot = cc->animation.curAnimation.addr;
    if (last[p][0] == mode && last[p][1] == mot)
        return;
    last[p][0] = mode;
    last[p][1] = mot;
    SDL_Log("[coop-motion] tick %u player %d mode %s motion 0x%08x '%s' frame %.2f", ::aom::dbg::padScriptTick(), p + 1,
            modeNameOf(mode), static_cast<unsigned>(mot), motionNameOf(mot), cc->animation.animationFrame);
}

// AOM_COOP_DOWN_AT=<tick>:<player>[,...]: from pad tick <tick> on, the player's HP is set to 0 once, in its
// own context (the scripted test of a down).
inline void debugPoke(int player) {
    static const char* const env = std::getenv("AOM_COOP_DOWN_AT");
    static bool done[8] = {};
    if (env == nullptr)
        return;
    int i = 0;
    for (const char* p = env; *p != '\0' && i < 8; ++i) {
        char* end = nullptr;
        const std::uint32_t tick = std::strtoul(p, &end, 10);
        if (end == p || *end != ':')
            return;
        const std::int32_t who = std::strtol(end + 1, &end, 10);
        if (!done[i] && who - 1 == player && ::aom::dbg::padScriptTick() >= tick) {
            done[i] = true;
            SDL_Log("[coop-down] tick %u: player %d HP %.1f -> 0 (AOM_COOP_DOWN_AT)", ::aom::dbg::padScriptTick(),
                    player + 1, getPlayerHp());
            ::gamecore::achievements::taint("AOM_COOP_DOWN_AT");
            setPlayerHp(0.0f);
        }
        p = (*end == ',') ? end + 1 : end;
    }
}
#endif

}  // namespace coopDown

// processCharacterActionDamage, each frame before its death test, in the context of the player `obj`
// is: a downed player's bleed-out and the partner's revive.
inline void aom_coopDownTick(std::uint32_t obj, std::uint32_t work) {
    ::gamecore::PlayerWork* const workObj = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(work);
    namespace cd = coopDown;
    namespace coop = ::kernel::platform::coop;
    if (!::kernel::platform::coopOn())
        return;
    const int p = coop::downPlayerOf(obj);
    if (p < 0)
        return;
#if AOM_DEBUG_TOOLS
    if (cd::inPlay())
        cd::debugPoke(p);
    cd::dumpModes();

    cd::motionLog(p, obj);
#endif
    // The owner keeps a player's down and revive: a remote player's comes from its machine.
    if (!coop::isLocal(p))
        return;
    cd::reviverTick(p, obj);
    coop::Down& all = coop::down();
    coop::DownState& d = all.p[p];
    const int q = cd::reviverOf(p, obj);
    d.nearBy = -1;
    cd::refreshPartnerNear();
    if (!d.down)
        return;
    if (d.obj != obj || getPlayerHp() > 0.0f) {
        SDL_Log("[coop-down] player %d is up again (%s)", p + 1, d.obj != obj ? "a new object" : "HP restored");
        cd::columnLower(p, "up again");
        d = {};
        cd::refreshPartnerNear();
        return;
    }
    if (cd::gameflowState() != 0 || !cd::played() || aom_netRushWon())
        return;
    if (aom_netRush() && !d.expired && !aom_netRushOthersStand()) {
        d.expired = true;
        SDL_Log("[coop-down] nobody is left standing in the run: game over");
        gameflowGameOver();
        return;
    }
    if (cd::inPlay())
        cd::columnKeep(p, obj, cd::reviver(q));
    if (!cd::inPlay()) {
        if (!d.expired) {
            d.expired = true;
            SDL_Log("[coop-down] player %d is down with no partner in play: game over", p + 1);
            cd::columnLower(p, "game over");
            gameflowGameOver();
        }
        return;
    }
    const float dt = gcGlobal()->gameDelta;
    const float dist = cd::distance(obj, coop::downPlayerObject(q));
    const bool near = !coop::isDown(q) && dist >= 0.0f && dist <= coop::kReviveRadius;
    d.nearBy = near ? q : -1;
    cd::refreshPartnerNear();
    if (near && cd::grabHeld(q)) {
        if (d.hold == 0.0f)
            SDL_Log("[coop-down] player %d holds grab beside player %d (distance %.2f)", q + 1, p + 1, dist);
        d.hold += dt;
    } else {
        if (d.hold > 0.0f)
            SDL_Log("[coop-down] player %d's revive interrupted after %.2f s", p + 1, d.hold);
        d.hold = 0.0f;
    }
    if (d.hold >= coop::kReviveHoldSeconds) {
        setPlayerHp(getPlayerMaxHp() * coop::kReviveHpFraction);
        workObj->deathLatched = 0;
        cd::columnLower(p, "revived");
        cd::getUp(obj, work);
        SDL_Log("[coop-down] player %d revived by player %d: HP %.1f of %.1f, control mode 0x%08x", p + 1, q + 1,
                getPlayerHp(), getPlayerMaxHp(), static_cast<unsigned>(cd::controlMode(obj)));
        ::gamecore::achievements::unlock(::gamecore::achievements::kNotYet);
        d = {};
        cd::refreshPartnerNear();
        return;
    }
    if (::kernel::platform::coopBleedoutSeconds() > 0 && !d.expired) {
        d.bleed -= dt;
        if (d.bleed <= 0.0f) {
            d.bleed = 0.0f;
            d.expired = true;
            if (aom_netRushComesBack()) {
                cd::columnLower(p, "back to the fight");
                return;
            }
            SDL_Log("[coop-down] player %d bled out: game over", p + 1);
            ::gamecore::achievements::unlock(::gamecore::achievements::kCaesar);
            for (int k = 0; k < coop::kMaxPlayers; ++k)
                cd::columnLower(k, "game over");
            gameflowGameOver();
        }
    }
}

// processCharacterActionDamage, where the binary calls gameflowGameOver: true when the death is taken as
// a down (two players in play and the partner still up); false lets the game over run.
inline bool aom_coopPlayerDown(std::uint32_t obj) {
    namespace cd = coopDown;
    namespace coop = ::kernel::platform::coop;
    if (!cd::inPlay())
        return aom_netRushComesBack();
    const int p = coop::downPlayerOf(obj);
    if (p < 0)
        return false;
    // CHOICE: a remote player's death is its machine's down or game over; here it never ends the game (true).
    if (!coop::isLocal(p))
        return true;
    coop::DownState& d = coop::down().p[p];
    d = {};
    d.down = true;
    d.obj = obj;
    d.bleed = static_cast<float>(::kernel::platform::coopBleedoutSeconds());
    SDL_Log("[coop-down] player %d down (obj 0x%08x, bleed-out %d s)", p + 1, static_cast<unsigned>(obj),
            ::kernel::platform::coopBleedoutSeconds());
    if (aom_netRush() ? !aom_netRushOthersStand() : cd::allDown()) {
        SDL_Log("[coop-down] every player is down: game over");
        for (int k = 0; k < coop::kMaxPlayers; ++k)
            cd::columnLower(k, "game over");
        return false;
    }
    cd::columnRaise(p, obj);
    return true;
}

// Online, aom_netFrame: a remote player's down as its machine tells it, so that the hint, the marker, the colossus's
// choice of target and this machine's player's pray work as for a player of this machine. Its machine counts the hold
// and gets it up.
// Name invented: not in the binary
inline void aom_coopRemoteDown(int p, bool down, float bleed, float hold) {
    namespace cd = coopDown;
    namespace coop = ::kernel::platform::coop;
    coop::DownState& d = coop::down().p[p];
    const std::uint32_t obj = coop::playerObject(p);
    if (!down || obj == 0) {
        if (!d.down)
            return;
        SDL_Log("[coop-down] remote player %d is up again", aom_netInkOf(p) + 1);
        cd::columnLower(p, "up again");
        d = {};
        cd::refreshPartnerNear();
        return;
    }
    if (!d.down)
        SDL_Log("[coop-down] remote player %d is down", aom_netInkOf(p) + 1);
    d.down = true;
    d.obj = obj;
    d.bleed = bleed;
    d.hold = hold;
    const float dist = cd::distance(coop::downPlayerObject(0), obj);
    d.nearBy = !coop::isDown(0) && dist >= 0.0f && dist <= coop::kReviveRadius ? 0 : -1;
    cd::refreshPartnerNear();
    if (cd::gameflowState() == 0 && cd::played())
        cd::columnKeep(p, obj, cd::reviver(0));
}

inline void aom_achievementsPopupFrame();  // gamecore/ui/achievements_ui_backend.h
inline void aom_playerMarkersHud();        // link/bridges/player_markers.h
inline std::string aom_netWorldNote(std::string& under);  // link/bridges/net_world.h
inline void aom_netPauseDraw();                           // link/bridges/net_pause.h

// playerlifebar_script, in the view player's context: the downed player's countdown in its own half, and
// the partner's revive hint in the other.
inline void aom_coopDownHud() {
    const ::kernel::GsVramBackend::HudExemptScope hudExempt;
    namespace cd = coopDown;
    namespace coop = ::kernel::platform::coop;
    namespace mui = ::manager::menuui;
    aom_achievementsPopupFrame();
    aom_playerMarkersHud();
    if (!cd::inPlay() || cd::gameflowState() != 0 || (coop::view().picture && !coop::view().split))
        return;
    const int vp = coop::activePlayer();
    int q = -1;  // the downed partner the hint names: the one vp is beside, else the first downed one
    for (int k = 0; k < coop::kMaxPlayers && q < 0; ++k)
        if (k != vp && coop::isDown(k) && coop::down().p[k].nearBy == vp)
            q = k;
    for (int k = 0; k < coop::kMaxPlayers && q < 0; ++k)
        if (k != vp && coop::isDown(k))
            q = k;
    if (q < 0)
        q = cd::firstOther(vp);
    auto fill = [](std::string s, const char* key, const std::string& v) {
        const std::string k = std::string("{") + key + "}";
        const std::size_t at = s.find(k);
        if (at != std::string::npos)
            s.replace(at, k.size(), v);
        return s;
    };
    aom_netPauseDraw();
    std::string line1, line2;
    std::uint32_t ink1 = 0xFFFFFFu;
    if (coop::isDown(vp)) {
        const coop::DownState& d = coop::down().p[vp];
        ink1 = 0xFF9096u;
        if (::kernel::platform::coopBleedoutSeconds() > 0)
            line1 =
                fill(pauseSaveText::text("coop_down_timer"), "n", std::to_string(static_cast<int>(std::ceil(d.bleed))));
        else
            line1 = pauseSaveText::text("coop_down");
        if (d.hold > 0.0f)
            line2 = pauseSaveText::text("coop_down_reviving");
    } else if (coop::isDown(q)) {
        if (coop::down().partnerNear[vp]) {
            static const char* const kTokens[8] = {"{L2}",       "{R2}",     "{L1}",    "{R1}",
                                                   "{TRIANGLE}", "{CIRCLE}", "{CROSS}", "{SQUARE}"};
            const std::uint32_t bit = cd::grabBit();
            line1 = fill(pauseSaveText::text("coop_revive_hint"), "button", bit < 8 ? kTokens[bit] : "{R1}");
            if (coop::down().p[q].hold > 0.0f)
                line2 = pauseSaveText::text("coop_down_reviving");
        } else {
            line1 = fill(pauseSaveText::text("coop_partner_down"), "n", std::to_string(aom_netInkOf(q) + 1));
        }
    }
    if (line1.empty())
        line1 = aom_netWorldNote(line2);
    if (line1.empty())
        return;
    const mui::DrawCtx ctx;
    const float big = ::manager::textRoleLine(::manager::TextRole::Display);
    const float small = ::manager::textRoleLine(::manager::TextRole::Title);
    {
        // A dark band behind the text keeps it readable over the sky.
        const float w = std::max(mui::textWidth(line1, big), line2.empty() ? 0.0f : mui::textWidth(line2, small));
        mui::drawFill(-w * 0.5f - 12.0f, -130.0f, w * 0.5f + 12.0f, line2.empty() ? -94.0f : -70.0f, 0x000000u, 0.45f,
                      ctx);
    }
    mui::drawText(line1, 0.0f, -112.0f, big, ink1, mui::Align::Centre, 1.0f, ctx);
    if (!line2.empty())
        mui::drawText(line2, 0.0f, -84.0f, small, 0xFFFFFFu, mui::Align::Centre, 1.0f, ctx);
}

// stagemanager_unloadstagecore, before a stage's last reference goes: the check object points into the
// definition of whichever shrine area it was made from, so it goes before any stage does and is made again
// on the downed player's next frame from a definition still resident.
inline void aom_coopDownBeforeStageUnload() {
    for (int k = 0; k < ::kernel::platform::coop::kMaxPlayers; ++k)
        coopDown::columnLower(k, "stage unload");
}

}  // namespace gamecore
