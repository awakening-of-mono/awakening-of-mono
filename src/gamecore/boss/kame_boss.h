#pragma once

#include "../ios/isys_accessors.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

#include <cstdint>
#include "../../manager/character/character_class_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "boss_chara_work_struct.h"
#include "../../manager/root_dynamics/root_fit_node_param_struct.h"

// MANAGER import (GetCharacterClass @ 0x402419e0, reached by jal @ 0x401b1f20)

namespace gamecore {

inline void _setRootXYZHPB(float posX, float posY, float posZ, float heading, float pitch, float bank,
                           uint8_t* boneChain, uint8_t* boneData, float* baseQuat, float* outPos, float* scale);

// Forward declare unknown helper (returns pointer to Kame work structure)

// Exact port of SCRFuncKameNextAtkTimeInit (RETAIL GAMECORE 0x401CBAD8)
// UPGRADED: mods -- SCRFuncKameNextAtkTimeInit is hookable
//   Initializes next attack time for Kame boss.
//   If current attack time is negative, sets it to param value.
inline void SCRFuncKameNextAtkTimeInit(void* ctx, float time) {
    AOM_MOD_HOOK(SCRFuncKameNextAtkTimeInit, ctx, time);
    ::gamecore::TortoiseWork* const kameWork =
        static_cast<::gamecore::TortoiseWork*>(::gamecore::GetSCRCharaAIWorkPtr(ctx));
    float* attackTime = &kameWork->nextAtkTime;
    if (*attackTime < 0.0f) {
        *attackTime = time;
    }
}

// Exact port of SCRFuncKameMoveTimeSet (RETAIL GAMECORE 0x401CBA08)
// UPGRADED: mods -- SCRFuncKameMoveTimeSet is hookable
//   Sets movement time for Kame boss.
//   If current move time is <= 0, sets it to param value.
inline void SCRFuncKameMoveTimeSet(void* ctx, float time) {
    AOM_MOD_HOOK(SCRFuncKameMoveTimeSet, ctx, time);
    ::gamecore::TortoiseWork* const kameWork =
        static_cast<::gamecore::TortoiseWork*>(::gamecore::GetSCRCharaAIWorkPtr(ctx));
    float* moveTime = &kameWork->moveTime;
    if (*moveTime <= 0.0f) {
        *moveTime = time;
    }
}

// Exact port of SCRFuncKameNextAtkTimeMain (RETAIL GAMECORE 0x401CBB10)
// UPGRADED: mods -- SCRFuncKameNextAtkTimeMain is hookable
inline void SCRFuncKameNextAtkTimeMain(void* ctx) {
    AOM_MOD_HOOK(SCRFuncKameNextAtkTimeMain, ctx);
    ::gamecore::TortoiseWork* const kameWork =
        static_cast<::gamecore::TortoiseWork*>(::gamecore::GetSCRCharaAIWorkPtr(ctx));
    float* attackTime = &kameWork->nextAtkTime;

    if (0.0f <= *attackTime) {  // 401cbb2c c.ole.s f0,f1: zero decrements too
        *attackTime -= gcGlobal()->gameDelta;
    }
}

// Exact port of SCRConditionKameMoveTimeChack (RETAIL GAMECORE 0x401CB9D0)
// UPGRADED: mods -- SCRConditionKameMoveTimeChack is hookable
inline int32_t SCRConditionKameMoveTimeChack(int32_t scriptVM) {
    AOM_MOD_HOOK(SCRConditionKameMoveTimeChack, scriptVM);
    // Get boss AI work.  The canonical body is `void* gamecore::GetSCRCharaAIWorkPtr(void*)`
    // (link/bridges/gamecore_to_manager.h), so the PS2 32-bit a0 word is widened with the standard idiom
    // used by every other call in this file rather than passed as a bare int32_t.
    void* aiWork =
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(scriptVM)));

    float moveTime = static_cast<::gamecore::TortoiseWork*>(aiWork)->moveTime;

    // Return 1 if moveTime <= 0.0, else 0
    return (moveTime <= 0.0f) ? 1 : 0;
}

// Exact port of SCRConditionKameNextAtkTime (RETAIL GAMECORE 0x401CBAA0)
// UPGRADED: mods -- SCRConditionKameNextAtkTime is hookable
inline int32_t SCRConditionKameNextAtkTime(int32_t scriptVM) {
    AOM_MOD_HOOK(SCRConditionKameNextAtkTime, scriptVM);
    // Get boss AI work (see the widening note in SCRConditionKameMoveTimeChack above).
    void* aiWork =
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(scriptVM)));

    float nextAtkTime = static_cast<::gamecore::TortoiseWork*>(aiWork)->nextAtkTime;

    // Return 1 if nextAtkTime < 0.0 (c.olt.s), else 0
    return (nextAtkTime < 0.0f) ? 1 : 0;
}

