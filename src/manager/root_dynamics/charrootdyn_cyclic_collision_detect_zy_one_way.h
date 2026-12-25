#pragma once
// Exact port of charrootdyn_getCyclicCollisionDetectZYOneWay (PREVIEW MANAGER 0x4025E910)

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

// Collision-filter callback wired at its raw-address site below. Declared at
// GLOBAL scope, extern "C" (NOT inside any namespace — a namespaced extern-C
// decl aliases the global symbol and makes &fn an ambiguous overload set).
extern "C" std::int64_t collisionSurfTypeExclude30CB(std::int32_t* entry,
                                                     std::int32_t unusedFilterArg);  // 0x4025f688

namespace kernel {
float iosGetTableSin(int16_t angle);  // 0x40011530 - ported in kernel
float iosGetTableCos(int16_t angle);  // 0x40011580 - ported in kernel
}

namespace manager {

// ClipCollisionFinderCallBack (0x402A09F0) - ported in clip_finder.h
int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                     int32_t* collDB, void* filterCB, int32_t filterParam);

// Exact port of charrootdyn_getCyclicCollisionDetectZYOneWay (PREVIEW MANAGER 0x4025E910)
// UPGRADED: mods -- charrootdyn_getCyclicCollisionDetectZYOneWay is hookable
//   UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools, so
//   f(ptr,ptr,ptr,ptr,int,float,ptr) and f(ptr,float,ptr,ptr,int,ptr) compile to
//   IDENTICAL PS2 code. On x64 they differ. CHOICE: float as arg2.  No host call site remains
//   to break the tie; the order stands as first ported so the mod hook signature is unchanged.
//
//   Args:
//     arg0 (a0/s8): collision context pointer
//     radius (f12/f21): radius of the circular sweep
//     posData (a1/s3): 16-byte position vector
//     quatData (a2/s2): 16-byte quaternion
//     count (a3/s4): number of angular steps to test
//     arg6 (t0/s7): collision DB pointer
inline int charrootdyn_getCyclicCollisionDetectZYOneWay(uint8_t* arg0, float radius, const uint8_t* posData,
                                                        const uint8_t* quatData, int count, uint8_t* arg6) {
    AOM_MOD_HOOK(charrootdyn_getCyclicCollisionDetectZYOneWay, arg0, radius, posData, quatData, count, arg6);
    using namespace vu0;

    // Stack frame: 208 bytes.
    alignas(16) float sp0[4] = {};
    alignas(16) float sp10[4] = {};
    alignas(16) float sp20[4] = {};
    alignas(16) float sp30[4] = {};

    // Constants from binary (verified hex)
    constexpr float NEG_PI = -0x1.921fb4p-1f;     // 0xbf490fda at 0x400ae974
    constexpr float POS_PI = 0x1.921fb4p-1f;      // 0x3f490fda at 0x400ae988
    constexpr float SCALE_32K = 32768.0f;         // 0x47000000 at 0x400aea08
    constexpr float PI_SCALE = 3.1415925f;        // 0x4049 0fda at 0x400aeab8
    constexpr float QUARTER_PI = 0x1.921fb4p-1f;  // 0x3f49 0fda at 0x400aeabc
    constexpr float ONE = 1.0f;                   // 0x3f800000 at 0x400ae9c8

    // Handle negative radius (0x400ae920-0x400ae990)
    float absRadius = radius;
    float angleOffset;
    if (radius < 0.0f) {
        absRadius = -radius;
        angleOffset = POS_PI;  // 0x400ae988
    } else {
        angleOffset = NEG_PI;  // 0x400ae974
    }

    // Early exit check (assembly jumps to 0x400aec08 if this path taken)
    // This appears to be dead code in the binary (unreachable beq after nop)

    // Calculate angle step (0x400ae9b0-0x400ae9ec)
    float angleStep = ::vu0::ps2_div(ONE, static_cast<float>(count));  // f22 = 1.0 / count

    // First iteration setup (0x400ae9a8-0x400aea24)
    float angle0 = ::vu0::ps2_div((angleOffset * SCALE_32K), PI_SCALE);  // 0x400ae9c4-0x400ae9e8
    int16_t angle0Int = static_cast<int16_t>(angle0);                    // cvt.w.s + extract

    // Get sin/cos for first angle (0x400ae9fc-0x400aea14)
    float sin0 = ::kernel::iosGetTableSin(angle0Int);
    float cos0 = ::kernel::iosGetTableCos(angle0Int);
    sin0 *= absRadius;
    cos0 *= absRadius;

    // Build input vector for first transform (0x400aea18-0x400aea20)
    float* inputVec0 = sp10;
    inputVec0[0] = 0.0f;
    inputVec0[1] = sin0;
    inputVec0[2] = cos0;
    inputVec0[3] = ONE;

    // VU0 transformation (0x400aea24-0x400aeaa0)
    // Load inputs
    vec4f vf8 = load(inputVec0);  // 400aea24 lqc2 vf8,0(v0)
    vec4f vf18 = load(posData);   // 400aea28 lqc2 vf18,0(s3)
    vf18 = vmove_w(vf18, VF00);
    vec4f vf12 = vaddbc_w(VF00, VF00);
    vec4f vf11 = load(quatData);  // 400aea34 lqc2 vf11,0(s2)

    // 400aea38/3c/40 vmr32.w vf14/vf15/vf16,vf0 — ONLY lane .w is written (= vf0.x = 0).
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    vec4f ACC = vopmula(vf11, vf12);  // 400aea44 4bcc5afe vopmula.xyz ACC,vf11,vf12
    vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};
    vec4f vf10 = vmadd_xyz(ACC, vf11, vf12);
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
    ACC = vopmula(vf11, vf10);  // 400aea54 4bca5afe vopmula.xyz ACC,vf11,vf10
    vf15 = {ACC.x + vf10.x * vf11.w, ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};
    vf16 = {ACC.x - vf10.x * vf11.w, ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};
    ACC = vopmula(vf13, vf12);  // 400aea60 4bcc6afe vopmula.xyz ACC,vf13,vf12
    vec4f vf17 = vmadd_xyz(ACC, vf13, vf12);
    ACC = vopmula(vf15, vf12);  // 400aea68 4bcc7afe vopmula.xyz ACC,vf15,vf12
    vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};
    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};
    // 400aea74..400aea8c: the seven lane-masked vmoves.  vu0::vmove_* take (dest, src) and
    // the mnemonic is `vmove.<mask> vfd,vfs`, so vfd is the FIRST argument -- the old
    // spellings had the two the wrong way round.
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // Matrix multiply: result = [vf14 vf15 vf16 vf18] * vf8
    vec4f vf10_result = mat4_mul_vec4(vf14, vf15, vf16, vf18, vf8);
    store(sp0, vf10_result);  // sp+0x00

    // Main loop (0x400aeaa4-0x400aec00)
    if (count <= 0)
        return 0;

    for (int i = 0; i < count; i++) {
        // Calculate angle for this iteration (0x400aeae0-0x400aeb28)
        float iPlus1 = static_cast<float>(i + 1);
        float angleRad = (iPlus1 * PI_SCALE * angleStep) - QUARTER_PI;
        if (radius < 0.0f) {
            angleRad = -angleRad;
        }
        float angle = ::vu0::ps2_div((angleRad * SCALE_32K), PI_SCALE);
        int16_t angleInt = static_cast<int16_t>(angle);

        // Get sin/cos (0x400aeb28-0x400aeb48)
        float sinI = ::kernel::iosGetTableSin(angleInt);
        float cosI = ::kernel::iosGetTableCos(angleInt);
        sinI *= absRadius;
        cosI *= absRadius;

        // Build input vector (0x400aeb08-0x400aeb4c)
        float* inputVecI = sp30;
        inputVecI[0] = 0.0f;
        inputVecI[1] = sinI;
        inputVecI[2] = cosI;
        inputVecI[3] = ONE;

        // VU0 transformation (0x400aeb4c-0x400aebc8)
        vec4f vf8_i = load(inputVecI);  // 400aeb4c lqc2 vf8,0(s5)
        vec4f vf18_i = load(posData);   // 400aeb50 lqc2 vf18,0(s3)
        vf18_i = vmove_w(vf18_i, VF00);
        vec4f vf12_i = vaddbc_w(VF00, VF00);
        vec4f vf11_i = load(quatData);  // 400aeb5c lqc2 vf11,0(s2)
        // 400aeb60/64/68 vmr32.w vf14/vf15/vf16,vf0 — ONLY lane .w is written (= vf0.x = 0).
        vec4f vf14_i = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf15_i = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf16_i = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

        // Same 26-word block; rows feed the UNMASKED 400aebb8/bc/c0, so their .w are LIVE.
        ACC = vopmula(vf11_i, vf12_i);  // 400aeb6c 4bcc5afe vopmula.xyz ACC,vf11,vf12
        vf11_i = {ACC.x, ACC.y, ACC.z, vf11_i.w};
        vec4f vf10_i = vmadd_xyz(ACC, vf11_i, vf12_i);
        vec4f vf13_i = {vf11_i.x * vf10_i.x, vf11_i.y * vf10_i.y, vf11_i.z * vf10_i.z, 0.0f};
        ACC = vopmula(vf11_i, vf10_i);  // 400aeb7c 4bca5afe vopmula.xyz ACC,vf11,vf10
        vf15_i = {ACC.x + vf10_i.x * vf11_i.w, ACC.y + vf10_i.y * vf11_i.w, ACC.z + vf10_i.z * vf11_i.w, vf15_i.w};
        vf16_i = {ACC.x - vf10_i.x * vf11_i.w, ACC.y - vf10_i.y * vf11_i.w, ACC.z - vf10_i.z * vf11_i.w, vf16_i.w};
        ACC = vopmula(vf13_i, vf12_i);  // 400aeb88 4bcc6afe vopmula.xyz ACC,vf13,vf12
        vec4f vf17_i = vmadd_xyz(ACC, vf13_i, vf12_i);
        ACC = vopmula(vf15_i, vf12_i);  // 400aeb90 4bcc7afe vopmula.xyz ACC,vf15,vf12
        vf15_i = {ACC.x, ACC.y, ACC.z, vf15_i.w};
        vf14_i = {vf12_i.x - vf17_i.x, vf12_i.y - vf17_i.y, vf12_i.z - vf17_i.z, vf14_i.w};
        // 400aeb9c..400aebb4: seven lane-masked vmoves, dest FIRST
        vf17_i = vmove_yz(vf17_i, vf14_i);
        vf14_i = vmove_y(vf14_i, vf16_i);
        vf16_i = vmove_y(vf16_i, vf15_i);
        vf15_i = vmove_y(vf15_i, vf17_i);
        vf14_i = vmove_z(vf14_i, vf15_i);
        vf15_i = vmove_z(vf15_i, vf16_i);
        vf16_i = vmove_z(vf16_i, vf17_i);

        vec4f vf10_res = mat4_mul_vec4(vf14_i, vf15_i, vf16_i, vf18_i, vf8_i);
        store(sp20, vf10_res);  // sp+0x20 (s6)

        // Call ClipCollisionFinderCallBack (0x400aebcc-0x400aebec)
        // a0=arg0, a1=sp20, a2=sp0, a3=arg6, t0=0x4025f688 (collisionSurfTypeExclude30CB), t1=0
        int32_t* collResult = ClipCollisionFinderCallBack(arg0, sp20, reinterpret_cast<const int32_t*>(sp0),
                                                          reinterpret_cast<int32_t*>(arg6),
                                                          reinterpret_cast<void*>(&collisionSurfTypeExclude30CB), 0);

        // Check result (0x400aebf0-0x400aebfc)
        if (collResult != nullptr) {
            return 1;  // Early exit on collision (0x400ae9a0)
        }

        // Copy result for next iteration (0x400aebf8-0x400aec00)
        std::memcpy(sp0, sp20, 16);
    }

    return 0;  // No collision found (0x400aec04)
}

}  // namespace manager
