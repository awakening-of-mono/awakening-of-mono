#pragma once
#include "scr_condition_decls.h"

namespace gamecore {
// Exact port of SCRConditionOverMyselfLife (RETAIL GAMECORE 0x4021FAE0)
// UPGRADED: mods -- SCRConditionOverMyselfLife is hookable
inline bool SCRConditionOverMyselfLife(float threshold, const char* obj) {
    AOM_MOD_HOOK(SCRConditionOverMyselfLife, threshold, obj);
    const BossWork* bossWork =
        ::kernel::ps2mem::ps2ptr<const BossWork>(static_cast<std::uint32_t>(SCRGetBossWork(obj)));
    const float maxHP = bossWork->maxLife;
    const float curHP = bossWork->life;
    return threshold <= (::vu0::ps2_div(curHP, maxHP)) * 100.0f;
}

// Exact port of SCRConditionLessMyselfLife (RETAIL GAMECORE 0x4021FB38)
// UPGRADED: mods -- SCRConditionLessMyselfLife is hookable
// UNRECOVERABLE: the source-level PARAMETER ORDER. The threshold arrives in f12 and the object in
// a0, and PS2 EABI draws GPR and FP argument registers from independent pools, so either order
// compiles to this code. CHOICE: threshold first, object second. Tie-breaker: the record seam binds
// by register, and the other life conditions in this file take the value first.
inline bool SCRConditionLessMyselfLife(float threshold, const char* obj) {
    AOM_MOD_HOOK(SCRConditionLessMyselfLife, threshold, obj);
    const BossWork* bossWork =
        ::kernel::ps2mem::ps2ptr<const BossWork>(static_cast<std::uint32_t>(SCRGetBossWork(obj)));
    const float maxHP = bossWork->maxLife;
    const float curHP = bossWork->life;
    return (::vu0::ps2_div(curHP, maxHP)) * 100.0f <= threshold;
}

// Exact port of SCRConditionOverMyselfPartsLife (PREVIEW GAMECORE 0x401FD640):
inline float getBossPartsLifeRatio(uint64_t param1, uint32_t colAttr);  // 0x40138B88
inline bool SCRConditionOverMyselfPartsLife(float threshold, const char* obj, uint32_t partAttr) {
    const float lifeRatio =
        getBossPartsLifeRatio(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(obj)), partAttr);
    return threshold <= lifeRatio * 100.0f;
}

// Exact port of SCRConditionLessMyselfPartsLife (RETAIL GAMECORE 0x4021FBD8)
// UPGRADED: mods -- SCRConditionLessMyselfPartsLife is hookable
inline bool SCRConditionLessMyselfPartsLife(float threshold, const char* obj, uint32_t partAttr) {
    AOM_MOD_HOOK(SCRConditionLessMyselfPartsLife, threshold, obj, partAttr);
    const float lifeRatio =
        getBossPartsLifeRatio(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(obj)), partAttr);
    return lifeRatio * 100.0f <= threshold;
}

// Exact port of SCRConditionMyselfPartsDamaged (PREVIEW GAMECORE 0x401FD6D0):
// UPGRADED: mods -- SCRConditionMyselfPartsDamaged is hookable
inline bool SCRConditionMyselfPartsDamaged(float curDamage) {
    AOM_MOD_HOOK(SCRConditionMyselfPartsDamaged, curDamage);
    return curDamage != 0.0f;
}

// Exact port of SCRConditionOverPlayerLife (PREVIEW GAMECORE 0x401FD798):
// UPGRADED: mods -- SCRConditionOverPlayerLife is hookable
inline bool SCRConditionOverPlayerLife(float threshold, float hpRatio) {
    AOM_MOD_HOOK(SCRConditionOverPlayerLife, threshold, hpRatio);
    return threshold <= hpRatio * 100.0f;
}

// Exact port of SCRConditionLessPlayerLife (PREVIEW GAMECORE 0x401FD7D8)
// UPGRADED: mods -- SCRConditionLessPlayerLife is hookable
inline bool SCRConditionLessPlayerLife(float threshold, float hpRatio) {
    AOM_MOD_HOOK(SCRConditionLessPlayerLife, threshold, hpRatio);
    return hpRatio * 100.0f <= threshold;
}

}  // namespace gamecore
