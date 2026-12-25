#pragma once

#include "../ios/isys_accessors.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include <cmath>
#include <malloc.h>                                // alloca: the host form of `subu sp,sp,v0`
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector (KERNEL 0x40033050)
#include "../ai/ai_debug.h"                        // SetKiteAdvertiseStartFlag / GetKiteAdvertiseStartFlag
#include "../ai/ai_util/animal_work_struct.h"
#include "../path/user_path_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../ai/small_manager_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
::gamecore::PassageWork* getPassageWork(void* pathWork, uint32_t index);
void* getPointDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);
extern void updateUserPathWork(std::uintptr_t ownerObj, std::uintptr_t pathWorkAddr);
// Exact port of nico_SmallKiteAdvertiseStart (RETAIL GAMECORE 0x401A9110)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40198CB0 -- 0x920 kite work; waits for the advertise start flag, allocates its own user path work into +0x360 and waits for its first point
// UPGRADED: mods -- nico_SmallKiteAdvertiseStart is hookable
inline void nico_SmallKiteAdvertiseStart() {
    AOM_MOD_HOOK(nico_SmallKiteAdvertiseStart);
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    void* const selfp = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(self)));
    void* const handle = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
        static_cast<std::uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x953))));
    ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)))->ownedMemory =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(handle));
    ::manager::CharaCtrlResetCtrlStatus(selfp);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(selfp);
    ::manager::ScriptCharacterClass* const container =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
    const std::uintptr_t work = reinterpret_cast<std::uintptr_t>(_SCRMallocAlign(handle, 0x920, 0x10));
    ::gamecore::KiteWork* const workObj = reinterpret_cast<::gamecore::KiteWork*>(work);
    container->aiWork.addr = static_cast<std::uint32_t>(work);
    ::manager::CharaCtrlResetCtrlStatus(selfp);
    std::int32_t* const kitePathWork = &workObj->kitePathWork.animalId;
    const std::uintptr_t scriptClass = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self))));
    const std::uint32_t initData = static_cast<std::uint32_t>(
        getEditWorkInitData(reinterpret_cast<const ::manager::ScriptClassHeader*>(scriptClass)->editWorkDef));
    workObj->editWorkInitData.addr = initData;
    SetKiteAdvertiseStartFlag(0);
    ::manager::SetLayoutObjAccessSwitch(self, 0);
    while (GetKiteAdvertiseStartFlag() == 0)
        scrRun();
    AI_InitAnimalWork(work, ::gamecore::kAnimalKiteAdvertise);
    ::initKiteAnimalWorkStructure(work);
    const float* const init =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(workObj->editWorkInitData.addr));
    Kite_InitKiteAdvertisePathWork(init[0xE8 / 4], init[0xE4 / 4], kitePathWork, self);
    Kite_SetAnimalID_KitePathWork(kitePathWork, 6);
    ::resolveSetupRecordScale(work);
    ::manager::setCharacterObjCollisionProcFlag(reinterpret_cast<uint8_t*>(selfp), 0);

    std::uint32_t* const pathCell = &workObj->userPathWork.addr;
    for (;;) {
        *pathCell = static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, 0x3C60, 16)));
        if (*pathCell != 0)
            break;
        scrRun();
    }
    ::manager::SetLayoutObjAccessSwitch(self, 1);
    const float* const init2 =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(workObj->editWorkInitData.addr));
    createUserPathWork(init2[0xE8 / 4], init2[0xE4 / 4], static_cast<std::uintptr_t>(static_cast<std::uint32_t>(self)),
                       *pathCell, 3);
    setForceRouteAttrPathWork(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(*pathCell)), 1);
    setStabilizeYPathWork(static_cast<int>(*pathCell), 1);
    setUserPathMode(static_cast<int>(*pathCell), 1);
    setRouteColCheckPathWork(static_cast<int>(*pathCell), 0);
    setSearchRouteMaxAngle(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(*pathCell)),
                           3.14159250f);                         // 0x40490FDA
    setRouteMinAngle(static_cast<int>(*pathCell), 0.34906584f);  // 0x3EB2B8C2
    ::setupAnimalLayout(work);
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::Kite_FreeUserPathWork),
        static_cast<std::uint32_t>(work));
    for (;;) {
        updateUserPathWork(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(self)), *pathCell);
        void* const pathWork = reinterpret_cast<void*>(static_cast<std::uintptr_t>(*pathCell));
        ::gamecore::UserPathWork* const pathWorkObj = reinterpret_cast<::gamecore::UserPathWork*>(pathWork);
        const ::gamecore::PassageWork* const passage = getPassageWork(pathWork, 0);
        if (getPointDataByAreaIdx(pathWorkObj, static_cast<uint32_t>(passage->pointIdx), passage->areaIdx) != nullptr)
            break;
        scrRun();
    }
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::smallKiteFrameBody))),
                                reinterpret_cast<void*>(work));
}

