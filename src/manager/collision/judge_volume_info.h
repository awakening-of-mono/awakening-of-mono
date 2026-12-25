#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include "../../kernel/math/ios_vector.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"
#include "judge_volume_info_struct.h"  // canonical unresolved helper decls
#include "../../kernel/math/ios_math_constants.h"

namespace manager {

// Forward declarations for bounding volume test helpers

// Exact port of CheckEllipticalSphereVolumeShape (PREVIEW MANAGER 0x402B05E8) — RELOCATED 2026-08-22 from
// UPGRADED: mods -- CheckEllipticalSphereVolumeShape is hookable
inline int CheckEllipticalSphereVolumeShape(const float* mtx, const float* point, const float* ellipsoid,
                                            const float* sphere) {
    AOM_MOD_HOOK(CheckEllipticalSphereVolumeShape, mtx, point, ellipsoid, sphere);
    using namespace vu0;

    float invMtx[16];
    ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(invMtx), reinterpret_cast<const std::uint8_t*>(mtx));

    // 402b0638/0648/065c: scaleZ/X/Y = 1.0 / ellipsoid[2/0/1]
    float scaleX = ::vu0::ps2_div(1.0f, ellipsoid[0]);
    float scaleY = ::vu0::ps2_div(1.0f, ellipsoid[1]);
    float scaleZ = ::vu0::ps2_div(1.0f, ellipsoid[2]);

    // 402b0674-0694: transform point by the inverse matrix
    vec4f vf8 = load(point);
    vec4f vf14 = load(invMtx + 0);
    vec4f vf15 = load(invMtx + 4);
    vec4f vf16 = load(invMtx + 8);
    vec4f vf17 = load(invMtx + 12);
    vec4f ACC = vmulabc_x(vf14, vf8);
    ACC = vmaddabc_y(ACC, vf15, vf8);
    ACC = vmaddabc_z(ACC, vf16, vf8);
    vec4f vf10 = vmaddbc_w(ACC, vf17, vf8);

    float tempVec[4];
    store(tempVec, vf10);

    // 402b06a0-06ac: scale xyz
    vec4f vf5 = load(tempVec);
    vf5.x *= scaleX;
    vf5.y *= scaleY;
    vf5.z *= scaleZ;
    store(tempVec, vf5);

    // 402b06b0-06cc: squared magnitude; reject when > 1.0
    float magSq = vf5.x * vf5.x + vf5.y * vf5.y + vf5.z * vf5.z;
    if (!(magSq <= 1.0f)) {  // c.ole.s f1,f3 ; bc1f
        return 0;
    }

    // 402b06d4-06e4: require sphere[1]^2 <= magSq
    float sphereRadiusSq = sphere[1] * sphere[1];
    if (!(sphereRadiusSq <= magSq)) {  // c.ole.s f0,f1 ; bc1f
        return 0;
    }

    // 402b06e8-06fc: cosHalf = iosGetCosf(sphere[0] * 0.5)
    float halfAngle = sphere[0] * 0.5f;
    float cosHalf = ::kernel::iosGetCosf(halfAngle);

    // 402b0700-071c: normalize (vrsqrt/vmulq)
    vf5 = load(tempVec);
    float len2 = vf5.x * vf5.x + vf5.y * vf5.y + vf5.z * vf5.z;
    float invLen = vrsqrt(1.0f, len2);  // vrsqrt Q,vf0w,vf7w
    vf5.x *= invLen;
    vf5.y *= invLen;
    vf5.z *= invLen;

    // 402b0724-0744: dot with ZUnitVector (reloc-NAMED; decoded 0x40033070 is +0x10 stale)
    vec4f zAxis = load(::ZUnitVector);
    float dot = vf5.x * zAxis.x + vf5.y * zAxis.y + vf5.z * zAxis.z;

    // 402b074c-0760: accept when cosHalf < dot
    if (cosHalf < dot) {
        return 1;
    }
    return 0;
}

