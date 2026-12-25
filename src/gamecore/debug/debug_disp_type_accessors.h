#pragma once

#include <cstdint>
#include <cstring>

namespace manager {
uint32_t ExecObjectAnimation(int64_t obj, uint32_t param2, float f12, float f13);
}

namespace gamecore {

// Exact port of getDebugDispType (PREVIEW GAMECORE 0x4013C328).
// UPGRADED: mods -- getDebugDispType is hookable
static int getDebugDispType() {
    AOM_MOD_HOOK(getDebugDispType);
    return 0;
}

// Exact port of getDebugMotionStop (PREVIEW GAMECORE 0x4013C330):
// UPGRADED: mods -- getDebugMotionStop is hookable
static int getDebugMotionStop() {
    AOM_MOD_HOOK(getDebugMotionStop);
    return 0;
}

// Exact port of getDebugScrDataPrintf (PREVIEW GAMECORE 0x4013C338)
// UPGRADED: mods -- getDebugScrDataPrintf is hookable
static int getDebugScrDataPrintf() {
    AOM_MOD_HOOK(getDebugScrDataPrintf);
    return 0;
}

// Exact port of getDebugParentAttrReset (PREVIEW GAMECORE 0x4013C350):
// UPGRADED: mods -- getDebugParentAttrReset is hookable
static int getDebugParentAttrReset() {
    AOM_MOD_HOOK(getDebugParentAttrReset);
    return 0;
}

// Exact port of getDebugTrigerPrintf (PREVIEW GAMECORE 0x4013C358):
// UPGRADED: mods -- getDebugTrigerPrintf is hookable
static int getDebugTrigerPrintf() {
    AOM_MOD_HOOK(getDebugTrigerPrintf);
    return 0;
}

// Exact port of getDebugViewDisp (PREVIEW GAMECORE 0x4013C360):
// UPGRADED: mods -- getDebugViewDisp is hookable
static int getDebugViewDisp() {
    AOM_MOD_HOOK(getDebugViewDisp);
    return 0;
}

// Exact port of GetDebugDispType (PREVIEW GAMECORE 0x4013C368).
// UPGRADED: mods -- GetDebugDispType is hookable
inline int GetDebugDispType() {
    AOM_MOD_HOOK(GetDebugDispType);
    return 0;
}

// Exact port of GetDebugMotionStop (PREVIEW GAMECORE 0x4013C370).
// UPGRADED: mods -- GetDebugMotionStop is hookable
inline int GetDebugMotionStop() {
    AOM_MOD_HOOK(GetDebugMotionStop);
    return 0;
}

// Exact port of GetDebugScrDataPrintf (PREVIEW GAMECORE 0x4013C378).
// UPGRADED: mods -- GetDebugScrDataPrintf is hookable
inline int GetDebugScrDataPrintf() {
    AOM_MOD_HOOK(GetDebugScrDataPrintf);
    return 0;
}

// Exact port of GetDebugViewDisp (PREVIEW GAMECORE 0x4013C380).
// UPGRADED: mods -- GetDebugViewDisp is hookable
inline int GetDebugViewDisp() {
    AOM_MOD_HOOK(GetDebugViewDisp);
    return 0;
}

// Exact port of _SCRPlayLWSWithTargetAttackedPoint (RETAIL GAMECORE 0x401417C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013BC80 -- script-anim sequence block offsets; returns the object
// UPGRADED: mods -- _SCRPlayLWSWithTargetAttackedPoint is hookable
inline uint32_t _SCRPlayLWSWithTargetAttackedPoint(uint32_t animObjDef, void* targetObj) {
    AOM_MOD_HOOK(_SCRPlayLWSWithTargetAttackedPoint, animObjDef, targetObj);
    const int32_t attackPoint = static_cast<int32_t>(
        reinterpret_cast<uintptr_t>(&::manager::GetDamageClass(static_cast<uint8_t*>(targetObj))->hitGeometryPointer));

    const float* const plane = ::manager::GetGeometryPointerSurfacePlane(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(attackPoint)));

    alignas(16) float upVector[4];  // sp+0x00
    ::kernel::iosGetArbitraryUpVectorElement(upVector, plane);

    alignas(16) float quatZY[4];  // sp+0x10 (vf12)
    ::kernel::GetQuaternionByAxisDirZY(quatZY, upVector, plane);

    alignas(16) float gpQuat[4];  // sp+0x20 (vf11)
    ::manager::GetGeometryPointerQuaternion(
        gpQuat, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(attackPoint)));

    vu0::vec4f vf11 = {gpQuat[0], gpQuat[1], gpQuat[2], gpQuat[3]};
    const vu0::vec4f vf5 = vu0::vsubbc_w(vu0::VF00, vu0::VF00);  // vf5.x = -1
    vf11 = vu0::vmulbc_xyz_x(vf11, vf5);                         // .xyz *= -1, .w kept
    const vu0::vec4f vf12 = {quatZY[0], quatZY[1], quatZY[2], quatZY[3]};

    const vu0::vec4f result = vu0::quat_mul(vf12, vf11);

    static thread_local const std::uintptr_t s_lwsQuatScratch = ::kernel::ps2mem::createPartition(16, 0x40);
    float* const lwsQuat = reinterpret_cast<float*>(s_lwsQuatScratch);
    lwsQuat[0] = result.x;
    lwsQuat[1] = result.y;
    lwsQuat[2] = result.z;
    lwsQuat[3] = result.w;

    alignas(16) uint32_t desc[11];
    desc[0] = animObjDef;
    desc[1] = ::kernel::rootPtn;
    desc[2] = static_cast<uint32_t>(attackPoint);
    desc[3] = cell::kernel::ZeroPoint;  // ZeroPoint
    desc[4] = static_cast<uint32_t>(s_lwsQuatScratch);
    desc[5] = 0;
    desc[6] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(targetObj));
    desc[7] = 0;
    desc[8] = 0;
    desc[9] = 1;
    desc[10] = 0xFFFFFFFFu;

    const int32_t lwsHandle = static_cast<int32_t>(static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(::manager::CreateScriptAnimationSequence(reinterpret_cast<uint8_t*>(desc)))));

    if (lwsHandle != 0) {
        ::manager::PlayScriptAnimationSequence(lwsHandle, 0, -1, 3);

        void* cameraObj = ::gamecore::get_main_cameraman_camera_obj();
        ::manager::ExecObjectAnimation(static_cast<int64_t>(static_cast<uint32_t>(lwsHandle)),
                                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cameraObj)),
                                       gcGlobal()->gameDelta, gcGlobal()->gameDeltaInv);
    }

    return static_cast<uint32_t>(lwsHandle);
}

}  // namespace gamecore

#include "../horse/horse_common.h"
#include "../nico/nico_script_funcs.h"
// === end transitional wrapper ===
