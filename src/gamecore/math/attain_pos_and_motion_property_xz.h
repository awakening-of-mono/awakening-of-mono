#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include "../../manager/character/character_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../../manager/motion/motion_kind_struct.h"

// Forward declarations for manager/kernel functions called from gamecore namespace
namespace manager {
int32_t GetMotionResourceFrames(int32_t motionPtr);
}

namespace kernel {
float iosGetATan2fExact(float x, float y);
float iosGetACosfExact(float x);
}

namespace gamecore {

// Exact port of calcAttainPosForDirExec (RETAIL GAMECORE 0x4020C8F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ED220 -- user path work offsets
// UPGRADED: mods -- calcAttainPosForDirExec is hookable
inline void calcAttainPosForDirExec(std::int32_t obj, uint8_t* paramsRaw, uint8_t* target_pos, uint8_t* out_pos) {
    AOM_MOD_HOOK(calcAttainPosForDirExec, obj, paramsRaw, target_pos, out_pos);
    ::gamecore::UserPathWork* const params = reinterpret_cast<::gamecore::UserPathWork*>(paramsRaw);
    using namespace vu0;

    // Get the character class (0x401ed23c `jal 0x000419e0`, reloc-named GetCharacterClass ->
    // MANAGER 0x402419E0).  Its delay slot is `daddu s2,a2,zero`, so a0 is forwarded UNCHANGED,
    // and v0 is a 32-bit PS2 address — int32_t is this tree's flat-address carrier for it.
    ::manager::CharacterClass* const work =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));


    const std::int32_t src_pos_addr = static_cast<std::int32_t>(work->layout.posPtr.addr);
    vec4f src_pos = load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(src_pos_addr)));

    // Load target position
    vec4f target = load(target_pos);

    // Compute direction: target - src_pos (vsub.xyzw)
    vec4f dir = vsub(target, src_pos);

    // Zero out Y component for horizontal-only direction (afa00004: sw zero,4(sp))
    dir.y = 0.0f;

    // Normalize direction (VU0: vmul.xyz, vmulabc chain, vrsqrt, vmulq)
    // This is the normalize3 pattern but we need to preserve the zero Y
    dir = vmove_xyz(dir, vmulq(dir, vrsqrt(VF00.w, dot3(dir, dir))));  // 0x401ed278, no guard

    // Compute distance scalar (float math at 401ed288-401ed2a4)
    float range_min = params->attainRange[4];                       // c6000010
    float range_max = params->attainRange[5];                       // c6020014
    float base_dist = params->attainRange[2];                       // c6010008
    float avg_range = (range_min + range_max) * 0.5f;               // 3c013f00 = 0.5f
    float distance = base_dist + avg_range;

    // Scale direction by distance (vmulbc.xyz.x)
    dir.x *= distance;
    dir.y *= distance;
    dir.z *= distance;

    // Add back to source position (vadd.xyzw)
    vec4f result = vadd(dir, src_pos);

    // Store result to output
    store(out_pos, result);

    // Add Y offset to output (c6020004: lwc1 f2,4(s0), add to result.y)
    float y_offset = params->attainRange[1];
    float final_y = result.y + y_offset;
    *reinterpret_cast<float*>(out_pos + 4) = final_y;

    // Set W component to 1.0 (e621000c: swc1 f1,12(s1) where f1 = 1.0)
    *reinterpret_cast<float*>(out_pos + 12) = 1.0f;
}