// Exact port of CheckPositionInsideOfJudgeVolumeInfo (PREVIEW MANAGER 0x4026b8a8):
// UPGRADED: mods -- CheckPositionInsideOfJudgeVolumeInfo is hookable
inline int32_t CheckPositionInsideOfJudgeVolumeInfo(uint8_t* volumeInfo, const float* position) {
    AOM_MOD_HOOK(CheckPositionInsideOfJudgeVolumeInfo, volumeInfo, position);
    using namespace vu0;
    JudgeVolumeInfo* const vi = reinterpret_cast<JudgeVolumeInfo*>(volumeInfo);

    int32_t volumeType = vi->type;

    // vsub.xyzw / vmul.xyz / vaddbc.x.y / vaddbc.x.z (0x400BB8F4..0x400BB900): both adds write
    // lane x only, so this is (x^2 + y^2) + z^2.
    const vec4f diff = vsub(load(volumeInfo), load(position));
    const float distSq = (diff.x * diff.x + diff.y * diff.y) + diff.z * diff.z;

    alignas(16) float matrix[16];
    alignas(16) float scale[4];

    switch (volumeType) {
    case kJudgeVolumeEllipticalCylinder: {
        const float* dimensions = vi->scale;
        float radiusX = dimensions[0];
        float radiusZ = dimensions[2];
        float radius = (radiusZ <= radiusX) ? radiusX : radiusZ;
        float radiusY = dimensions[1];
        float maxRadius = radius * radius + radiusY * radiusY;

        if (!(distSq < maxRadius)) {  // c.olt.s f3,f0 ; bc1f
            return 0;
        }

        const float* q = vi->quat;
        float qx = q[0], qy = q[1], qz = q[2], qw = q[3];
        float twoX = qx + qx, twoY = qy + qy, twoZ = qz + qz;  // vf10 = q.yzx + q.yzx
        matrix[0] = 1.0f - (qz * twoZ + qy * twoY);            // vf14.x = 1 - vf17.x
        matrix[1] = qx * twoY - twoZ * qw;                     // vf16.y (vmsubbc.w)
        matrix[2] = qz * twoX + twoY * qw;                     // vf15.x pre-rotate (vmaddbc.w)
        matrix[3] = 0.0f;                                      // vmr32.w vf14,vf0
        matrix[4] = qx * twoY + twoZ * qw;                     // vf15.y pre-rotate
        matrix[5] = 1.0f - (qx * twoX + qz * twoZ);            // vf14.y
        matrix[6] = qy * twoZ - twoX * qw;                     // vf16.z
        matrix[7] = 0.0f;
        matrix[8] = qz * twoX - twoY * qw;            // vf16.x
        matrix[9] = qy * twoZ + twoX * qw;            // vf15.z pre-rotate
        matrix[10] = 1.0f - (qy * twoY + qx * twoX);  // vf14.z
        matrix[11] = 0.0f;
        // Row3 = volume POSITION with w forced to 1 (lqc2 vf4,0(vi); vmove.w vf4,vf0 sets
        // ONLY w — the old transcription wiped the whole row to vf0, zeroing the translation).
        matrix[12] = vi->pos[0];
        matrix[13] = vi->pos[1];
        matrix[14] = vi->pos[2];
        matrix[15] = 1.0f;

        float* scaleDims = vi->shapeParams;
        scale[0] = scaleDims[0];
        scale[1] = scaleDims[1];
        scale[2] = 1.0f;
        scale[3] = 1.0f;

        return CheckEllipticalCylinderVolumeShape(matrix, position, vi->scale, scale);
    }

    case kJudgeVolumeEllipticalSphere: {
        const float* dimensions = vi->scale;
        float dimX = dimensions[0];
        float dimY = dimensions[1];
        float dimZ = dimensions[2];
        // max-of-3 @0x400bba30: outer is c.olt.s dimY,dimX => (dimY<dimX), NOT (dimZ<dimX) — the
        // prior transcription dropped dimY (e.g. dimX=1,dimY=5,dimZ=0 wrongly gave 1 instead of 5).
        float maxDim = (dimY < dimX) ? ((dimZ < dimX) ? dimX : dimZ) : ((dimZ < dimY) ? dimY : dimZ);
        float maxDimSq = maxDim * maxDim;

        if (!(distSq < maxDimSq)) {  // c.olt.s f2,f0 ; bc1f
            return 0;
        }

        const float* q = vi->quat;
        float qx = q[0], qy = q[1], qz = q[2], qw = q[3];
        float twoX = qx + qx, twoY = qy + qy, twoZ = qz + qz;  // vf10 = q.yzx + q.yzx
        matrix[0] = 1.0f - (qz * twoZ + qy * twoY);            // vf14.x = 1 - vf17.x
        matrix[1] = qx * twoY - twoZ * qw;                     // vf16.y (vmsubbc.w)
        matrix[2] = qz * twoX + twoY * qw;                     // vf15.x pre-rotate (vmaddbc.w)
        matrix[3] = 0.0f;                                      // vmr32.w vf14,vf0
        matrix[4] = qx * twoY + twoZ * qw;                     // vf15.y pre-rotate
        matrix[5] = 1.0f - (qx * twoX + qz * twoZ);            // vf14.y
        matrix[6] = qy * twoZ - twoX * qw;                     // vf16.z
        matrix[7] = 0.0f;
        matrix[8] = qz * twoX - twoY * qw;            // vf16.x
        matrix[9] = qy * twoZ + twoX * qw;            // vf15.z pre-rotate
        matrix[10] = 1.0f - (qy * twoY + qx * twoX);  // vf14.z
        matrix[11] = 0.0f;
        // Row3 = volume POSITION with w forced to 1 (lqc2 vf4,0(vi); vmove.w vf4,vf0 sets
        // ONLY w — the old transcription wiped the whole row to vf0, zeroing the translation).
        matrix[12] = vi->pos[0];
        matrix[13] = vi->pos[1];
        matrix[14] = vi->pos[2];
        matrix[15] = 1.0f;

        float* scaleDims = vi->shapeParams;
        scale[0] = scaleDims[0];
        scale[1] = scaleDims[1];
        scale[2] = 1.0f;
        scale[3] = 1.0f;

        return CheckEllipticalSphereVolumeShape(matrix, position, vi->scale, static_cast<const float*>(scale));
    }

    case kJudgeVolumeCube: {
        const float* q = vi->quat;
        float qx = q[0], qy = q[1], qz = q[2], qw = q[3];
        float twoX = qx + qx, twoY = qy + qy, twoZ = qz + qz;  // vf10 = q.yzx + q.yzx
        matrix[0] = 1.0f - (qz * twoZ + qy * twoY);            // vf14.x = 1 - vf17.x
        matrix[1] = qx * twoY - twoZ * qw;                     // vf16.y (vmsubbc.w)
        matrix[2] = qz * twoX + twoY * qw;                     // vf15.x pre-rotate (vmaddbc.w)
        matrix[3] = 0.0f;                                      // vmr32.w vf14,vf0
        matrix[4] = qx * twoY + twoZ * qw;                     // vf15.y pre-rotate
        matrix[5] = 1.0f - (qx * twoX + qz * twoZ);            // vf14.y
        matrix[6] = qy * twoZ - twoX * qw;                     // vf16.z
        matrix[7] = 0.0f;
        matrix[8] = qz * twoX - twoY * qw;            // vf16.x
        matrix[9] = qy * twoZ + twoX * qw;            // vf15.z pre-rotate
        matrix[10] = 1.0f - (qy * twoY + qx * twoX);  // vf14.z
        matrix[11] = 0.0f;
        // Row3 = volume POSITION with w forced to 1 (lqc2 vf4,0(vi); vmove.w vf4,vf0 sets
        // ONLY w — the old transcription wiped the whole row to vf0, zeroing the translation).
        matrix[12] = vi->pos[0];
        matrix[13] = vi->pos[1];
        matrix[14] = vi->pos[2];
        matrix[15] = 1.0f;

        const float* scaleDims = vi->scale;
        return CheckCubeVolume(*reinterpret_cast<const ::kernel::Mat4*>(matrix),
                               *reinterpret_cast<const vu0::vec4f*>(position), vi->scale);
    }

    default:
        return 0;
    }
}

