#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/kernel_decls.h"
#include "../character/character_class_struct.h"
#include "link_secure_parent_info_struct.h"
#include "damage_class_struct.h"

extern void iosInverseMatrix(std::uint8_t* dst, const std::uint8_t* src);

namespace manager {

float GetTurnYAngleFromGlobalDir(const float* quat, const float* refDir);  // 0x402AF280
void normalizeAndAxisAlignVector(std::uint8_t* vec);                       // 0x402479C0
void GetCharacterClassMotionFrontDirection(float* out, std::int32_t cc);   // 0x40241E00
void GetCharacterClassMotionTopDirection(float* out, std::int32_t cc);     // 0x40241CC0
void computeDirectionAngles(float* outAngleXZ, float* outAngleYZ,
                            const float* dirVector);                           // 0x40247B78
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);  // 0x402ABC88
std::int32_t GetDamagerClassDamageSheetType(std::uint8_t* damagerClass);       // 0x402DF728

// Exact port of computeSecureParentLinkInfo (RETAIL MANAGER 0x4024C5D0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40247E90 -- radians to degrees is one multiply by 0x42652EE0, not *180/PI
// UPGRADED: mods -- computeSecureParentLinkInfo is hookable
// RETAIL-LAYOUT: character class offsets
// an UNNAMED MANAGER function (PREVIEW MANAGER 0x40247E90).
inline void computeSecureParentLinkInfo(std::uint8_t* output, std::uint8_t* charClass, const float* param3) {
    AOM_MOD_HOOK(computeSecureParentLinkInfo, output, charClass, param3);
    ::manager::CharacterClass* const chara = reinterpret_cast<::manager::CharacterClass*>(charClass);
    ::manager::SecureParentLinkInfo* const out = reinterpret_cast<::manager::SecureParentLinkInfo*>(output);
    using namespace vu0;

    // 40247E90 `addiu sp,sp,-416`.  sp+352..415 hold the seven saved registers (s0-s5, ra), so
    // only sp+0..351 are locals.  Every slot below is written before it is read.
    alignas(16) float invCharMtx[16];
    alignas(16) float charYAxis[4];
    alignas(16) float sp50[4];
    alignas(16) float invMotionMtx[16];
    alignas(16) float dirVectorA0[4];
    alignas(16) float quat[4];
    alignas(16) float frontDirection[4];
    alignas(16) float topDirection[4];
    alignas(16) float invRootRotMtx[16];
    alignas(16) float rootRotQuat[4];
    alignas(16) float sp130[4];
    alignas(16) float damagePos[4];
    alignas(16) float dirVector150[4];

    // 40247EC8 `lw s5,316(s4)` -- a PS2 pointer, i.e. a 32-bit cell.
    std::uint8_t* const rootQuat = ::kernel::ps2mem::ps2ptr<std::uint8_t>(
        static_cast<std::uint32_t>(static_cast<const std::int32_t>(chara->layout.quatPtr.addr)));

    // Bit patterns, NOT decimal literals: 0.01f is 0x3C23D70A, float(pi) is 0x40490FDB and 1e-4f
    // is 0x38D1B717 -- each 1-2 ULP away from what the binary bakes.
    const float k0_01 = 0x1.47ae10p-7f;      // 3C23D708, at 40247F04/08
    const float kRadToDeg = 0x1.ca5dc0p+5f;  // 42652EE0
    const float k1e_4 = 0x1.a36e2cp-14f;     // 38D1B716, at 4024811C/20 and 4024823C/40
    const float kMinus1 = -1.0f;             // BF800000
    const float kPlus1 = 1.0f;               // 3F800000

    static const std::uint32_t constTableBits[48] = {
        0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u,
        0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u,
        0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u,
        0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
        0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u,
        0x00000000u, 0xffffffffu, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
    };
    // 40247ECC..40247EFC: six iterations of four `ld`/`sd` pairs, v1 = s3, bound v0+192.
    std::memcpy(out, constTableBits, sizeof(::manager::SecureParentLinkInfo));

    // ---- 40247F00..40247F34: optional turn-Y angle ------------------------------------------
    if (k0_01 < param3[0]) {  // 40247F10 c.olt.s f0,f1 / 40247F14 bc1fl
        const float ang = GetTurnYAngleFromGlobalDir(
            reinterpret_cast<const float*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(
                static_cast<const std::int32_t>(chara->layout.quatPtr.addr)))),
            param3 + 4);
        out->turnYAngle = ang;
        out->turnYAngleValid = 1;
    }

    // ---- 40247F38..40247FA0: row 1 of R(*s5) -> sp+64, then acos of its .y ------------------
    {
        const vec4f vf4 = load(rootQuat);  // 40247F38 lqc2 vf4,0(s5)
        vec4f vf5 = vmul(vf4, vf4);        // 40247F3C vmul.xyzw
        vec4f vf6 = vmr32(vf4);            // 40247F40 vmr32.xyzw vf6,vf4
        const vec4f vf7 = vmul(vf6, vf4);  // 40247F44 vmul.xyzw vf7,vf6,vf4
        vf6.z = vaddbc_y(VF00, vf7).z;     // 40247F48 vaddbc.z.y vf6,vf0,vf7
        vf6.z = vsubbc_w(vf6, vf7).z;      // 40247F4C vsubbc.z.w vf6,vf6,vf7
        vf6.y = vsubbc_x(VF00, vf5).y;     // 40247F50 vsubbc.y.x vf6,vf0,vf5
        vf6.y = vsubbc_z(vf6, vf5).y;      // 40247F54 vsubbc.y.z vf6,vf6,vf5
        vf6.x = vaddbc_z(vf7, vf7).x;      // 40247F58 vaddbc.x.z vf6,vf7,vf7
        vf6.w = vsub(VF00, VF00).w;        // 40247F5C vsub.w vf6,vf0,vf0
        vf5.w = vadd(VF00, VF00).w;        // 40247F60 vadd.w vf5,vf0,vf0
        vf6 = vmulbc_xyz_w(vf6, vf5);      // 40247F64 vmulbc.xyz.w
        vf6.y = vaddbc_w(vf6, VF00).y;     // 40247F68 vaddbc.y.w vf6,vf6,vf0
        store(charYAxis, vf6);             // 40247F6C sqc2 vf6,0(v0)
        const float a = ::kernel::iosGetACosf(charYAxis[1]);
        out->tiltAngle = ::vu0::ps2_fmul(a, kRadToDeg);  // 40247FA0 swc1 f0,76(s3)
    }

    // ---- 40247FA4..40248088: R(*s5) into sp+0, row3 = vf0, then invert in place -------------
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(rootQuat), r0, r1, r2);
        store(invCharMtx, r0);
        store(&invCharMtx[4], r1);
        store(&invCharMtx[8], r2);
    }
    store(&invCharMtx[12], VF00);  // 40248014 sqc2 vf0,0(v0)
    {                              // rigid inverse: transpose rows 0..2, row 3 = -R^T t, w = 1
        vec4f vf28 = vmulbc_xyz_x(load(&invCharMtx[12]), vsubbc_w(VF00, VF00));  // vsubbc.x.w -> -1 ; vmulbc.xyz.x
        vf28.w = vsub(vf28, vf28).w;                                             // vsub.w
        vec4i t0 = load_i(invCharMtx);
        vec4i t1 = load_i(&invCharMtx[4]);
        vec4i t2 = load_i(&invCharMtx[8]);
        vec4i t3;
        std::memcpy(&t3, &VF00, 16);  // qmfc2 t3,vf0
        const vec4i t4 = pextlw(t1, t0);
        const vec4i t5 = pextuw(t1, t0);
        const vec4i t6 = pextlw(t3, t2);
        const vec4i t7 = pextuw(t3, t2);
        t0 = pcpyld(t6, t4);
        t1 = pcpyud(t4, t6);
        t2 = pcpyld(t7, t5);  // `pcpyud t3,t5,t7` is computed and never read
        vec4f vf24, vf25, vf26;
        std::memcpy(&vf24, &t0, 16);
        std::memcpy(&vf25, &t1, 16);
        std::memcpy(&vf26, &t2, 16);
        vec4f acc = vmulabc_x(vf24, vf28);
        acc = vmaddabc_y(acc, vf25, vf28);
        acc = vmaddabc_z(acc, vf26, vf28);
        vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
        vf29.w = vsub(vf29, vf29).w;  // vsub.w
        vf29.w = vadd(vf29, VF00).w;  // vadd.w
        store(invCharMtx, vf24);
        store(&invCharMtx[4], vf25);
        store(&invCharMtx[8], vf26);
        store(&invCharMtx[12], vf29);
    }

    // ---- 4024808C..402480EC: transform two rows of *(s4+412) into output+16 / output+32 -----
    {
        const ::manager::GeoDynamics* const m = chara->layout.geoDynamics.get();  // 4024808C lw v0,412(s4)
        store(out->groundVelocityDeltaDir,
              mat4_mul_vec4(load(invCharMtx), load(&invCharMtx[4]), load(&invCharMtx[8]), load(&invCharMtx[12]),
                            load(m->groundVelocityDelta)));  // +48 at 40248094
    }
    {
        const ::manager::GeoDynamics* const m = chara->layout.geoDynamics.get();  // 402480C4 lw v0,412(s4)
        store(out->groundVelocityDir, mat4_mul_vec4(load(invCharMtx), load(&invCharMtx[4]), load(&invCharMtx[8]),
                                                    load(&invCharMtx[12]), load(m->groundVelocity)));
    }
    normalizeAndAxisAlignVector(reinterpret_cast<std::uint8_t*>(out->groundVelocityDeltaDir));
    normalizeAndAxisAlignVector(reinterpret_cast<std::uint8_t*>(out->groundVelocityDir));

    // ---- 40248100..40248218: row 0 of *(s4+412) -> output+96 / +80 / +112, or the fallback ---
    {
        const float* const groundVel = chara->layout.geoDynamics->groundVelocity;  // 40248100 lw a0,412(s4)
        vec4f vf7 = load(groundVel);                                               // 40248104 lqc2 vf7,0(a0)
        {
            const vec4f t = vmul(vf7, vf7);
            vf7.x = t.x;
            vf7.y = t.y;
            vf7.z = t.z;
        }  // vmul.xyz
        vf7.x = vaddbc_y(vf7, vf7).x;  // 4024810C vaddbc.x.y
        vf7.x = vaddbc_z(vf7, vf7).x;  // 40248110 vaddbc.x.z
        const float lenSq = vf7.x;     // 40248114 qmfc2 v0,vf7
        // 40248130 `swc1 f1,116(s3)` sits in the delay slot of a PLAIN bc1f, so it runs on both
        // paths.
        out->groundSpeedSq = lenSq;
        if (k1e_4 < lenSq) {                                    // 40248128/2C c.olt.s + bc1f
            const float len = ::vu0::ps2_sqrt(lenSq);           // 40248134 sqrt.s f1,f0,f1
            const float invNeg = ::vu0::ps2_div(kMinus1, len);  // 4024814C div.s f0,f0,f1
            {
                vec4f vf5 = load(groundVel);            // 40248154 lqc2 vf5,0(a0)
                vf5 = vmulbc_x(vf5, qmtc2(invNeg));     // 4024815C vmulbc.xyzw.x
                store(out->negGroundVelocityDir, vf5);  // 40248160 sqc2 vf5,0(v1)
            }
            store(out->localGroundVelocity,
                  mat4_mul_vec4(load(invCharMtx), load(&invCharMtx[4]), load(&invCharMtx[8]), load(&invCharMtx[12]),
                                load(groundVel)));          // 40248168..4024818C
            const float inv = ::vu0::ps2_div(kPlus1, len);  // 402481A4 div.s f0,f0,f1
            {
                vec4f vf5 = load(out->localGroundVelocity);  // 402481AC lqc2 vf5,0(v0)
                vf5 = vmulbc_x(vf5, qmtc2(inv));             // 402481B4 vmulbc.xyzw.x
                store(sp50, vf5);                            // 402481B8 sqc2 vf5,0(v1)
            }
            // 402481BC/C0/C4 jal 40011480 with f12 = sp+80 (.x) and f13 = sp+88 (.z)
            const float ang = ::kernel::iosGetATan2fExact(sp50[0], sp50[2]);
            out->groundVelocityHeading = ::vu0::ps2_fmul(ang, kRadToDeg);  // 402481F0
        } else {
            std::memcpy(out->negGroundVelocityDir, ::ZUnitVector, 16);          // 40248208/0C lq/sq 96(s3)
            *reinterpret_cast<std::int32_t*>(&out->groundVelocityHeading) = 0;  // 40248214 sw zero,112(s3)
            std::memcpy(out->localGroundVelocity, ::ZeroVector, 16);            // 40248210/18 lq/sq 80(s3)
        }
    }

    // ---- 4024821C..4024832C: *(s4+412)+112 -> output+144 / +128 / +160, or the fallback ------
    {
        const float* const windVec = chara->layout.geoDynamics->wind;  // 4024821C/20
        vec4f vf7 = load(windVec);                                     // 40248224 lqc2 vf7,0(a1)
        {
            const vec4f t = vmul(vf7, vf7);
            vf7.x = t.x;
            vf7.y = t.y;
            vf7.z = t.z;
        }
        vf7.x = vaddbc_y(vf7, vf7).x;                       // 4024822C vaddbc.x.y
        vf7.x = vaddbc_z(vf7, vf7).x;                       // 40248230 vaddbc.x.z
        const float lenSq = vf7.x;                          // 40248234 qmfc2 v0,vf7
        if (k1e_4 < lenSq) {                                // 40248248/4C c.olt.s + bc1f
            const float len = ::vu0::ps2_sqrt(lenSq);       // 40248254 sqrt.s f1,f0,f1
            const float inv = ::vu0::ps2_div(kPlus1, len);  // 4024826C div.s f0,f0,f1
            {
                vec4f vf5 = load(windVec);        // 40248274 lqc2 vf5,0(a1)
                vf5 = vmulbc_x(vf5, qmtc2(inv));  // 4024827C vmulbc.xyzw.x
                store(out->windDir, vf5);         // 40248280 sqc2 vf5,0(v1)
            }
            store(out->negLocalWind,
                  mat4_mul_vec4(load(invCharMtx), load(&invCharMtx[4]), load(&invCharMtx[8]), load(&invCharMtx[12]),
                                load(windVec)));  // 40248288..402482AC
            {
                vec4f vf5 = load(out->negLocalWind);      // 402482BC lqc2 vf5,0(v0)
                vf5 = vmulbc_xyz_x(vf5, qmtc2(kMinus1));  // 402482C4 vmulbc.XYZ.x
                store(out->negLocalWind, vf5);            // 402482C8 sqc2 vf5,0(v0)
            }
            {
                vec4f vf5 = load(out->negLocalWind);  // 402482D0 lqc2 vf5,0(v0)
                vf5 = vmulbc_x(vf5, qmtc2(inv));      // 402482D8 vmulbc.xyzw.x
                store(sp50, vf5);                     // 402482DC sqc2 vf5,0(v1)
            }
            // 402482E0/E4/E8 jal 40011480 with f12 = sp+80 (.x), f13 = sp+88 (.z)
            const float ang = ::kernel::iosGetATan2fExact(sp50[0], sp50[2]);
            out->windHeading = ::vu0::ps2_fmul(ang, kRadToDeg);  // 40248314
        } else {
            std::memcpy(out->windDir, ::ZeroVector, 16);              // 4024831C/20 lq/sq 144(s3)
            *reinterpret_cast<std::int32_t*>(&out->windHeading) = 0;  // 40248328 sw zero,160(s3)
            std::memcpy(out->negLocalWind, ::ZeroVector, 16);         // 40248324/2C lq/sq 128(s3)
        }
    }

    // ---- 40248330..40248388: the s4+857 flag ------------------------------------------------
    if (chara->hitGround != 0) {  // 40248330 lb / 40248334 beq
        const std::uint8_t* const landingVel = reinterpret_cast<std::uint8_t*>(&chara->landingVelocity[0]);
        vec4f vf7 = load(landingVel);  // 40248340 lqc2 vf7,0(v1)
        {
            const vec4f t = vmul(vf7, vf7);
            vf7.x = t.x;
            vf7.y = t.y;
            vf7.z = t.z;
        }
        vf7.x = vaddbc_y(vf7, vf7).x;  // 40248348 vaddbc.x.y
        vf7.x = vaddbc_z(vf7, vf7).x;  // 4024834C vaddbc.x.z
        out->landingSpeedSq = vf7.x;   // 40248358 swc1 f0,64(s3)
        store(out->localLandingVelocity, mat4_mul_vec4(load(invCharMtx), load(&invCharMtx[4]), load(&invCharMtx[8]),
                                                       load(&invCharMtx[12]), load(landingVel)));  // 40248360..40248384
    }

    // 40248338 (delay slot, always) and 40248388 both `lbu v1,857(s4)`; 4024838C `beq v1,zero`.
    if (static_cast<const std::uint8_t>(chara->hitGround) != 0) {
        // ---- 40248394..40248524 -------------------------------------------------------------
        *reinterpret_cast<std::int32_t*>(&out->downAngleXZ) = 0;  // 402483A0 sw zero,72(s3)
        out->downAngleYZ = -90.0f;                                // 402483A4 swc1 f0,68(s3)
        {
            vec4f vf5 = load(::YUnitVector);          // 402483B8 lqc2 vf5,0(v0)
            vf5 = vmulbc_xyz_x(vf5, qmtc2(kMinus1));  // 402483C0 vmulbc.XYZ.x
            store(sp50, vf5);                         // 402483C4 sqc2 vf5,0(v1)
        }
        GetCharacterClassMotionFrontDirection(frontDirection,
                                              static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(charClass)));
        GetCharacterClassMotionTopDirection(topDirection,
                                            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(charClass)));
        ::kernel::GetQuaternionByAxisDirZY(quat, frontDirection, topDirection);
        {  // 40248400..40248468
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quat), r0, r1, r2);
            store(invMotionMtx, r0);
            store(&invMotionMtx[4], r1);
            store(&invMotionMtx[8], r2);
        }
        store(&invMotionMtx[12], VF00);  // 40248470 sqc2 vf0,0(v1)
        {                                // rigid inverse: transpose rows 0..2, row 3 = -R^T t, w = 1 40248478..402484E8
            vec4f vf28 =
                vmulbc_xyz_x(load(&invMotionMtx[12]), vsubbc_w(VF00, VF00));  // vsubbc.x.w -> -1 ; vmulbc.xyz.x
            vf28.w = vsub(vf28, vf28).w;                                      // vsub.w
            vec4i t0 = load_i(invMotionMtx);
            vec4i t1 = load_i(&invMotionMtx[4]);
            vec4i t2 = load_i(&invMotionMtx[8]);
            vec4i t3;
            std::memcpy(&t3, &VF00, 16);  // qmfc2 t3,vf0
            const vec4i t4 = pextlw(t1, t0);
            const vec4i t5 = pextuw(t1, t0);
            const vec4i t6 = pextlw(t3, t2);
            const vec4i t7 = pextuw(t3, t2);
            t0 = pcpyld(t6, t4);
            t1 = pcpyud(t4, t6);
            t2 = pcpyld(t7, t5);  // `pcpyud t3,t5,t7` is computed and never read
            vec4f vf24, vf25, vf26;
            std::memcpy(&vf24, &t0, 16);
            std::memcpy(&vf25, &t1, 16);
            std::memcpy(&vf26, &t2, 16);
            vec4f acc = vmulabc_x(vf24, vf28);
            acc = vmaddabc_y(acc, vf25, vf28);
            acc = vmaddabc_z(acc, vf26, vf28);
            vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
            vf29.w = vsub(vf29, vf29).w;  // vsub.w
            vf29.w = vadd(vf29, VF00).w;  // vadd.w
            store(invMotionMtx, vf24);
            store(&invMotionMtx[4], vf25);
            store(&invMotionMtx[8], vf26);
            store(&invMotionMtx[12], vf29);
        }
        store(dirVectorA0,
              mat4_mul_vec4(load(invMotionMtx), load(&invMotionMtx[4]), load(&invMotionMtx[8]), load(&invMotionMtx[12]),
                            load(sp50)));  // 402484F4..40248518
        computeDirectionAngles(&out->downAngleXZ, &out->downAngleYZ, dirVectorA0);
    }

    // ---- 40248528..402486CC: the s4+1304 flag -----------------------------------------------
    if (chara->rootRotDynamicsEnable != 0) {  // 40248528 lb / 4024852C beq
        {
            store(rootRotQuat, quat_mul(load(rootQuat),
                                        load(chara->rootRotDynamicsQuat)));  // 40248538..40248568
        }
        {  // 40248570..402485D8
            vec4f r0, r1, r2;
            quat_matrix_rows(load(rootRotQuat), r0, r1, r2);
            store(invRootRotMtx, r0);
            store(&invRootRotMtx[4], r1);
            store(&invRootRotMtx[8], r2);
        }
        store(&invRootRotMtx[12], VF00);  // 402485E0 sqc2 vf0,0(v0)
        {  // rigid inverse: transpose rows 0..2, row 3 = -R^T t, w = 1 402485E4..40248658
            vec4f vf28 =
                vmulbc_xyz_x(load(&invRootRotMtx[12]), vsubbc_w(VF00, VF00));  // vsubbc.x.w -> -1 ; vmulbc.xyz.x
            vf28.w = vsub(vf28, vf28).w;                                       // vsub.w
            vec4i t0 = load_i(invRootRotMtx);
            vec4i t1 = load_i(&invRootRotMtx[4]);
            vec4i t2 = load_i(&invRootRotMtx[8]);
            vec4i t3;
            std::memcpy(&t3, &VF00, 16);  // qmfc2 t3,vf0
            const vec4i t4 = pextlw(t1, t0);
            const vec4i t5 = pextuw(t1, t0);
            const vec4i t6 = pextlw(t3, t2);
            const vec4i t7 = pextuw(t3, t2);
            t0 = pcpyld(t6, t4);
            t1 = pcpyud(t4, t6);
            t2 = pcpyld(t7, t5);  // `pcpyud t3,t5,t7` is computed and never read
            vec4f vf24, vf25, vf26;
            std::memcpy(&vf24, &t0, 16);
            std::memcpy(&vf25, &t1, 16);
            std::memcpy(&vf26, &t2, 16);
            vec4f acc = vmulabc_x(vf24, vf28);
            acc = vmaddabc_y(acc, vf25, vf28);
            acc = vmaddabc_z(acc, vf26, vf28);
            vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
            vf29.w = vsub(vf29, vf29).w;  // vsub.w
            vf29.w = vadd(vf29, VF00).w;  // vadd.w
            store(invRootRotMtx, vf24);
            store(&invRootRotMtx[4], vf25);
            store(&invRootRotMtx[8], vf26);
            store(&invRootRotMtx[12], vf29);
        }
        {
            const ::manager::GeoDynamics* const m = chara->layout.geoDynamics.get();  // 4024865C lw v0,412(s4)
            store(sp130, mat4_mul_vec4(load(invRootRotMtx), load(&invRootRotMtx[4]), load(&invRootRotMtx[8]),
                                       load(&invRootRotMtx[12]),
                                       load(m->groundRotAxis)));  // +64 at 40248664
        }
        const float a = ::kernel::iosGetACosf(sp130[1]);
        out->rootRotTiltAngle = ::vu0::ps2_fmul(a, kRadToDeg);  // 402486C0 swc1 f0,184(s3)
    } else {
        *reinterpret_cast<std::int32_t*>(&out->rootRotTiltAngle) = 0;  // 402486C8 sw zero,184(s3)
    }

    // ---- 402486CC..40248714: mode dispatch --------------------------------------------------
    std::uint8_t* const damager = reinterpret_cast<std::uint8_t*>(&chara->damageClass);
    std::int32_t mode = *reinterpret_cast<const std::int32_t*>(damager);
    if (mode == 1) {
        out->damageSheetType = GetDamagerClassDamageSheetType(damager);
    } else if (mode == 3) {
        out->weaponDamaged = 1;
    }
    // 402486FC `lw v1,0(s0)` is reached only from the two arms above -- the mode-is-neither path
    // branches straight to 40248704 with v1 still holding the first load.  Same value either way.
    if (mode == 1 || mode == 3) {
        mode = *reinterpret_cast<const std::int32_t*>(damager);
    }
    if (mode != 1 && mode != 3) {  // 40248704 beq / 4024870C bnel
        return;                    // -> epilogue at 40248810
    }

    GetGeometryPointerPosition(damagePos, &reinterpret_cast<::manager::DamageClass*>(damager)->hitGeometryPointer);
    const std::uint8_t* const posSrc = ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(
        static_cast<const std::int32_t>(chara->layout.posPtr.addr)));  // 40248720 lw v1,308(s4)
    {                                                                  // 40248728..40248790
        vec4f r0, r1, r2;
        quat_matrix_rows(load(rootQuat), r0, r1, r2);
        store(invCharMtx, r0);
        store(&invCharMtx[4], r1);
        store(&invCharMtx[8], r2);
    }
    {
        vec4f vf4 = load(posSrc);     // 40248794 lqc2 vf4,0(v1)
        vf4 = vmove_w(vf4, VF00);     // 40248798 vmove.w vf4,vf0
        store(&invCharMtx[12], vf4);  // 4024879C sqc2 vf4,48(v0)
    }
    ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(invCharMtx), reinterpret_cast<const std::uint8_t*>(invCharMtx));
    store(damagePos, mat4_mul_vec4(load(invCharMtx), load(&invCharMtx[4]), load(&invCharMtx[8]), load(&invCharMtx[12]),
                                   load(damagePos)));  // 402487B0..402487D4
    {
        vec4f vf5 = load(damagePos);  // 402487DC lqc2 vf5,0(v0)
        // 402487E0..EC vmul.xyz + vmulabc.w.x/vmaddabc.w.y/vmaddbc.w.z by vf0.w
        const float q = vrsqrt(VF00.w, dot3(vf5, vf5));  // 402487F0 vrsqrt Q,vf0w,vf7w
                                                         // 402487F4 vwaitq
        vf5 = vmove_xyz(vf5, vmulq(vf5, q));             // 402487F8 vmulq.xyz vf5,vf5,Q
        store(dirVector150, vf5);                        // 402487FC sqc2 vf5,0(a2)
    }
    computeDirectionAngles(&out->damageAngleXZ, &out->damageAngleYZ, dirVector150);
    // 4024880C..4024882C: register restores, `jr ra`, `addiu sp,sp,416`.
}

}  // namespace manager
