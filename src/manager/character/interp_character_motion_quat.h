#pragma once
// Exact port of interpCharacterMotionQuat (RETAIL MANAGER 0x4024B630)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40246EB8 -- both octant frames wrap with & 7 (preview left the first unwrapped)

#include "../../kernel/math/vu0_intrinsics.h"
#include "../animation/anim_keyframe_decode.h"
#include "../motion/anim_obj_def_struct.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

float iosGetATan2fExact(float y, float x);

// Exact port of GetMotionNodeIntFrameDirectResource (PREVIEW MANAGER 0x40237610) — 4-arg keyframe
// UPGRADED: mods -- GetMotionNodeIntFrameDirectResource is hookable
extern "C" inline void GetMotionNodeIntFrameDirectResource(uint8_t* out, const uint8_t* resource, int node, int frame) {
    AOM_MOD_HOOK(GetMotionNodeIntFrameDirectResource, out, resource, node, frame);
    // 1:1 PS2 memory model: 32-bit stored offsets are pointers into the arena.
    int32_t typeArr = static_cast<int32_t>(reinterpret_cast<const ::manager::AnimObjResource*>(resource)->nodeTypes);
    int32_t dataArr = static_cast<int32_t>(reinterpret_cast<const ::manager::AnimObjResource*>(resource)->nodeRecs);
    uint8_t compType = *::kernel::ps2mem::ps2ptr<const uint8_t>(
        static_cast<std::uint32_t>(static_cast<uintptr_t>(static_cast<uint32_t>(typeArr)) + node));
    int32_t channelData = *::kernel::ps2mem::ps2ptr<const int32_t>(
        static_cast<std::uint32_t>(static_cast<uintptr_t>(static_cast<uint32_t>(dataArr)) + node * 4));
    void* dataPtr = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(channelData)));
    decodeAnimKeyframeQuat(reinterpret_cast<float*>(reinterpret_cast<void*>(out)), compType, dataPtr, frame);
}

namespace manager {
namespace vu0_ports {

inline void interpCharacterMotionQuat(uint8_t* quat_array, int* params, float* input_dir) {
    using namespace vu0;

    uint8_t sp_0x00[16];
    uint8_t sp_0x10[16];
    uint8_t sp_0x20[16];
    uint8_t sp_0x30[16];
    uint8_t sp_0x40[16];
    uint8_t sp_0x50[16];
    uint8_t sp_0x60[16];
    uint8_t sp_0x70[16];

    // --- prologue: read params, clamp input direction to [-1,1] ---
    float input_y = input_dir[1];
    float input_x = input_dir[0];
    int bone_index = params[1];
    // Resource is read as a raw 32-bit WORD (lw a2,8(a2)), not a float.
    int32_t resource_word = reinterpret_cast<int32_t*>(input_dir)[2];
    const uint8_t* motion_resource = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(resource_word));

    float clamped_y = -1.0f;  // f21 init -1.0
    if (input_y >= -1.0f) {   // !(input_y < -1.0)
        clamped_y = 1.0f;
        if (input_y <= 1.0f) {  // !(1.0 < input_y)
            clamped_y = input_y;
        }
    }

    float clamped_x = -1.0f;  // f20 init -1.0
    if (input_x >= -1.0f) {
        clamped_x = 1.0f;
        if (input_x <= 1.0f) {
            clamped_x = input_x;
        }
    }

    // angle = atan2(clamped_x, clamped_y)  (f12=clamped_x, f13=clamped_y).
    float angle = ::kernel::iosGetATan2fExact(clamped_x, clamped_y);
    float angle_wrapped = angle;
    if (angle < 0.0f) {
        angle_wrapped = ::vu0::ps2_fadd(angle, 6.283185f);  // + 2*PI (0x40c90fda)
    }

    // magnitude of the clamped direction (held in f21 and f22 for the loop).
    float magnitude =
        ::vu0::ps2_sqrt(::vu0::ps2_fadd(::vu0::ps2_fmul(clamped_y, clamped_y), ::vu0::ps2_fmul(clamped_x, clamped_x)));

    // octant_f = wrapped_angle * 8 / (2*PI)
    float octant_f = ::vu0::ps2_div(::vu0::ps2_fmul(angle_wrapped, 8.0f), 6.283185f);
    int octant_i = ::vu0::ps2_cvt_w_s(octant_f);                                  // cvt.w.s
    const int octant_base = (octant_i & 7) + 1;
    float lerp_factor = ::vu0::ps2_fsub(octant_f, static_cast<float>(octant_i));  // f20 = frac

    // quat_out points at quat_array[bone_index] - 16; bone_index pre-decremented.
    uint8_t* quat_out = quat_array + bone_index * 16 - 16;  // s4 = a0 - 16
    bone_index -= 1;                                        // s1 -= 1

