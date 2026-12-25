#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

namespace kernel {
void GetQuaternionByAxisDirZYExact(float* q, const float* zDir, const float* yDir);
void iosGetArbitraryUpVectorElement(float* out, const float* in);
}

namespace manager {

namespace freshre_a_detail {

// Exact port of GetArbitraryDirectionInverseMatrix (RETAIL MANAGER 0x402BA6F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402AD450 -- the basis quaternion is GetQuaternionByAxisDirZYExact
// UPGRADED: mods -- fra_GetArbitraryDirectionInverseMatrix is hookable
inline float fra_GetArbitraryDirectionInverseMatrix(float* outMat, float* temp, const float* dirA, const float* dirB) {
    AOM_MOD_HOOK(fra_GetArbitraryDirectionInverseMatrix, outMat, temp, dirA, dirB);
    using namespace vu0;

    // The PS2 frame is modelled as a single 112-byte stack so the f0 return
    // (lwc1 f0,8(sp)) and the scratch sub-vectors keep their literal sp offsets.
    alignas(16) float sp0[4];
    alignas(16) float zDir[4];
    alignas(16) float yDir[4];
    alignas(16) float quat[4];
    auto* s0 = zDir;  // addiu s0,sp,16 — direction scratch (sp+16)

    // 0x400fd480-8c: direction = *dirB - *dirA  (vf5=*s3, vf6=*s2, vf7=vf5-vf6)
    vec4f vf5 = load(dirB);
    vec4f vf6 = load(dirA);
    vec4f vf7 = vsub(vf5, vf6);
    store(s0, vf7);  // sqc2 vf7,0(s0)

    float dx = zDir[0];  // dir.x
    float dy = zDir[1];  // dir.y
    float dz = zDir[2];  // dir.z
    bool valid = true;   // addiu v0,zero,1 (set when the build runs)
    bool degenerate = (dx == 0.0f) && (dx == dy) && (dy == dz);
    if (degenerate) {
        valid = false;  // daddu v0,zero,zero (delay slot @0x400fd4b8)
        // falls through past the whole build to 0x400fd57c
    } else {
        // 0x400fd4bc-dc: normalize the direction.
        //   vf7 = dir*dir ; ACC.w = dir.x+dir.y+dir.z (sum of squares via .w mask)
        //   Q = vf0.w / sqrt(vf7.w) = 1/sqrt(|dir|^2) ; dir.xyz *= Q
        vec4f dir = load(s0);       // lqc2 vf5,0(s0)
        vec4f sq = vmul(dir, dir);  // vmul.xyz vf7,vf5,vf5
        // vmulabc.w.x / vmaddabc.w.y / vmaddbc.w.z — .w lane accumulation:
        float accW = VF00.w * sq.x;      // vmulabc.w.x ACC,vf0,vf7
        accW += VF00.w * sq.y;           // vmaddabc.w.y
        sq.w = accW + VF00.w * sq.z;     // vmaddbc.w.z vf7,vf0,vf7
        float Q = vrsqrt(VF00.w, sq.w);  // vrsqrt Q,vf0w,vf7w
        dir = vmulq(dir, Q);             // vmulq.xyz vf5,vf5,Q (w preserved; w was dir.w)
        // Note: vmulq.xyz preserves w, but binary multiplies only xyz; model exact:
        {
            vec4f tmp = load(s0);
            dir.w = tmp.w;
        }
        store(s0, dir);  // sqc2 vf5,0(s0)

        // 0x400fd4e0-f8: KERNEL helpers — build an orthonormal basis.
        //   iosGetArbitraryUpVectorElement(out=sp+32, dir=sp+16)
        //   GetQuaternionByAxisDirZYExact(out=sp+48, axisDir=sp+16, up=sp+32)
        ::kernel::iosGetArbitraryUpVectorElement(yDir, zDir);
        ::kernel::GetQuaternionByAxisDirZYExact(quat, zDir, yDir);

        // 0x400fd4fc-568: quaternion -> rotation matrix (faithful VU0 op chain).
        // v0 already 1 (set below at 0x400fd578); the build proceeds.
        // 400fd500 4bc00303 vaddbc.xyz.w vf12,vf0,vf0 -> vf12.xyz = vf0.xyz + vf0.w = 1
        vec4f vf12 = vaddbc_w(VF00, VF00);
        // (only the xyz mask is written; vf12.w is never written by the binary and never read)
        vec4f vf11 = load(quat);  // 400fd504 lqc2 vf11,0(v0)  (v0=sp+48 = quat)

        // vmr32.w vf14/vf15/vf16,vf0 (0x402BA7A8..B0): w = vf0.x = 0.  Every later write to
        // these three is .xyz, so the rows stored to temp keep w = 0.
        vec4f vf14 = vmr32(VF00), vf15 = vmr32(VF00), vf16 = vmr32(VF00);

        vec4f acc = vopmula(vf11, vf12);  // 400fd514 4bcc5afe vopmula.xyz ACC,vf11,vf12
        vf11 = {acc.x, acc.y, acc.z, vf11.w};

        vec4f vf10 = vmadd_xyz(acc, vf11, vf12);
        vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};

        // vopmula.xyz ACC,vf11,vf10
        acc = vopmula(vf11, vf10);
        // vmaddbc.xyz.w vf15,vf10,vf11 -> ACC + vf10.xyz * vf11.w
        vf15 = vmove_xyz(vf15, vmaddbc_w(acc, vf10, vf11));
        // vmsubbc.xyz.w vf16,vf10,vf11 -> ACC - vf10.xyz * vf11.w
        vf16 = vmove_xyz(vf16, vmsubbc_w(acc, vf10, vf11));

        // vopmula.xyz ACC,vf13,vf12 ; vmadd.xyz vf17,vf13,vf12
        acc = vopmula(vf13, vf12);
        vec4f vf17 = vmadd(acc, vf13, vf12);

        // vopmula.xyz ACC,vf15,vf12 ; vmadd.xyz vf15,vf0,vf0 -> vf15.xyz = ACC.xyz
        acc = vopmula(vf15, vf12);
        vf15 = vmove_xyz(vf15, vmadd(acc, VF00, VF00));

        // vsub.xyz vf14,vf12,vf17
        vf14 = vmove_xyz(vf14, vsub(vf12, vf17));

        // Lane-wise vmove shuffles (partial-component copies).
        vf17 = vmove_yz(vf17, vf14);  // vf17.y=vf14.y, vf17.z=vf14.z
        vf14 = vmove_y(vf14, vf16);   // vf14.y=vf16.y
        vf16 = vmove_y(vf16, vf15);   // vf16.y=vf15.y
        vf15 = vmove_y(vf15, vf17);   // vf15.y=vf17.y
        vf14 = vmove_z(vf14, vf15);   // vf14.z=vf15.z
        vf15 = vmove_z(vf15, vf16);   // vf15.z=vf16.z
        vf16 = vmove_z(vf16, vf17);   // vf16.z=vf17.z

        // 0x400fd560-574: store the 3 basis rows + row-3 into `temp` (s1).
        store(temp + 0, vf14);
        store(temp + 4, vf15);
        store(temp + 8, vf16);
        vec4f vf4 = load(dirA);
        vf4 = vmove_w(vf4, VF00);  // vf4.w = 1
        store(temp + 12, vf4);

        // v0 = 1 (addiu v0,zero,1 @0x400fd578) — build succeeded
        valid = true;

        // ---- 0x400fd58c-628 transform/transpose block (only when v0!=0) ----
        // 0x400fd58c-598: vf28 = -(temp.row3).xyz, w = 0.  0x400fd590 `vsubbc.x.w vf25,vf0,vf0`
        // gives vf25.x = vf0.x - vf0.w = -1, so the translation column is -dirA.
        const vec4f row3 = load(temp + 12);
        vec4f vf28 = {-row3.x, -row3.y, -row3.z, 0.0f};

        vec4f r0 = load(temp + 0);
        vec4f r1 = load(temp + 4);
        vec4f r2 = load(temp + 8);
        vec4f r3 = VF00;                        // {0,0,0,1}
        vec4f vf24 = {r0.x, r1.x, r2.x, r3.x};  // column 0
        vec4f vf25 = {r0.y, r1.y, r2.y, r3.y};  // column 1
        vec4f vf26 = {r0.z, r1.z, r2.z, r3.z};  // column 2

        // 0x400fd5d8-5ec: vf29 = (vf24*vf28.x + vf25*vf28.y + vf26*vf28.z + vf0*vf28.w),
        //   then vf29.w = vf29.w - vf29.w = 0, then vf29.w += vf0.w = 1.
        vec4f acc2 = vmulabc_x(vf24, vf28);
        acc2 = vmaddabc_y(acc2, vf25, vf28);
        acc2 = vmaddabc_z(acc2, vf26, vf28);
        vec4f vf29 = vmaddbc_w(acc2, VF00, vf28);
        vf29.w = vf29.w - vf29.w;  // vsub.w vf29,vf29,vf29
        vf29.w = vf29.w + VF00.w;  // vadd.w vf29,vf29,vf0 -> w = 1

        // 0x400fd5f0-5fc: store the inverse matrix into outMat (s4)
        store(outMat + 0, vf24);
        store(outMat + 4, vf25);
        store(outMat + 8, vf26);
        store(outMat + 12, vf29);

        // 0x400fd600-624: vf10 = inverseMatrix * dirB  (vf8 = *s3 = dirB)
        vec4f vf8 = load(dirB);
        vec4f m0 = load(outMat + 0);
        vec4f m1 = load(outMat + 4);
        vec4f m2 = load(outMat + 8);
        vec4f m3 = load(outMat + 12);
        vec4f accm = vmulabc_x(m0, vf8);
        accm = vmaddabc_y(accm, m1, vf8);
        accm = vmaddabc_z(accm, m2, vf8);
        vec4f vf10r = vmaddbc_w(accm, m3, vf8);
        store(sp0, vf10r);  // sqc2 vf10,0(sp)
    }

    // 0x400fd57c-588: f0 = -1.0f (0xbf800000); if v0==0 (degenerate) -> epilogue with f0=-1.
    if (!valid) {
        return -1.0f;  // lui 0xbf80; mtc1 -> f0; beq v0,zero -> ret
    }

    return sp0[2];
}

}  // namespace freshre_a_detail
}  // namespace manager
