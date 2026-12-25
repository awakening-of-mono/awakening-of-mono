#pragma once

#include <cstdint>
#include "judge_volume_info_struct.h"

namespace manager {

// Forward declarations for functions defined elsewhere
// (cannot include those here — circular dependency chain)
// CheckPositionInsideOfJudgeVolumeInfo (0x4026b8a8): bounding volume rejection test
int32_t CheckPositionInsideOfJudgeVolumeInfo(uint8_t* volumeInfo, const float* position);
// projectNormalizeClampVector (0x4026bbe0): project/normalize/clamp a vector
void projectNormalizeClampVector(float* output, uint8_t* param1, uint8_t* param2);
// clipPositionToEllipsoid (0x4026bee0): clip position to ellipsoid bounding volume
void clipPositionToEllipsoid(float* outPos, const uint8_t* volumeInfo, const float* pos);

// Exact port of GetJudgeVolumeClass (PREVIEW MANAGER 0x4026c510):
// UPGRADED: mods -- GetJudgeVolumeClass is hookable
inline int32_t GetJudgeVolumeClass(int32_t obj) {
    AOM_MOD_HOOK(GetJudgeVolumeClass, obj);
    uint8_t type = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;
    if (type == ::kernel::kScriptAnimationObj) {
        ::manager::ScriptAnimationClass* sac =
            GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        return sac ? static_cast<int32_t>(sac->judgeVolume33C.addr) : 0;
    }
    if (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj) {
        int32_t cc = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        return cc ? cc + 0x2A0 : 0;
    }
    return 0;
}

// Exact port of ClipJudgeVolumeInfo (PREVIEW MANAGER 0x4026C220)
// UPGRADED: mods -- ClipJudgeVolumeInfo is hookable
inline float ClipJudgeVolumeInfo(float* outPosition, const uint8_t* volumeInfo, const float* inputPosition) {
    AOM_MOD_HOOK(ClipJudgeVolumeInfo, outPosition, volumeInfo, inputPosition);
    using namespace vu0;
    const JudgeVolumeInfo* const vi = reinterpret_cast<const JudgeVolumeInfo*>(volumeInfo);

    alignas(16) float stackPos[4];      // sp+0x00
    alignas(16) float matrixLocal[16];  // sp+0x10  -- M (local -> world)
    alignas(16) float matrixWorld[16];  // sp+0x50  -- M^-1 (world -> local)
    alignas(16) float localPos[4];      // sp+0x90
    alignas(16) float scale[4];         // sp+0xa0

    // 0x400BC250..6C: the quick-reject.  The input quad is spilled to sp+0x00 in the jal's
    // delay slot, so it is saved whichever way the test goes.
    vec4f inputVec = load(inputPosition);
    store(stackPos, inputVec);

    int32_t quickReject = CheckPositionInsideOfJudgeVolumeInfo(const_cast<uint8_t*>(volumeInfo), inputPosition);
    if (quickReject != 0) {
        store(outPosition, inputVec);  // 0x400BC264/6C lq v0,0(s1) / sq v0,0(s4)
        return 0.0f;                   // the tail computes |out - stackPos|^2 == 0
    }

    // 0x400BC278..0x400BC2D4 -- canonical per-lane quat->matrix (see note (1) above).
    const float* q = vi->quat;
    const float qx = q[0], qy = q[1], qz = q[2], qw = q[3];
    const float twoX = qx + qx, twoY = qy + qy, twoZ = qz + qz;
    matrixLocal[0] = 1.0f - (qz * twoZ + qy * twoY);
    matrixLocal[1] = qx * twoY - twoZ * qw;
    matrixLocal[2] = qz * twoX + twoY * qw;
    matrixLocal[3] = 0.0f;
    matrixLocal[4] = qx * twoY + twoZ * qw;
    matrixLocal[5] = 1.0f - (qx * twoX + qz * twoZ);
    matrixLocal[6] = qy * twoZ - twoX * qw;
    matrixLocal[7] = 0.0f;
    matrixLocal[8] = qz * twoX - twoY * qw;
    matrixLocal[9] = qy * twoZ + twoX * qw;
    matrixLocal[10] = 1.0f - (qy * twoY + qx * twoX);
    matrixLocal[11] = 0.0f;
    // 0x400BC2E4/E8/EC: lqc2 vf4,0(s0) then vmove.w vf4,vf0 -- ONLY w is replaced, and vf0 is
    // (0,0,0,1), so the translation row is the volume position with w forced to 1.
    matrixLocal[12] = vi->pos[0];
    matrixLocal[13] = vi->pos[1];
    matrixLocal[14] = vi->pos[2];
    matrixLocal[15] = 1.0f;

    // 0x400BC2F0..0x400BC360 -- the inverse (see note (2) above).
    const vec4f mRow0 = load(&matrixLocal[0]);
    const vec4f mRow1 = load(&matrixLocal[4]);
    const vec4f mRow2 = load(&matrixLocal[8]);
    const vec4f mRow3 = load(&matrixLocal[12]);
    const vec4f negT = {-mRow3.x, -mRow3.y, -mRow3.z, 0.0f};  // vf28
    // The pext/pcpy network takes its FOURTH source row from vf0, so these w lanes are
    // vf0.x/.y/.z = 0 -- not matrixLocal's w column.
    const vec4f invRow0 = {mRow0.x, mRow1.x, mRow2.x, 0.0f};
    const vec4f invRow1 = {mRow0.y, mRow1.y, mRow2.y, 0.0f};
    const vec4f invRow2 = {mRow0.z, mRow1.z, mRow2.z, 0.0f};
    vec4f invRow3;
    invRow3.x = invRow0.x * negT.x + invRow1.x * negT.y + invRow2.x * negT.z;
    invRow3.y = invRow0.y * negT.x + invRow1.y * negT.y + invRow2.y * negT.z;
    invRow3.z = invRow0.z * negT.x + invRow1.z * negT.y + invRow2.z * negT.z;
    invRow3.w = 1.0f;  // vsub.w then vadd.w vf0
    store(&matrixWorld[0], invRow0);
    store(&matrixWorld[4], invRow1);
    store(&matrixWorld[8], invRow2);
    store(&matrixWorld[12], invRow3);

    // 0x400BC36C..0x400BC390: position -> volume-local space through the inverse.
    {
        const vec4f p = load(inputPosition);
        vec4f acc = vmulabc_x(invRow0, p);
        acc = vmaddabc_y(acc, invRow1, p);
        acc = vmaddabc_z(acc, invRow2, p);
        store(localPos, vmaddbc_w(acc, invRow3, p));
    }

    // 0x400BC394..0x400BC4A8: mode dispatch, SIGNED (slti v0,a0,2).
    const int32_t volumeType = vi->type;

    if (volumeType == 0) {
        // 0x400BC3D0/D4/D8: a0 = localPos, a1 = volumeInfo, a2 = localPos.
        projectNormalizeClampVector(localPos, const_cast<uint8_t*>(volumeInfo), reinterpret_cast<uint8_t*>(localPos));
    } else if (volumeType == 1) {
        // 0x400BC3E8/EC/F0/F4: same three arguments.
        clipPositionToEllipsoid(localPos, volumeInfo, localPos);
    } else if (volumeType == 2) {
        // 0x400BC400..0x400BC4A4: three-axis clamp toward the volume origin.
        kernel::iosAbsVector(scale, vi->scale);

        // 0x400BC41C/20: the epsilon word is 0x3A83126E, NOT 1e-5 (see note (3) above).
        const float kEpsilon = 0x1.0624dcp-10f;  // 0x3A83126E
        const float kOne = 1.0f;                 // 0x3F800000

        for (int32_t i = 0; i < 3; i++) {  // 0x400BC49C slti v0,a0,3
            // 0x400BC440..50: `lwc1 f1,0(v0)` sits in a PLAIN bc1f delay slot, so the extent is
            // loaded whichever way the sign test goes; only the neg is conditional.
            const float extent = scale[i];
            float mag = localPos[i];
            if (mag < 0.0f) {
                mag = -mag;
            }

            if (kEpsilon < mag) {                                 // 0x400BC454/58 c.olt.s f3,f0 ; bc1fl
                const float ratio = ::vu0::ps2_div(extent, mag);  // 0x400BC468 div.s f0,f1,f0
                if (ratio < kOne) {                               // 0x400BC46C/70 c.olt.s f0,f2 ; bc1fl
                    // 0x400BC478..94.  vf8.w = vf0.w - ratio = 1 - ratio (vsubbc.w.x), and both
                    // the multiply and the accumulate are .xyz-MASKED, so localPos.w survives.
                    const vec4f lp = load(localPos);
                    const vec4f zero = load(::ZeroVector);  // reloc NAME; (0,0,0,0)
                    const float inv = kOne - ratio;
                    const vec4f blended = {lp.x * ratio + zero.x * inv, lp.y * ratio + zero.y * inv,
                                           lp.z * ratio + zero.z * inv, lp.w};
                    store(localPos, blended);
                }
            }
        }
    }
    // Any other mode (including a NEGATIVE one) skips the clip entirely -- 0x400BC3B4 and
    // 0x400BC3C8 both branch straight to 0x400BC4A8.

    // 0x400BC4A8..0x400BC4CC: local -> world through M.
    {
        const vec4f lp = load(localPos);
        const vec4f r0 = load(&matrixLocal[0]);
        const vec4f r1 = load(&matrixLocal[4]);
        const vec4f r2 = load(&matrixLocal[8]);
        const vec4f r3 = load(&matrixLocal[12]);
        vec4f acc = vmulabc_x(r0, lp);
        acc = vmaddabc_y(acc, r1, lp);
        acc = vmaddabc_z(acc, r2, lp);
        store(outPosition, vmaddbc_w(acc, r3, lp));
    }

    // 0x400BC4D0..0x400BC4EC: |out - originalPosition|^2, returned in f0.
    vec4f diff = vsub(load(outPosition), load(stackPos));
    vec4f diffSq = vmul(diff, diff);
    diffSq.x = vaddbc_y(diffSq, diffSq).x;
    diffSq.x = vaddbc_z(diffSq, diffSq).x;
    return qmfc2_x(diffSq);
}

}  // namespace manager
