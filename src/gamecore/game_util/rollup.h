#pragma once
#include "game_util_decls.h"
#include <cstring>
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector (KERNEL 0x40033050) = {0,1,0,0}
#include "attack_effect_rec_struct.h"

namespace gamecore {

extern std::uint8_t* const gcGlobalVar;
inline float& rollUpTarget = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::rollUpTarget));
inline float& rollUpPrev = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::rollUpPrev));

inline void gauge_effect_update(int sel);

// Exact port of setrollup (RETAIL GAMECORE 0x401BB768)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AA618 -- arming the record first calls gauge_effect_update(4)
// UPGRADED: mods -- setrollup is hookable
// Record A (.bss+0x1B560) is the one setrollup arms; the idle test reads record B+0x14
// (.bss+0x1B58C, startAttackEffect's record).
inline void setrollup(float targetValue) {
    AOM_MOD_HOOK(setrollup, targetValue);
    AttackEffectRec* const work = reinterpret_cast<AttackEffectRec*>(gAttackEffectWork);
    if (0.0f < work[1].pulse)
        return;
    if (targetValue == rollUpTarget)
        return;
    rollUpTarget = targetValue;
    const float threshold = g_circleScaleFactor - __builtin_bit_cast(float, 0x3A83126Eu);  // [0x4020A3CC]
    const float current = rollUpValue;
    rollUpValue = targetValue;
    rollUpPrev = current;
    if (!(current < threshold))
        return;
    if (!(threshold <= targetValue))
        return;
    gauge_effect_update(4);
    work[0].active = 1;
    work[0].startTime = gcGlobal()->gameTime;
    work[0].duration = __builtin_bit_cast(float, 0x3F199999u);
    work[0].amplitude = 0.5f;
}

// --- Weak Point Glow System ---

}  // namespace gamecore
