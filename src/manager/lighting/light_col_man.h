#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>

#include "../../kernel/kernel.h"               // kernel::iosSprToMemDmaAdrCopy
#include "calc_light_layout_obj.h"             // manager::lightlayout::SetWorkFromGlobalLight
#include "../../kernel/math/vu0_intrinsics.h"  // vu0::load/store (lqc2/sqc2)
#include "light_col_man_struct.h"

namespace manager {

// Exact port of LoopExecAfterLightColMan (PREVIEW MANAGER 0x40273998)
// UPGRADED: mods -- LoopExecAfterLightColMan is hookable
inline void LoopExecAfterLightColMan() {
    AOM_MOD_HOOK(LoopExecAfterLightColMan);
    ::kernel::iosSprToMemDmaAdrCopy(lightColManWork(),  // MADR
                                    0xbdu,              // QWC count
                                    0x70000000u);       // SADR
    ::lightColMan() = cell::manager::lightColManWork;
}

// Exact port of InitLightColMan (PREVIEW MANAGER 0x40273938)
// UPGRADED: mods -- InitLightColMan is hookable
inline void InitLightColMan() {
    AOM_MOD_HOOK(InitLightColMan);
    constexpr uint32_t base = cell::manager::lightColManWork;  // sect13 0x4031B200 + 0x1960
    ::lightColMan() = base;                                    // sw s0 (jal delay slot)
    std::memset(lightColManWork(), 0, 0xBD0);
    ::manager::LightColMan* const baseObj = lightColManWork();
    ::kernel::isysInitGroup(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&baseObj->globalLightFreeGroup)));
    ::kernel::isysInitGroup(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&baseObj->globalLightGroup518)));
    ::kernel::isysInitGroup(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&baseObj->globalLightActiveGroup)));
    ::kernel::isysInitGroup(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&baseObj->gameLightFreeGroup)));
    ::kernel::isysInitGroup(
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&baseObj->gameLightActiveGroup)));  // j (tail call)
}

// Exact port of getColLightDebugSts (PREVIEW MANAGER 0x40273B40):
// UPGRADED: mods -- getColLightDebugSts is hookable
inline int32_t* getColLightDebugSts() {
    AOM_MOD_HOOK(getColLightDebugSts);
    return &colLightDebugSts();
}

// Exact port of GetLightColMan (PREVIEW MANAGER 0x40273928):
// UPGRADED: mods -- GetLightColMan is hookable
//   lui v1, 0x4031; jr ra; lw v0, 0x6a0(v1) (delay slot)
//   Returns *(int*)0x403106a0 — global light/collision manager pointer.
inline int32_t GetLightColMan() {
    AOM_MOD_HOOK(GetLightColMan);
    return reinterpret_cast<int32_t&>(::lightColMan());
}

// Exact port of TaskExecLightColMan (PREVIEW MANAGER 0x402739d8):
// UPGRADED: mods -- TaskExecLightColMan is hookable
inline void TaskExecLightColMan() {
    AOM_MOD_HOOK(TaskExecLightColMan);
    // lightColMan: global light-col-man work-block pointer (absolute deref, 1:1 model).
    reinterpret_cast<int32_t&>(::lightColMan()) = cell::manager::lightColManWork;  // sect13 0x4031B200 + 0x1960
}

int32_t globalLightCalcLightNum(uint8_t* param1, int32_t stageId);     // 0x40276540
void CalcColorParamDistantLight(uint8_t* lightWork);                   // 0x40276618
void CalcColorParamAmbientLight(uint8_t* lightWork);                   // 0x40276660
void ExchangeLWQuaternion(uint8_t* output, const uint8_t* quatInput);  // 0x402AF6D0

