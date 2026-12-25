#pragma once
#include "../ios/isys_accessors.h"  // self-relative: resolves on DIRECT inclusion too.
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../boss/boss_chara_work_struct.h"
// The old "../ios/..." only resolved via MSVC's
// include-stack search from a src/gamecore/ subdir,
// so any probe of this file C1083'd at line 2.

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // was "../../link/..." -> <repo>/link/,
// which does not exist  // canonical unresolved helper decls

namespace manager {
extern std::int64_t ClipCollisionDirectCallBackOneObj(unsigned char* outResult, float const* dirVec, float* rayStruct,
                                                      unsigned long long layoutHandle, int cb1, int cb2, int cb3,
                                                      int cbParam);
}
namespace gamecore {
uint64_t nico_GetGeometryPointerAttr(void* geo);
}

// Exact port of checkAIPickupCollision (RETAIL GAMECORE 0x401CBB50)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B2ED8 -- the hit flag and attribute move to +0x41B0 / +0x41B8 (preview +0x4170 / +0x4178)
// UPGRADED: mods -- checkAIPickupCollision is hookable
inline void checkAIPickupCollision(void* param1, uint8_t* param2) {
    AOM_MOD_HOOK(checkAIPickupCollision, param1, param2);
    using namespace vu0;
    namespace fn = ::kernel::name_registry::fn;

    // In a ps2mem partition: it reaches nico_GetGeometryPointerAttr as a 32-bit word (0x401B2FD0).
    static thread_local const std::uintptr_t s_stack_buf = ::kernel::ps2mem::createPartition(128, 0x10);
    uint8_t* const stack_buf = reinterpret_cast<uint8_t*>(s_stack_buf);
    float* const zAxis = reinterpret_cast<float*>(stack_buf + 0x50);
    float* const rayEnd = reinterpret_cast<float*>(stack_buf + 0x50);

    ::manager::LayoutClass* layoutClass = ::manager::GetLayoutClass(static_cast<uint8_t*>(param1));
    ::manager::LayoutClass* obj = layoutClass;
    // NOTE: the binary has NO null test here -- 0x401b2ef4/0x401b2efc dereference s1
    // unconditionally.  This guard is a pre-existing host safety net, not a ported branch.
    if (!obj)
        return;

    ::manager::LayoutClass* obj_base = obj;

    // Check 3 floats at +0x90, +0x94, +0x98 - early exit if any are zero
    float scaleX = obj_base->scale[0];
    if (scaleX == 0.0f)
        return;

    float scaleY = obj_base->scale[1];
    if (scaleY == 0.0f)
        return;

    float scaleZ = obj_base->scale[2];
    if (scaleZ == 0.0f)
        return;

    int32_t subThread = ::kernel::isysGetThisSubThread();

    // Load quaternion from obj+0x13c
    void* quat_ptr = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj_base->quatPtr.addr));
    vec4f vf4 = load(static_cast<uint8_t*>(quat_ptr));

    // Quaternion transformation (builds a new quaternion on stack)
    // vmul.xyzw vf5, vf4, vf4  → square components
    vec4f vf5 = vmul(vf4, vf4);

    // vmr32.xyzw vf6, vf4  → rotate: (x,y,z,w) → (y,z,w,x)
    vec4f vf6 = vmr32(vf4);

    // vmul.xyzw vf7, vf6, vf4
    vec4f vf7 = vmul(vf6, vf4);

    // vmr32.xyzw vf6, vf6  → rotate again
    vf6 = vmr32(vf6);

    // vmul.xyzw vf8, vf6, vf4
    vec4f vf8 = vmul(vf6, vf4);

    // vsubbc.z.x vf6, vf0, vf5  → vf6.z = vf0.z - vf5.x
    vf6.z = VF00.z - vf5.x;

    // vsubbc.z.y vf6, vf6, vf5  → vf6.z = vf6.z - vf5.y
    vf6.z = vf6.z - vf5.y;

    // vaddbc.y.w vf6, vf7, vf7  → vf6.y = vf7.y + vf7.w
    vf6.y = vf7.y + vf7.w;

    // vsubbc.x.y vf6, vf8, vf8  → vf6.x = vf8.x - vf8.y
    vf6.x = vf8.x - vf8.y;

    // vsub.w vf6, vf0, vf0  → vf6.w = 0
    vf6.w = VF00.w - VF00.w;

    // vadd.w vf5, vf0, vf0  → vf5.w = 2
    vf5.w = VF00.w + VF00.w;

    // vmulbc.xyz.w vf6, vf6, vf5  → vf6.xyz *= vf5.w (2)
    vf6.x = vf6.x * vf5.w;
    vf6.y = vf6.y * vf5.w;
    vf6.z = vf6.z * vf5.w;

    // vaddbc.z.w vf6, vf6, vf0  → vf6.z += vf0.w (which is 1)
    vf6.z = vf6.z + VF00.w;

    // Store the Z axis to stack+80
    store(zAxis, vf6);

    // Load position from obj+0x134
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    void* pos_ptr = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj_base->posPtr.addr));
    vec4f pos = load(static_cast<uint8_t*>(pos_ptr));

    // Store to stack+80 (overwrites the Z axis)
    store(rayEnd, pos);

    // Add 50.0 to Y component (stack+84)
    float* y_ptr = &rayEnd[1];
    *y_ptr += 50.0f;  // 0x4248 = 50.0f

    ::manager::CharacterClass* cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subThread)));
    ::manager::CharacterClass* obj_data = cc;

    // Extract the class collision data handle -- a 4-byte PS2 field the callee narrows straight
    // back to int32 (`static_cast<std::int32_t>(static_cast<std::uint32_t>(layoutHandle))`), so it
    // stays a handle rather than round-tripping through a host pointer.
    uint32_t collision_handle = static_cast<uint32_t>(obj_data->collisionObjs[1]);

    // Get position pointer for collision check
    void* check_pos_ptr = reinterpret_cast<void*>(static_cast<uintptr_t>(obj_base->posPtr.addr));

    std::int64_t result = ::manager::ClipCollisionDirectCallBackOneObj(
        stack_buf, reinterpret_cast<const float*>(check_pos_ptr), rayEnd, collision_handle, 0,
        0,  // t0/t1: 401b2fb8/fbc
        static_cast<int>(
            ::kernel::name_registry::handleOf(fn::gamecore::isPickupCollisionAttr)),  // t2: 401b2fa4+fb4, a code word
        0                                                                             // t3: 401b2fc4
    );

    if (result != 0) {
        const uint64_t attr = ::gamecore::nico_GetGeometryPointerAttr(stack_buf);

        ::gamecore::TortoiseWork* const work = reinterpret_cast<::gamecore::TortoiseWork*>(param2);
        work->geyserDamaged = 1;
        work->geyserHitColAttr = attr;
    }
}