    if (bone_index == -1) {  // beq s1,-1 -> exit
        return;
    }

    const int octant_wrapped = ((octant_i + 1) & 7) + 1;

    // --- per-bone loop: bone_index down to 0 ---
    do {
        // Sample three keyframe quaternions (4-arg sampler; frame load-bearing).
        ::GetMotionNodeIntFrameDirectResource(sp_0x00, motion_resource, bone_index, 0);
        ::GetMotionNodeIntFrameDirectResource(sp_0x10, motion_resource, bone_index, octant_base);
        ::GetMotionNodeIntFrameDirectResource(sp_0x20, motion_resource, bone_index, octant_wrapped);

        // Conjugate the frame-0 sample (negate xyz, keep w) into sp_0x30.
        vec4f q0 = load(sp_0x00);
        q0 = {-q0.x, -q0.y, -q0.z, q0.w};  // vmulbc.xyz.x by vf5.x = -1.0
        store(sp_0x30, q0);

        // Relative rotations q_base * conj(q0), q_wrapped * conj(q0): vf12 (the sample) leads the
        // vopmula at 400970b4 / 400970e8.
        store(sp_0x10, quat_mul(load(sp_0x10), load(sp_0x30)));
        store(sp_0x20, quat_mul(load(sp_0x20), load(sp_0x30)));

        // Blend sp_0x10 (A) toward IdentityQuaternion (reloc @0x400970fc) by magnitude (f22).
        std::memcpy(sp_0x40, ::IdentityQuaternion, 16);
        {  // 40097110..40097170: shortest-arc lerp, `bgez` on the dot's BITS
            const float dot = dot4(load(sp_0x10), load(sp_0x40));
            int32_t dotBits;
            std::memcpy(&dotBits, &dot, 4);
            if (dotBits < 0)
                store(sp_0x40, vmulbc_x(load(sp_0x40), qmtc2(-1.0f)));
            store(sp_0x10, vmaddbc_w(vmulbc_x(load(sp_0x10), qmtc2(magnitude)), load(sp_0x40),
                                     vsubbc_x(VF00, qmtc2(magnitude))));
        }
        store(sp_0x10, vmulq(load(sp_0x10), vrsqrt(1.0f, dot4(load(sp_0x10), load(sp_0x10)))));

        // Blend sp_0x20 (B) toward IdentityQuaternion by magnitude (f21).
        std::memcpy(sp_0x50, ::IdentityQuaternion, 16);
        {  // 400971b8..40097214: shortest-arc lerp, `bgez` on the dot's BITS
            const float dot = dot4(load(sp_0x20), load(sp_0x50));
            int32_t dotBits;
            std::memcpy(&dotBits, &dot, 4);
            if (dotBits < 0)
                store(sp_0x50, vmulbc_x(load(sp_0x50), qmtc2(-1.0f)));
            store(sp_0x20, vmaddbc_w(vmulbc_x(load(sp_0x20), qmtc2(magnitude)), load(sp_0x50),
                                     vsubbc_x(VF00, qmtc2(magnitude))));
        }
        store(sp_0x20, vmulq(load(sp_0x20), vrsqrt(1.0f, dot4(load(sp_0x20), load(sp_0x20)))));

        // Copy normalized A (sp_0x10) into sp_0x70 (lq 16(sp) -> sq 112(sp)),
        // then blend B (sp_0x20) toward A by lerp_factor (f20) into sp_0x60.
        std::memcpy(sp_0x70, sp_0x10, 16);
        {  // 40097254..400972b0: shortest-arc lerp, `bgez` on the dot's BITS
            const float dot = dot4(load(sp_0x20), load(sp_0x70));
            int32_t dotBits;
            std::memcpy(&dotBits, &dot, 4);
            if (dotBits < 0)
                store(sp_0x70, vmulbc_x(load(sp_0x70), qmtc2(-1.0f)));
            store(sp_0x60, vmaddbc_w(vmulbc_x(load(sp_0x20), qmtc2(lerp_factor)), load(sp_0x70),
                                     vsubbc_x(VF00, qmtc2(lerp_factor))));
        }
        store(sp_0x60, vmulq(load(sp_0x60), vrsqrt(1.0f, dot4(load(sp_0x60), load(sp_0x60)))));
        // The original emits a second normalize pass.
        store(sp_0x60, vmulq(load(sp_0x60), vrsqrt(1.0f, dot4(load(sp_0x60), load(sp_0x60)))));

        // Accumulate onto the running output quaternion: out = sp_0x60 * out (vf12 = sp_0x60 at 40097300).
        store(quat_out, quat_mul(load(sp_0x60), load(quat_out)));

        // Previous bone.
        bone_index -= 1;  // s1 -= 1
        quat_out -= 16;   // s4 -= 16
    } while (bone_index != -1);
}

}  // namespace vu0_ports
}  // namespace manager
