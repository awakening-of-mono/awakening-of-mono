#pragma once
#include "scr_func_decls.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"

namespace manager {
const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}

namespace gamecore {

inline std::int32_t getNearPointPosUserPathWork(std::uint8_t* work, std::uint8_t* outPos, const std::uint8_t* refPos,
                                                std::int32_t attrMask,
                                                std::int32_t pointTypeId);  // path/user_path_work_retail.h

// Exact port of MinoBWallThroughCallBack (RETAIL GAMECORE 0x40168E10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40160E90 -- mask and value come from the caller's user argument instead of 0x7C000000 / 0x64000000
// UPGRADED: mods -- MinoBWallThroughCallBack is hookable
inline bool MinoBWallThroughCallBack(int32_t collResult, const uint64_t* maskValue) {
    AOM_MOD_HOOK(MinoBWallThroughCallBack, collResult, maskValue);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));
    return ((flags & maskValue[0]) ^ maskValue[1]) == 0;
}

// Exact port of minoBRealColJudgeFunc (RETAIL GAMECORE 0x40168D80)
// Name invented: not in the binary
// UPGRADED: mods -- minoBRealColJudgeFunc is hookable
inline bool minoBRealColJudgeFunc(int32_t collResult) {
    AOM_MOD_HOOK(minoBRealColJudgeFunc, collResult);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));
    return (flags & ::manager::kCollisionAttrPath) == 0;  // 0x40168D94 ori 0x8000; dsll32 14
}

// Exact port of MinoAWallThroughCallBack (RETAIL GAMECORE 0x401694C0), unnamed FUN_401694c0
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40161320 -- the same 13 instructions at the retail address
// UPGRADED: mods -- MinoAWallThroughCallBack is hookable
inline bool MinoAWallThroughCallBack(int32_t collResult) {
    AOM_MOD_HOOK(MinoAWallThroughCallBack, collResult);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));
    return (flags & ::manager::kCollisionAttrActionMask) == ::manager::kCollisionActFallWall;
}

// Exact port of WallThroughCallBack (RETAIL GAMECORE 0x4016A0C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40161978 -- mask and value come from the caller's user argument; the bridge rays use it too (preview MinoCBridgeColCallBack)
// UPGRADED: mods -- WallThroughCallBack is hookable
inline bool WallThroughCallBack(int32_t collResult, const uint64_t* maskValue) {
    AOM_MOD_HOOK(WallThroughCallBack, collResult, maskValue);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));
    return ((flags & maskValue[0]) ^ maskValue[1]) == 0;
}

extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