// Exact port of KiteSpecial_SetNewPathPoint (RETAIL GAMECORE 0x401ABC58)
// UPGRADED: mods -- KiteSpecial_SetNewPathPoint is hookable
//   Computes a new kite path point with distance-based interpolation and constraints.
//   Uses VU0 vector math for distance calculations and normalization.
//   RETAIL-ONLY: not present in preview build
inline void KiteSpecial_SetNewPathPoint(float* outPos, void* specialLayout, ::gamecore::KitePathWork* kiteWork,
                                        float* targetPos) {
    AOM_MOD_HOOK(KiteSpecial_SetNewPathPoint, outPos, specialLayout, kiteWork, targetPos);
    using namespace ::vu0;
    // 401ABC88 `jal 0x401AB858` with a0 UNTOUCHED since entry (401ABC7C only COPIES it into
    // s0), a1 = `addiu a1,v0,496` from 401ABC60, a2 = the incoming a2.
    ::computeRandomGridOffset(outPos, &kiteWork->specialLayout, kiteWork);
    const float* const basePos = kiteWork->layout.pos;  // s1

    alignas(16) float delta[4];                                                // sp+0
    store(delta, vmove_xyz(load(outPos), vsub(load(outPos), load(basePos))));  // vsub.xyz: w is outPos.w
    const float deltaY = delta[1];                                             // f22
    delta[1] = 0.0f;
    alignas(16) float flat[4];  // sp+16
    std::memcpy(flat, delta, 16);
    const float dist = vsqrt(dot3(load(delta), load(delta)));  // 401abcc4 vsqrt Q,vf7w

    const float distThreshold = kiteWork->layout.radius;  // f21
    if (distThreshold < dist) {                           // 401abcd8
        // 401abcf8 c.olt.s f1,f20 with f1 = sp+4 (zeroed): keep thr - 50 only when it is above 0.
        float interpDist = ps2_fsub(distThreshold, 50.0f);
        if (!(delta[1] < interpDist))
            interpDist = ps2_fmul(distThreshold, 0.5f);
        // 401abd28 mov.s f16,f21: the fifth argument is the threshold, not the distance.
        const float t = AI_GetInterRatio(::kernel::iosGetRandom(), 0.0f, 1.0f, interpDist, distThreshold);
        const vec4f dir = normalize3(load(flat));  // 401abd4c vrsqrt + vmulq.xyz
        store(flat, dir);
        const vec4f step = vmulbc_x(dir, qmtc2(t));  // 401abd6c vmulbc.xyzw.x, sp+32
        outPos[0] = ps2_fadd(basePos[0], step.x);
        outPos[2] = ps2_fadd(basePos[2], step.z);
    }

    const float negY = -kiteWork->layout.halfHeight;
    if (deltaY < negY)
        outPos[1] = ps2_fadd(basePos[1], negY);

    // 401abdd4 vsqrt; 401abdec c.olt.s f1,f0: a point FARTHER than 30 from the target is pulled
    // back onto the 30 sphere, along target->point; vadd.xyz keeps the target's w.
    const vec4f toPoint = vsub(load(targetPos), load(outPos));
    if (30.0f < vsqrt(dot3(toPoint, toPoint))) {
        vec4f dir = normalize3(vmove_xyz(load(outPos), vsub(load(outPos), load(targetPos))));  // 401abe1c
        dir = vmulbc_x(dir, qmtc2(30.0f));                                                     // vmulbc.xyzw.x
        store(outPos, vadd_xyz(load(targetPos), dir));
    }
}

inline void AI_InitAnimalLayout(float* work);  // ai/ai_util/velocity2_and_animal_layout.h

// Exact port of Kite_InitSpecialPathWork (RETAIL GAMECORE 0x401AC538)
// UPGRADED: mods -- Kite_InitSpecialPathWork is hookable
inline void Kite_InitSpecialPathWork(float* layout) {
    AOM_MOD_HOOK(Kite_InitSpecialPathWork, layout);
    AI_InitAnimalLayout(layout);
}

