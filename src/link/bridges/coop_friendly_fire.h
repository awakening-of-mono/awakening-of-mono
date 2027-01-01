// Co-op friendly fire (PC upgrade, settings coop and coop_friendly_fire; no PS2 equivalent, user 2026-11-04):
// a player's sword and arrows hurt the other player. The game's attack rays judge character bodies out and a
// player's damage callback ignores a weapon's direct letter (kind 3), so the hit is found here against the
// partner's body and taken in the partner's own damage callback: HP, then the game's knock-down (FAINT, the
// mode a colossus's blow leaves Wander in).
#pragma once
#include "../../gamecore/boot/gc_global_var_struct.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include "../../gamecore/boss/coop_colossus_target_backend.h"
#include "../../gamecore/player/coop_player_backend.h"
#include "../../kernel/platform/coop_down_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../gamecore/script/character_work_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"
#include "coop_pillion.h"

namespace gamecore {

inline float getPlayerHp();
inline float getPlayerMaxHp();
inline void setPlayerHp(float hp);
inline float gStatGetPlayerAccessoriesDamgeRaitoToPlayer();
inline int getSelectWeapon();

namespace coop_ff_detail {

namespace coop = ::kernel::platform::coop;

// The partner's body: a vertical capsule on its root. CHOICE: Wander's height at the default scale.
inline constexpr float kRadius = 0.45f, kLow = 0.1f, kHigh = 1.7f;
// The share of the target's max HP a hit takes. CHOICE: no damage sheet exists for a player's weapon.
inline constexpr float kSwordShare = 0.10f, kArrowShare = 0.05f;

struct Pending {
    int kind = 0;  // 0 none, 1 sword, 2 arrow
    int from = 0;  // the attacking player
};
inline Pending& pending(int player) {
    static Pending s[coop::kMaxPlayers];
    return s[player];
}

inline std::uint32_t playerObj(int p) {
    if (p != 0)
        return coop::playerObject(p);
    std::int32_t first = 0;
    return ::kernel::isysGroupCollect(
               static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)), &first, 1) > 0
               ? static_cast<std::uint32_t>(first)
               : 0u;
}

inline bool inPlay() {
    if (!::kernel::platform::coopOn())
        return false;
    for (int p = 1; p < coop::kMaxPlayers; ++p)
        if (coop::playerObject(p) != 0)
            return true;
    return false;
}

// A hit target besides `self`: another player in play.
inline bool isTarget(int self, int other) {
    return other != self && playerObj(other) != 0;
}

// Squared distance between segments [p0,p1] and [q0,q1].
inline float segSegDist2(const float* p0, const float* p1, const float* q0, const float* q1) {
    float d1[3], d2[3], r[3];
    for (int i = 0; i < 3; ++i) {
        d1[i] = p1[i] - p0[i];
        d2[i] = q1[i] - q0[i];
        r[i] = p0[i] - q0[i];
    }
    auto dot = [](const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const float a = dot(d1, d1), e = dot(d2, d2), f = dot(d2, r);
    float s = 0.0f, t = 0.0f;
    if (a <= 1e-8f && e <= 1e-8f) {
    } else if (a <= 1e-8f) {
        t = std::fmin(std::fmax(f / e, 0.0f), 1.0f);
    } else {
        const float c = dot(d1, r);
        if (e <= 1e-8f) {
            s = std::fmin(std::fmax(-c / a, 0.0f), 1.0f);
        } else {
            const float b = dot(d1, d2), den = a * e - b * b;
            s = den > 1e-8f ? std::fmin(std::fmax((b * f - c * e) / den, 0.0f), 1.0f) : 0.0f;
            t = (b * s + f) / e;
            if (t < 0.0f) {
                t = 0.0f;
                s = std::fmin(std::fmax(-c / a, 0.0f), 1.0f);
            } else if (t > 1.0f) {
                t = 1.0f;
                s = std::fmin(std::fmax((b - c) / a, 0.0f), 1.0f);
            }
        }
    }
    float d = 0.0f;
    for (int i = 0; i < 3; ++i) {
        const float k = (p0[i] + d1[i] * s) - (q0[i] + d2[i] * t);
        d += k * k;
    }
    return d;
}

inline float& closest() {
    static float d2 = 1e30f;
    return d2;
}

inline bool hitsBody(std::uint32_t target, const float* a, const float* b) {
    float root[3];
    if (!coopObjPos(target, root))
        return false;
    const float lo[3] = {root[0], root[1] + kLow, root[2]};
    const float hi[3] = {root[0], root[1] + kHigh, root[2]};
    const float d2 = segSegDist2(a, b, lo, hi);
    if (d2 < closest())
        closest() = d2;
    return d2 <= kRadius * kRadius;
}

// AOM_COOP_FF_TRACE=1: each swing's and arrow's closest approach to the partner's body, logged.
inline bool tracing() {
    static const bool on = std::getenv("AOM_COOP_FF_TRACE") != nullptr;
    return on;
}

// A would-be hit: queued for the target's damage callback, or only logged with the setting off.
inline bool land(int from, int to, int kind) {
    const char* const what = kind == 1 ? "sword" : "arrow";
    if (!::kernel::platform::coopFriendlyFire()) {
        static int logged = 0;
        if (logged++ < 8)
            SDL_Log("[coop-ff] player %d's %s passes through player %d (coop_friendly_fire 0)", from + 1, what, to + 1);
        return false;
    }
    if (coop::isDown(to))
        return false;
    // The owner applies damage: a remote player's hit is its machine's to take (online sends it as an event).
    if (!coop::isLocal(to))
        return false;
    pending(to) = {kind, from};
    SDL_Log("[coop-ff] player %d's %s hits player %d", from + 1, what, to + 1);
    return true;
}

}  // namespace coop_ff_detail