// UNRECOVERABLE: the NAME. `clipPositionToEllipsoid` is invented -- absent from the preview and
//   retail MANAGER tables (the 0x978 gap between CheckPositionInsideOfJudgeVolumeInfo 0x4026b8a8
//   and ClipJudgeVolumeInfo 0x4026c220). Its ONLY reference is section-relative and therefore
//   carries no name:
//     4026c3f0 R_MIPS_26 sym_idx=1 sym.sect=1 name='' addend=0x0006bee0 truetarget=0x4026bee0
//   and no module imports it (zero GAMECORE relocs with sym.addr=0x0006bee0, against 869 sibling
//   0x0006xxxx entries, so the query is sound). CHOICE: keep the descriptive name; tie-breaker is
//   that the one caller 0x4026c3f0 lies inside ClipJudgeVolumeInfo (0x4026c220..0x4026c510), so
//   this is that function's clipping helper. It is a chosen label, not a derived fact.
// Exact port of clipPositionToEllipsoid (PREVIEW MANAGER 0x4026BEE0)
// Name invented: not in the binary
// UPGRADED: mods -- clipPositionToEllipsoid is hookable
//   Clips a 3D position to an ellipsoid volume. If outside (length≥1), normalizes; if inside and
//   mis-aligned with reference direction, applies rotation.
//   outPos: output clipped position (vec4)
//   volumeInfo: volume info (+0x40=scale, +0x54=angle threshold, +0x58=min length)
//   pos: input position (vec4)
inline void clipPositionToEllipsoid(float* outPos, const uint8_t* volumeInfo, const float* pos) {
    AOM_MOD_HOOK(clipPositionToEllipsoid, outPos, volumeInfo, pos);
    using namespace vu0;
    const JudgeVolumeInfo* const vi = reinterpret_cast<const JudgeVolumeInfo*>(volumeInfo);

    alignas(16) float normalized[4];
    alignas(16) float scaled[4];
    alignas(16) float axis[4];
    alignas(16) float quat[4];
    bool clipped = false;

    // Step 1: Scale input by inv_scale (relocated 0x400bbee4..0x400bbf74)
    const float* scale_inv = vi->scale;
    vec4f input = load(pos);
    vec4f inv_scale = {::vu0::ps2_div(1.0f, scale_inv[0]), ::vu0::ps2_div(1.0f, scale_inv[1]),
                       ::vu0::ps2_div(1.0f, scale_inv[2]), 0.0f};
    vec4f scaled_vec = vmul(input, inv_scale);
    store(scaled, scaled_vec);

    // Step 2: Compute length (relocated 0x400bbf88..0x400bbfa4)
    // vmul.xyz vf7,vf7,vf7; vmulabc.w.x ACC,vf0,vf7; vmaddabc.w.y; vmaddbc.w.z; vsqrt Q,vf7w
    vec4f sq = vmul(scaled_vec, scaled_vec);
    float length = vsqrt(sq.x + sq.y + sq.z);  // scalar dot3→sqrt, reads Q via cfc2

    // Step 3: Normalize or scale (relocated 0x400bbfb0..0x400bc014)
    vec4f normalized_vec = vmulbc_x(scaled_vec, qmtc2(::vu0::ps2_div(1.0f, length)));
    store(normalized, normalized_vec);

    float clipLength;
    if (1.0f <= length) {
        // Outside ellipsoid
        clipped = true;
        clipLength = 1.0f;
    } else {
        float minLength = vi->shapeParams[1];
        if (minLength < length) {
            clipLength = length;
        } else {
            vec4f scaled_min = vmulbc_x(normalized_vec, qmtc2(minLength));
            store(normalized, scaled_min);
            clipped = true;
            clipLength = minLength;
        }
    }

    // Step 4: Dot product with reference direction (relocated 0x400bc020..0x400bc044)
    // vmul.xyz vf6,vf5,vf6; vaddabc.x.x; vmaddabc.x.y; vmaddbc.x.z — scalar dot into .x lane
    vec4f ref_dir = load(::ZUnitVector);
    float alignDot = dot3(normalized_vec, ref_dir);

    // Step 5: Rotation check (relocated 0x400bc048..0x400bc1c4)
    float halfAngle = vi->shapeParams[0] * 0.5f;
    float cosHalfAngle = ::kernel::iosGetCosf(halfAngle);
    if (alignDot < cosHalfAngle) {
        int halfAngleShort = static_cast<int16_t>(::vu0::ps2_cvt_w_s((halfAngle * 32768.0f) / 3.1415925f));

        if (alignDot <= -0.9999f) {
            // 400bc0bc jal 0x4000f990 (a0 = sp+48 = quat, a1 = the sign-extended int16 angle,
            // a2 = the reference axis).  ::kernel:: is ROOT-qualified on purpose — several
            // MANAGER headers open a nested `manager::kernel` that would otherwise win lookup.
            ::kernel::SetQuaternionByAxisRotateV(quat, static_cast<int16_t>(halfAngleShort), ::YUnitVector);
        } else {
            // Normalize 2D projection (relocated 0x400bc0d0..0x400bc104)
            vec4f norm_2d = {normalized_vec.x, normalized_vec.y, 0.0f, 0.0f};  // sp+32: unscaled even below the floor
            vec4f sq_2d = vmul(norm_2d, norm_2d);
            float inv_len = vrsqrt(1.0f, sq_2d.x + sq_2d.y + sq_2d.z);  // scalar rsqrt
            vec4f norm_2d_normalized = vmulq(norm_2d, inv_len);
            store(axis, norm_2d_normalized);

            // Cross product (relocated 0x400bc108..0x400bc11c)
            // vopmula.xyz ACC,vf5,vf6; vopmsub.xyz vf7,vf6,vf5; vsub.w vf7,vf7,vf7
            vec4f ref = load(::ZUnitVector);
            vec4f norm = load(axis);
            vec4f cross = cross3(ref, norm);  // vopmula+vopmsub computes ref×norm
            store(axis, cross);

            ::kernel::SetQuaternionByAxisRotateV(quat, static_cast<int16_t>(-halfAngleShort), axis);
        }

        ellipsoidClipLocalPosZ() = clipLength;            // 400bc148
        vec4f pos_local = load(ellipsoidClipLocalPos());  // 400bc14c vf8
        vec4f q = load(quat);                             // vf11

        float qx = q.x, qy = q.y, qz = q.z, qw = q.w;
        float twoX = qx + qx, twoY = qy + qy, twoZ = qz + qz;  // vf10 = q.yzx + q.yzx
        vec4f col0 = {1.0f - (qz * twoZ + qy * twoY), qx * twoY - twoZ * qw, qz * twoX + twoY * qw, 0.0f};  // vf14
        vec4f col1 = {qx * twoY + twoZ * qw, 1.0f - (qx * twoX + qz * twoZ), qy * twoZ - twoX * qw, 0.0f};  // vf15
        vec4f col2 = {qz * twoX - twoY * qw, qy * twoZ + twoX * qw, 1.0f - (qy * twoY + qx * twoX), 0.0f};  // vf16

        // Matrix×vec (relocated 0x400bc1b0..0x400bc1bc): col0*x + col1*y + col2*z + VF00*w
        vec4f acc1 = vmulabc_x(col0, pos_local);
        vec4f acc2 = vmaddabc_y(acc1, col1, pos_local);
        vec4f acc3 = vmaddabc_z(acc2, col2, pos_local);
        vec4f result = vmaddbc_w(acc3, VF00, pos_local);
        store(normalized, result);  // 400bc1c0 sqc2 vf10,0(v1)  (v1 = sp, the normalized buffer)

        clipped = true;  // 400bc1c4 addiu s2,zero,1
        // (no second store here -- see the note at 400bc148 above)
    }

    // Step 6: Scale by volume dimensions (relocated 0x400bc1c8..0x400bc1ec)
    if (clipped) {
        vec4f final = load(normalized);
        const float* scale_ptr = vi->scale;
        vec4f scale_vec = load(scale_ptr);
        vec4f result = vmul(final, scale_vec);
        store(outPos, result);
        outPos[3] = 1.0f;
    } else {
        vec4f in = load(pos);
        store(outPos, in);
    }
}

