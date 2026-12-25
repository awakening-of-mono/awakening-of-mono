#pragma once
#include "../../kernel/isys/sheet_header_struct.h"

#include <cstdint>
#include <cstring>

#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../boot/game_object_status_struct.h"

namespace gamecore {

// Exact port of SCRSetCharaMotionPlaySpeedRatioDirect (RETAIL GAMECORE 0x40142658)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013CAB8 -- character class offsets
// UPGRADED: mods -- SCRSetCharaMotionPlaySpeedRatioDirect is hookable
// UNRECOVERABLE: the ORDER of `obj` (GPR a0) and `speedRatio` (FP f12).  PS2 EABI draws GPR and
//   FP argument registers from INDEPENDENT pools, so `f(void*, float)` and `f(float, void*)`
//   compile to byte-identical PS2 code and no disassembly can separate them.  CHOICE: pointer
//   first.  TIE-BREAKER (this function's own call sites only): the two existing in-tree
//   declarations of THIS symbol and all three of its call sites put the object first.
inline void SCRSetCharaMotionPlaySpeedRatioDirect(void* obj, float speedRatio) {
    AOM_MOD_HOOK(SCRSetCharaMotionPlaySpeedRatioDirect, obj, speedRatio);
    ::manager::CharacterClass* const charObj = ::manager::GetCharacterClass(static_cast<uint8_t*>(obj));

    if (charObj == 0)
        return;

    charObj->motionPlaySpeedRatio = speedRatio;
}

// Exact port of SCRSetLWSGeometryWithNoParentChange (PREVIEW GAMECORE 0x4013CE30):
// UPGRADED: mods -- SCRSetLWSGeometryWithNoParentChange is hookable
inline uint32_t SCRSetLWSGeometryWithNoParentChange(uint64_t obj, uint64_t* pos, uint64_t* quat) {
    AOM_MOD_HOOK(SCRSetLWSGeometryWithNoParentChange, obj, pos, quat);
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x4013ce48
    uint8_t* const layoutBytes = reinterpret_cast<uint8_t*>(layout);

    // Copy position (pos) to +0x134
    uint64_t xy = *pos;
    uint32_t z = *reinterpret_cast<uint32_t*>(pos + 1);
    uint32_t w = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(pos) + 0xc);
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint32_t* dst = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(layout->posPtr.addr));
    dst[0] = static_cast<int>(xy);
    dst[1] = static_cast<int>(xy >> 32);
    dst[2] = z;
    dst[3] = w;

    // Copy rotation quaternion (quat) to +0x13c
    xy = *quat;
    z = *reinterpret_cast<uint32_t*>(quat + 1);
    w = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(quat) + 0xc);
    dst = ::kernel::ps2mem::ps2ptr<uint32_t>(layout->quatPtr.addr);
    dst[0] = static_cast<int>(xy);
    dst[1] = static_cast<int>(xy >> 32);
    dst[2] = z;
    dst[3] = w;

    // If object has parent, update local cache
    if (layout->hasGeometryPointer != 0) {
        // Copy rotation to +0x60
        xy = *quat;
        z = *reinterpret_cast<uint32_t*>(quat + 1);
        w = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(quat) + 0xc);
        reinterpret_cast<int&>(layout->parentLocalQuat[0]) = static_cast<int>(xy);
        reinterpret_cast<int&>(layout->parentLocalQuat[1]) = static_cast<int>(xy >> 32);
        reinterpret_cast<uint32_t&>(layout->parentLocalQuat[2]) = z;
        reinterpret_cast<uint32_t&>(layout->parentLocalQuat[3]) = w;

        // Copy position to +0x70
        xy = *pos;
        z = *reinterpret_cast<uint32_t*>(pos + 1);
        w = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(pos) + 0xc);
        reinterpret_cast<int&>(layout->parentLocalPos[0]) = static_cast<int>(xy);
        reinterpret_cast<int&>(layout->parentLocalPos[1]) = static_cast<int>(xy >> 32);
        reinterpret_cast<uint32_t&>(layout->parentLocalPos[2]) = z;
        reinterpret_cast<uint32_t&>(layout->parentLocalPos[3]) = w;

        ::manager::UpdateLayoutClassParentSimpleGeometry(layout);
    }

    ::manager::UpdateLayoutClassSimpleGeometry(layoutBytes, 0.0f);
    return 1;
}