// handleCollisionTwoBoneRayWeapon, in the swinger's context every frame: while its strike is armed (work
// +0xE0) or it is in ControlMode_PLAYER_ATTACK (the plain swing, which arms nothing), once per swing, the
// blade's two nodes, last and current, against each other player in slot order. True: the strike landed on one.
inline bool aom_coopFriendlySword(std::uint32_t obj, bool armed) {
    namespace D = coop_ff_detail;
    if (!D::inPlay())
        return false;
    const int self = D::coop::playerOfObject(obj);
    static bool spent[D::coop::kMaxPlayers] = {};
    const bool attacking = coopDown::controlMode(obj) == coopDown::controlModeOf("ControlMode_PLAYER_ATTACK");
    if (!attacking)
        spent[self] = false;
    if (!armed && (!attacking || spent[self]))
        return false;
    bool anyTarget = false;
    for (int other = 0; other < D::coop::kMaxPlayers; ++other)
        anyTarget = anyTarget || (D::isTarget(self, other) && D::playerObj(other) != obj);
    const int weapon = getSelectWeapon();
    if (D::tracing())
        SDL_Log("[coop-ff] trace: player %d's strike armed, weapon %d", self + 1, weapon);
    if (!anyTarget || weapon < 1 || weapon > 3)  // the three swords (WeaponList rows 1..3)
        return false;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
    if (cc == nullptr)
        return false;
    using ::kernel::xff_import::importedRecordField;
    const std::int32_t n1 = static_cast<std::int32_t>(
        importedRecordField("SkelFocusDef_PLAYER_SWORD", offsetof(::manager::SkelFocusDef, focusNode)));
    const std::int32_t n2 = static_cast<std::int32_t>(
        importedRecordField("SkelFocusDef_PLAYER_SWORDTOP", offsetof(::manager::SkelFocusDef, focusNode)));
    alignas(16) float c1[4], c2[4], l1[4], l2[4];
    if (::manager::GetCharacterClassMotionInterpNodePosition(c2, cc, n2) == 0)
        return false;
    ::manager::GetCharacterClassMotionInterpNodePosition(c1, cc, n1);
    ::manager::GetCharacterClassMotionInterpNodeLastPosition(l1, cc, n1);
    ::manager::GetCharacterClassMotionInterpNodeLastPosition(l2, cc, n2);
    for (int other = 0; other < D::coop::kMaxPlayers; ++other) {
        const std::uint32_t target = D::playerObj(other);
        if (!D::isTarget(self, other) || target == obj)
            continue;
        D::closest() = 1e30f;
        const bool hit = D::hitsBody(target, c1, c2) || D::hitsBody(target, l1, c1) || D::hitsBody(target, l2, c2) ||
                         D::hitsBody(target, l1, c2) || D::hitsBody(target, l2, c1);
        if (D::tracing())
            SDL_Log("[coop-ff] trace: player %d armed swing, weapon %d, closest %.2f to player %d's body", self + 1,
                    weapon, std::sqrt(D::closest()), other + 1);
        if (hit && D::land(self, other, 1)) {
            spent[self] = true;
            return true;
        }
    }
    return false;
}

