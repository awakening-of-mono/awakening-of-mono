#pragma once

#include "scr_condition_decls.h"
#include <cstdint>

namespace gamecore {
// Exact port of SCRConditionDamagedType (PREVIEW GAMECORE 0x401FB1F8):
// UPGRADED: mods -- SCRConditionDamagedType is hookable
inline uint32_t SCRConditionDamagedType(void* charaObj, std::int32_t damageSheetType) {
    AOM_MOD_HOOK(SCRConditionDamagedType, charaObj, damageSheetType);
    ::manager::DamageClass* damage = ::manager::GetDamageClass(static_cast<uint8_t*>(charaObj));
    bool matches;
    if (static_cast<int>(damage->damageType) == ::manager::kDamageTypeSheet) {
        std::int32_t sheetType = ::manager::GetDamagerClassDamageSheetType(reinterpret_cast<uint8_t*>(damage));
        if (damageSheetType == sheetType) {
            matches = true;
        } else {
            matches = false;
        }
    } else {
        matches = false;
    }
    return matches;
}

// Exact port of SCRConditionDamagedColType (RETAIL GAMECORE 0x4021D358)
// UPGRADED: mods -- SCRConditionDamagedColType is hookable
// t0 and t1 arrive `ld` (64-bit); 0x401FB354 `xor v1,v0,s2` compares all 64 bits against t1.
inline bool SCRConditionDamagedColType(void* charaObj, std::uint64_t gpAttrMask, std::int64_t gpAttrExpected) {
    AOM_MOD_HOOK(SCRConditionDamagedColType, charaObj, gpAttrMask, gpAttrExpected);
    ::manager::DamageClass* damage = ::manager::GetDamageClass(static_cast<uint8_t*>(charaObj));
    bool matches = false;
    if (damage->damageType != 0) {
        const std::int64_t gpAttr = static_cast<std::int64_t>(nico_GetCharacterAttackedGPAttr(charaObj, gpAttrMask));
        matches = gpAttr != 0;
        if (gpAttrExpected != -1) {
            matches = gpAttr == gpAttrExpected;
        }
    }
    return matches;
}

// Exact port of SCRConditionDamagedPosRight (PREVIEW GAMECORE 0x401FB380):
// UPGRADED: mods -- SCRConditionDamagedPosRight is hookable
inline uint32_t SCRConditionDamagedPosRight(void* charaObj) {
    AOM_MOD_HOOK(SCRConditionDamagedPosRight, charaObj);
    // ARITY: a0 is charaObj.  0x401fb38c `jal GetDamageClass` runs with a0 unwritten; its delay
    // slot 0x401fb390 `daddu s0,a0,zero` saves that same a0, and 0x401fb3b0 `daddu a1,s0,zero`
    // hands it to SCRGetTargetPosXZDirOnMyCtrlGeo below -- where the port already spelled charaObj.
    ::manager::DamageClass* damage = ::manager::GetDamageClass(static_cast<uint8_t*>(charaObj));
    bool onRight = false;
    if (damage->damageType != 0) {
        float hitVec[4];
        ::manager::GetGeometryPointerPosition(hitVec, &damage->hitGeometryPointer);
        SCRGetTargetPosXZDirOnMyCtrlGeo(hitVec, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(charaObj)), hitVec);
        onRight = false;
        if (0.0f <= hitVec[0]) {
            onRight = true;
        }
    }
    return onRight;
}
}  // namespace gamecore
