#pragma once
#if AOM_DEBUG_TOOLS
// Player cheats that write the game's own cells:
//   motion speed  character class +0x524 (CharacterClass::motionPlaySpeedRatio), the per-character motion play
//                 ratio every animation slot multiplies its rate by; written through
//                 SCRSetCharaMotionPlaySpeedRatioDirect (RETAIL GAMECORE 0x40142658).
//   invincible    character class +0x532 (p_51F), the damage-target byte InitCharacterObj sets and the
//                 sphere/cylinder/box damage-letter filters (RETAIL MANAGER 0x402EC368 / 0x402EC840 /
//                 0x402ED188) test; 0 rejects every shape damage letter, the colossi's attacks.
//   cannot die    playerEnableDeath 0x4022CCF4, the guard updateAttackPowerDecay clears while a
//                 colossus dies: processCharacterActionDamage then floors HP at 0.01 instead of
//                 calling gameflowGameOver. st_gameflow also refuses the Start pause while it is 0.
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include "../manager/character/character_class_struct.h"
#include "../manager/geometry/layout_class_struct.h"
#include "../gamecore/ui/achievements_backend.h"

extern "C" void DebugSetObjectGeometry(std::uint64_t obj, void* matrix, float* position);

namespace gamecore {
inline void SCRSetCharaMotionPlaySpeedRatioDirect(void* obj, float speedRatio);  // script/scr_set.h
}

namespace aom::dbg::player_cheats {

constexpr std::uint32_t kPlayerGroup = (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, playerGroup));
constexpr std::uint32_t kHorseGroup = (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, horseGroup));
constexpr std::uint32_t kEnableDeath = cell::gamecore::playerEnableDeath;

inline std::uint32_t groupObj(std::uint32_t group) {
    return static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(group));
}

inline std::uint8_t* charaClass(std::uint32_t obj) {
    if (obj < 0x10000u || ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type != ::kernel::kScriptCharObj)
        return nullptr;
    return reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj)));
}

inline bool position(std::uint32_t obj, float out[3]) {
    if (obj < 0x10000u)
        return false;
    const std::uint32_t lc = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj))));
    ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
    const std::uint32_t p = lc ? lcObj->posPtr.addr : 0u;
    if (p < 0x10000u)
        return false;
    std::memcpy(out, ::kernel::ps2mem::ps2ptr<const float>(p), 12);
    return true;
}

inline bool sameBits(float a, float b) {
    return std::memcmp(&a, &b, 4) == 0;
}

// A multiplier over the ratio the game itself keeps in the cell: a value the game writes is taken as
// the new base, and the base goes back when the slider returns to 1x.
struct MotionSpeed {
    float ratio = 1.0f;
    std::uint32_t obj = 0;
    float base = 1.0f;
    float written = 1.0f;
    bool active = false;
};

inline MotionSpeed& playerSpeed() {
    static MotionSpeed s;
    return s;
}
inline MotionSpeed& horseSpeed() {
    static MotionSpeed s;
    return s;
}

inline float cellRatio(std::uint32_t obj) {
    std::uint8_t* const cc = charaClass(obj);
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    return cc ? ccObj->motionPlaySpeedRatio : 0.0f;
}

inline void tickSpeed(MotionSpeed& s, std::uint32_t obj) {
    if (obj != s.obj) {
        s.obj = obj;
        s.active = false;
    }
    ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(charaClass(obj));
    if (cc == nullptr)
        return;
    const float cur = cc->motionPlaySpeedRatio;
    if (!s.active || !sameBits(cur, s.written))
        s.base = cur;
    if (s.ratio == 1.0f) {
        if (s.active && sameBits(cur, s.written))
            ::gamecore::SCRSetCharaMotionPlaySpeedRatioDirect(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj), s.base);
        s.active = false;
        return;
    }
    const float target = s.base * s.ratio;
    if (!sameBits(cur, target))
        ::gamecore::SCRSetCharaMotionPlaySpeedRatioDirect(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj), target);
    s.written = target;
    s.active = true;
}

struct DamageTarget {
    bool on = false;
    std::uint32_t obj = 0;
    std::int8_t saved = 1;
    bool applied = false;
};
inline DamageTarget& invincible() {
    static DamageTarget d;
    return d;
}

inline void tickInvincible(std::uint32_t obj) {
    DamageTarget& d = invincible();
    ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(charaClass(obj));
    if (cc == nullptr)
        return;
    std::int8_t& cell = cc->damageEnable;
    if (d.on) {
        if (!d.applied || d.obj != obj || cell != 0) {
            d.saved = cell;
            d.obj = obj;
            d.applied = true;
        }
        cell = 0;
    } else if (d.applied) {
        if (d.obj == obj)
            cell = d.saved;
        d.applied = false;
    }
}

struct DeathGuard {
    bool on = false;
    std::uint32_t saved = 1;
    bool applied = false;
};
inline DeathGuard& cannotDie() {
    static DeathGuard g;
    return g;
}

inline std::uint32_t& enableDeath() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(kEnableDeath);
}

inline void tickCannotDie() {
    DeathGuard& g = cannotDie();
    if (g.on) {
        if (!g.applied || enableDeath() != 0) {
            g.saved = enableDeath();
            g.applied = true;
        }
        enableDeath() = 0;
    } else if (g.applied) {
        if (enableDeath() == 0)
            enableDeath() = g.saved;
        g.applied = false;
    }
}

