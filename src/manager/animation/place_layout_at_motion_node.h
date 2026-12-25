#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../geometry/layout_class_struct.h"
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// Forward declarations (canonical signatures from their home files)
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel,
                                         int flags);  // 0x40237548

}  // namespace manager

namespace manager {

// Exact port of placeLayoutAtMotionNode (PREVIEW MANAGER 0x40281E80)
// Name invented: not in the binary
// UPGRADED: mods -- placeLayoutAtMotionNode is hookable
// Selector 46 animation helper. Transforms motion node data through quaternion and matrix operations.
inline void placeLayoutAtMotionNode(int32_t activeEntry, int32_t obj, int32_t nodeSel, uint8_t* keyframeBuf,
                                    int32_t param) {
    AOM_MOD_HOOK(placeLayoutAtMotionNode, activeEntry, obj, nodeSel, keyframeBuf, param);
    using namespace vu0;

    uint32_t sp, s0, s1, s2, s3, s4, s5, s6, s7, s8, ra, v0, v1, a0, a1, a2, a3, a4, a5, at, t8;
    // Low-4GB arena: stack_data goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stack_data =
        ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 208, 0x10);
    uint8_t* const stack_data = reinterpret_cast<uint8_t*>(s_stack_data);

    // Map stack offsets to local variables
    uint32_t* stack_words = reinterpret_cast<uint32_t*>(stack_data);
    float* stack_floats = reinterpret_cast<float*>(stack_data);
    uint8_t* stack_16 = stack_data + 16;
    uint8_t* stack_50 = stack_data + 80;
    uint8_t* stack_60 = stack_data + 96;

    // 400d1e80-1eb4: prologue saves
    s0 = static_cast<uint32_t>(obj);                      // 400d1e88
    s3 = static_cast<uint32_t>(nodeSel);                  // 400d1e94
    uint8_t* const kf = keyframeBuf;                      // 400d1e9c s6: a host stack buffer of the caller
    uint32_t stack_70_t0 = static_cast<uint32_t>(param);  // 400d1ebc sw t0,112(sp)

