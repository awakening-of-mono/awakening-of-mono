#pragma once
#include "boss_decls.h"
#include <cstdint>
#include "boss_chara_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

// External dependencies for chkBossTrigTexExist
extern int32_t DldSysUndefSymbol;

// Exact port of chkBossTrigTurnOff (RETAIL GAMECORE 0x4013E670)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40138FD8 -- weak-point records are 0x58 bytes (id +0x28, condition +0x54)
// UPGRADED: mods -- chkBossTrigTurnOff is hookable
inline uint64_t chkBossTrigTurnOff(std::int32_t trigKind) {
    AOM_MOD_HOOK(chkBossTrigTurnOff, trigKind);
    // gcGlobalVar+0x270 = the BOSS object group; reloc at 0x40138FF4, combined addend 0x270.
    // Was retail 0x4023c7a8; 0x40100210 before that was the bare-base misread of sym.addr 0x210.
    std::uintptr_t obj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    if (obj == 0) {
        return 0;
    }

    // The jal's delay slot is `daddu a0,s1,zero`: a0 is the SCRGetFirstObj result, not 0.
    int* aiWork = reinterpret_cast<int*>(GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(obj)));
    int32_t entryCount = reinterpret_cast<const ::gamecore::BossWork*>(static_cast<std::intptr_t>(*aiWork))->partCount;
    if (entryCount <= 0) {
        return 1;
    }

    int32_t entryBase = static_cast<int32_t>(
        reinterpret_cast<const ::gamecore::BossWork*>(static_cast<std::intptr_t>(*aiWork))->partDefs.addr);
    int64_t targetId = (trigKind + 0x1b) * 0x80000000LL;

    for (int32_t i = 0; i < entryCount; i++) {
        int32_t entry = entryBase + i * 0x58;
        int64_t entryId = static_cast<int64_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::BossPartsDamage>(static_cast<std::uint32_t>(entry))->weakAttr);

        if (entryId == targetId) {
            return execCondition(obj, entry + offsetof(::gamecore::BossPartsDamage, conditionList));
        }
    }

    return 1;  // Not found, return default true
}

// Exact port of SCRConditionNargaWallCheck (RETAIL GAMECORE 0x4016CD60)
// UPGRADED: mods -- SCRConditionNargaWallCheck is hookable
inline int SCRConditionNargaWallCheck(intptr_t selfObj, int32_t expectedState) {
    AOM_MOD_HOOK(SCRConditionNargaWallCheck, selfObj, expectedState);
    const NargaWork* const aiWork =
        static_cast<const NargaWork*>(GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(selfObj)));
    int32_t currentState = aiWork->wallCheck;
    return (currentState == expectedState) ? 1 : 0;
}

// Exact port of SCRConditionNargaWallNear (RETAIL GAMECORE 0x4016CE80)
// UPGRADED: mods -- SCRConditionNargaWallNear is hookable
inline int SCRConditionNargaWallNear(intptr_t selfObj, intptr_t unreadA1, intptr_t unreadA2, intptr_t unreadA3,
                                     uint64_t mask, uint64_t expectedValue) {
    AOM_MOD_HOOK(SCRConditionNargaWallNear, selfObj, unreadA1, unreadA2, unreadA3, mask, expectedValue);
    const NargaWork* const aiWork =
        static_cast<const NargaWork*>(GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(selfObj)));
    uint64_t wallFlags = aiWork->wallNear;
    uint64_t maskedValue = wallFlags & mask;
    return (maskedValue == expectedValue) ? 1 : 0;
}

// Exact port of getTargetAIControlMode (PREVIEW GAMECORE 0x4012A518)
// UPGRADED: mods -- getTargetAIControlMode is hookable
inline void* getTargetAIControlMode() {
    AOM_MOD_HOOK(getTargetAIControlMode);
    return reinterpret_cast<void*>(&::targetAIControlMode());
}

// Exact port of getBosstatusDispMode (PREVIEW GAMECORE 0x4013E160)
// UPGRADED: mods -- getBosstatusDispMode is hookable
inline void* getBosstatusDispMode() {
    AOM_MOD_HOOK(getBosstatusDispMode);
    return ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::bossStatusDispMode));
}

// Forward declarations for dependencies
extern void GAMEUTIL_set_auto_get_flag_boss_interest_position(int32_t flag);
extern int DldSysUndefSymbol;  // Global null object marker

// Exact port of enableAutoGetBossInterestPos (PREVIEW GAMECORE 0x40144BC0)
// Name invented: not in the binary
// UPGRADED: mods -- enableAutoGetBossInterestPos is hookable
//   Sets auto-get flag for boss interest position to 1.
inline void enableAutoGetBossInterestPos() {
    AOM_MOD_HOOK(enableAutoGetBossInterestPos);
    GAMEUTIL_set_auto_get_flag_boss_interest_position(1);
}

// Exact port of chkBossWeakTexExist (RETAIL GAMECORE 0x4013E4D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40138E40 -- weak-point records are 0x58 bytes (id +0x28, texture link +0x44)
// UPGRADED: mods -- chkBossWeakTexExist is hookable
inline bool chkBossWeakTexExist(int weakPointIndex) {
    AOM_MOD_HOOK(chkBossWeakTexExist, weakPointIndex);
    // gcGlobalVar+0x270 = the BOSS object group; reloc at 0x40138E58, combined addend 0x270.
    // Was retail 0x4023c7a8; 0x40100210 before that was the bare-base misread of sym.addr 0x210.
    std::int32_t obj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    if (obj == 0) {
        return false;
    }

    // `daddu a0,v0,zero` puts the SCRGetFirstObj result in a0 -- that object, not 0.
    int* aiWork =
        reinterpret_cast<int*>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    int* bossDef = ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(*aiWork));
    int partsCount = bossDef[0x54 / 4];
    int* partsArray = ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(bossDef[0x10 / 4]));

    for (int i = 0; i < partsCount; i++) {
        uint8_t* part = reinterpret_cast<uint8_t*>(partsArray) + i * 0x58;
        // `ld v0,40(a1)` is an 8-byte load, and `dsll32 v1,v1,22` is a
        // 64-bit shift by 32+22. Both halves must be 64-bit or the compare can never be true.
        int64_t partId = static_cast<int64_t>(reinterpret_cast<const ::gamecore::BossPartsDamage*>(part)->weakAttr);

        if (static_cast<uint64_t>(partId) == (static_cast<uint64_t>(static_cast<int64_t>(weakPointIndex + 1)) << 54)) {
            uint32_t offset = reinterpret_cast<const ::gamecore::BossPartsDamage*>(part)->clutRefs[0].word &
                              ::kernel::ps2mem::kBackRefOffsetMask;
            int texPtr;
            if (offset == 0) {
                texPtr = 0;
            } else {
                texPtr = *reinterpret_cast<int*>((part + offsetof(::gamecore::BossPartsDamage, clutRefs)) - offset);
            }

            // Check if texture is valid
            int textureData = 0;
            if (texPtr != 0) {
                if (texPtr == DldSysUndefSymbol) {
                    textureData = 0;
                } else {
                    textureData = static_cast<int>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(texPtr))->dataAdrs);
                }
            }
            return textureData != 0;
        }
    }

    return false;
}
}  // namespace gamecore