// AOM_PLAYER_SPEED_TEST=frame[:ratio[:phase]]: `phase` frames (default 240) at 1x, then at `ratio`
// (default 2), then at 1x again, both sliders; each phase logs the XZ path length of the player and Agro.
inline void speedSelfTest(long frame) {
    static const char* const env = std::getenv("AOM_PLAYER_SPEED_TEST");
    if (env == nullptr)
        return;
    static char* rest = nullptr;
    static const long start = std::strtol(env, &rest, 10);
    static char* rest2 = nullptr;
    static const float ratio = (rest && *rest == ':') ? std::strtof(rest + 1, &rest2) : 2.0f;
    static const long kPhase = (rest2 && *rest2 == ':') ? std::strtol(rest2 + 1, nullptr, 10) : 240L;
    if (frame < start || frame > start + 3 * kPhase)
        return;
    const long step = frame - start;
    static float path[2] = {0.0f, 0.0f};
    static float last[2][3];
    static bool have[2] = {false, false};
    const std::uint32_t objs[2] = {groupObj(kPlayerGroup), groupObj(kHorseGroup)};
    for (int i = 0; i < 2; ++i) {
        float p[3];
        if (!position(objs[i], p)) {
            have[i] = false;
            continue;
        }
        if (have[i]) {
            const float dx = p[0] - last[i][0], dz = p[2] - last[i][2];
            path[i] += std::sqrt(dx * dx + dz * dz);
        }
        std::memcpy(last[i], p, 12);
        have[i] = true;
    }
    if (step % 30 == 0)
        SDL_Log("[player-speed] frame %ld player (%.2f %.2f %.2f) ratio %.3f horse (%.2f %.2f %.2f) ratio %.3f "
                "riding %d",
                frame, last[0][0], last[0][1], last[0][2], cellRatio(objs[0]), last[1][0], last[1][1], last[1][2],
                cellRatio(objs[1]),
                ::gamecore::nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint64_t>(objs[0])) != 0);
    if (step % kPhase == 0) {
        if (step > 0)
            SDL_Log("[player-speed] phase %ld at %.2fx: player path %.3f, horse path %.3f over %ld frames",
                    step / kPhase - 1, playerSpeed().ratio, path[0], path[1], kPhase);
        path[0] = path[1] = 0.0f;
        const float r = (step == kPhase) ? ratio : 1.0f;
        playerSpeed().ratio = r;
        horseSpeed().ratio = r;
    }
}

// AOM_PLAYER_MUTEKI_TEST=frame:mode[:lift]: mode bit 0 Invincible, bit 1 Cannot die. At `frame` the
// player is lifted `lift` units (DebugSetObjectGeometry) to fall; HP is logged on every change.
inline void mutekiSelfTest(long frame) {
    static const char* const env = std::getenv("AOM_PLAYER_MUTEKI_TEST");
    if (env == nullptr)
        return;
    static char* rest = nullptr;
    static const long start = std::strtol(env, &rest, 10);
    static char* rest2 = nullptr;
    static const long mode = (rest && *rest == ':') ? std::strtol(rest + 1, &rest2, 10) : 0L;
    static const float lift = (rest2 && *rest2 == ':') ? std::strtof(rest2 + 1, nullptr) : 0.0f;
    if (frame < start - 10 || frame > start + 2400)
        return;
    const std::uint32_t player = groupObj(kPlayerGroup);
    if (frame == start - 10) {
        invincible().on = (mode & 1) != 0;
        cannotDie().on = (mode & 2) != 0;
    }
    if (frame == start && lift != 0.0f) {
        const std::uint32_t lc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(player))));
        ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
        alignas(16) float pos[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        alignas(16) float quat[4];
        if (lc != 0 && position(player, pos)) {
            std::memcpy(quat, ::kernel::ps2mem::ps2ptr<const float>(lcObj->quatPtr.addr), 16);
            pos[1] += lift;
            SDL_Log("[player-muteki] frame %ld lift player to (%.2f %.2f %.2f)", frame, pos[0], pos[1], pos[2]);
            DebugSetObjectGeometry(player, quat, pos);
        }
    }
    static float lastHp = -1.0f;
    const float hp = ::gamecore::getPlayerHp();
    std::uint8_t* const cc = charaClass(player);
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    if (hp != lastHp || (frame - start) % 120 == 0) {
        float p[3] = {0.0f, 0.0f, 0.0f};
        position(player, p);
        SDL_Log("[player-muteki] frame %ld mode %ld hp %.3f/%.1f damageTarget %d enableDeath %u y %.2f", frame, mode,
                hp, ::gamecore::getPlayerMaxHp(), cc ? static_cast<int>(ccObj->damageEnable) : -1, enableDeath(), p[1]);
        lastHp = hp;
    }
}

inline void tick(long frame) {
    speedSelfTest(frame);
    mutekiSelfTest(frame);
    tickSpeed(playerSpeed(), groupObj(kPlayerGroup));
    tickSpeed(horseSpeed(), groupObj(kHorseGroup));
    tickInvincible(groupObj(kPlayerGroup));
    tickCannotDie();
    if (invincible().on || cannotDie().on || playerSpeed().ratio != 1.0f || horseSpeed().ratio != 1.0f)
        ::gamecore::achievements::taint("player cheat");
}

}  // namespace aom::dbg::player_cheats
#endif  // AOM_DEBUG_TOOLS
