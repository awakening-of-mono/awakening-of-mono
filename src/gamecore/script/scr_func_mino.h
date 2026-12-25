#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include <cmath>
#include "script_tasks/script_tasks_decls.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "scr_data_ctrl_work_struct.h"
#include "../../manager/geometry/geometry_pointer_struct.h"

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

namespace gamecore {

inline std::int32_t getNearPointPosUserPathWork(std::uint8_t* work, std::uint8_t* outPos, const std::uint8_t* refPos,
                                                std::int32_t attrMask,
                                                std::int32_t pointTypeId);  // path/user_path_work_retail.h
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

// Pulled in via call sites — declared elsewhere in the namespace.

// Exact port of SCRMinoCResetAddFlag (RETAIL GAMECORE 0x4016A200) -- retail-only; the name is
// in no preview table and preview 0x4016A200 is another function's `lwc1 f20` epilogue.
// UPGRADED: mods -- SCRMinoCResetAddFlag is hookable
// 7-instruction thunk: a1 = 0x4016A398 (`lui a1,0x4017` / `addiu a1,a1,-23656`), tail `j`
// @0x4016a214 relocs R_MIPS_26 sym.sect=0 'RequestCharacterMotionShiftFunc'.
inline void SCRMinoCResetAddFlag(void* obj) {
    AOM_MOD_HOOK(SCRMinoCResetAddFlag, obj);
    ::manager::RequestCharacterMotionShiftFunc(
        obj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::minoCResetAddFlag));
}

// Exact port of SCRConditionMinoCAddFlagChack (RETAIL GAMECORE 0x4016A220)
// UPGRADED: mods -- SCRConditionMinoCAddFlagChack is hookable
inline int32_t SCRConditionMinoCAddFlagChack(void* ctx) {
    AOM_MOD_HOOK(SCRConditionMinoCAddFlagChack, ctx);
    return static_cast<::gamecore::MinotaurCWork*>(::gamecore::GetSCRCharaAIWorkPtr(ctx))->addFlag;
}

// Exact port of SCRFuncMinoCSetPlayerInCorridorFlag (RETAIL GAMECORE 0x4016A260)
// UPGRADED: mods -- SCRFuncMinoCSetPlayerInCorridorFlag is hookable
//   Sets the player-in-corridor flag for MinoC to 1.
inline void SCRFuncMinoCSetPlayerInCorridorFlag(void* ctx) {
    AOM_MOD_HOOK(SCRFuncMinoCSetPlayerInCorridorFlag, ctx);
    static_cast<::gamecore::MinotaurCWork*>(::gamecore::GetSCRCharaAIWorkPtr(ctx))->playerInCorridorFlag = 1;
}

// Exact port of SCRFuncMinoCResetPlayerInCorridorFlag (RETAIL GAMECORE 0x4016A288)
// UPGRADED: mods -- SCRFuncMinoCResetPlayerInCorridorFlag is hookable
//   Clears the player-in-corridor flag for MinoC to 0.
//   Assembly: jal 0x194728; sw zero,16884(v0); jr ra
inline void SCRFuncMinoCResetPlayerInCorridorFlag(void* ctx) {
    AOM_MOD_HOOK(SCRFuncMinoCResetPlayerInCorridorFlag, ctx);
    static_cast<::gamecore::MinotaurCWork*>(::gamecore::GetSCRCharaAIWorkPtr(ctx))->playerInCorridorFlag = 0;
}

// Exact port of SCRFuncMinoCPlayerInCorridorFlagChack (RETAIL GAMECORE 0x4016A2A8)
// UPGRADED: mods -- SCRFuncMinoCPlayerInCorridorFlagChack is hookable
//   Returns the player-in-corridor flag for MinoC (Minotaur C variant).
//   Misspelling "Chack" is in the original symbol name.
inline uint32_t SCRFuncMinoCPlayerInCorridorFlagChack(void* ctx) {
    AOM_MOD_HOOK(SCRFuncMinoCPlayerInCorridorFlagChack, ctx);
    return static_cast<uint32_t>(
        static_cast<::gamecore::MinotaurCWork*>(::gamecore::GetSCRCharaAIWorkPtr(ctx))->playerInCorridorFlag);
}

// Exact port of SCRMinotourCResetWeaponCameraFlag (RETAIL GAMECORE 0x4016A2C8)
// UPGRADED: mods -- SCRMinotourCResetWeaponCameraFlag is hookable
// RETAIL-ONLY.
inline void SCRMinotourCResetWeaponCameraFlag(void* selfObj) {
    AOM_MOD_HOOK(SCRMinotourCResetWeaponCameraFlag, selfObj);
    ::manager::RequestCharacterMotionShiftFunc(
        selfObj,
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::gamecore::minoCSetWeaponCollision));  // 4016a2dc tail call
}

