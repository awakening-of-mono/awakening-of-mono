#pragma once
#include "../nico/nico_common_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "mot_spd_ctrl_work_struct.h"
#include "direct_turn_work_struct.h"

namespace manager {
int32_t GetDamagerClassDamageSheetType(uint8_t* damagerClass);
}

namespace gamecore {

// Exact port of ColCont2_IsParentObj (RETAIL GAMECORE 0x4015EC90)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40158160 -- ColCont2 offsets
// UPGRADED: mods -- ColCont2_IsParentObj is hookable
// UNRECOVERABLE: objPtr is only compared for equality, so its width and signedness are not in the
//   disassembly (the getPathColiGroupByType precedent).  CHOICE, with the definition as
//   tie-breaker: keep `int`, which is also what all three declarations already say.
// Return `bool` is derived, not chosen: 4015ECC8 `sltiu v0,v0,1` and 4015ECD0
// `daddu v0,zero,zero` are the only two writers of v0, so it is exactly 0 or 1.
inline bool ColCont2_IsParentObj(void* colCont2Ptr, int objPtr) {
    AOM_MOD_HOOK(ColCont2_IsParentObj, colCont2Ptr, objPtr);
    const ColCont2* colCont2 = static_cast<const ColCont2*>(colCont2Ptr);
    const int link = static_cast<int>(colCont2->linkActive);
    const int parent = static_cast<int>(colCont2->parentObj);
    if (link == 0 || parent == 0) {
        return false;
    }
    ::manager::LayoutClass* objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent)));
    return objPtr == static_cast<int>(objData->ownerObj.addr);
}

// Exact port of MotSpdCtrl_Update (RETAIL GAMECORE 0x4015E780)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40157CD0 -- character class offsets
// UPGRADED: mods -- MotSpdCtrl_Update is hookable
inline void MotSpdCtrl_Update(char* motWork, char* objData, float gameTimeScale) {
    AOM_MOD_HOOK(MotSpdCtrl_Update, motWork, objData, gameTimeScale);
    ::gamecore::MotSpdCtrlWork* const work = reinterpret_cast<::gamecore::MotSpdCtrlWork*>(motWork);
    int32_t configPtr = work->config;
    if (configPtr == 0)
        return;
    float* config = reinterpret_cast<float*>(static_cast<intptr_t>(configPtr));

    float timer = work->phase;
    if (timer > 0.0f) {
        // Determine decay rate based on phase
        float decayTime;
        if (timer >= MOTSPD_PI) {
            decayTime = config[1];  // first half: timeA
        } else {
            decayTime = config[2];  // second half: timeB
        }
        // A zero decay time (the speed block of a motion without one, e.g. Valus's down_l_*) divides
        // to max-float, so every step below must saturate as the EE does.
        using ::vu0::ps2_fadd;
        using ::vu0::ps2_fmul;
        using ::vu0::ps2_fsub;
        timer = ps2_fsub(timer, ps2_fmul(::vu0::ps2_div(MOTSPD_PI, decayTime), gameTimeScale));
        work->phase = timer;

        float outSpeed;
        if (work->restarted == 0 || timer >= MOTSPD_PI) {
            outSpeed = ::kernel::iosGetCosf(ps2_fmul(ps2_fmul(ps2_fadd(timer, 1.0f), 0.5f), work->savedSpeed));
            if (outSpeed < config[0]) {
                outSpeed = config[0];
            }
            work->restarted = 0;
        } else {
            const float rest = ps2_fsub(MOTSPD_TWO_PI, timer);
            const float phase = ps2_fsub(MOTSPD_PI, rest);
            outSpeed =
                ps2_fmul(ps2_fadd(ps2_fmul(work->restartSpeed, phase), ps2_fmul(config[0], rest)), MOTSPD_INV_PI);
        }
        outSpeed = ps2_fmul(work->scale, ps2_fmul(outSpeed, outSpeed));  // 0x4015e88c / 0x4015e89c
        ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(objData));
        cc->motionPlaySpeedRatio = ps2_fmul(outSpeed, outSpeed);
    } else if (timer < 0.0f) {
        // Timer expired: restore stored speed, deactivate
        work->phase = 0.0f;
        ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(objData));
        cc->motionPlaySpeedRatio = work->savedSpeed;
        work->restarted = 0;
        work->active = 0;
    }
}

