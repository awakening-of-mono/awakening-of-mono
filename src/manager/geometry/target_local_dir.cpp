#include "../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include <cstring>
#include <cmath>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/libm.h"
#include "../../kernel/math/ios_math.h"
#include "../../kernel/math/quaternion.h"

namespace kernel {
void iosGetStabXZVector(float* out, const float* in);
float iosGetATan2fExact(float y, float x);
}

namespace manager {

// Exact port of GetTargetLocalDir (PREVIEW MANAGER 0x402af920):
// UPGRADED: mods -- GetTargetLocalDir is hookable
float GetTargetLocalDir(uint8_t* output, const uint8_t* quat_in, const uint8_t* vec_in) {
    AOM_MOD_HOOK(GetTargetLocalDir, output, quat_in, vec_in);
    using namespace vu0;

    // ====================
    // PHASE 1: Load quaternion and build rotation matrix
    // ====================

    // 402af928 4bc00303 vaddbc.xyz.w vf12,vf0,vf0 -- dest .xyz, broadcast .w, so
    //   vf12.xyz = vf0.xyz + vf0.w = 1, NOT 0.  (The old comment said `vaddbc.w`; the raw
    //   word's dest field is 1110, not 0001.)  vf12.w is never written and never read.
    vec4f vf12 = vaddbc_xyz_w(VF00, VF00);
    vec4f vf11 = load(quat_in);  // 402af92c lqc2 vf11,0(a1)

    // 402af930/934/938 vmr32.w vf14/vf15/vf16,vf0 â€” ONLY lane .w written (= vf0.x = 0)
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    vec4f ACC = vopmula(vf11, vf12);  // 402af93c 4bcc5afe vopmula.xyz ACC,vf11,vf12
    // 402af940 4bc002e9 vmadd.xyz vf11,vf0,vf0 -- vf11.w keeps the quaternion's w from the
    //   lqc2.  The whole-vector vmadd set it to ACC.w + 1*1 = 1.0, i.e. the matrix was built
    //   as if every quaternion had w == 1.
    vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};
    vec4f vf10 = vmadd(ACC, vf11, vf12);  // 402af944 4bcc5aa9 vmadd.xyz vf10 (w dead)

    // Lines 402af948-968: build matrix rows (.w of each is dead, see the note above)
    vec4f vf13 = vmul(vf11, vf10);      // 402af948 4bca5b6a vmul.xyz vf13,vf11,vf10
    ACC = vopmula(vf11, vf10);          // 402af94c 4bca5afe vopmula.xyz ACC,vf11,vf10
    vf15 = vmaddbc_w(ACC, vf10, vf11);  // 402af950 4bcb53cb vmaddbc.xyz.w vf15,vf10,vf11
    vf16 = vmsubbc_w(ACC, vf10, vf11);  // 402af954 4bcb540f vmsubbc.xyz.w vf16,vf10,vf11

    ACC = vopmula(vf13, vf12);            // 402af958 4bcc6afe vopmula.xyz ACC,vf13,vf12
    vec4f vf17 = vmadd(ACC, vf13, vf12);  // 402af95c 4bcc6c69 vmadd.xyz vf17,vf13,vf12

    ACC = vopmula(vf15, vf12);      // 402af960 4bcc7afe vopmula.xyz ACC,vf15,vf12
    vf15 = vmadd(ACC, VF00, VF00);  // 402af964 4bc003e9 vmadd.xyz vf15,vf0,vf0

    vf14 = vsub(vf12, vf17);  // 402af968 4bd163ac vsub.xyz vf14,vf12,vf17

    // 400ff96c-984: masked lane shuffle (each vmove reads current values before write)
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // At this point, vf14/vf15/vf16 contain the 3x4 rotation matrix from the quaternion

    // ====================
    // PHASE 2: Transpose the matrix
    // ====================

    // The original matrix rows are vf14, vf15, vf16, {0,0,0,1}
    // Transpose to get columns as rows:
    vec4f col0 = {vf14.x, vf15.x, vf16.x, 0.0f};
    vec4f col1 = {vf14.y, vf15.y, vf16.y, 0.0f};
    vec4f col2 = {vf14.z, vf15.z, vf16.z, 0.0f};
    vec4f col3 = {0.0f, 0.0f, 0.0f, 1.0f};  // lines 402afa00-404: vsub+vadd â†’ {0,0,0,1}

    // ====================
    // PHASE 3: Multiply transposed matrix by input vector
    // ====================

    vec4f vf8 = load(vec_in);  // line 402afa14: lqc2 vf8,0(a2)

    // Lines 402afa28-34: mat4Ã—vec using vmulabc pattern
    ACC = vmulabc_x(col0, vf8);
    ACC = vmaddabc_y(ACC, col1, vf8);
    ACC = vmaddabc_z(ACC, col2, vf8);
    vec4f result = vmaddbc_w(ACC, col3, vf8);

    // Line 402afa38: sqc2 vf10,0(a0)
    store(output, result);

    return reinterpret_cast<const float*>(output)[1];
}

