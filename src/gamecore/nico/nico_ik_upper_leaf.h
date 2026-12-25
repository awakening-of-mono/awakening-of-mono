#pragma once

#include <cstring>
#include "../../kernel/math/ios_math_constants.h"
#include "nico_script_funcs_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
// Exact port of nico_IK_legCalcAndSetUpper (RETAIL GAMECORE 0x4013AA80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40135578 -- the limit object's fields move +4, and the class takes the bone's limit, a 1.0 weight and the result quaternion
// UPGRADED: mods -- nico_IK_legCalcAndSetUpper is hookable
inline void nico_IK_legCalcAndSetUpper(::manager::MotIkCtrlWork* ikParam) {
    AOM_MOD_HOOK(nico_IK_legCalcAndSetUpper, ikParam);
    using namespace vu0;

    // Stack frame: 192 bytes
    vec4f sp;          // sp+0
    vec4f yAxis;       // sp+16
    vec4f scaledDir;   // sp+32
    vec4f localDir;    // sp+48
    uint8_t sp64[16];  // sp+80
    float f20, angleA, reachSq, lenBSq, lenASq, reach, lenA;

    uint32_t* temp_ptr = ::kernel::ps2mem::ps2ptr<uint32_t>(ikParam->typeParameterRef);
    uint32_t index_key = temp_ptr[0];

    // s2 is never null-tested: an unresolved ref reads page 0.
    const ::manager::MotionIkLegTypeParameterSegment* s2_obj;
    {
        extern int32_t DldSysUndefSymbol;
        const uint32_t ref = ikParam->typeParameterRef;
        const uint32_t offset = index_key & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t objAddr = offset != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - offset) : 0u;
        uint32_t segmentAddr = 0;
        if (objAddr != 0 && objAddr != static_cast<uint32_t>(DldSysUndefSymbol)) {
            const ::kernel::SheetHeader* const sheet = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(objAddr);
            segmentAddr = sheet->dataAdrs +
                          ((index_key >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                              sheet->type->recordSize;
        }
        s2_obj = ::kernel::ps2mem::ps2ptr<const ::manager::MotionIkLegTypeParameterSegment>(segmentAddr);
    }

    uint8_t* global1 = reinterpret_cast<uint8_t*>(::nicoIkLegMirror());
    vec4f vf7 = load(global1);
    vf7 = vmul(vf7, vf7);
    vf7.x = vf7.x + vf7.y;
    vf7.x = vf7.x + vf7.z;
    *reinterpret_cast<float*>(&lenASq) = vf7.x;
    lenA = ::vu0::ps2_sqrt(lenASq);

    // The second length reads a different cell from global1.
    uint8_t* global1b = reinterpret_cast<uint8_t*>(::nicoIkLegDir());
    vec4f vf7_2 = load(global1b);
    vf7_2 = vmul(vf7_2, vf7_2);
    vf7_2.x = vf7_2.x + vf7_2.y;
    vf7_2.x = vf7_2.x + vf7_2.z;
    *reinterpret_cast<float*>(&lenBSq) = vf7_2.x;
    float f1_len2 = ::vu0::ps2_sqrt(lenBSq);

    // Third length: distance between two points
    uint8_t* global2 = reinterpret_cast<uint8_t*>(::nicoIkLegTargetPos());
    vec4f vf5_pos1 = load(global2);

    int32_t bone_idx = ikParam->nodeIndex;
    uint8_t* bone_struct = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ikParam->matrices));
    uint32_t bone_offset = bone_idx << 6;  // * 64
    uint8_t* bone_data = bone_struct + bone_offset + 0x30;
    vec4f vf6_pos2 = load(bone_data);

    vec4f vf5_diff = vmove_xyz(vf5_pos1, vsub(vf5_pos1, vf6_pos2));
    store(&sp, vf5_diff);

    vec4f vf7_dist = load(&sp);
    vf7_dist = vmul(vf7_dist, vf7_dist);
    vf7_dist.x = vf7_dist.x + vf7_dist.y;
    vf7_dist.x = vf7_dist.x + vf7_dist.z;
    *reinterpret_cast<float*>(&reachSq) = vf7_dist.x;
    reach = ::vu0::ps2_sqrt(reachSq);

    // Law of cosines: check if target is reachable
    float sum_lengths = lenA + f1_len2;
    if (!(reach < sum_lengths)) {
        // Out of reach: the bc1f delay slot forms the nicoIkLegAngleSum cell, and it is zeroed.
        ::nicoIkLegAngleSum() = 0.0f;
        f20 = 0.0f;
    } else {
        // Law of cosines for two-bone IK
        // f20 = 2 * f25 * f26
        f20 = reach + reach;

        // First angle: acos((f22 + f23 - f24) / (2*f25*f1_len2))
        float numerator1 = reachSq + lenBSq - lenASq;
        float denominator1 = f20 * f1_len2;
        f20 = f20 * lenA;  // Save for later
        float angle1_cos = ::vu0::ps2_div(numerator1, denominator1);
        angleA = ::kernel::iosGetACosfExact(angle1_cos);  // acos

        // Second angle: acos((f22 + f24 - f23) / (2*f25*f26))
        float numerator2 = reachSq + lenASq - lenBSq;
        float angle2_cos = ::vu0::ps2_div(numerator2, f20);
        f20 = ::kernel::iosGetACosfExact(angle2_cos);  // acos

        // Store sum of angles
        float total_angle = f20 + angleA;
        ::nicoIkLegAngleSum() = total_angle;

        uint32_t negate_flag = s2_obj->negateAngle;
        if (negate_flag != 0) {
            total_angle = -total_angle;
            f20 = -f20;
            ::nicoIkLegAngleSum() = total_angle;
        }
    }

    uint8_t* s0_char = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ikParam->characterObj));
    ::manager::CharacterClass* const charClass = ::manager::GetCharacterClass(s0_char);
    // cc+0x13c holds a pointer to the quaternion.  sp+16 is never read again.
    const uint8_t* const quat_ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(charClass->layout.quatPtr.addr);
    store(&yAxis, quat_axis_y(load(quat_ptr)));

    // Normalize direction vector: -1.0 / f25 * diff
    constexpr float neg_one = -1.0f;  // 0xbf800000
    float scale = ::vu0::ps2_div(neg_one, reach);
    vec4f vf5_dir = load(&sp);
    vec4f vf6_scale = qmtc2(scale);
    vf5_dir = vmulbc_xyz_x(vf5_dir, vf6_scale);
    store(&scaledDir, vf5_dir);

    // Quaternion-to-matrix conversion (same pattern as SCRFuncInputRotateMotionKey)
    int32_t bone_idx2 = ikParam->nodeIndex;
    uint8_t* quat_array = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ikParam->quats));
    uint32_t quat_offset = bone_idx2 << 4;  // * 16
    vec4f vf11_quat = load(quat_array + quat_offset);

    vec4f vf5_neg_x;
    vf5_neg_x.x = VF00.x - VF00.w;                   // vsubbc.x.w vf5,vf0,vf0 → -1.0
    vf11_quat = vmulbc_xyz_x(vf11_quat, vf5_neg_x);  // the conjugate, w kept
    store(sp64, vf11_quat);

    // Build quaternion-to-matrix (same as previous functions)
    vec4f vf12 = vaddbc_w(VF00, VF00);  // vaddbc.xyz.w: xyz = 1, only xyz read
    // vmr32.w vf14/vf15/vf16,vf0 writes ONLY lane .w (= vf0.x = 0)
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    vec4f acc = vopmula(vf11_quat, vf12);
    vf11_quat.x = acc.x + VF00.x * VF00.x;
    vf11_quat.y = acc.y + VF00.y * VF00.y;
    vf11_quat.z = acc.z + VF00.z * VF00.z;

    vec4f vf10;
    vf10.x = acc.x + vf11_quat.x * vf12.x;
    vf10.y = acc.y + vf11_quat.y * vf12.y;
    vf10.z = acc.z + vf11_quat.z * vf12.z;

    vec4f vf13;
    vf13.x = vf11_quat.x * vf10.x;
    vf13.y = vf11_quat.y * vf10.y;
    vf13.z = vf11_quat.z * vf10.z;

    acc = vopmula(vf11_quat, vf10);
    vf15.x = acc.x + vf10.x * vf11_quat.w;
    vf15.y = acc.y + vf10.y * vf11_quat.w;
    vf15.z = acc.z + vf10.z * vf11_quat.w;

    vf16.x = acc.x - vf10.x * vf11_quat.w;
    vf16.y = acc.y - vf10.y * vf11_quat.w;
    vf16.z = acc.z - vf10.z * vf11_quat.w;

    acc = vopmula(vf13, vf12);
    vec4f vf17;
    vf17.x = acc.x + vf13.x * vf12.x;
    vf17.y = acc.y + vf13.y * vf12.y;
    vf17.z = acc.z + vf13.z * vf12.z;

    acc = vopmula(vf15, vf12);
    vf15.x = acc.x + VF00.x * VF00.x;
    vf15.y = acc.y + VF00.y * VF00.y;
    vf15.z = acc.z + VF00.z * VF00.z;

    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;

    // vmove shuffle operations
    vf17.y = vf14.y;
    vf17.z = vf14.z;
    vf14.y = vf16.y;
    vf16.y = vf15.y;
    vf15.y = vf17.y;
    vf14.z = vf15.z;
    vf15.z = vf16.z;
    vf16.z = vf17.z;

    // Matrix × vector multiply
    vec4f vf8_input = load(&scaledDir);
    acc = vmulabc_x(vf14, vf8_input);
    acc = vmaddabc_y(acc, vf15, vf8_input);
    acc = vmaddabc_z(acc, vf16, vf8_input);
    vec4f vf10_output = vmaddbc_w(acc, VF00, vf8_input);
    store(&localDir, vf10_output);

    // a2's HI16/LO16 pair relocates against the KERNEL DATA import ZUnitVector (by NAME).
    ::kernel::GetDifferencialQuaternionWithNoRegularize(reinterpret_cast<float*>(sp64),
                                                        reinterpret_cast<const float*>(&localDir), ::ZUnitVector,
                                                        ikParam->fallbackAxis);

    // Quaternion multiply
    int32_t bone_idx3 = ikParam->nodeIndex;
    uint8_t* quat_list = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ikParam->localQuats));
    uint32_t quat_off = bone_idx3 << 4;
    vec4f vf11_q1 = load(quat_list + quat_off);
    vec4f vf12_q2 = load(sp64);

    // Hamilton product: q1 * q2
    vec4f vf13_prod = vmul(vf11_q1, vf12_q2);
    vf13_prod.x = vf13_prod.x + vf13_prod.y;  // vaddbc.x.y
    vf13_prod.x = vf13_prod.x + vf13_prod.z;  // vaddbc.x.z
    vf13_prod.w = vf13_prod.w - vf13_prod.x;  // vsubbc.w.x

    vec4f vf14_scaled1 = vmulbc_w(vf12_q2, vf11_q1);
    vec4f vf15_scaled2 = vmulbc_w(vf11_q1, vf12_q2);

    acc = vopmula(vf12_q2, vf11_q1);
    vec4f vf16_cross = vopmsub(acc, vf11_q1, vf12_q2);

    vf13_prod.x = vf14_scaled1.x + vf15_scaled2.x;
    vf13_prod.y = vf14_scaled1.y + vf15_scaled2.y;
    vf13_prod.z = vf14_scaled1.z + vf15_scaled2.z;

    vf13_prod.x = vf13_prod.x + vf16_cross.x;
    vf13_prod.y = vf13_prod.y + vf16_cross.y;
    vf13_prod.z = vf13_prod.z + vf16_cross.z;

    store(quat_list + quat_off, vf13_prod);

    // Load damping factor
    float damping = s2_obj->dampingPercent;
    constexpr float k0_01 = 0.01f;  // 0x3c23d70a
    constexpr float k1_0 = 1.0f;    // 0x3f80
    damping = damping * k0_01;

    float angle_blend = ::nicoIkLegBlendAngle();
    float blend = k1_0 - damping;
    float final_angle = angle_blend * blend;

    // Apply angle rotation to quaternion
    int32_t bone_idx4 = ikParam->nodeIndex;
    uint8_t* quat_ptr2 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ikParam->localQuats));
    uint8_t* target_quat = quat_ptr2 + (bone_idx4 << 4);
    // out and q alias (a1 = a0).
    ::kernel::RotQuaternionZExact(reinterpret_cast<float*>(target_quat), reinterpret_cast<const float*>(target_quat),
                                  final_angle);

    // Apply second angle rotation
    ::kernel::RotQuaternionXExact(reinterpret_cast<float*>(target_quat), reinterpret_cast<const float*>(target_quat),
                                  f20);

    // Normalize quaternion
    vec4f vf14_final = load(target_quat);
    vec4f vf15_sq = vmul(vf14_final, vf14_final);
    vf15_sq.x = vf15_sq.x + vf15_sq.y;  // vaddbc.x.y
    vf15_sq.x = vf15_sq.x + vf15_sq.z;  // vaddbc.x.z
    vf15_sq.x = vf15_sq.x + vf15_sq.w;  // vaddbc.x.w

    float invLen = vrsqrt(VF00.w, vf15_sq.x);
    vf15_sq = vmulq(vf14_final, invLen);
    store(target_quat, vf15_sq);

    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ikParam->characterObj)));
    const int32_t bone = ikParam->nodeIndex;
    ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(cc->ikNodeInterpFrames))[bone] = s2_obj->interpFrames;
    ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(cc->ikNodeInterpWeights))[bone] = 1.0f;
    std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cc->ikNodeTargetQuaternions)) + (bone << 4),
                reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(ikParam->localQuats)) +
                    (ikParam->nodeIndex << 4),
                16);  // GPR lq/sq
}

// Exact port of nico_IK_leafSetWithMotion (PREVIEW GAMECORE 0x401365A8):
// UPGRADED: mods -- nico_IK_leafSetWithMotion is hookable
inline void nico_IK_leafSetWithMotion() {
    AOM_MOD_HOOK(nico_IK_leafSetWithMotion);
    // Empty - no operation
}
}  // namespace gamecore