// Exact port of InitStageLightColMan (PREVIEW MANAGER 0x40273740)
// UPGRADED: mods -- InitStageLightColMan is hookable
inline void InitStageLightColMan(uint8_t* anglesHPB, const float* colourQuad, int32_t index) {
    AOM_MOD_HOOK(InitStageLightColMan, anglesHPB, colourQuad, index);
    ::manager::LightColMan* const work = ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(
        static_cast<uint32_t>(reinterpret_cast<int32_t&>(::lightColMan())));  // lw s1,1696(v0)
    ::manager::GlobalLightClass* const slot0 = &work->stageLight;             // addiu s0,s1,240
    uint8_t* const slot0Bytes = reinterpret_cast<uint8_t*>(slot0);

    vu0::vec4f colour = vu0::load(colourQuad);  // lqc2 vf5,0(a1)
    colour.x *= 255.0f;                         // vmulbc.xyz vf5,vf5,vf6.x, vf6.x = 0x437f0000
    colour.y *= 255.0f;
    colour.z *= 255.0f;  // the xyz mask leaves lane 3 as loaded

    vu0::vec4f angles = vu0::load(anglesHPB);  // lq v0,0(a0)
    const float angleLane0 = angles.x;
    angles.x = -angles.y;   // 400c3790 neg.s / 400c379c swc1 f0,16(sp)
    angles.y = angleLane0;  // 400c3794 swc1 f1,20(sp)

    switch (index) {
    case 0: {
        globalLightCalcLightNum(slot0Bytes, 26);
        slot0->flags |= kGlobalLightStageDistant0;
        slot0->slots[0].intensity = 1.0f;
        vu0::store(slot0->slots[0].color, colour);  // sq in the jal delay slot: stored before the call
        CalcColorParamDistantLight(slot0Bytes);
        ::kernel::GetQuaternionByDegEulerYXZ(slot0->slots[0].quaternion, angles.x, angles.y, angles.z);
        ExchangeLWQuaternion(slot0Bytes, slot0Bytes);
        slot0->slots[0].flags |= 0x40000u;
        break;
    }
    case 1:
    case 2: {
        globalLightCalcLightNum(slot0Bytes, 26);
        ::manager::GlobalLightSlot* const slot = (index == 1) ? &slot0->slots[1] : &slot0->slots[2];
        uint8_t* const slotBytes = reinterpret_cast<uint8_t*>(slot);
        slot0->flags |= ((index == 1) ? kGlobalLightStageDistant1 : kGlobalLightStageDistant2);
        slot->intensity = 1.0f;
        vu0::store(slot->color, colour);
        CalcColorParamDistantLight(slotBytes);
        ::kernel::GetQuaternionByDegEulerYXZ(slot->quaternion, angles.x, angles.y, angles.z);
        ExchangeLWQuaternion(slotBytes, slotBytes);
        break;
    }
    case 3: {
        std::memset(slot0, 0, 0x150);
        slot0->rate = 1.0f;
        slot0->flags |= 0x40000u;
        globalLightCalcLightNum(slot0Bytes, 25);
        slot0->ambientIntensity = 1.0f;
        vu0::store(slot0->ambientColor, colour);
        CalcColorParamAmbientLight(slot0Bytes);
        break;
    }
    default:
        break;  // 400c37b4 / 400c37d0 go straight to the epilogue
    }
}

}  // namespace manager

// Forward decl: ExecGlobalLightMan (0x40275c90) — real body in
// src/manager/lighting/exec_global_light_man.h (manager::, uint8_t*,uint8_t*->int32_t).
namespace manager {
int32_t ExecGlobalLightMan(uint8_t* lightMgr, uint8_t* stateMan);
}
// Pull in the faithful ExecGlobalLightMan body (+ applySortedGlobalLights sorted-light apply).
// This is the sole TU that odr-uses it (SetCameraReverbFlag below), so its inline comdat emits.
#include "exec_global_light_man.h"

inline bool aom_coopReverbFromThisView();  // link/bridges/coop_voice.h
inline void aom_coopReverbDiag();          // link/bridges/coop_voice.h

// Exact port of SetCameraReverbFlag (PREVIEW MANAGER 0x402739F0)
// UPGRADED: coop -- a frame drawing P2's half leaves the reverb bit as P1's camera set it
// UPGRADED: mods -- SetCameraReverbFlag is hookable
extern "C" inline void SetCameraReverbFlag(int32_t camCtxField) {
    AOM_MOD_HOOK(SetCameraReverbFlag, camCtxField);
    // camVec = camera-context vec4 at camCtx+0x140 (the int address, 1:1 deref).
    int32_t* camVec = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(camCtxField));

    // lightMan = cell lightColMan (light-col-man work block).
    ::manager::LightColMan* lightMan =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(::lightColMan());  // 400c3a04 lw s1,1696(v0)

    // Read the camera vec4 before any store (lq v1,0(a0)).
    int32_t camX = camVec[0];
    int32_t camY = camVec[1];
    int32_t camZ = camVec[2];
    int32_t camW = camVec[3];

    lightMan->initRadiusSq = 0.0f;                             // sw zero,16(s1)
    reinterpret_cast<int32_t&>(lightMan->position[0]) = camX;  // sq v1,0(s1)
    reinterpret_cast<int32_t&>(lightMan->position[1]) = camY;
    reinterpret_cast<int32_t&>(lightMan->position[2]) = camZ;
    reinterpret_cast<int32_t&>(lightMan->position[3]) = camW;
    lightMan->radiusSq = lightMan->initRadiusSq;
    lightMan->position[3] = 1.0f;
    lightMan->outsideFlag = 0;
    lightMan->workLightCount = 0;

    int32_t activeCount =
        ::manager::ExecGlobalLightMan(reinterpret_cast<uint8_t*>(lightMan), reinterpret_cast<uint8_t*>(lightMan));

    const bool fromView = ::aom_coopReverbFromThisView();
    if (fromView)
        ::kernel::soundSetRevMode(1, 1);  // 400c3a3c/40/44 -- a0=1, a1=1: clears bit 0

    if (fromView && 0 < activeCount) {
        int32_t a0_name = static_cast<int32_t>(lightMan->activeLights[0].get()->name.addr);
        int32_t cmp = std::strncmp(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(a0_name)),
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::strReverbOffPrefix)), 6);
        if (cmp != 0) {
            ::kernel::soundSetRevMode(0, 1);  // 400c3a68/70/74 -- a0=0, a1=1: sets bit 0
        }
    }
    ::aom_coopReverbDiag();
}
