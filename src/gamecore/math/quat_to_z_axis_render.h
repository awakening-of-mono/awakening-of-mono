#pragma once
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/animation/skel_focus_def_struct.h"
#include "../../kernel/math/vu0_intrinsics.h"

// GAMECORE VU0 quaternion utilities
// Ported from GAMECORE.XFF decompilation

namespace manager {
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, std::uint8_t* obj, std::int32_t nodeId,
                                std::int32_t flags);
}

namespace gamecore {

void SCRSetupArrow1ByPlayer2(std::int32_t objHandle, uint32_t weaponType, uint8_t* direction,
                             uint8_t* position);  // 0x4012E9F8

// Exact port of quatToZAxisAndRender (PREVIEW GAMECORE 0x4014FDD8), unnamed FUN_4014fdd8:
// Name invented: not in the binary
// UPGRADED: mods -- quatToZAxisAndRender is hookable
inline void quatToZAxisAndRender(uint8_t* obj) {
    AOM_MOD_HOOK(quatToZAxisAndRender, obj);
    using namespace vu0;

    alignas(16) float nodePos[4];   // sp+0, position out
    alignas(16) float zDir[4];      // sp+16, direction out
    alignas(16) float nodeQuat[4];  // sp+32, quaternion out

    const std::uintptr_t bowgunFocusDef = static_cast<std::uintptr_t>(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_Guard_B_Bowgun")));

    const uint32_t focusNode =
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(bowgunFocusDef)->focusNode);

    ::manager::GetMotionNodeQuaternionPos(nodeQuat, nodePos, obj, static_cast<int32_t>(focusNode), 1);

    vec4f vf4 = load(nodeQuat);

    vec4f vf5;
    vf5.x = vf4.x * vf4.x;
    vf5.y = vf4.y * vf4.y;
    vf5.z = vf4.z * vf4.z;
    vf5.w = vf4.w * vf4.w;

    vec4f vf6;
    vf6.x = vf4.y;
    vf6.y = vf4.z;
    vf6.z = vf4.w;
    vf6.w = vf4.x;

    vec4f vf7;
    vf7.x = vf6.x * vf4.x;
    vf7.y = vf6.y * vf4.y;
    vf7.z = vf6.z * vf4.z;
    vf7.w = vf6.w * vf4.w;

    vec4f vf6_rotated;
    vf6_rotated.x = vf6.y;
    vf6_rotated.y = vf6.z;
    vf6_rotated.z = vf6.w;
    vf6_rotated.w = vf6.x;
    vf6 = vf6_rotated;

    vec4f vf8;
    vf8.x = vf6.x * vf4.x;
    vf8.y = vf6.y * vf4.y;
    vf8.z = vf6.z * vf4.z;
    vf8.w = vf6.w * vf4.w;

    vf6.z = 0.0f - vf5.x;

    vf6.z = vf6.z - vf5.y;

    vf6.y = vf7.y + vf7.w;

    vf6.x = vf8.x - vf8.y;

    vf6.w = 1.0f - 1.0f;

    vf5.w = 1.0f + 1.0f;

    vf6.x = vf6.x * vf5.w;
    vf6.y = vf6.y * vf5.w;
    vf6.z = vf6.z * vf5.w;

    vf6.z = vf6.z + 1.0f;

    store(zDir, vf6);

    zDir[3] = 1.0f;

    SCRSetupArrow1ByPlayer2(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(obj)), 4,
                            reinterpret_cast<uint8_t*>(zDir), reinterpret_cast<uint8_t*>(nodePos));
}

}  // namespace gamecore