// The arrow loop's flight, after the binary's own test: the arrow's move this frame against the body of the
// players who did not shoot it (in slot order), when nothing nearer was hit. True: the arrow is spent on one.
inline bool aom_coopFriendlyArrow(std::uint32_t arrowObj, const float* from, const float* to,
                                  ::manager::GeometryPointer* geo, bool hit) {
    namespace D = coop_ff_detail;
    if (!D::inPlay())
        return false;
    const int shooter = D::coop::playerOfObject(arrowObj);
    bool anyTarget = false;
    for (int other = 0; other < D::coop::kMaxPlayers; ++other)
        anyTarget = anyTarget || D::isTarget(shooter, other);
    if (!anyTarget)
        return false;
    float end[3] = {to[0], to[1], to[2]};
    if (hit) {
        alignas(16) float at[4];
        ::manager::GetGeometryPointerPosition(at, geo);
        end[0] = at[0];
        end[1] = at[1];
        end[2] = at[2];
    }
    for (int other = 0; other < D::coop::kMaxPlayers; ++other) {
        if (!D::isTarget(shooter, other))
            continue;
        // On one horse the bow sits inside the other rider's body, so every shot past them would hit.
        if (coop_pillion::shareHorse(static_cast<std::int32_t>(D::playerObj(shooter)),
                                     static_cast<std::int32_t>(D::playerObj(other))))
            continue;
        D::closest() = 1e30f;
        const bool body = D::hitsBody(D::playerObj(other), from, end);
        if (D::tracing())
            SDL_Log("[coop-ff] trace: player %d's arrow 0x%08x (%.2f %.2f %.2f) -> (%.2f %.2f %.2f)%s, closest %.2f to "
                    "player %d's body",
                    shooter + 1, arrowObj, from[0], from[1], from[2], end[0], end[1], end[2], hit ? " (stopped)" : "",
                    std::sqrt(D::closest()), other + 1);
        if (body && D::land(shooter, other, 2))
            return true;
    }
    return false;
}

// AOM_COOP_FF_FACE=<tick>:<dist>[:<side>] (debug-tool builds): at that tick of P1's damage callback P2 is put
// <dist> along P1's heading (in front: facing P1; behind: P1's heading) and <side> to P1's right, so a scripted
// swing or shot meets P1.
inline void debugFaceSecond(std::uint32_t obj) {
#if AOM_DEBUG_TOOLS
    namespace D = coop_ff_detail;
    static std::int32_t at = -2, ticks = 0;
    static float dist = 3.0f, side = 0.0f;
    if (at == -2) {
        const char* e = std::getenv("AOM_COOP_FF_FACE");
        at = -1;
        if (e != nullptr && std::sscanf(e, "%d:%f:%f", &at, &dist, &side) < 1)
            at = -1;
    }
    if (at < 0 || D::coop::playerOfObject(obj) != 0 || ++ticks != at)
        return;
    const std::uint32_t p2 = D::coop::playerObject(1);
    const ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
    if (p2 == 0 || lc == nullptr)
        return;
    const float* p = ::kernel::ps2mem::ps2ptr<float>(lc->posPtr.addr);
    const float* q = ::kernel::ps2mem::ps2ptr<float>(lc->quatPtr.addr);
    const float fwd[3] = {2 * (q[0] * q[2] + q[3] * q[1]), 0.0f, 1 - 2 * (q[0] * q[0] + q[1] * q[1])};
    const float right[3] = {1 - 2 * (q[1] * q[1] + q[2] * q[2]), 0.0f, 2 * (q[0] * q[2] - q[3] * q[1])};
    alignas(16) float pos[4] = {p[0] + fwd[0] * dist + right[0] * side, p[1], p[2] + fwd[2] * dist + right[2] * side,
                                1.0f};
    // P1's heading turned half a revolution about Y: (0,1,0,0) * q.
    // In front (dist > 0): P1's heading turned half a revolution. Behind: P1's own heading.
    alignas(16) float quat[4] = {q[2], q[3], -q[0], -q[1]};
    if (dist < 0.0f)
        std::memcpy(quat, q, sizeof quat);
    DebugSetObjectGeometry(p2, quat, pos);
    {
        const ::kernel::platform::coop::Scope scope(1);
        coop_detail::resetSecondCamera();
    }
    SDL_Log("[coop-ff] AOM_COOP_FF_FACE: P2 0x%08x put %.1f along P1's heading at (%.2f %.2f %.2f), facing P1", p2,
            dist, pos[0], pos[1], pos[2]);
#else
    (void)obj;
#endif
}

namespace coop_ff_detail {

// A hit player's root over the frames after the hit: the knock-back the reaction's motion gives it.
struct Trace {
    std::uint32_t obj = 0;
    int frames = -1;
    float start[3] = {}, last[3] = {};
};
inline Trace& trace(int player) {
    static Trace t[coop::kMaxPlayers];
    return t[player];
}

inline void traceTick(int self, std::uint32_t obj) {
    Trace& t = trace(self);
    if (t.frames < 0 || t.obj != obj)
        return;
    float now[3];
    if (!coopObjPos(obj, now)) {
        t.frames = -1;
        return;
    }
    ++t.frames;
    if (t.frames == 2 || t.frames == 8 || t.frames == 20 || t.frames == 45) {
        const float dx = now[0] - t.start[0], dz = now[2] - t.start[2];
        const float vx = now[0] - t.last[0], vy = now[1] - t.last[1], vz = now[2] - t.last[2];
        SDL_Log("[coop-ff] player %d knock-back +%d frames: moved %.2f (dy %.2f) from the hit spot, velocity "
                "(%.3f %.3f %.3f) per frame, mode %s, motion '%s'",
                self + 1, t.frames, std::sqrt(dx * dx + dz * dz), now[1] - t.start[1], vx, vy, vz,
                coopDown::modeNameOf(coopDown::controlMode(obj)),
                coopDown::motionNameOf(::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj))
                                           ->animation.curAnimation.addr));
    }
    std::memcpy(t.last, now, sizeof now);
    if (t.frames >= 45)
        t.frames = -1;
}

}  // namespace coop_ff_detail