// Exact port of SetJudgeVolumeInfo (PREVIEW MANAGER 0x4026CB40)
// UPGRADED: mods -- SetJudgeVolumeInfo is hookable
inline void SetJudgeVolumeInfo(int32_t* volumeInfo, int32_t type, const uint32_t* posQ, const uint32_t* dirQ,
                               const uint32_t* dimQ, const uint32_t* q20, const uint32_t* q30, float shapeParam0,
                               float shapeParam1, float shapeParam2) {
    AOM_MOD_HOOK(SetJudgeVolumeInfo, volumeInfo, type, posQ, dirQ, dimQ, q20, q30, shapeParam0, shapeParam1,
                 shapeParam2);
    JudgeVolumeInfo* const vi = reinterpret_cast<JudgeVolumeInfo*>(volumeInfo);
    vi->type = type;
    std::memcpy(vi->pos, posQ, 16);
    std::memcpy(vi->quat, dirQ, 16);
    std::memcpy(vi->scale, dimQ, 16);
    std::memcpy(vi->parentLocalPos, q20, 16);
    std::memcpy(vi->parentLocalQuat, q30, 16);
    vi->shapeParams[2] = shapeParam2;
    vi->shapeParams[0] = shapeParam0;
    vi->shapeParams[1] = shapeParam1;
}

}  // namespace manager

#include "get_judge_volume_class.h"
// === end transitional wrapper ===