// Exact port of SCRSetLWSGeometryWithZY (PREVIEW GAMECORE 0x4013CF50):
// UPGRADED: mods -- SCRSetLWSGeometryWithZY is hookable
inline uint32_t SCRSetLWSGeometryWithZY(uint64_t obj, std::int32_t parentObj, uint64_t* localPos, uint64_t zDir,
                                        uint64_t yDir) {
    AOM_MOD_HOOK(SCRSetLWSGeometryWithZY, obj, parentObj, localPos, zDir, yDir);
    alignas(16) uint32_t dirZYQuat[4];   // sp+0x00: the quaternion quadword the callee stores
    ::kernel::GetQuaternionByAxisDirZY(  // 0x4013cf78
        reinterpret_cast<float*>(dirZYQuat),
        reinterpret_cast<const float*>(static_cast<uintptr_t>(zDir)),   // a1 = a3
        reinterpret_cast<const float*>(static_cast<uintptr_t>(yDir)));  // a2 = t0

    if (parentObj != 0) {
        // 4013cf80 `daddu a0,s1,zero` (s1 = obj) and 4013cf88 `daddu a1,s0,zero`
        // (s0 = parentObj, delay slot, always executed) set both argument registers.
        ::manager::ForceParentLayoutObj(
            static_cast<int32_t>(static_cast<uint32_t>(obj)),
            reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(parentObj))));
    }

    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x4013cf94
    uint8_t* const layoutBytes = reinterpret_cast<uint8_t*>(layout);

    // Copy position (localPos) to +0x134
    uint64_t posXY = *localPos;
    uint32_t posZ = *reinterpret_cast<uint32_t*>(localPos + 1);
    uint32_t posW = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(localPos) + 0xc);
    uint32_t* dst = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(layout->posPtr.addr));
    dst[0] = static_cast<int>(posXY);
    dst[1] = static_cast<int>(posXY >> 32);
    dst[2] = posZ;
    dst[3] = posW;

    // Copy computed quaternion to +0x13c
    dst = ::kernel::ps2mem::ps2ptr<uint32_t>(layout->quatPtr.addr);
    dst[0] = dirZYQuat[0];
    dst[1] = dirZYQuat[1];
    dst[2] = dirZYQuat[2];
    dst[3] = dirZYQuat[3];

    // If object has parent, update local cache
    if (layout->hasGeometryPointer != 0) {
        // Copy quaternion to +0x60
        reinterpret_cast<uint32_t&>(layout->parentLocalQuat[0]) = dirZYQuat[0];
        reinterpret_cast<uint32_t&>(layout->parentLocalQuat[1]) = dirZYQuat[1];
        reinterpret_cast<uint32_t&>(layout->parentLocalQuat[2]) = dirZYQuat[2];
        reinterpret_cast<uint32_t&>(layout->parentLocalQuat[3]) = dirZYQuat[3];

        // Copy position to +0x70
        const uint32_t localY = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(localPos) + 4);
        const uint32_t localZ = *reinterpret_cast<uint32_t*>(localPos + 1);
        uint32_t localW = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(localPos) + 0xc);
        reinterpret_cast<uint32_t&>(layout->parentLocalPos[0]) = *reinterpret_cast<uint32_t*>(localPos);
        reinterpret_cast<uint32_t&>(layout->parentLocalPos[1]) = localY;
        reinterpret_cast<uint32_t&>(layout->parentLocalPos[2]) = localZ;
        reinterpret_cast<uint32_t&>(layout->parentLocalPos[3]) = localW;

        ::manager::UpdateLayoutClassParentSimpleGeometry(layout);
    }

    ::manager::UpdateLayoutClassSimpleGeometry(layoutBytes, 0.0f);
    return 1;
}