// Exact port of Kite_SetPathOfs (RETAIL GAMECORE 0x401AC900)
// UPGRADED: mods -- Kite_SetPathOfs is hookable
//   RETAIL-ONLY: not present in preview build
inline void Kite_SetPathOfs(::gamecore::KitePathWork* kiteWork, const float* pathOfs) {
    AOM_MOD_HOOK(Kite_SetPathOfs, kiteWork, pathOfs);
    // The source is read once per destination.
    KitePathWork* const pw = kiteWork;
    vu0::store(pw->childOfs, vu0::load(pathOfs));
    vu0::store(pw->leaderOfs, vu0::load(pathOfs));
}

}  // namespace gamecore
inline void AI_SetAnimalLayout(float radius, float halfHeight, float* layout,
                               const float* pos);  // ai/ai_util/animal_ai_setup.h, global scope
namespace gamecore {

// Exact port of Kite_SetSpecialPathLayout (RETAIL GAMECORE 0x401AC918)
// UPGRADED: mods -- Kite_SetSpecialPathLayout is hookable
inline void Kite_SetSpecialPathLayout(float radius, float halfHeight, ::gamecore::KitePathWork* kitePathWork,
                                      const float* pos) {
    AOM_MOD_HOOK(Kite_SetSpecialPathLayout, radius, halfHeight, kitePathWork, pos);
    ::AI_SetAnimalLayout(radius, halfHeight, kitePathWork->specialLayout.pos, pos);
}

// Exact port of Kite_SucceedKitePathWork (RETAIL GAMECORE 0x401AC930)
// UPGRADED: mods -- Kite_SucceedKitePathWork is hookable
inline void Kite_SucceedKitePathWork(::gamecore::KitePathWork* destPathWork,
                                     const ::gamecore::KitePathWork* srcPathWork) {
    AOM_MOD_HOOK(Kite_SucceedKitePathWork, destPathWork, srcPathWork);
    std::memcpy(destPathWork->childPoints, srcPathWork->childPoints, sizeof(KitePathWork::childPoints));
}

// Exact port of KiteGroundInitFunc (RETAIL GAMECORE 0x401A9360)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40198E48 -- small animal type entries 0x30 -> 0x34
// UPGRADED: mods -- KiteGroundInitFunc is hookable
inline void* KiteGroundInitFunc(uint32_t* outPos, uintptr_t outQuat, uintptr_t outGeometry, uintptr_t layoutPoint,
                                uintptr_t loadedCount) {
    AOM_MOD_HOOK(KiteGroundInitFunc, outPos, outQuat, outGeometry, layoutPoint, loadedCount);
    const std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                        ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                        ->dataAdrs;

    float direction[4] = {};
    direction[1] = -1.0f;

    if (tableBase == 0)
        return nullptr;
    if (layoutPoint == 0)
        return nullptr;

    uintptr_t p4 = layoutPoint;
    int16_t index;
    float scatter;

    if ((reinterpret_cast<LayoutPoint*>(p4)->flags & 1) != 0 && loadedCount == 0) {
        scatter = 0.0f;
        index = reinterpret_cast<LayoutPoint*>(p4)->animalType;
    } else {
        index = reinterpret_cast<LayoutPoint*>(p4)->animalType;
        scatter = ::kernel::ps2mem::ps2ptr<SmallAnimalType>(static_cast<std::uint32_t>(index * 0x34 + tableBase))
                      ->scatterRadius;
    }

    int result = AI_GetGeometryPointerOfLayout(
        reinterpret_cast<uint8_t*>(outGeometry), reinterpret_cast<uint8_t*>(layoutPoint),
        reinterpret_cast<uint8_t*>(direction),
        scatter * ::kernel::ps2mem::ps2ptr<SmallAnimalType>(static_cast<std::uint32_t>(index * 0x34 + tableBase))
                      ->scatterInnerScale,
        scatter, reinterpret_cast<LayoutPoint*>(p4)->halfHeight);

    if (result != 0) {
        outPos[0] = reinterpret_cast<const uint32_t*>(::ZeroPoint)[0];
        outPos[1] = reinterpret_cast<const uint32_t*>(::ZeroPoint)[1];
        outPos[2] = reinterpret_cast<const uint32_t*>(::ZeroPoint)[2];
        outPos[3] = reinterpret_cast<const uint32_t*>(::ZeroPoint)[3];

        float rnd = ::kernel::iosGetRandom();
        int16_t angleFixed =
            static_cast<int16_t>(static_cast<int32_t>((rnd * 3.1415925f + rnd * 3.1415925f) * 32768.0f / 3.1415925f));
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(outQuat), angleFixed,
                                                             ::YUnitVector);
    }
    // 401A94B8 `daddu v0,s0,zero` -- the callee's v0 is returned unchanged.
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<uint32_t>(result)));
}

}  // namespace gamecore