// processCharacterActionDamage, in each player's own context before its life test: a pending friendly hit
// takes its share of this player's max HP (times the mask's damage ratio). With life left and the player
// standing in DEFAULT, the game's own reaction to a blow: the turn to face where the blow came from (the
// damage path's turn case 33: the root quaternion, work +0x180 = 1), then the game's medium blow,
// player_A_damage_m_fly1 in ControlMode_PLAYER_DAMAGE_FLY, whose root motion carries the knock-back. An emptied life is left to the binary's test that follows (the co-op down).
inline void aom_coopFriendlyTick(std::uint32_t obj, std::uint32_t workRaw) {
    ::gamecore::PlayerWork* const work = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(workRaw);
    namespace D = coop_ff_detail;
    if (!D::inPlay())
        return;
    debugFaceSecond(obj);
    const int self = D::coop::playerOfObject(obj);
    if (D::playerObj(self) != obj || !D::coop::isLocal(self))
        return;
    D::traceTick(self, obj);
    D::Pending& p = D::pending(self);
    if (p.kind == 0)
        return;
    const D::Pending hitBy = p;
    p = D::Pending{};
    const float before = getPlayerHp();
    const float share = hitBy.kind == 1 ? D::kSwordShare : D::kArrowShare;
    setPlayerHp(before - getPlayerMaxHp() * share * gStatGetPlayerAccessoriesDamgeRaitoToPlayer());
    const float after = getPlayerHp();
    namespace U = coopDown;
    ::manager::CharacterClass* const ccObj = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
    std::uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    std::uint8_t* const lc =
        reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj)));
    const bool standing =
        cc != nullptr && lc != nullptr && U::controlMode(obj) == U::controlModeOf("ControlMode_PLAYER_DEFAULT");
    const char* reaction = after > 0.0f ? "none (not standing)" : "none (life empty)";
    float yaw = 0.0f;
    if (after > 0.0f && standing) {
        float me[3], from[3];
        if (coopObjPos(obj, me) && coopObjPos(D::playerObj(hitBy.from), from)) {
            alignas(16) float dir[4] = {from[0] - me[0], 0.0f, from[2] - me[2], 0.0f};
            if (dir[0] * dir[0] + dir[2] * dir[2] > 1e-6f) {
                alignas(16) float q[4];
                ::kernel::GetYRotQuaternionFromDir(q, dir);
                ::manager::SetLayoutClassRootQuaternion(lc, q);
                work->actionDamageFlag = 1;
                yaw = std::atan2(dir[0], dir[2]) * 57.2957795f;
            }
        }
        // CHOICE: the medium blow for both weapons (player_A_damage_m_fly1: thrown back, then its own loop and
        // end in DAMAGE_FLY), the record and mode set together as initLayoutCharObj sets them.
        const std::uint32_t mot = U::findMotion(ccObj, "_damage_m_fly1.", false);
        const std::uint32_t fly = U::controlModeOf("ControlMode_PLAYER_DAMAGE_FLY");
        if (mot != 0 && fly != 0) {
            ::manager::ForceAcceptMotion(0.0f, cc, static_cast<std::int32_t>(mot));
            ::manager::forceAcceptMotionControlChange(ccObj, static_cast<std::int32_t>(fly));
            reaction = "PLAYER_DAMAGE_FLY, player_A_damage_m_fly1";
        } else {
            reaction = "none (no damage_m_fly1 record or DAMAGE_FLY mode)";
        }
        D::Trace& t = D::trace(self);
        t.obj = obj;
        t.frames = 0;
        coopObjPos(obj, t.start);
        std::memcpy(t.last, t.start, sizeof t.start);
    }
    SDL_Log("[coop-ff] player %d hurt by player %d's %s: HP %.1f -> %.1f of %.1f; turned to the blow (yaw %.1f), "
            "reaction %s",
            self + 1, hitBy.from + 1, hitBy.kind == 1 ? "sword" : "arrow", before, after, getPlayerMaxHp(), yaw,
            reaction);
}

}  // namespace gamecore
