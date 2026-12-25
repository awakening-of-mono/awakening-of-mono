#pragma once
#include "../gamecore_cells_scalar.h"

#include "boss_common_decls.h"
#include "../script/character_work_retail_layout.h"

namespace gamecore {

// Exact port of runBossAttackCounterLoop (RETAIL GAMECORE 0x401D1C30)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B4AE8 -- counter, timer and limit at yamori2 work +0x41E4/+0x41E8/+0x41EC; reset value 0x40233540
// UPGRADED: mods -- runBossAttackCounterLoop is hookable
inline void runBossAttackCounterLoop(uint32_t* bossWork) {
    AOM_MOD_HOOK(runBossAttackCounterLoop, bossWork);
    Yamori2Work* const w = reinterpret_cast<Yamori2Work*>(bossWork);
    int32_t* const count = &w->bellyDamage;
    float* const timer = &w->bellyDamageProgress;
    const float* const limit = &w->bellyDamageParam;
    void* const self = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    for (;;) {
        const uintptr_t obj = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
        SCRExecBossPreProcess(bossWork[0]);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(obj));
        updateScriptDataSystem(obj);

        ::manager::DamageClass* const hit = ::manager::GetDamageClass(static_cast<uint8_t*>(self));  // 401d1c8c
        if (hit != nullptr && static_cast<int32_t>(hit->damageType) == ::manager::kDamageTypeLetter) {
            // 401d1cac..cf8: the attacked GP attribute is re-read for each of the four parts.
            if (nico_GetCharacterAttackedGPAttr(self, ::manager::kCollisionAttrPartsMask) ==
                    ::manager::kCollisionPartsBreastR ||
                nico_GetCharacterAttackedGPAttr(self, ::manager::kCollisionAttrPartsMask) ==
                    ::manager::kCollisionPartsBellyR ||
                nico_GetCharacterAttackedGPAttr(self, ::manager::kCollisionAttrPartsMask) ==
                    ::manager::kCollisionPartsBreastL ||
                nico_GetCharacterAttackedGPAttr(self, ::manager::kCollisionAttrPartsMask) ==
                    ::manager::kCollisionPartsBellyL) {
                const int32_t kind = hit->weaponType;
                if (static_cast<uint32_t>(kind - ::manager::kDamageWeaponBow) < 2u ||
                    kind == ::manager::kDamageWeaponExplosiveBow) {  // 401d1d08 sltiu / 401d1d18
                    *timer = 0.0f;
                    *count = *count + 1;
                }
            }
        }
        if (*count > 0) {
            *timer = *timer + gcGlobal()->gameDelta;  // gcGlobalVar+0x180
        }
        if (*limit < *timer) {  // 401d1d50
            *count = 0;
            *timer = bossAttackTimerReset();
        }
        ::kernel::isysGetThisSubThread();
        SCRExecBossPostProcess(bossWork[0]);
        scrRunM(1);
    }
}

}  // namespace gamecore