// Exact port of SCRSetRootScaleRatio (RETAIL GAMECORE 0x401426C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013CB28 -- character class offsets
// UPGRADED: mods -- SCRSetRootScaleRatio is hookable
// UNRECOVERABLE: the ORDER of `obj` (GPR a0) and `scale` (FP $f12).  PS2 EABI draws GPR and
//   FP argument registers from INDEPENDENT pools, so `f(void*, float)` and `f(float, void*)`
//   compile to byte-identical PS2 code.  CHOICE: obj first.  TIE-BREAKER: both in-tree call
//   sites already write `SCRSetRootScaleRatio(obj, scale)`.  ⚠ This is the OPPOSITE order
//   from the twin below, whose own call sites put the scale first -- each symbol is decided
//   by ITS OWN call sites, so the two are not expected to agree.
inline bool SCRSetRootScaleRatio(void* obj, float scale) {
    AOM_MOD_HOOK(SCRSetRootScaleRatio, obj, scale);
    ::manager::CharacterClass* const charObj = ::manager::GetCharacterClass(static_cast<uint8_t*>(obj));
    if (charObj == 0) {
        return false;
    }
    charObj->rootScaleRatio = scale;
    return true;
}

// Exact port of SCRSetCharaRootTurnScaleRatio (RETAIL GAMECORE 0x40142700)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013CB60 -- character class offsets
// UPGRADED: mods -- SCRSetCharaRootTurnScaleRatio is hookable
// UNRECOVERABLE: the ORDER of `scale` (FP $f12) and `obj` (GPR a0).  PS2 EABI draws GPR and
//   FP argument registers from INDEPENDENT pools, so `f(float, void*)` and `f(void*, float)`
//   compile to byte-identical PS2 code.  CHOICE: scale first.  TIE-BREAKER: both existing
//   declarations of THIS symbol and both of its call sites already put the scale first.
inline bool SCRSetCharaRootTurnScaleRatio(float scale, void* obj) {
    AOM_MOD_HOOK(SCRSetCharaRootTurnScaleRatio, scale, obj);
    ::manager::CharacterClass* const charObj = ::manager::GetCharacterClass(static_cast<uint8_t*>(obj));
    if (charObj == 0) {
        return false;
    }
    charObj->rootTurnScaleRatio = scale;
    return true;
}

// Exact port of SCRSetMyOwnGameFlag (PREVIEW GAMECORE 0x4013E398)
// UPGRADED: mods -- SCRSetMyOwnGameFlag is hookable
inline void SCRSetMyOwnGameFlag(uint64_t obj) {
    AOM_MOD_HOOK(SCRSetMyOwnGameFlag, obj);
    int layoutAddr = static_cast<int>(static_cast<uint32_t>(  // 0x4013e3a0
        reinterpret_cast<uintptr_t>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<uint32_t>(obj)))))));
    ::manager::LayoutClass* layout =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutAddr));
    int statRecord = 0;
    uint32_t* statRef = ::kernel::ps2mem::ps2ptr<uint32_t>(
        static_cast<std::uint32_t>(static_cast<int>(layout->ownerObj.addr) + offsetof(GameObject, gobjStatRef)));
    int sheet = 0;
    ::manager::LayoutClass* sheetAsLayout =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(sheet));
    uint32_t statRefWord = *statRef;
    uint32_t relOffset = statRefWord & ::kernel::ps2mem::kBackRefOffsetMask;
    if (relOffset != 0) {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(statRef) - relOffset);
        sheetAsLayout = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(sheet));
    }
    const int dldSysUndefSymbol =
        *::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::kernel::DldSysUndefSymbol));
    if ((sheet != 0) && (sheet != dldSysUndefSymbol)) {
        statRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
            ((statRefWord >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                        ->type->recordSize);
    }
    if (statRecord != 0) {  // 0x4013e400 beq a0,zero
        ::gamecore::_gameFlagSet(
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<GameObjectStatus>(static_cast<std::uint32_t>(statRecord))
                                     ->dispFlagId));  // 0x4013e408/e40c
    }
}

// moved: setIsWeapon -> see TU restructure pass

}  // namespace gamecore

#include "../player/player_common.h"

#include "../boss/minotaur.h"
