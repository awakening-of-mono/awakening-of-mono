#pragma once

#include "../nico/nico_common_decls.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint {0,0,0,1} — nico_IK_getParentPoint's source
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {
// Exact port of nico_StabCharacterRootRotationToXZ (RETAIL GAMECORE 0x401127A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401117E8 -- character class offsets
// UPGRADED: mods -- nico_StabCharacterRootRotationToXZ is hookable
inline void nico_StabCharacterRootRotationToXZ(std::int32_t obj) {
    AOM_MOD_HOOK(nico_StabCharacterRootRotationToXZ, obj);
    using namespace vu0;
    std::uint8_t* const c = ::kernel::ps2mem::ps2ptr<std::uint8_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    ::manager::CharacterClass* const cObj = reinterpret_cast<::manager::CharacterClass*>(c);
    cObj->rootRotDynamicsEnable = 0;
    store(cObj->rootRotDynamicsQuat, VF00);  // sqc2 vf0 = (0,0,0,1)
    ::kernel::StabilizeToYRotQuaternion(::kernel::ps2mem::ps2ptr<float>(cObj->layout.quatPtr.addr));

    float* const q = ::kernel::ps2mem::ps2ptr<float>(cObj->layout.quatPtr.addr);
    const vec4f vf14 = load(q);
    vec4f vf15 = vmul(vf14, vf14);
    vf15.x = vaddbc_y(vf15, vf15).x;
    vf15.x = vaddbc_z(vf15, vf15).x;
    vf15.x = vaddbc_w(vf15, vf15).x;
    const float Q = vrsqrt(VF00.w, vf15.x);
    store(q, vmulq(vf14, Q));

    ::manager::SetLayoutClassRootQuaternion(c, ::kernel::ps2mem::ps2ptr<float>(cObj->layout.quatPtr.addr));
}

// Exact port of nico_RotCharacterRootRotationX90 (PREVIEW GAMECORE 0x40111858):
// UPGRADED: mods -- nico_RotCharacterRootRotationX90 is hookable
inline void nico_RotCharacterRootRotationX90() {
    AOM_MOD_HOOK(nico_RotCharacterRootRotationX90);
    // GetLayoutClass() returns int (PS2 address); preserve as uintptr_t for offset access
    uintptr_t layoutAddr =
        reinterpret_cast<uintptr_t>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(0u)));
    ::manager::LayoutClass* const layout = reinterpret_cast<::manager::LayoutClass*>(layoutAddr);
    // 0x40111888 `lw s0,316(s1)` -- a 4-BYTE PS2 pointer field.  The 8-byte host read pulled
    // *(layoutAddr+0x140) in as the high half and built a garbage 64-bit pointer.
    void* quatCell = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(layout->quatPtr.addr));

    unsigned char rotQuat[16];
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
        reinterpret_cast<float*>(rotQuat),
        static_cast<int16_t>(-16384),  // 0x40111880 addiu a1,zero,-16384
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::kernel::XUnitVector)));

    // VU0 quaternion multiply and normalize using intrinsics
    using namespace vu0;
    vec4f vf11 = load(quatCell);  // current quat
    vec4f vf12 = load(rotQuat);   // rotation quat

    vec4f vf13 = quat_mul(vf12, vf11);
    store(quatCell, vf13);  // write back

    // Normalize the quaternion
    // 0x401118c0 `lw v0,316(s1)` -- a second, independent 4-byte re-read of the same field
    // (the binary re-issues `lw` rather than reusing s0/quatCell); was read 8 bytes wide.
    void* layoutQuat = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(layout->quatPtr.addr));
    vec4f vf14 = load(layoutQuat);
    vec4f vf15 = vmul(vf14, vf14);  // square all components
    vf15.x = vaddbc_y(vf15, vf15).x;
    vf15.x = vaddbc_z(vf15, vf15).x;
    vf15.x = vaddbc_w(vf15, vf15).x;
    float Q = vrsqrt(VF00.w, vf15.x);  // Q = 1/sqrt(length^2)
    vf15 = vmulq(vf14, Q);             // normalize
    store(layoutQuat, vf15);

    // Apply to object hierarchy
    ::manager::SetLayoutClassRootQuaternion(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutAddr)),
                                            ::kernel::ps2mem::ps2ptr<const float>(layout->quatPtr.addr));
}

}  // namespace gamecore