// Exact port of analyzeMotionPropertyXZ (PREVIEW GAMECORE 0x401ED938):
// UPGRADED: mods -- analyzeMotionPropertyXZ is hookable
//   Same as analyzeMotionProperty but zeros Y component before magnitude calculation.
//   This computes XZ-plane-only magnitude (horizontal distance).
//   VU0 patterns: vsqrt for XZ magnitude, normalize with vrsqrt + vmulq, atan2 for angle.
inline void analyzeMotionPropertyXZ(uint8_t* src1, uint8_t* src2, float scale1, float scale2, float* out_magnitude,
                                    float* out_ratio, float* out_angle) {
    AOM_MOD_HOOK(analyzeMotionPropertyXZ, src1, src2, scale1, scale2, out_magnitude, out_ratio, out_angle);
    using namespace vu0;

    // VU0 accumulator.  On the hardware ACC is a persistent register, written by the
    // vmulabc/vmaddabc chains at 0x401ed9dc-0x401ed9e4 AND again at 0x401eda4c-0x401eda54,
    // i.e. across two sibling blocks — so it is declared once at function scope.
    vec4f ACC;

    // Stack frame (144 bytes = 0x90)
    alignas(16) float sp0[4];
    alignas(16) float sp10[4];
    alignas(16) float sp20[4];
    uint8_t* vec_output = reinterpret_cast<uint8_t*>(sp20);  // sp+0x20
    uint8_t* vec_temp = reinterpret_cast<uint8_t*>(sp0);     // sp+0
    uint8_t* vec_norm = reinterpret_cast<uint8_t*>(sp10);    // sp+0x10

    // The result is read as a SIGNED 32-bit word (0x401ED9BC `cvt.s.w f20,f20`).
    uint8_t* src2_ptr = reinterpret_cast<::manager::MotionKind*>(src2)->resource50;
    const std::int32_t kernel_result =
        ::manager::GetMotionResourceFrames(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(src2_ptr)));

    // Convert src2[92] to float, multiply by scale1
    int32_t src2_val = reinterpret_cast<::manager::MotionKind*>(src2)->frameRate;
    float src2_float = static_cast<float>(src2_val);
    float scaled_val = src2_float * scale1;

    // Convert kernel_result to float
    float kernel_float = static_cast<float>(kernel_result);

    ::manager::PredictMotionGeometryPotentialWithScaleElem(vec_output, vec_temp, src1, src2, scale2, -1.0f);

    // If out_magnitude provided, compute XZ-plane magnitude (zero Y first)
    if (out_magnitude != nullptr) {
        // Zero Y component (afa00004: sw zero,4(sp))
        *reinterpret_cast<uint32_t*>(vec_temp + 4) = 0;

        // VU0: load vector, compute squared magnitude, vsqrt
        vec4f vf7 = load(vec_temp);
        vf7 = vmul(vf7, vf7);  // Square components

        // Dot product into vf7.w
        ACC = vmulabc_x(VF00, vf7);
        ACC = vmaddabc_y(ACC, VF00, vf7);
        vf7 = vmaddbc_z(ACC, VF00, vf7);

        float mag = vsqrt(vf7.w);  // 0x401ed9e8 vsqrt Q,vf7w
        *out_magnitude = mag;
    }

    // If out_ratio provided, compute ratio (same as analyzeMotionProperty)
    if (out_ratio != nullptr) {
        float denominator =
            ::manager::GetMotionStretchRatio(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(src2_ptr)));
        float numerator = kernel_float - scale2;
        float ratio = ::vu0::ps2_div(::vu0::ps2_div(numerator, denominator), scaled_val);
        *out_ratio = ratio;
    }

    // If out_angle provided, normalize and compute angle (same as analyzeMotionProperty)
    if (out_angle != nullptr) {
        ::kernel::GetZDirFromQuaternion(reinterpret_cast<float*>(vec_norm), reinterpret_cast<const float*>(vec_output));
        *reinterpret_cast<uint32_t*>(vec_norm + 4) = 0;  // Zero Y

        vec4f vf5 = load(vec_norm);
        vec4f vf7 = vmul(vf5, vf5);
        ACC = vmulabc_x(VF00, vf7);
        ACC = vmaddabc_y(ACC, VF00, vf7);
        vf7 = vmaddbc_z(ACC, VF00, vf7);

        float inv_len = ::vu0::vrsqrt(::vu0::VF00.w, vf7.w);
        vf5 = ::vu0::vmove_xyz(vf5, ::vu0::vmulq(vf5, inv_len));
        store(vec_norm, vf5);

        float x = *reinterpret_cast<float*>(vec_norm);
        float z = *reinterpret_cast<float*>(vec_norm + 8);
        float angle = ::kernel::iosGetATan2fExact(x, z);
        *out_angle = -angle;
    }
}

