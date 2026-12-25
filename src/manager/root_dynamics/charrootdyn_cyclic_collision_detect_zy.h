#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

// Forward declarations (exact signatures from disassembly)

namespace kernel {
float iosGetTableSin(int16_t angle);  // 0x40011530
float iosGetTableCos(int16_t angle);  // 0x40011580
}

namespace manager {
std::int32_t* ClipCollisionFinderCallBack(std::uint8_t* rayCtx, const float* rayParams, const std::int32_t* raySegment,
                                          std::int32_t* collDB, void* filterCB,
                                          std::int32_t filterParam);  // 0x402a09f0
}

extern "C" std::int64_t collisionSurfTypeExclude30CB(std::int32_t* entry,
                                                     std::int32_t unusedFilterArg);  // 0x4025f688

namespace manager {

// Exact port of charrootdyn_getCyclicCollisionDetectZY (RETAIL MANAGER 0x40261048)
// UPGRADED: mods -- charrootdyn_getCyclicCollisionDetectZY is hookable
inline int32_t charrootdyn_getCyclicCollisionDetectZY(uint8_t* out_hit, uint8_t* motion_data, uint8_t* quat_ptr,
                                                      int32_t count, uint8_t* collDB, float arcRadius) {
    AOM_MOD_HOOK(charrootdyn_getCyclicCollisionDetectZY, out_hit, motion_data, quat_ptr, count, collDB, arcRadius);
    using namespace vu0;

    alignas(16) float prevPointA[4] = {};  // sp+0x00
    alignas(16) float prevPointB[4] = {};  // sp+0x10
    alignas(16) float startOfs[4] = {};    // sp+0x20
    alignas(16) float pointA[4] = {};      // sp+0x30 (s7)
    alignas(16) float pointB[4] = {};      // sp+0x40
    alignas(16) float arcOfs[4] = {};      // sp+0x50 (s4)

    // Convert count to float and compute angle step
    float countF = static_cast<float>(count);
    float invCount = ::vu0::ps2_div(1.0f, countF);  // Angle step per iteration
    float f21 = arcRadius;                          // Ray scale

    float sin0 = ::kernel::iosGetTableSin(static_cast<int16_t>(0));  // 0x40011530
    float cos0 = ::kernel::iosGetTableCos(static_cast<int16_t>(0));  // 0x40011580

    startOfs[0] = 0.0f;
    startOfs[1] = f21 * sin0;
    startOfs[2] = f21 * cos0;
    startOfs[3] = 1.0f;

    vec4f vf8 = load(startOfs);
    vec4f vf18 = load(motion_data);
    vf18.w = VF00.w;
    vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};
    vec4f vf11 = load(quat_ptr);
    // 400abac0/c4/c8: vmr32.w vf14/vf15/vf16,vf0 -> .w = vf0.x = 0; xyz written-before-read
    vec4f vf14 = {0.0f, 0.0f, 0.0f, 0.0f};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, 0.0f};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, 0.0f};
    vec4f ACC = vopmula(vf11, vf12);
    vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};
    vec4f vf10 = {ACC.x + vf11.x * vf12.x, ACC.y + vf11.y * vf12.y, ACC.z + vf11.z * vf12.z, 0.0f};
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
    ACC = vopmula(vf11, vf10);
    vf15 = {ACC.x + vf10.x * vf11.w, ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};
    vf16 = {ACC.x - vf10.x * vf11.w, ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};
    ACC = vopmula(vf13, vf12);
    vec4f vf17 = {ACC.x + vf13.x * vf12.x, ACC.y + vf13.y * vf12.y, ACC.z + vf13.z * vf12.z, 0.0f};
    ACC = vopmula(vf15, vf12);
    vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};
    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};

    // 400abafc-400abb14: field-masked vmove shuffle into matrix rows
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // 400abb18-400abb24: mat*vec — ACC = vf14*vf8.x + vf15*vf8.y + vf16*vf8.z, then
    //   vmaddbc.xyzw.w vf10,vf18,vf8 adds vf18 * vf8.w (the base position, w = 1).
    ACC = vmulabc_x(vf14, vf8);
    ACC = vmaddabc_y(ACC, vf15, vf8);
    ACC = vmaddabc_z(ACC, vf16, vf8);
    vec4f vf10_result = vmaddbc_w(ACC, vf18, vf8);

    store(prevPointA, vf10_result);
    // 400abb2c/400abb38: lq v0,0(sp) ; sq v0,16(sp)  (the blez delay slot — always runs)
    store(prevPointB, vf10_result);

    if (count <= 0) {
        return 0;  // Early exit if count <= 0
    }

    const float PI = 3.141592502593994f;  // 0x40490fda
    const float SCALE = 32768.0f;         // 0x47000000

    // Callback pointer: raw site carries 0x4025f688 (Ghidra 0x4021f688 =
    // relocated 0x4006f688) = collisionSurfTypeExclude30CB.  Pass the
    // HOST fn-ptr, full-width so the R5900 t0 slot is not truncated.
    std::uint64_t callback_t0 = reinterpret_cast<std::uint64_t>(&collisionSurfTypeExclude30CB);

    for (int32_t i = 0; i < count; i++) {
        int32_t next_i = i + 1;
        float angle_normalized = static_cast<float>(next_i);

        float angle_step = angle_normalized * PI;    // Multiply by pi
        float angle_scaled = angle_step * invCount;  // Scale by 1/count

        // Conditional negate based on f21 sign
        if (f21 < 0.0f) {
            angle_scaled = -angle_scaled;
        }

        // Convert to fixed-point angle (16-bit)
        float angle_fixed = ::vu0::ps2_div(angle_scaled * SCALE, PI);
        int16_t angle_int = static_cast<int16_t>(static_cast<int32_t>(angle_fixed));

        float sin_val = ::kernel::iosGetTableSin(angle_int);
        float cos_val = ::kernel::iosGetTableCos(angle_int);

        // sp+0x50: [0, f21*sin, f21*cos, 1.0f]
        arcOfs[0] = 0.0f;
        arcOfs[1] = f21 * sin_val;
        arcOfs[2] = f21 * cos_val;
        arcOfs[3] = 1.0f;

        // 400abbd0-400abc4c: byte-identical to the 0x400abab8 block above.
        vf8 = load(arcOfs);                                                // 400abbd0 lqc2 vf8,0(s4)
        vf18 = load(motion_data);                                          // 400abbd4 lqc2 vf18,0(s2)
        vf18.w = VF00.w;                                                   // 400abbd8 vmove.w vf18,vf0
        vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};  // 400abbdc
        vf11 = load(quat_ptr);                                             // 400abbe0 lqc2 vf11,0(s1)
        vf14 = {0.0f, 0.0f, 0.0f, 0.0f};                                   // 400abbe4 vmr32.w
        vf15 = {0.0f, 0.0f, 0.0f, 0.0f};                                   // 400abbe8 vmr32.w
        vf16 = {0.0f, 0.0f, 0.0f, 0.0f};                                   // 400abbec vmr32.w
        ACC = vopmula(vf11, vf12);                                         // 400abbf0
        vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};                              // 400abbf4
        vf10 = {ACC.x + vf11.x * vf12.x, ACC.y + vf11.y * vf12.y, ACC.z + vf11.z * vf12.z,
                0.0f};                                                     // 400abbf8 (ACC reused)
        vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};  // 400abbfc
        ACC = vopmula(vf11, vf10);                                         // 400abc00
        vf15 = {ACC.x + vf10.x * vf11.w, ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};  // 400abc04
        vf16 = {ACC.x - vf10.x * vf11.w, ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};  // 400abc08
        ACC = vopmula(vf13, vf12);                                                                   // 400abc0c
        vf17 = {ACC.x + vf13.x * vf12.x, ACC.y + vf13.y * vf12.y, ACC.z + vf13.z * vf12.z, 0.0f};    // 400abc10
        ACC = vopmula(vf15, vf12);                                                                   // 400abc14
        vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};                                                        // 400abc18
        vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};                          // 400abc1c
        vf17 = vmove_yz(vf17, vf14);                                                                 // 400abc20
        vf14 = vmove_y(vf14, vf16);                                                                  // 400abc24
        vf16 = vmove_y(vf16, vf15);                                                                  // 400abc28
        vf15 = vmove_y(vf15, vf17);                                                                  // 400abc2c
        vf14 = vmove_z(vf14, vf15);                                                                  // 400abc30
        vf15 = vmove_z(vf15, vf16);                                                                  // 400abc34
        vf16 = vmove_z(vf16, vf17);                                                                  // 400abc38
        ACC = vmulabc_x(vf14, vf8);                                                                  // 400abc3c
        ACC = vmaddabc_y(ACC, vf15, vf8);                                                            // 400abc40
        ACC = vmaddabc_z(ACC, vf16, vf8);                                                            // 400abc44
        vf10_result = vmaddbc_w(ACC, vf18, vf8);                                                     // 400abc48

        store(pointA, vf10_result);  // 400abc4c sqc2 vf10,0(v0)  [v0 = sp+0x30]

        const std::int32_t* hit = ::manager::ClipCollisionFinderCallBack(
            out_hit,                                            // a0 (s6)
            pointA,                                             // a1 (sp+0x30 — disasm 0x400abc58)
            reinterpret_cast<const std::int32_t*>(prevPointA),  // a2 (sp+0x00 — disasm 0x400abc68)
            reinterpret_cast<std::int32_t*>(collDB),            // a3 (s5 = t0 collDB — disasm 0x400abc6c)
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(callback_t0)),  // t0 (callback 0x4025f688)
            0);                                                                 // t1 (flag = 0)

        if (hit != nullptr) {
            return 1;  // Hit detected, early exit (400abd3c)
        }

        float sin_neg = -arcOfs[1];
        arcOfs[1] = sin_neg;

        // 400abc8c-400abd08: the THIRD copy of the same block (the marker listed only two).
        vf8 = load(arcOfs);                                                // 400abc8c lqc2 vf8,0(s4)
        vf18 = load(motion_data);                                          // 400abc90 lqc2 vf18,0(s2)
        vf18.w = VF00.w;                                                   // 400abc94 vmove.w vf18,vf0
        vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};  // 400abc98
        vf11 = load(quat_ptr);                                             // 400abc9c lqc2 vf11,0(s1)
        vf14 = {0.0f, 0.0f, 0.0f, 0.0f};                                   // 400abca0 vmr32.w
        vf15 = {0.0f, 0.0f, 0.0f, 0.0f};                                   // 400abca4 vmr32.w
        vf16 = {0.0f, 0.0f, 0.0f, 0.0f};                                   // 400abca8 vmr32.w
        ACC = vopmula(vf11, vf12);                                         // 400abcac
        vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};                              // 400abcb0
        vf10 = {ACC.x + vf11.x * vf12.x, ACC.y + vf11.y * vf12.y, ACC.z + vf11.z * vf12.z,
                0.0f};                                                     // 400abcb4 (ACC reused)
        vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};  // 400abcb8
        ACC = vopmula(vf11, vf10);                                         // 400abcbc
        vf15 = {ACC.x + vf10.x * vf11.w, ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};  // 400abcc0
        vf16 = {ACC.x - vf10.x * vf11.w, ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};  // 400abcc4
        ACC = vopmula(vf13, vf12);                                                                   // 400abcc8
        vf17 = {ACC.x + vf13.x * vf12.x, ACC.y + vf13.y * vf12.y, ACC.z + vf13.z * vf12.z, 0.0f};    // 400abccc
        ACC = vopmula(vf15, vf12);                                                                   // 400abcd0
        vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};                                                        // 400abcd4
        vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};                          // 400abcd8
        vf17 = vmove_yz(vf17, vf14);                                                                 // 400abcdc
        vf14 = vmove_y(vf14, vf16);                                                                  // 400abce0
        vf16 = vmove_y(vf16, vf15);                                                                  // 400abce4
        vf15 = vmove_y(vf15, vf17);                                                                  // 400abce8
        vf14 = vmove_z(vf14, vf15);                                                                  // 400abcec
        vf15 = vmove_z(vf15, vf16);                                                                  // 400abcf0
        vf16 = vmove_z(vf16, vf17);                                                                  // 400abcf4
        ACC = vmulabc_x(vf14, vf8);                                                                  // 400abcfc
        ACC = vmaddabc_y(ACC, vf15, vf8);                                                            // 400abd00
        ACC = vmaddabc_z(ACC, vf16, vf8);                                                            // 400abd04
        vf10_result = vmaddbc_w(ACC, vf18, vf8);                                                     // 400abd08

        store(pointB, vf10_result);  // 400abd0c sqc2 vf10,0(v0)  [v0 = sp+0x40]

        hit = ::manager::ClipCollisionFinderCallBack(
            out_hit,                                        // a0 (s6)
            prevPointB,                                     // a1 (sp+0x10 — disasm 0x400abd1c)
            reinterpret_cast<const std::int32_t*>(pointB),  // a2 (sp+0x40 — disasm 0x400abd10 a2=v0)
            reinterpret_cast<std::int32_t*>(collDB),        // a3 (s5 = t0 collDB — disasm 0x400abd20)
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(callback_t0)),  // t0 (callback 0x4025f688)
            0);                                                                 // t1 (flag = 0)

        if (hit != nullptr) {
            return 1;  // Hit detected
        }

        store(prevPointA, load(pointA));  // Copy sp+0x30 to sp+0x00
        store(prevPointB, load(pointB));  // Copy sp+0x40 to sp+0x10

        // Continue to next iteration (bne at 400abd54)
    }

    // ====================
    // EPILOGUE
    // ====================
    return 0;  // No collision detected across all samples
}

}  // namespace manager