// Exact port of IsDamaged (PREVIEW GAMECORE 0x40157F48):
// UPGRADED: mods -- IsDamaged is hookable
inline int32_t IsDamaged(void* obj, int32_t sheetType) {
    AOM_MOD_HOOK(IsDamaged, obj, sheetType);
    ::manager::DamageClass* const dmgClass = ::manager::GetDamageClass(static_cast<uint8_t*>(obj));  // 40157f58/5c/60
    int32_t state = static_cast<int32_t>(dmgClass->damageType);                                      // 40157f68
    if (state != 1)
        return 0;          // 40157f64/6c/70
    if (sheetType >= 0) {  // 40157f74
        int32_t actualType =
            ::manager::GetDamagerClassDamageSheetType(reinterpret_cast<uint8_t*>(dmgClass));  // 40157f7c/80
        if (actualType != sheetType)
            return 0;  // 40157f84/88
    }
    float damageAmt = dmgClass->damageAmount;  // 40157f78 / 8c
    return (0.0f < damageAmt) ? 1 : 0;    // 40157f90-a0
}

inline void MotSpdCtrl_Reset(char* motWork);

// Exact port of MotSpdCtrl_Init (PREVIEW GAMECORE 0x401581B8).
// UPGRADED: mods -- MotSpdCtrl_Init is hookable
inline void MotSpdCtrl_Init(char* motWork, int32_t configPtr) {
    AOM_MOD_HOOK(MotSpdCtrl_Init, motWork, configPtr);
    MotSpdCtrl_Reset(motWork);                                // 401581cc jal 0x401582C8
    reinterpret_cast<::gamecore::MotSpdCtrlWork*>(motWork)->config = configPtr;  // 401581d8 sw s1,20(s0)
}

// Forward declaration for MotSpdCtrl_Start's tail call, kept ABOVE the banner below on purpose:
// a declaration sitting between a banner and its definition makes the body invisible to the
// address-keyed censuses (check_lost_bodies.py reported 0x401581F0 as LOST when it sat there).
inline int32_t MotSpdCtrl_StartExt(float scaleFactor, char* motWork, char* objData);

// Exact port of MotSpdCtrl_Start (PREVIEW GAMECORE 0x401581F0):
// UPGRADED: mods -- MotSpdCtrl_Start is hookable
inline int32_t MotSpdCtrl_Start(char* motWork, char* objData) {
    AOM_MOD_HOOK(MotSpdCtrl_Start, motWork, objData);
    return MotSpdCtrl_StartExt(1.0f, motWork, objData);
}

// Exact port of MotSpdCtrl_StartExt (RETAIL GAMECORE 0x4015ED40)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40158210 -- character class offsets
// UPGRADED: mods -- MotSpdCtrl_StartExt is hookable
inline int32_t MotSpdCtrl_StartExt(float scaleFactor, char* motWork, char* objData) {
    AOM_MOD_HOOK(MotSpdCtrl_StartExt, scaleFactor, motWork, objData);
    ::gamecore::MotSpdCtrlWork* const work = reinterpret_cast<::gamecore::MotSpdCtrlWork*>(motWork);
    int32_t configPtr = work->config;
    if (configPtr == 0)
        return 0;
    float* config = reinterpret_cast<float*>(static_cast<intptr_t>(configPtr));
    work->scale = scaleFactor;
    if (config[1] == 0.0f) {
        if (config[2] == 0.0f)
            return 0;
    }
    const int32_t obj = static_cast<int32_t>(reinterpret_cast<intptr_t>(objData));
    if (work->active == 0) {
        work->active = 1;  // 40158268 (delay slot)
        ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40158264 jal
        float curSpeed = cc->motionPlaySpeedRatio;
        work->phase = MOTSPD_TWO_PI;
        work->savedSpeed = curSpeed;
        work->restarted = 0;
        return 1;
    } else {
        work->restarted = 1;          // 4015829c
        work->phase = MOTSPD_TWO_PI;  // 401582a4 (delay slot)
        ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 401582a0 jal
        work->restartSpeed = cc->motionPlaySpeedRatio;
        return 0;
    }
}

// Exact port of MotSpdCtrl_Reset (PREVIEW GAMECORE 0x401582C8):
// UPGRADED: mods -- MotSpdCtrl_Reset is hookable
inline void MotSpdCtrl_Reset(char* motWork) {
    AOM_MOD_HOOK(MotSpdCtrl_Reset, motWork);
    reinterpret_cast<::gamecore::MotSpdCtrlWork*>(motWork)->restarted = 0;
    reinterpret_cast<::gamecore::MotSpdCtrlWork*>(motWork)->active = 0;
    *reinterpret_cast<int32_t*>(motWork) = 0;
}

// Exact port of MotSpdCtrl_SetSpeed (RETAIL GAMECORE 0x4015EE08)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401582D8 -- character class offsets
// UPGRADED: mods -- MotSpdCtrl_SetSpeed is hookable
inline int32_t MotSpdCtrl_SetSpeed(float speed, char* motWork, char* objData) {
    AOM_MOD_HOOK(MotSpdCtrl_SetSpeed, speed, motWork, objData);
    int32_t configPtr = reinterpret_cast<::gamecore::MotSpdCtrlWork*>(motWork)->config;
    if (configPtr == 0)
        return 0;  // 401582e8/ec  lw v1,20(a0) / beq
    if (reinterpret_cast<::gamecore::MotSpdCtrlWork*>(motWork)->active != 0)
        return 0;  // 401582f4/f8  lbu v0,16(a0) / bnel -- active
    const int32_t obj = static_cast<int32_t>(reinterpret_cast<intptr_t>(objData));
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40158300 jal
    cc->motionPlaySpeedRatio = speed;
    return 1;  // 4015830c  addiu v0,zero,1
}