// Exact port of SCRFuncMinoASetTemporaryTarget (RETAIL GAMECORE 0x401691D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40161358 -- rays start from the nearest user-path point (two-step, 30 units out along the first wall), else from the boss; f13 adds a Y offset
// UPGRADED: mods -- SCRFuncMinoASetTemporaryTarget is hookable
inline void SCRFuncMinoASetTemporaryTarget(void* scrWork, float distance, float yOffset) {
    AOM_MOD_HOOK(SCRFuncMinoASetTemporaryTarget, scrWork, distance, yOffset);
    using namespace vu0;

    // The 256-byte frame: sp+0x10 clip result (hit position at +0x50), sp+0x60 path point, sp+0x70
    // target, sp+0x80 attain position, sp+0x90 attain direction, sp+0xA0 wall normal.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x100, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    std::uint8_t* const clip = sp + 0x10;
    std::uint8_t* const pathPoint = sp + 0x60;
    std::uint8_t* const target = sp + 0x70;
    std::uint8_t* const attainPos = sp + 0x80;
    std::uint8_t* const attainDir = sp + 0x90;
    std::uint8_t* const normal = sp + 0xa0;

    std::uint8_t* const aiWork = static_cast<std::uint8_t*>(GetSCRCharaAIWorkPtr(scrWork));
    ::gamecore::SCRDataCtrlWork* const dataCtrl = getSCRDataCtrlWork(scrWork);
    std::uint8_t* const pathWork = aiWork + 16;
    ::manager::LayoutClass* const targetObj = dataCtrl->playerLayout.get();
    store(target, load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(targetObj->posPtr.addr))));

    const std::int32_t clipParams =
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup));  // gcGlobalVar+0x238
    std::int32_t (*const wallThrough)(void*, void*) = aomcc_clip_ccdRecFn(::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::gamecore::MinoAWallThroughCallBack));  // 4016925c

    bool hit;
    if (getNearPointPosUserPathWork(pathWork, pathPoint, target, 1, -1) != 0) {
        if (::manager::ClipCollisionDirectCallBack(
                reinterpret_cast<std::int32_t*>(clip), reinterpret_cast<float*>(pathPoint),
                reinterpret_cast<float*>(target), clipParams, nullptr, nullptr, nullptr, wallThrough, nullptr) == 0) {
            return;
        }
        store(normal,
              load(::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(clip))));
        *reinterpret_cast<std::uint32_t*>(normal + 4) = 0;
        store(normal, normalize3(load(normal)));
        vec4f scale{};
        scale.x = 30.0f;
        store(attainPos, vmulbc_xyz_x(load(normal), scale));
        store(attainPos, vadd_xyz(load(target), load(attainPos)));
        *reinterpret_cast<float*>(attainPos + 0xc) = 1.0f;
        hit = ::manager::ClipCollisionDirectCallBack(
                  reinterpret_cast<std::int32_t*>(clip), reinterpret_cast<float*>(attainPos),
                  reinterpret_cast<float*>(target), clipParams, nullptr, nullptr, nullptr, wallThrough, nullptr) != 0;
    } else {
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<std::uint8_t*>(scrWork));
        hit = ::manager::ClipCollisionDirectCallBack(
                  reinterpret_cast<std::int32_t*>(clip),
                  reinterpret_cast<float*>(static_cast<std::uintptr_t>(layout->posPtr.addr)),
                  reinterpret_cast<float*>(target), clipParams, nullptr, nullptr, nullptr, wallThrough, nullptr) != 0;
    }
    if (!hit) {
        return;
    }

    store(normal, load(::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(clip))));
    *reinterpret_cast<std::uint32_t*>(normal + 4) = 0;
    store(normal, normalize3(load(normal)));
    vec4f scale{};
    scale.x = distance;
    store(attainPos, vmulbc_xyz_x(load(normal), scale));
    store(attainPos, vadd_xyz(load(clip + 0x40), load(attainPos)));
    *reinterpret_cast<float*>(attainPos + 0xc) = 1.0f;
    *reinterpret_cast<float*>(attainPos + 4) = *reinterpret_cast<const float*>(attainPos + 4) + yOffset;
    scale.x = -1.0f;
    store(attainDir, vmulbc_xyz_x(load(normal), scale));
    *reinterpret_cast<float*>(attainDir + 0xc) = 1.0f;
    setAttainmentPosAndDir(reinterpret_cast<std::intptr_t>(pathWork), attainPos, attainDir);
}