// Exact port of SCRFuncMinoCSetTemporaryTarget (RETAIL GAMECORE 0x401697A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401619B0 -- rays from the nearest user-path point, two-step 30 units out; the hit wall's attribute picks the distance (f12/f13/f14) and sets the wall-case words +0x41F0/+0x41F8/+0x41FC/+0x4204
// UPGRADED: mods -- SCRFuncMinoCSetTemporaryTarget is hookable
inline void SCRFuncMinoCSetTemporaryTarget(void* scrWork, float distOther, float distWallB, float distWallA,
                                           std::uint64_t attrMask, std::uint64_t attrValue) {
    AOM_MOD_HOOK(SCRFuncMinoCSetTemporaryTarget, scrWork, distOther, distWallB, distWallA, attrMask, attrValue);
    extern SCRDataCtrlWork* getSCRDataCtrlWork(void* param);
    using namespace vu0;

    // The 288-byte frame: sp+0x10 clip result (hit position at +0x50), sp+0x60 the callback's
    // {mask, value}, sp+0x70 path point, sp+0x80 target, sp+0x90 wall normal, sp+0xA0 attain
    // position, sp+0xB0 attain direction.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x120, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    std::uint8_t* const clip = sp + 0x10;
    std::uint64_t* const userArg = reinterpret_cast<std::uint64_t*>(sp + 0x60);
    std::uint8_t* const pathPoint = sp + 0x70;
    std::uint8_t* const target = sp + 0x80;
    std::uint8_t* const normal = sp + 0x90;
    std::uint8_t* const attainPos = sp + 0xa0;
    std::uint8_t* const attainDir = sp + 0xb0;

    ::gamecore::MinotaurCWork* const aiWork =
        static_cast<::gamecore::MinotaurCWork*>(::gamecore::GetSCRCharaAIWorkPtr(scrWork));
    ::gamecore::SCRDataCtrlWork* const dataCtrl = getSCRDataCtrlWork(scrWork);
    std::uint8_t* const pathWork = reinterpret_cast<std::uint8_t*>(&aiWork->scrDataCtrlWork10);
    ::manager::LayoutClass* const targetObj = dataCtrl->playerLayout.get();
    userArg[1] = attrValue;
    userArg[0] = attrMask;
    store(target, load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(targetObj->posPtr.addr))));
    // 0x40169838: the result is not tested; the rays start from the path point either way.
    getNearPointPosUserPathWork(pathWork, pathPoint, target, 1, -1);

    const std::int32_t clipParams =
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup));  // gcGlobalVar+0x238
    std::int32_t (*const wallThrough)(void*, void*) = aomcc_clip_ccdRecFn(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::WallThroughCallBack));

    if (::manager::ClipCollisionDirectCallBack(reinterpret_cast<std::int32_t*>(clip),
                                               reinterpret_cast<float*>(pathPoint), reinterpret_cast<float*>(target),
                                               clipParams, nullptr, nullptr, nullptr, wallThrough, userArg) == 0) {
        aiWork->wallCaseFlag = 0;
        return;
    }
    store(normal, load(::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(clip))));
    *reinterpret_cast<std::uint32_t*>(normal + 4) = 0;
    store(normal, normalize3(load(normal)));
    vec4f scale{};
    scale.x = 30.0f;
    store(attainPos, vmulbc_xyz_x(load(normal), scale));
    store(attainPos, vadd_xyz(load(target), load(attainPos)));
    *reinterpret_cast<float*>(attainPos + 0xc) = 1.0f;
    if (::manager::ClipCollisionDirectCallBack(reinterpret_cast<std::int32_t*>(clip),
                                               reinterpret_cast<float*>(attainPos), reinterpret_cast<float*>(target),
                                               clipParams, nullptr, nullptr, nullptr, wallThrough, userArg) == 0) {
        aiWork->wallCaseFlag = 0;
        return;
    }
    store(normal, load(::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(clip))));
    *reinterpret_cast<std::uint32_t*>(normal + 4) = 0;
    store(normal, normalize3(load(normal)));

    const std::uint64_t attr = ::manager::GetGeometryPointerCharColAttr(clip);
    const std::uint64_t wallClass = attr & ::manager::kCollisionAttrDpMask;
    std::int32_t wallCase;
    if (wallClass == (0x8000ULL << 34)) {
        scale.x = distWallA;
        wallCase = 2;
    } else if (wallClass == (0xc000ULL << 33)) {
        scale.x = distWallB;
        wallCase = 2;
    } else {
        scale.x = distOther;
        wallCase = 1;
    }
    store(attainPos, vmulbc_xyz_x(load(normal), scale));
    if (aiWork->wallCase != wallCase) {
        aiWork->wallCase = wallCase;
        if (aiWork->targetWallChange == 0) {
            aiWork->targetWallChange = 1;
        }
    }
    aiWork->atkWallEx = (wallClass == (0xa000ULL << 34)) ? 1 : 0;

    store(attainPos, vadd_xyz(load(clip + 0x40), load(attainPos)));
    *reinterpret_cast<float*>(attainPos + 0xc) = 1.0f;
    scale.x = -1.0f;
    store(attainDir, vmulbc_xyz_x(load(normal), scale));
    *reinterpret_cast<float*>(attainDir + 0xc) = 1.0f;
    setAttainmentPosAndDir(reinterpret_cast<std::intptr_t>(pathWork), attainPos, attainDir);
    aiWork->wallCaseFlag = 1;
}

}  // namespace gamecore