// Exact port of getTurnAndPitchFromQuaternion (PREVIEW GAMECORE 0x401EDFC8) -- PREVIEW build.
// UPGRADED: mods -- getTurnAndPitchFromQuaternion is hookable
inline void getTurnAndPitchFromQuaternion(const float* quat, float* outTurn, float* outPitch) {
    AOM_MOD_HOOK(getTurnAndPitchFromQuaternion, quat, outTurn, outPitch);
    using namespace vu0;

    const vec4f vf4 = load(quat);

    vec4f vf5 = vmul(vf4, vf4);
    vec4f vf6 = vmr32(vf4);
    vec4f vf7 = vmul(vf6, vf4);
    vf6 = vmr32(vf6);
    const vec4f vf8 = vmul(vf6, vf4);

    vf6.z = VF00.z - vf5.x;
    vf6.z = vf6.z - vf5.y;
    vf6.y = vf7.y + vf7.w;
    vf6.x = vf8.x - vf8.y;
    vf6.w = VF00.w - VF00.w;
    vf5.w = VF00.w + VF00.w;
    // 0x401ee014  4bc5319b  vmulbc.xyz.w vf6,vf6,vf5 dest xyz, bc w: vf6.xyz *= 2.0f
    //   vfd IS the first argument, so vmulbc_xyz_w's carried .w is vf6's own -- case (b) of
    //   the caveat in vu0_intrinsics.h.
    vf6 = vmulbc_xyz_w(vf6, vf5);
    vf6.z = vf6.z + VF00.w;

    vec4f dir = vf6;
    vec4f dirXZ = dir;
    dirXZ.y = 0.0f;

    // Normalize the XZ projection.  Canonical VU0 normalize3: squares, ACC dot into .w,
    // vrsqrt, vmulq.  Because dirXZ.y is 0 the sum is dir.x^2 + dir.z^2.
    // 0x401ee030  da050000  lqc2 vf5,0(s0)
    vf5 = load(&dirXZ);
    vf7 = vmul(vf5, vf5);
    vec4f ACC = vmulabc_x(VF00, vf7);
    ACC = vmaddabc_y(ACC, VF00, vf7);
    vf7 = vmaddbc_z(ACC, VF00, vf7);
    const float q = vrsqrt(VF00.w, vf7.w);
    vf5.x = vf5.x * q;
    vf5.y = vf5.y * q;
    vf5.z = vf5.z * q;
    store(&dirXZ, vf5);

    *outTurn = ::kernel::iosGetATan2fExact(dirXZ.x, dirXZ.z);

    // Dot the ORIGINAL dir against the normalized XZ direction.  dirXZ.y is 0, so the y term
    // drops out and the result is sqrt(dir.x^2 + dir.z^2) = cos(elevation).
    // 0x401ee064  dba50000  lqc2 vf5,0(sp)    the original quad, Y lane intact
    vf5 = load(&dir);
    vf6 = load(&dirXZ);
    vf7.x = VF00.x + VF00.w;
    vf6 = vmul(vf5, vf6);
    ACC = vaddabc_x(VF00, vf6);
    ACC = vmaddabc_y(ACC, vf7, vf6);
    vf6 = vmaddbc_z(ACC, vf7, vf6);
    const float pitch = ::kernel::iosGetACosfExact(vf6.x);

    *outPitch = pitch;
    if (0.0f <= dir.y) {
        *outPitch = -pitch;
    }
    // 0x401ee0b0..0x401ee0c4  ld s0/s1/s2/ra ; jr ra ; addiu sp,sp,64
}

// Exact port of getBankAndPitchFromDir (PREVIEW GAMECORE 0x401EE0C8):
// UPGRADED: mods -- getBankAndPitchFromDir is hookable
inline void getBankAndPitchFromDir(const float* dir, float* outBank, float* outPitch) {
    AOM_MOD_HOOK(getBankAndPitchFromDir, dir, outBank, outPitch);
    using namespace vu0;

    // Step 1: Build XY vector (zero Z, keep W): {dir.x, dir.y, 0, dir.w}
    vec4f xy;
    xy.x = dir[0];
    xy.y = dir[1];
    xy.z = 0.0f;
    xy.w = dir[3];

    vec4f vf5 = load(&xy);
    // Compute squared length of XY: dot(xy,xy)
    vec4f vf7 = vmul(vf5, vf5);           // vmul.xyz vf7,vf5,vf5
    vec4f ACC = vmulabc_x(VF00, vf7);     // vmulabc.w.x ACC,vf0,vf7  → ACC.w = vf7.x
    ACC = vmaddabc_y(ACC, VF00, vf7);     // vmaddabc.w.y  → ACC.w += vf7.y
    vf7 = vmaddbc_z(ACC, VF00, vf7);      // vmaddbc.w.z  → vf7.w = ACC.w + 0 = x²+y²
    float q = vrsqrt(VF00.w, vf7.w);      // Q = 1/sqrt(x²+y²)
    vf5 = vmove_xyz(vf5, vmulq(vf5, q));  // vmulq.xyz
    store(&xy, vf5);

    // Step 3: bank = -atan2(normalized_x, normalized_y)
    *outBank = -::kernel::iosGetATan2fExact(xy.x, xy.y);

    vec4f vf_orig = load(dir);
    vec4f vf_norm = load(&xy);
    // 0x401ee134..144: vaddbc.x.w makes vf7.x = 1, then vaddabc.x.x / vmaddabc.x.y / vmaddbc.x.z.
    float dotProd = dot3(vf_orig, vf_norm);

    // Step 5: pitch = acos(dotProd)
    float pitch = ::kernel::iosGetACosfExact(dotProd);

    // Step 6: Negate if dir.z < 0
    if (dir[2] < 0.0f) {
        pitch = -pitch;
    }
    *outPitch = pitch;
}

}  // namespace gamecore

#include "../locomotion/human_ctrl_work_setters.h"
// === end transitional wrapper ===