// Exact port of SCRFuncMinoBSetTemporaryTarget (RETAIL GAMECORE 0x401687B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40160EC8 -- as SCRFuncMinoASetTemporaryTarget, and a3/t0 (attribute mask, value) go to the wall-through callback as its user argument
// UPGRADED: mods -- SCRFuncMinoBSetTemporaryTarget is hookable
inline void SCRFuncMinoBSetTemporaryTarget(void* scrWork, float distance, float yOffset, std::uint64_t attrMask,
                                           std::uint64_t attrValue) {
    AOM_MOD_HOOK(SCRFuncMinoBSetTemporaryTarget, scrWork, distance, yOffset, attrMask, attrValue);
    using namespace vu0;

    // The 272-byte frame: sp+0x10 clip result (hit position at +0x50), sp+0x60 the callback's
    // {mask, value}, sp+0x70 path point, sp+0x80 target, sp+0x90 attain position, sp+0xA0 attain
    // direction, sp+0xB0 wall normal.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x110, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    std::uint8_t* const clip = sp + 0x10;
    std::uint64_t* const userArg = reinterpret_cast<std::uint64_t*>(sp + 0x60);
    std::uint8_t* const pathPoint = sp + 0x70;
    std::uint8_t* const target = sp + 0x80;
    std::uint8_t* const attainPos = sp + 0x90;
    std::uint8_t* const attainDir = sp + 0xa0;
    std::uint8_t* const normal = sp + 0xb0;

    std::uint8_t* const aiWork = static_cast<std::uint8_t*>(GetSCRCharaAIWorkPtr(scrWork));
    ::gamecore::SCRDataCtrlWork* const dataCtrl = getSCRDataCtrlWork(scrWork);
    std::uint8_t* const pathWork = aiWork + 16;
    ::manager::LayoutClass* const targetObj = dataCtrl->playerLayout.get();
    store(target, load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(targetObj->posPtr.addr))));
    userArg[0] = attrMask;
    userArg[1] = attrValue;

    const std::int32_t clipParams =
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup));  // gcGlobalVar+0x238
    std::int32_t (*const wallThrough)(void*, void*) = aomcc_clip_ccdRecFn(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::MinoBWallThroughCallBack));

    bool hit;
    if (getNearPointPosUserPathWork(pathWork, pathPoint, target, 1, -1) != 0) {
        if (::manager::ClipCollisionDirectCallBack(
                reinterpret_cast<std::int32_t*>(clip), reinterpret_cast<float*>(pathPoint),
                reinterpret_cast<float*>(target), clipParams, nullptr, nullptr, nullptr, wallThrough, userArg) == 0) {
            return;
        }
        store(normal,
              load(::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(clip))));
        *reinterpret_cast<std::uint32_t*>(normal + 4) = 0;
        store(normal, normalize3(load(normal)));
        vec4f scale{};
        scale.x = 30.0f;
        store(attainPos, vmulbc_xyz_x(load(normal), scale));
        store(attainPos, vadd_xyz(load(target), load(attainPos)));
        *reinterpret_cast<float*>(attainPos + 0xc) = 1.0f;
        hit = ::manager::ClipCollisionDirectCallBack(
                  reinterpret_cast<std::int32_t*>(clip), reinterpret_cast<float*>(attainPos),
                  reinterpret_cast<float*>(target), clipParams, nullptr, nullptr, nullptr, wallThrough, userArg) != 0;
    } else {
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<std::uint8_t*>(scrWork));
        hit = ::manager::ClipCollisionDirectCallBack(
                  reinterpret_cast<std::int32_t*>(clip),
                  reinterpret_cast<float*>(static_cast<std::uintptr_t>(layout->posPtr.addr)),
                  reinterpret_cast<float*>(target), clipParams, nullptr, nullptr, nullptr, wallThrough, userArg) != 0;
    }
    if (!hit) {
        return;
    }

    store(normal, load(::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(clip))));
    *reinterpret_cast<std::uint32_t*>(normal + 4) = 0;
    store(normal, normalize3(load(normal)));
    vec4f scale{};
    scale.x = distance;
    store(attainPos, vmulbc_xyz_x(load(normal), scale));
    store(attainPos, vadd_xyz(load(clip + 0x40), load(attainPos)));
    *reinterpret_cast<float*>(attainPos + 0xc) = 1.0f;
    *reinterpret_cast<float*>(attainPos + 4) = *reinterpret_cast<const float*>(attainPos + 4) + yOffset;
    scale.x = -1.0f;
    store(attainDir, vmulbc_xyz_x(load(normal), scale));
    *reinterpret_cast<float*>(attainDir + 0xc) = 1.0f;
    setAttainmentPosAndDir(reinterpret_cast<std::intptr_t>(pathWork), attainPos, attainDir);
}

}  // namespace gamecore