    s1 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(activeEntry)))));  // result to s1 at 400d1ec0

    bool s7Default = true;
    s7 = cell::kernel::All1Vector;  // &All1Vector

    // 400d1ec8-1ee0: if (s0 != 0) { lc2 = GetLayoutClass(s0); if (lc2) s7 = lc2+144 }
    if (s0 != 0) {
        v0 = static_cast<uint32_t>(
            reinterpret_cast<uintptr_t>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s0)))));
        if (v0 != 0) {
            s7 = v0 + 144;  // 400d1edc/1ee0 movn
            s7Default = false;
        }
    }

    // 400d1ee4-1ef4: load and scale keyframe+16
    vec4f vf5 = load(kf + 16);
    vec4f vf6 = s7Default ? load(::All1Vector)  // 400d1eec lqc2 vf6,0(s7)
                          : load(::kernel::ps2mem::ps2ptr<uint8_t>(s7));
    vf5 = vmove_xyz(vf5, vmul(vf5, vf6));
    store(stack_data, vf5);  // sqc2 vf5,0(sp)

    // 400d1ef8-1f04: save lc+0x134/13c to stack and s2
    uint32_t stack_74 = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(s1))->posPtr.addr;
    s2 = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(s1))->quatPtr.addr;

    // 400d1f08: GetLayoutClass(s0) again
    ::manager::LayoutClass* v1_lc = GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s0)));

    // 400d1f10-1f34: setup locals
    s8 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(stack_16));
    s4 = s8;

    // 400d1f30-1f6c: a negative nodeSel, or a positive one with the option-node bit, takes the tool-coord
    // quaternion; zero and the other positive ones load from the lc arrays.
    if (static_cast<int32_t>(s3) < 0 || (s3 != 0 && (s3 & ::manager::kMotionOptionNode) != 0)) {
        // 400d1f70: GetMotionNodeQuaternionPosToolCoord(stack_50, stack_60, s0, s3, 0)
        GetMotionNodeQuaternionPosToolCoord(reinterpret_cast<float*>(stack_50), reinterpret_cast<float*>(stack_60),
                                            static_cast<int>(s0), static_cast<int32_t>(s3), 1);  // 400d1f2c t0 = 1

        // 400d1f78-1ff4: quaternion→matrix conversion
        vec4f vf14, vf15, vf16;
        quat_matrix_rows(load(stack_50), vf14, vf15, vf16);

        store(stack_16, vf14);
        store(stack_16 + 16, vf15);
        store(stack_16 + 32, vf16);
        vec4f vf4 = load(stack_60);
        vf4.w = VF00.w;
        store(stack_16 + 48, vf4);
    } else {
        // 400d1f50-1f68: load from indexed arrays
        a5 = v1_lc->nodeMatrices4.addr;
        uint32_t idx64 = s3 << 6;
        uint32_t v1_arr = v1_lc->nodeQuats.addr;
        uint32_t idx16 = s3 << 4;
        s8 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(stack_16));
        s4 = a5 + idx64;
        *reinterpret_cast<uint32_t**>(&stack_50) = ::kernel::ps2mem::ps2ptr<uint32_t>(v1_arr + idx16);
    }

    // 400d1ff8-2028: quaternion multiply (stack_50 quat × s5 quat → s2)
    {
        vec4f vf11 = load(stack_50);
        vec4f vf12 = load(kf + 32);  // 400d1ffc lqc2 vf12,0(s5), s5 = a3+32
        store(::kernel::ps2mem::ps2ptr<uint8_t>(s2), quat_mul(vf12, vf11));
    }

    // 400d202c-204c: normalize s2 quaternion
    {
        vec4f vf14 = load(::kernel::ps2mem::ps2ptr<uint8_t>(s2));
        vec4f vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        vf15 = vmulq(vf14, vrsqrt(VF00.w, vf15.x));
        store(::kernel::ps2mem::ps2ptr<uint8_t>(s2), vf15);
    }

    // 400d2050-2078: matrix × vector (stack_vf5 × s4 matrix → stack_74)
    {
        vec4f vf8 = load(stack_data);
        vec4f row0 = load(::kernel::ps2mem::ps2ptr<uint8_t>(s4));
        vec4f row1 = load(::kernel::ps2mem::ps2ptr<uint8_t>(s4 + 16));
        vec4f row2 = load(::kernel::ps2mem::ps2ptr<uint8_t>(s4 + 32));
        vec4f row3 = load(::kernel::ps2mem::ps2ptr<uint8_t>(s4 + 48));

        vec4f acc = vmulabc_x(row0, vf8);
        acc = vmaddabc_y(acc, row1, vf8);
        acc = vmaddabc_z(acc, row2, vf8);
        vec4f vf10 = vmaddbc_w(acc, row3, vf8);
        store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(stack_74)), vf10);
    }

    s0 = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(s1))->quatPtr.addr;
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
        reinterpret_cast<float*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(stack_16)))),
        static_cast<int16_t>(-32768), ::XUnitVector);

    // 400d2094-20c4: quat multiply (s0 quat × stack_16 quat → s0)
    {
        vec4f vf11 = load(::kernel::ps2mem::ps2ptr<uint8_t>(s0));
        vec4f vf12 = load(stack_16);
        store(::kernel::ps2mem::ps2ptr<uint8_t>(s0), quat_mul(vf12, vf11));
    }

    // 400d20c8-2148: quaternion→matrix (s0 quat → *(s1+0x158) matrix)
    {
        ::kernel::Mat4* const dst_mat =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(s1))->nodeMatrices2.get();
        uint32_t src_quat =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(s1))->quatPtr.addr;
        uint32_t src_pos =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(s1))->posPtr.addr;

        // Same 26-word block as above, at image 0x400d20d4..0x400d2114 (ghidra 0x402820d4);
        // every op is .xyz-masked, so each live .w lane is written out explicitly.
        // 400d20d4 4bc00303 vaddbc.xyz.w vf12,vf0,vf0 -- vf12.xyz = 1, not 0; vf12.w dead
        vec4f vf14, vf15, vf16;
        quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(src_quat))), vf14, vf15,
                         vf16);

        store(dst_mat->m[0], vf14);
        store(dst_mat->m[1], vf15);
        store(dst_mat->m[2], vf16);
        vec4f vf4 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(src_pos)));
        vf4.w = VF00.w;
        store(dst_mat->m[3], vf4);
    }

    // 400d214c-2164: scale keyframe+48 and store to lc+144
    {
        vec4f vf5 = load(kf + 48);
        vec4f vf6 = s7Default ? load(::All1Vector)  // 400d2158 lqc2 vf6,0(s7)
                              : load(::kernel::ps2mem::ps2ptr<uint8_t>(s7));
        vf5 = vmove_xyz(vf5, vmul(vf5, vf6));
        store(::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(s1))->scale, vf5);
    }

    // 400d2164-2190: write state fields
    uint32_t state_ptr =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(s1))->prevPosPtr.addr;
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(state_ptr)) = 2;
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(state_ptr + 4)) = static_cast<int32_t>(stack_70_t0);
    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(s1))->rootPos[0] = 1.0f;

    // 400d2194-21b4: epilogue (restores + return)
}

}  // namespace manager
