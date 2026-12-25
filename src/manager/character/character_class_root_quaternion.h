// Exact port of SetCharacterClassRootQuaternionWithInterpolationGeometry (RETAIL MANAGER 0x40247BA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402436A0 -- character class offsets
void MultiGlobalQuaternionToRootSkeleton(float* quatArray, const float* globalQuat, int32_t skelInfo);

inline void SetCharacterClassRootQuaternionWithInterpolationGeometry(uint8_t* charClass, const float* quat) {
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    using namespace vu0;

    // 400936a0 `addiu sp,sp,-48`; sp+0 is a 16-byte quaternion scratch shared by the first
    // two calls (400936b8 `daddu a0,sp,zero`, 400936d0 `daddu a1,sp,zero`).
    alignas(16) float stack16[4];

    // 400936bc jal — R_MIPS_26 @0x402436bc names 'DivQuaternion' (sect=0 KERNEL import,
    //   sym.addr 0x0000fa40).  a0 = sp (400936b8), a1 = the incoming a1 (still quat --
    //   400936b0 only COPIES it into s1), a2 = *(s0+0x13c) (delay slot 400936c0).
    ::kernel::DivQuaternion(
        stack16, quat,
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(charClassObj->layout.quatPtr.addr)));

    // 400936cc jal — R_MIPS_26 @0x402436cc names 'MultiGlobalQuaternionToRootSkeleton'
    //   (truetarget 0x402389a0).  a0 = *(s0+0x2d8) (400936c4), a2 = *(s0+0x354) (400936c8),
    //   a1 = sp (delay slot 400936d0).
    MultiGlobalQuaternionToRootSkeleton(::kernel::ps2mem::ps2ptr<float>(charClassObj->snapNodeQuaternions), stack16,
                                        charClassObj->skeleton);

    SetLayoutClassRootQuaternion(charClass, quat);

    // VU0 quaternion multiply: currentQuat * deltaQuat
    // This computes the delta quaternion and stores at charClass+0x460
    const float* currentQuat =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(charClassObj->layout.quatPtr.addr));
    const float* referenceQuat = &charClassObj->rootQuatOffset[0];

    vec4f vf11 = load(currentQuat);
    vec4f vf12 = load(referenceQuat);

    vec4f vf13 = quat_mul(vf12, vf11);

    // Store result at charClass+0x460
    float* destDelta = &charClassObj->rootQuaternion[0];
    store(destDelta, vf13);
}

}  // namespace manager

#include "character_obj.h"
#include "../motion/motion_includes.h"
#include "character_class_struct.h"
// === end transitional wrapper ===