// Exact port of SCRConditionKameNextTime (RETAIL GAMECORE 0x401CB968)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2E90 -- preview's SCRConditionKameNextTemporaryTarget; modeTime 0x4074 -> 0x40A4
// UPGRADED: mods -- SCRConditionKameNextTime is hookable
inline int32_t SCRConditionKameNextTime(int32_t scriptVM, int32_t period) {
    AOM_MOD_HOOK(SCRConditionKameNextTime, scriptVM, period);
    ::gamecore::SCRDataCtrlWork* entity =
        ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(scriptVM)));

    // Get time value at offset 0x40a4
    float timeValue = entity->modeTime;

    // Div-by-zero check (beql s0,zero,break)
    if (period == 0) {
        // Would trigger break (trap) in original, return 0 for safety
        return 0;
    }

    // Convert float to int
    int32_t timeInt = static_cast<int32_t>(timeValue);

    // Get modulo (remainder of division)
    int32_t remainder = timeInt % period;

    // Return 1 if remainder < 1 (i.e., remainder == 0), else 0
    return (remainder < 1) ? 1 : 0;
}

// Exact port of SCRConditionKameWallCaseFlagChack (RETAIL GAMECORE 0x401CB9B0)
// UPGRADED: mods -- SCRConditionKameWallCaseFlagChack is hookable
inline int32_t SCRConditionKameWallCaseFlagChack(int32_t scriptVM) {
    AOM_MOD_HOOK(SCRConditionKameWallCaseFlagChack, scriptVM);
    // Get boss AI work (see the widening note in SCRConditionKameMoveTimeChack above).
    void* aiWork =
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(scriptVM)));

    return static_cast<::gamecore::TortoiseWork*>(aiWork)->wallCaseFlag;
}

// Exact port of nico_kameBodyExpression (RETAIL GAMECORE 0x401CA7D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B1F00 -- the root height is lowered by 1.0; character class offsets
// UPGRADED: mods -- nico_kameBodyExpression is hookable
inline void nico_kameBodyExpression(void* obj) {
    AOM_MOD_HOOK(nico_kameBodyExpression, obj);
    ::manager::CharacterClass* charaClass = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));
    uint32_t exprPoints = static_cast<uint32_t>(charaClass->expressionDataPoints);
    uint32_t skeletonAddr = static_cast<uint32_t>(charaClass->skeleton);
    uint32_t fkQuats = static_cast<uint32_t>(charaClass->fkNodeQuaternions);

    float frontRight = static_cast<float>(
        getexpressiondatapoint(exprPoints, ((::kernel::ps2mem::ps2ptr<::manager::MotRootHeightAdjustNodeDef>(
                                                 ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                     "MotRootHeightAdjustNodeDef_KAME_FRONT_RIGHT")))
                                                 ->outputFocus.word >>
                                             0x12) &
                                            0xfff)));  // 401b1f4c -> f21
    float frontLeft = static_cast<float>(
        getexpressiondatapoint(exprPoints, ((::kernel::ps2mem::ps2ptr<::manager::MotRootHeightAdjustNodeDef>(
                                                 ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                     "MotRootHeightAdjustNodeDef_KAME_FRONT_LEFT")))
                                                 ->outputFocus.word >>
                                             0x12) &
                                            0xfff)));  // 401b1f6c -> f20
    float rearRight = static_cast<float>(
        getexpressiondatapoint(exprPoints, ((::kernel::ps2mem::ps2ptr<::manager::MotRootHeightAdjustNodeDef>(
                                                 ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                     "MotRootHeightAdjustNodeDef_KAME_REAR_RIGHT")))
                                                 ->outputFocus.word >>
                                             0x12) &
                                            0xfff)));  // 401b1f8c -> f22
    float rearLeft = static_cast<float>(
        getexpressiondatapoint(exprPoints, ((::kernel::ps2mem::ps2ptr<::manager::MotRootHeightAdjustNodeDef>(
                                                 ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                     "MotRootHeightAdjustNodeDef_KAME_REAR_LEFT")))
                                                 ->outputFocus.word >>
                                             0x12) &
                                            0xfff)));  // 401b1fac -> f0

    float frontSum = frontLeft + frontRight;
    float rearSum = rearLeft + rearRight;
    float crossDiff = (frontLeft + rearLeft) - (frontRight + rearRight);

    // 0x3E4CCCCC and 0x3FCCCCCC are one ulp below 0.2f and 1.6f.
    const float k02 = __builtin_bit_cast(float, 0x3E4CCCCCu);
    _setRootXYZHPB(crossDiff * __builtin_bit_cast(float, 0xBE4CCCCCu),
                   (frontSum * 0.5f + (rearSum + rearSum)) * k02 - 1.0f, (frontSum - rearSum) * k02, 0,
                   frontSum * __builtin_bit_cast(float, 0x3FCCCCCCu) - rearSum * __builtin_bit_cast(float, 0x3FB33333u),
                   -crossDiff,
                   reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(skeletonAddr)),  // boneChain = *(state+0x354)
                   reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(fkQuats)),       // boneData  = *(state+0x2e4)
                   &charaClass->rootQuaternion[0],                                         // baseQuat
                   &charaClass->layout.rootPos[0],                                         // outPos
                   &charaClass->layout.scale[0]                                            // scale
    );
}

}  // namespace gamecore

// The two transitional-wrapper includes below stay at GLOBAL scope on purpose -- see the
// namespace note above.  Both files open their own `namespace manager` / `namespace gamecore`
// blocks and are written to be included at global scope.

#include "../demo/demo_common.h"

#include "../boss/poseidon.h"
// === end transitional wrapper ===