// Exact port of GetTurnYLimitAngleFromGlobalDir (PREVIEW MANAGER 0x402AF3F8):
// UPGRADED: mods -- GetTurnYLimitAngleFromGlobalDir is hookable
float GetTurnYLimitAngleFromGlobalDir(void* out_quat, const float* in_quat, const float* global_dir,
                                      float angle_limit) {
    AOM_MOD_HOOK(GetTurnYLimitAngleFromGlobalDir, out_quat, in_quat, global_dir, angle_limit);
    using namespace vu0;

    float f21 = angle_limit;
    float yawAngle;
    uint8_t* s1 = (uint8_t*)out_quat;

    // 0x400FF424..0x400FF48C: rows vf14/vf15/vf16 of R(q) -> sp+32, row 3 = vf0 (sp+80).
    alignas(16) float rows[16];  // sp+32
    {
        vec4f vf10{}, vf12{}, vf13{}, vf14{}, vf15{}, vf16{}, vf17{};
        vf12.x = VF00.x + VF00.w;
        vf12.y = VF00.y + VF00.w;
        vf12.z = VF00.z + VF00.w;
        vec4f vf11 = load(in_quat);
        vec4f acc = vopmula(vf11, vf12);
        {
            const vec4f t = vmadd(acc, VF00, VF00);
            vf11.x = t.x;
            vf11.y = t.y;
            vf11.z = t.z;
        }
        {
            const vec4f t = vmadd(acc, vf11, vf12);
            vf10.x = t.x;
            vf10.y = t.y;
            vf10.z = t.z;
        }
        {
            const vec4f t = vmul(vf11, vf10);
            vf13.x = t.x;
            vf13.y = t.y;
            vf13.z = t.z;
        }
        acc = vopmula(vf11, vf10);
        {
            const vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15.x = t.x;
            vf15.y = t.y;
            vf15.z = t.z;
        }
        {
            const vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16.x = t.x;
            vf16.y = t.y;
            vf16.z = t.z;
        }
        acc = vopmula(vf13, vf12);
        {
            const vec4f t = vmadd(acc, vf13, vf12);
            vf17.x = t.x;
            vf17.y = t.y;
            vf17.z = t.z;
        }
        acc = vopmula(vf15, vf12);
        {
            const vec4f t = vmadd(acc, VF00, VF00);
            vf15.x = t.x;
            vf15.y = t.y;
            vf15.z = t.z;
        }
        {
            const vec4f t = vsub(vf12, vf17);
            vf14.x = t.x;
            vf14.y = t.y;
            vf14.z = t.z;
        }
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);
        store(rows + 0, vf14);
        store(rows + 4, vf15);
        store(rows + 8, vf16);
        store(rows + 12, VF00);
    }

    // 0x400FF4A0..0x400FF510: MMI transpose into sp+96 (columns of the rows) plus the rigid
    // inverse translation; 0x400FF514..0x400FF538 combines the columns by global_dir's lanes,
    // so local_dir = R * global_dir.
    float local_dir[4];  // sp+16
    {
        const vec4f vf24in = load(rows + 12);
        vec4f vf25{};
        vf25.x = VF00.x - VF00.w;
        vec4f vf28{};
        vf28.x = vf24in.x * vf25.x;
        vf28.y = vf24in.y * vf25.x;
        vf28.z = vf24in.z * vf25.x;
        vf28.w = vf28.w - vf28.w;
        const vec4f vf24{rows[0], rows[4], rows[8], VF00.x};
        const vec4f vf25t{rows[1], rows[5], rows[9], VF00.y};
        const vec4f vf26{rows[2], rows[6], rows[10], VF00.z};
        vec4f acc = vmulabc_x(vf24, vf28);
        acc = vmaddabc_y(acc, vf25t, vf28);
        acc = vmaddabc_z(acc, vf26, vf28);
        vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
        vf29.w = vf29.w - vf29.w;
        vf29.w = vf29.w + VF00.w;
        const vec4f vf8 = load(global_dir);
        acc = vmulabc_x(vf24, vf8);
        acc = vmaddabc_y(acc, vf25t, vf8);
        acc = vmaddabc_z(acc, vf26, vf8);
        store(local_dir, vmaddbc_w(acc, vf29, vf8));
    }

    float atan2_buf[4];                                                  // sp+0
    ::kernel::iosGetStabXZVector(atan2_buf, local_dir);                  // 402af53c
    yawAngle = ::kernel::iosGetATan2fExact(atan2_buf[0], atan2_buf[2]);  // 402af548, arctan2

    // ---- Clamp f20 to [-f21, f21] with axis flip ----
    if (yawAngle < 0.0f) {
        if (f21 < -yawAngle) {
            yawAngle = (yawAngle < 0.0f) ? -f21 : f21;
        }
    } else {
        if (f21 < yawAngle) {
            yawAngle = (yawAngle < 0.0f) ? -f21 : f21;
        }
    }

    float rot_buf[4];                                   // sp+160
    constexpr float kAngleUnitsPerHalfTurn = 32768.0f;  // 0x47000000 (402af5b0 lui at,0x4700)
    constexpr float kPi = 3.1415925f;                   // 0x40490FDA (402af5b8/bc)
    const int angle =
        static_cast<int>(0u - static_cast<uint32_t>(::vu0::ps2_cvt_w_s(::vu0::ps2_div(
                                  ::vu0::ps2_fmul(yawAngle, kAngleUnitsPerHalfTurn), kPi))));  // 402af5c4..e0
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rot_buf, static_cast<int16_t>(angle), ::YUnitVector);

    const float* refQuat = ::IdentityQuaternion;  // s0
    vec4f ref_quat = load(refQuat);
    vec4f rot_quat = load(rot_buf);
    vec4f result = quat_mul(rot_quat, ref_quat);  // quat_mul(vf12, vf11)
    store(s1, result);

    return yawAngle;
}

}  // namespace manager
