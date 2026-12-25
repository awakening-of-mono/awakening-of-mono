#pragma once

#include "../../manager/character/character_class_struct.h"
#include <cstdint>

// Exact port of chooseTargetPosition (RETAIL GAMECORE 0x401D1ED0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B4D68 -- character class, script control work and character work offsets
// UPGRADED: mods -- chooseTargetPosition is hookable
inline void chooseTargetPosition(uintptr_t charaObj) {
    AOM_MOD_HOOK(chooseTargetPosition, charaObj);
    uint8_t stackA0[96];
    uint8_t stack40[16];
    const ::gamecore::Yamori2Work* const aiWork = static_cast<const ::gamecore::Yamori2Work*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj))));
    ::manager::CharacterClass* character = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<uint32_t>(charaObj))));
    // `lw s1,4364(v0)` in the jal's delay slot, v0 = GetCharacterClass's return.
    int32_t fallback = static_cast<int32_t>(character->workModules[0]);
    std::int32_t cloak = ::gamecore::equipmentInvisibilityCloak();  // 401b4d94 jal 0x40200b58
    if (cloak == 0) {
        uintptr_t hit = ::manager::CheckPositionInsideOfJudgeVolumeObject(
            reinterpret_cast<int32_t*>(stackA0), static_cast<int32_t>(static_cast<uint32_t>(charaObj)),
            reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(aiWork->breathVolume)),
            reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<uint32_t>(fallback))));
        if (hit == 0) {
            ::GetVolumeClippedTargetPos(
                reinterpret_cast<float*>(stack40), static_cast<int32_t>(static_cast<uint32_t>(charaObj)),
                aiWork->breathVolume,
                reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<uint32_t>(fallback))));
            computeAimDirectionAndFireMissile(
                charaObj, stack40,
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_BOSS_OPT_ATTACK")));
            return;
        }
    } else {
        uintptr_t dataWork = reinterpret_cast<uintptr_t>(
            ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)))
                ->perceptionWork);
        uintptr_t hit = ::manager::CheckPositionInsideOfJudgeVolumeObject(
            reinterpret_cast<int32_t*>(stackA0), static_cast<int32_t>(static_cast<uint32_t>(charaObj)),
            reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(aiWork->breathVolume)),
            reinterpret_cast<const float*>(dataWork));
        if (hit == 0) {
            ::GetVolumeClippedTargetPos(reinterpret_cast<float*>(stack40),
                                        static_cast<int32_t>(static_cast<uint32_t>(charaObj)), aiWork->breathVolume,
                                        reinterpret_cast<const float*>(dataWork));
            computeAimDirectionAndFireMissile(
                charaObj, stack40,
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_BOSS_OPT_ATTACK")));
            return;
        }
        fallback = static_cast<int32_t>(dataWork);
    }
    computeAimDirectionAndFireMissile(
        charaObj, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(fallback)),
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_BOSS_OPT_ATTACK")));
}