// Exact port of MotSpdCtrl_SetParam (PREVIEW GAMECORE 0x40158320)
// UPGRADED: mods -- MotSpdCtrl_SetParam is hookable
inline void MotSpdCtrl_SetParam(char* motWork, int32_t param) {
    AOM_MOD_HOOK(MotSpdCtrl_SetParam, motWork, param);
    reinterpret_cast<::gamecore::MotSpdCtrlWork*>(motWork)->config = param;
}

// Exact port of IsColStatus (RETAIL GAMECORE 0x4015EE58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40158328 -- character class offsets
// UPGRADED: mods -- IsColStatus is hookable
inline bool IsColStatus(const char* obj, uint64_t mask, uint64_t expected) {
    AOM_MOD_HOOK(IsColStatus, obj, mask, expected);
    if (!obj)
        return false;  // 40158348
    const int32_t objHandle = static_cast<int32_t>(reinterpret_cast<intptr_t>(obj));
    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));  // 40158350 jal
    ::manager::CharacterClass* const charClass = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));  // 4015835c jal
    // 40158364/6c: the +0x124 field is on the LAYOUT class (the jal's delay slot took the
    // PREVIOUS call's v0), and a zero there returns 0 before the status word is ever read.
    if (layoutClass->hasGeometryPointer == 0) {
        return false;
    }
    // 40158374: the status word is on the CHARACTER class.
    const uint64_t status = charClass->parentColAttr;
    return (status & mask) == expected;  // 40158378/7c
}

// Exact port of IsColStatusCUP (RETAIL GAMECORE 0x4015EED8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401583A8 -- character class offsets
// UPGRADED: mods -- IsColStatusCUP is hookable
inline bool IsColStatusCUP(const char* obj, uint64_t mask, uint64_t expected) {
    AOM_MOD_HOOK(IsColStatusCUP, obj, mask, expected);
    if (!obj)
        return false;  // 401583c8
    const int32_t objHandle = static_cast<int32_t>(reinterpret_cast<intptr_t>(obj));
    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));  // 401583d0 jal
    ::manager::CharacterClass* const charClass = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));  // 401583dc jal
    // 401583e0/e4: the +0x124 field is on the LAYOUT class (the jal's delay slot took the
    // PREVIOUS call's v0), and a zero there returns 0 before the status word is ever read.
    if (layoutClass->hasGeometryPointer == 0) {
        return false;
    }
    // 401583f4: the status word is on the CHARACTER class.
    const uint64_t status = charClass->parentColAttr;
    return (status & mask & expected) != 0;  // 401583f8/fc/40158400
}

// Exact port of IsGeoColStatus (PREVIEW GAMECORE 0x40158428)
// UNRECOVERABLE: the return WIDTH.  `sltiu v0,v0,1` @0x40158458 leaves 0 or 1 in a 64-bit v0 and
// every caller branches on it, so `bool` and `int64_t` are byte-identical in the binary.
// CHOOSING bool -- a choice, not a derivation; the tie-breaker is that the host call sites either
// branch on the result or widen it implicitly, so bool keeps every one of them unchanged.
uint64_t nico_GetGeometryPointerAttr(void* geo);
inline bool IsGeoColStatus(uint64_t geo, uint64_t mask, uint64_t expected) {
    // a0 is NOT a pre-resolved attribute: 0x4015843C `jal 0x40111700` with `daddu s1,a2,zero` in
    // the delay slot leaves a0 untouched, and the relocation names nico_GetGeometryPointerAttr
    // (sect=1, symBase 0x40111700).  A body that took the attribute would drop that call.
    return (nico_GetGeometryPointerAttr(reinterpret_cast<void*>(static_cast<std::uintptr_t>(geo))) & mask) ==
           expected;  // 40158444 / 4015844C / 40158458
}

// Exact port of DirectTurn_Reset (PREVIEW GAMECORE 0x40163080), 3 instructions:
// UPGRADED: mods -- DirectTurn_Reset is hookable
inline void DirectTurn_Reset(char* work) {
    AOM_MOD_HOOK(DirectTurn_Reset, work);
    DirectTurnWork* const turn = reinterpret_cast<DirectTurnWork*>(work);
    turn->unused_10 = 0;
    turn->unused_14 = 0;
}
}  // namespace gamecore
