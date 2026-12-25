#pragma once
// st_geodebug (0x40105418) — the "st_geodebug" NICO script-object thread.
// entry as a bare address, so nothing constrains a signature either. No UNRECOVERABLE: this
// function has no argument-pool ambiguity to record.
//
// VU0: every macro-op below was cross-checked against its raw instruction WORD (dest mask =
// bits[24:21] MSB-first x,y,z,w; broadcast = bits[1:0]; VMOVE/VMR32 write **ft**, not fd —
// PCSX2 _vuMOVE/_vuMR32). vf0 is (0,0,0,1), which this function leans on directly:
// `vsubbc.x.w vf25,vf0,vf0` is 0-1 = -1.0f and `qmfc2 t3,vf0` supplies the 0x3F800000 word
// that fills the transpose's 4th column. Masked ops are written as explicit lane assignments
// rather than through vu0_intrinsics helpers wherever the DESTINATION's unwritten lanes carry
// live data (e.g. `vmadd.xyz vf11,vf0,vf0` must preserve vf11.w = quat.w, but
// vu0::vmadd_xyz returns ACC's w — using it there would silently destroy the quaternion).

#include <cstdint>
#include <cstring>

#include "../../kernel/math/vu0_intrinsics.h"  // vu0::vec4f/vec4i + VU0 macro-op models
#include "../../kernel/kernel_decls.h"         // ::kernel::GetQuaternionByAxisDirZY,
#include "../../manager/geometry/layout_class_struct.h"
//   ::kernel::iosDlPushLayer / iosDlPopLayer
#include "../../kernel/math/ios_math_constants.h"     // ::UnitMatrix, ::YUnitVector, ::ZUnitVector
#include "../../manager/render/gl.h"                  // glEnable/glDisable/glZOffset/glLoadMatrixf/
                                                      //   glBegin/glEnd/glColor4f/glVertex3fv (global scope)
#include "../../manager/render/camera_blur_params.h"  // ::manager::glBlendFunc(int32_t,int64_t)
#include "../../manager/camera/camera_context.h"      // ::manager::get_camera_obj_layout_class
#include "../../link/canonical_decls.h"               // ::manager::GetLayoutClass
#include "debug_status_mode_accessors.h"              // ::gamecore::getDispGpsMarker / getGpsGridWidth
#include "../camera/cameraman_manager.h"              // ::gamecore::get_main_cameraman(_camera_obj),
                                                      //   ::get_cur_camera_target (GLOBAL scope on purpose)
#include "../script/scr_condition.h"                  // ::gamecore::scrRun (inline — must be INCLUDED,
                                                      //   a forward declaration of an inline never links)

namespace gamecore {

// Exact port of st_geodebug (PREVIEW GAMECORE 0x40105418)
// Name invented: not in the binary
// UPGRADED: mods -- st_geodebug is hookable
// see the header above.
[[noreturn]] inline void st_geodebug() {
    AOM_MOD_HOOK(st_geodebug);
    using vu0::vec4f;
    using vu0::vec4i;

    // ---- Stack frame, 736 bytes (40105418 addiu sp,sp,-736). Every slot below is named
    //      after its sp offset in the original frame; the offsets are load-bearing because
    //      invPrevMat's 4th row IS [sp+336], which the position LERP reads through s0.
    alignas(16) float camMat[16] = {};       // sp+0    .. sp+63
    alignas(16) float blurMat[2][16] = {};   // sp+64   .. sp+191
    alignas(16) float zAxisCur[4] = {};      // sp+192
    alignas(16) float yAxisCur[4] = {};      // sp+208
    alignas(16) float quatCur[4] = {};       // sp+224
    alignas(16) float zAxisPrev[4] = {};     // sp+240
    alignas(16) float yAxisPrev[4] = {};     // sp+256
    alignas(16) float quatPrev[4] = {};      // sp+272
    alignas(16) float invPrevMat[16] = {};   // sp+288  .. sp+351  (row3 == sp+336)
    alignas(16) float lerpQuat[4] = {};      // sp+352
    alignas(16) float lerpPos[4] = {};       // sp+368
    alignas(16) float lerpMat[16] = {};      // sp+384  .. sp+447
    alignas(16) float flipPrevQuat[4] = {};  // sp+448  (s8) quatPrev scratch
    alignas(16) float basePos[4] = {};       // sp+448  (s8) lattice-snapped world position
    alignas(16) float gridOfs[4] = {};       // sp+464
    alignas(16) float gridPt[4] = {};        // sp+480
    alignas(16) float gridPtCam[4] = {};     // sp+496
    alignas(16) float gridPtBlur[4] = {};    // sp+512
    alignas(16) float gridOfs2[4] = {};      // sp+528
    alignas(16) float gridPt2[4] = {};       // sp+544
    alignas(16) float gridPtCam2[4] = {};    // sp+560
    alignas(16) float gridPtBlur2[4] = {};   // sp+576

    const float f24_one = 1.0f;   // 40105458 lui at,0x3f80 / 4010545c mtc1 at,f24
    float* lerpMatPtr = lerpMat;  // 4010546c sw v0,596(sp)   (v0 = sp+384)

    for (;;) {  // 40105d54 beq zero,zero,0x40105470

        // ---- 40105470..401054b4 : acquire the camera, bail to the yield if anything is absent
        void* const cameraman = ::gamecore::get_main_cameraman();  // 40105470
        if (cameraman == nullptr) {                                // 4010547c
            ::gamecore::scrRun();                                  // 40105d4c
            continue;
        }
        if (*::gamecore::getDispGpsMarker() == 0) {  // 40105484 lw v0,-28856(0x40210000) = 0x40208F48
            ::gamecore::scrRun();                    // 40105488 -> 40105d4c
            continue;
        }
        void* const camObj = ::gamecore::get_main_cameraman_camera_obj();  // 40105490
        ::manager::LayoutClass* const camLc =
            ::manager::get_camera_obj_layout_class(static_cast<::manager::CameraObj*>(camObj));
        const std::int32_t camTarget = ::get_cur_camera_target(static_cast<const char*>(cameraman));  // 401054a4
        if (camTarget == 0) {                                                                         // 401054b0
            ::gamecore::scrRun();                                                                     // 40105d4c
            continue;
        }

        // ---- 401054b8/401054bc : two matrix pointers out of the camera layout class.
        //      PS2 pointers are 4 bytes — these are `lw`, so read 32 bits and widen.
        const float* const mat0x158 = ::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(camLc->nodeMatrices2.addr));  // 401054b8 lw a0,344(s1)
        const float* const mat0x168 = ::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(camLc->nodeMatrices20.addr));  // 401054bc lw v0,360(s1)

        // ---- 401054c0..4010552c : camMat.row_i = mat0x168.row_i transformed by mat0x158
        {
            const vec4f a0 = vu0::load(mat0x158 + 0);
            const vec4f a1 = vu0::load(mat0x158 + 4);
            const vec4f a2 = vu0::load(mat0x158 + 8);
            const vec4f a3 = vu0::load(mat0x158 + 12);
            for (int r = 0; r < 4; ++r) {               // 401054d0..4010551c, unrolled
                const vec4f v = vu0::load(mat0x168 + r * 4);
                vec4f acc = vu0::vmulabc_x(a0, v);                       // vmulabc.xyzw.x  ACC,vf14,vfN
                acc = vu0::vmaddabc_y(acc, a1, v);                       // vmaddabc.xyzw.y ACC,vf15,vfN
                acc = vu0::vmaddabc_z(acc, a2, v);                       // vmaddabc.xyzw.z ACC,vf16,vfN
                vu0::store(camMat + r * 4, vu0::vmaddbc_w(acc, a3, v));  // vmaddbc.xyzw.w  vfN,vf17,vfN
            }  // 40105520..4010552c sqc2 -> 0(sp)
        }

        // ---- 40105530..4010559c : the camera's current Z and Y axes, in world space
        {
            const vec4f a0 = vu0::load(mat0x158 + 0);
            const vec4f a1 = vu0::load(mat0x158 + 4);
            const vec4f a2 = vu0::load(mat0x158 + 8);
            const vec4f a3 = vu0::load(mat0x158 + 12);
            // 40105530/4010553c: reloc name 'ZUnitVector' (sym.addr 0x33070 is +0x10 stale)
            const vec4f zv = vu0::load(::ZUnitVector);          // 40105540 lqc2 vf8,0(a1)
            vec4f acc = vu0::vmulabc_x(a0, zv);                 // 40105554
            acc = vu0::vmaddabc_y(acc, a1, zv);                 // 40105558
            acc = vu0::vmaddabc_z(acc, a2, zv);                 // 4010555c
            vu0::store(zAxisCur, vu0::vmaddbc_w(acc, a3, zv));  // 40105560/40105564
            // 40105568/40105574: reloc name 'YUnitVector' (sym.addr 0x33060 is +0x10 stale)
            const vec4f yv = vu0::load(::YUnitVector);          // 40105578 lqc2 vf8,0(v1)
            acc = vu0::vmulabc_x(a0, yv);                       // 4010558c
            acc = vu0::vmaddabc_y(acc, a1, yv);                 // 40105590
            acc = vu0::vmaddabc_z(acc, a2, yv);                 // 40105594
            vu0::store(yAxisCur, vu0::vmaddbc_w(acc, a3, yv));  // 40105598/4010559c
        }
        // 401055a0..401055b8: a0 = out, a1 = zDir, a2 = yDir
        ::kernel::GetQuaternionByAxisDirZY(quatCur, zAxisCur, yAxisCur);  // 401055b4

        // ---- 401055bc..40105634 : invPrevMat = RIGID INVERSE of mat0x168
        {
            const vec4f t = vu0::load(mat0x168 + 12);  // 401055c4 lqc2 vf24,48(v0)
            vec4f vf25{};
            vf25.x = vu0::VF00.x - vu0::VF00.w;  // 401055c8 vsubbc.x.w -> -1.0f
            vec4f vf28{};
            vf28.x = t.x * vf25.x;  // 401055cc vmulbc.xyz.x
            vf28.y = t.y * vf25.x;
            vf28.z = t.z * vf25.x;
            vf28.w = 0.0f;  // 401055d0 vsub.w vf28,vf28,vf28

            const vec4i r0 = vu0::load_i(mat0x168 + 0);  // 401055d4 lq t0,0(v0)
            const vec4i r1 = vu0::load_i(mat0x168 + 4);  // 401055d8 lq t1,16(v0)
            const vec4i r2 = vu0::load_i(mat0x168 + 8);  // 401055dc lq t2,32(v0)
            vec4i r3{};
            std::memcpy(&r3, &vu0::VF00, 16);
            const vec4i e0 = vu0::pextlw(r1, r0);
            const vec4i e1 = vu0::pextuw(r1, r0);
            const vec4i e2 = vu0::pextlw(r3, r2);
            const vec4i e3 = vu0::pextuw(r3, r2);
            const vec4i c0 = vu0::pcpyld(e2, e0);
            const vec4i c1 = vu0::pcpyud(e0, e2);
            const vec4i c2 = vu0::pcpyld(e3, e1);
            (void)vu0::pcpyud(e1, e3);  // computed by the game, never read again
            vec4f vf24{}, vf26{}, vf29{};
            vec4f vf25c{};
            std::memcpy(&vf24, &c0, 16);                  // 40105604 qmtc2 t0,vf24
            std::memcpy(&vf25c, &c1, 16);                 // 40105608 qmtc2 t1,vf25
            std::memcpy(&vf26, &c2, 16);                  // 4010560c qmtc2 t2,vf26
            vec4f acc = vu0::vmulabc_x(vf24, vf28);       // 40105610
            acc = vu0::vmaddabc_y(acc, vf25c, vf28);      // 40105614
            acc = vu0::vmaddabc_z(acc, vf26, vf28);       // 40105618
            vf29 = vu0::vmaddbc_w(acc, vu0::VF00, vf28);  // 4010561c
            vf29.w = 0.0f;                                // 40105620 vsub.w
            vf29.w = vf29.w + vu0::VF00.w;                // 40105624 vadd.w  -> 1.0f
            vu0::store(invPrevMat + 0, vf24);             // 40105628
            vu0::store(invPrevMat + 4, vf25c);            // 4010562c
            vu0::store(invPrevMat + 8, vf26);             // 40105630
            vu0::store(invPrevMat + 12, vf29);            // 40105634  == [sp+336]
        }

        // ---- 40105638..401056a0 : the previous frame's Z and Y axes, through invPrevMat
        {
            const vec4f a0 = vu0::load(invPrevMat + 0);
            const vec4f a1 = vu0::load(invPrevMat + 4);
            const vec4f a2 = vu0::load(invPrevMat + 8);
            const vec4f a3 = vu0::load(invPrevMat + 12);
            const vec4f zv = vu0::load(::ZUnitVector);           // 40105644/40105648
            vec4f acc = vu0::vmulabc_x(a0, zv);                  // 4010565c
            acc = vu0::vmaddabc_y(acc, a1, zv);                  // 40105660
            acc = vu0::vmaddabc_z(acc, a2, zv);                  // 40105664
            vu0::store(zAxisPrev, vu0::vmaddbc_w(acc, a3, zv));  // 40105668/4010566c
            const vec4f yv = vu0::load(::YUnitVector);           // 40105678/4010567c
            acc = vu0::vmulabc_x(a0, yv);                        // 40105690
            acc = vu0::vmaddabc_y(acc, a1, yv);                  // 40105694
            acc = vu0::vmaddabc_z(acc, a2, yv);                  // 40105698
            vu0::store(yAxisPrev, vu0::vmaddbc_w(acc, a3, yv));  // 4010569c/401056a0
        }
        // 401056a8..401056c0: a0 = out, a1 = zDir, a2 = yDir
        ::kernel::GetQuaternionByAxisDirZY(quatPrev, zAxisPrev, yAxisPrev);  // 401056bc

        const float s5_negOne = -1.0f;  // 0xBF800000
        const float f3_one = 1.0f;      // 401056c4/c8 lui at,0x3f80
        const float f2_three = 3.0f;    // 401056e0/e4 lui at,0x4040

        // ================= 40105700..40105968 : two intermediate motion-trail matrices =======
        for (std::int32_t trailStep = 0; trailStep < 2; ++trailStep) {  // 401056a4 / 4010595c..40105968
            // 40105700/40105704 mtc1+cvt.s.w ; 40105710 add.s ; 4010571c div.s
            const float t = (static_cast<float>(trailStep) + f3_one) / f2_three;  // 1/3 then 2/3
            std::memcpy(flipPrevQuat, quatPrev, 16);                              // 40105708 lq / 4010570c sq

            // ---- 40105724..40105760 : dot(quatCur, flipPrevQuat); flip flipPrevQuat when the SIGN BIT is set
            {
                const vec4f a = vu0::load(quatCur);       // 40105724 lqc2 vf14,0(s3)
                const vec4f b = vu0::load(flipPrevQuat);  // 40105728 lqc2 vf15,0(a1)
                vec4f p = vu0::vmul(a, b);                // 4010572c vmul.xyzw
                p.x += p.y;                               // 40105730 vaddbc.x.y
                p.x += p.z;                               // 40105734 vaddbc.x.z
                p.x += p.w;                               // 40105738 vaddbc.x.w
                std::int32_t dotBits;
                std::memcpy(&dotBits, &p.x, 4);
                if (dotBits < 0) {                      // 4010574c bgez -> skip
                    vec4f q = vu0::load(flipPrevQuat);  // 40105754 lqc2 vf5,0(a1)
                    vec4f n{};
                    n.x = s5_negOne;                                // 40105758 qmtc2 s5,vf6
                    vu0::store(flipPrevQuat, vu0::vmulbc_x(q, n));  // 4010575c/40105760 (all 4 lanes)
                }
            }

            // ---- 40105764..40105780 : lerpQuat = quatCur*t + flipPrevQuat*(1-t)
            {
                vec4f vf7{};
                vf7.x = t;                                // 40105764/40105768 mfc1+qmtc2
                const vec4f a = vu0::load(quatCur);       // 4010576c lqc2 vf5,0(s3)
                const vec4f b = vu0::load(flipPrevQuat);  // 40105770 lqc2 vf6,0(a1)
                vec4f vf8{};
                vf8.w = vu0::VF00.w - vf7.x;                        // 40105774 vsubbc.w.x -> 1-t
                const vec4f acc = vu0::vmulabc_x(a, vf7);           // 40105778
                vu0::store(lerpQuat, vu0::vmaddbc_w(acc, b, vf8));  // 4010577c/40105780
            }

            // ---- 40105784..401057c8 : normalize lerpQuat, TWICE (the block is duplicated
            //      verbatim in the binary at 40105784 and 401057a8 — both are kept).
            for (int pass = 0; pass < 2; ++pass) {
                const vec4f v = vu0::load(lerpQuat);            // lqc2 vf14,0(a0)
                vec4f s = vu0::vmul(v, v);                      // vmul.xyzw vf15,vf14,vf14
                s.x += s.y;                                     // vaddbc.x.y
                s.x += s.z;                                     // vaddbc.x.z
                s.x += s.w;                                     // vaddbc.x.w
                const float q = vu0::vrsqrt(vu0::VF00.w, s.x);  // vrsqrt Q,vf0w,vf15x + vwaitq
                vu0::store(lerpQuat, vu0::vmulq(v, q));         // vmulq.xyzw + sqc2
            }

            // ---- 401057cc..401057f0 : lerpPos.xyz = mat0x158.row3.xyz*t + invPrevMat.row3.xyz*(1-t)
            //      (.w is left as mat0x158.row3.w — the vmaddbc dest mask is xyz.)
            {
                vec4f vf7{};
                vf7.x = t;                                   // 401057d4/401057d8
                vec4f a = vu0::load(mat0x158 + 12);          // 401057dc lqc2 vf5,0(v0+48)
                const vec4f b = vu0::load(invPrevMat + 12);  // 401057e0 lqc2 vf6,0(s0)
                vec4f vf8{};
                vf8.w = vu0::VF00.w - vf7.x;  // 401057e4 vsubbc.w.x
                vec4f acc{};                  // 401057e8 vmulabc.xyz.x
                acc.x = a.x * vf7.x;
                acc.y = a.y * vf7.x;
                acc.z = a.z * vf7.x;
                a.x = acc.x + b.x * vf8.w;  // 401057ec vmaddbc.xyz.w vf5,...
                a.y = acc.y + b.y * vf8.w;
                a.z = acc.z + b.z * vf8.w;
                vu0::store(lerpPos, a);  // 401057f0 sqc2 vf5,0(a3)
            }

            // ---- 401057f4..4010586c : quaternion -> 3x3 rotation rows, then row3 = lerpPos, w=1
            {
                float* const dst = lerpMatPtr;       // 401057f4 lw v1,596(sp)
                vec4f vf12{};                        // 401057f8 vaddbc.xyz.w vf12,vf0,vf0
                vf12.x = vu0::VF00.x + vu0::VF00.w;  //   -> (1,1,1); .w is never read
                vf12.y = vu0::VF00.y + vu0::VF00.w;
                vf12.z = vu0::VF00.z + vu0::VF00.w;
                vec4f vf11 = vu0::load(lerpQuat);  // 401057fc lqc2 vf11,0(a0)
                vec4f vf14{}, vf15{}, vf16{}, vf17{}, vf13{}, vf10{};
                vf14.w = vu0::VF00.x;  // 40105800 vmr32.w vf14,vf0 (=0)
                vf15.w = vu0::VF00.x;  // 40105804 vmr32.w vf15,vf0
                vf16.w = vu0::VF00.x;  // 40105808 vmr32.w vf16,vf0

                vec4f acc = vu0::vopmula(vf11, vf12);  // 4010580c ACC=(y,z,x)
                vf11.x = acc.x;
                vf11.y = acc.y;
                vf11.z = acc.z;                    // 40105810 vmadd.xyz vf11,vf0,vf0
                                                   //   (.w keeps quat.w — this is why
                                                   //    vu0::vmadd_xyz is NOT used)
                vf10.x = acc.x + vf11.x * vf12.x;  // 40105814 vmadd.xyz vf10,vf11,vf12
                vf10.y = acc.y + vf11.y * vf12.y;
                vf10.z = acc.z + vf11.z * vf12.z;
                vf13.x = vf11.x * vf10.x;  // 40105818 vmul.xyz vf13,vf11,vf10
                vf13.y = vf11.y * vf10.y;
                vf13.z = vf11.z * vf10.z;
                acc = vu0::vopmula(vf11, vf10);    // 4010581c
                vf15.x = acc.x + vf10.x * vf11.w;  // 40105820 vmaddbc.xyz.w vf15,vf10,vf11
                vf15.y = acc.y + vf10.y * vf11.w;
                vf15.z = acc.z + vf10.z * vf11.w;
                vf16.x = acc.x - vf10.x * vf11.w;  // 40105824 vmsubbc.xyz.w vf16,vf10,vf11
                vf16.y = acc.y - vf10.y * vf11.w;
                vf16.z = acc.z - vf10.z * vf11.w;
                acc = vu0::vopmula(vf13, vf12);    // 40105828
                vf17.x = acc.x + vf13.x * vf12.x;  // 4010582c vmadd.xyz vf17,vf13,vf12
                vf17.y = acc.y + vf13.y * vf12.y;
                vf17.z = acc.z + vf13.z * vf12.z;
                acc = vu0::vopmula(vf15, vf12);  // 40105830
                vf15.x = acc.x;
                vf15.y = acc.y;
                vf15.z = acc.z;            // 40105834 vmadd.xyz vf15,vf0,vf0
                vf14.x = vf12.x - vf17.x;  // 40105838 vsub.xyz vf14,vf12,vf17
                vf14.y = vf12.y - vf17.y;
                vf14.z = vf12.z - vf17.z;
                vf17.y = vf14.y;
                vf17.z = vf14.z;
                vf14.y = vf16.y;
                vf16.y = vf15.y;
                vf15.y = vf17.y;
                vf14.z = vf15.z;
                vf15.z = vf16.z;
                vf16.z = vf17.z;
                vu0::store(dst + 0, vf14);       // 40105858
                vu0::store(dst + 4, vf15);       // 4010585c
                vu0::store(dst + 8, vf16);       // 40105860
                vec4f vf4 = vu0::load(lerpPos);  // 40105864 lqc2 vf4,0(a3)
                vf4.w = vu0::VF00.w;             // 40105868 vmove.w vf4,vf0 (=1.0f)
                vu0::store(dst + 12, vf4);       // 4010586c
            }
            lerpMatPtr = lerpMat;  // 40105870 sw a2,596(sp)
                                   //   (a2 == sp+384; same value)

            // ---- 40105874..401058e4 : lerpMat = RIGID INVERSE of lerpMat, in place
            {
                const vec4f t3v = vu0::load(lerpMat + 12);  // 40105874 lqc2 vf24,48(a2)
                vec4f vf25{};
                vf25.x = vu0::VF00.x - vu0::VF00.w;  // 40105878 -> -1.0f
                vec4f vf28{};
                vf28.x = t3v.x * vf25.x;  // 4010587c vmulbc.xyz.x
                vf28.y = t3v.y * vf25.x;
                vf28.z = t3v.z * vf25.x;
                vf28.w = 0.0f;  // 40105880 vsub.w

                const vec4i r0 = vu0::load_i(lerpMat + 0);  // 40105884
                const vec4i r1 = vu0::load_i(lerpMat + 4);  // 40105888
                const vec4i r2 = vu0::load_i(lerpMat + 8);  // 4010588c
                vec4i r3{};
                std::memcpy(&r3, &vu0::VF00, 16);      // 40105890 qmfc2 t3,vf0
                const vec4i e0 = vu0::pextlw(r1, r0);  // 40105894
                const vec4i e1 = vu0::pextuw(r1, r0);  // 40105898
                const vec4i e2 = vu0::pextlw(r3, r2);  // 4010589c
                const vec4i e3 = vu0::pextuw(r3, r2);  // 401058a0
                const vec4i c0 = vu0::pcpyld(e2, e0);  // 401058a4
                const vec4i c1 = vu0::pcpyud(e0, e2);  // 401058a8
                const vec4i c2 = vu0::pcpyld(e3, e1);  // 401058ac
                (void)vu0::pcpyud(e1, e3);             // 401058b0 (unused, as above)
                vec4f vf24{}, vf25c{}, vf26{};
                std::memcpy(&vf24, &c0, 16);                        // 401058b4
                std::memcpy(&vf25c, &c1, 16);                       // 401058b8
                std::memcpy(&vf26, &c2, 16);                        // 401058bc
                vec4f acc = vu0::vmulabc_x(vf24, vf28);             // 401058c0
                acc = vu0::vmaddabc_y(acc, vf25c, vf28);            // 401058c4
                acc = vu0::vmaddabc_z(acc, vf26, vf28);             // 401058c8
                vec4f vf29 = vu0::vmaddbc_w(acc, vu0::VF00, vf28);  // 401058cc
                vf29.w = 0.0f;                                      // 401058d0 vsub.w
                vf29.w = vf29.w + vu0::VF00.w;                      // 401058d4 vadd.w -> 1.0f
                vu0::store(lerpMat + 0, vf24);                      // 401058d8
                vu0::store(lerpMat + 4, vf25c);                     // 401058dc
                vu0::store(lerpMat + 8, vf26);                      // 401058e0
                vu0::store(lerpMat + 12, vf29);                     // 401058e4
            }

            // ---- 401058e8..40105958 : blurMat[s4].row_i = lerpMat.row_i transformed by mat0x158
            {
                const vec4f a0 = vu0::load(mat0x158 + 0);   // 401058ec
                const vec4f a1 = vu0::load(mat0x158 + 4);   // 401058f0
                const vec4f a2 = vu0::load(mat0x158 + 8);   // 401058f4
                const vec4f a3 = vu0::load(mat0x158 + 12);  // 401058f8
                for (int r = 0; r < 4; ++r) {               // 401058fc..40105948, unrolled
                    const vec4f v = vu0::load(lerpMat + r * 4);
                    vec4f acc = vu0::vmulabc_x(a0, v);
                    acc = vu0::vmaddabc_y(acc, a1, v);
                    acc = vu0::vmaddabc_z(acc, a2, v);
                    vu0::store(blurMat[trailStep] + r * 4, vu0::vmaddbc_w(acc, a3, v));
                }  // 4010594c..40105958 sqc2 -> 0(s2)
            }
        }

        // ================= 4010596c..40105a18 : snap the target's position onto the lattice ===
        // 4010596c/40105970 a0 = camTarget
        const ::manager::LayoutClass* const targetLc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(camTarget)));
        const std::int32_t gridWidth = *::gamecore::getGpsGridWidth();  // 4010597c 0x40208F4C
        const float* const posPtr = ::kernel::ps2mem::ps2ptr<const float>(targetLc->posPtr.addr);
        std::memcpy(basePos, posPtr, 16);  // 40105998 lq / 401059a8 sq

        const float f22_one = f24_one;                                  // 401059bc mov.s f22,f24
        const float invGrid = f24_one / static_cast<float>(gridWidth);  // 4010598c..401059b8
        // 401059c0..40105a20. cvt.w.s truncates toward zero; `mult`/`mult1` are the R5900
        // three-operand forms, i.e. the low 32 bits of the product.
        const std::int32_t iz = static_cast<std::int32_t>(basePos[2] * invGrid);  // 401059c8/d0/d8/dc
        const std::int32_t ix = static_cast<std::int32_t>(basePos[0] * invGrid);  // 401059c0/cc/e0/e4
        const std::int32_t iy = static_cast<std::int32_t>(basePos[1] * invGrid);  // 401059c4/d4/e8/ec
        basePos[2] = static_cast<float>(iz * gridWidth);                          // 401059f0/fc..40105a14
        basePos[0] = static_cast<float>(ix * gridWidth);                          // 401059f4/40105a04..40105a18
        basePos[1] = static_cast<float>(iy * gridWidth);                          // 401059f8/40105a0c..40105a20

        // ================= 40105a1c..40105a5c : render state for the marker grid ==============
        ::glEnable(kGlCapBlend);           // 401059ac / 40105a1c
        ::glDisable(kGlCapPolygonSmooth);  // 40105a28 / 40105a24
        ::glZOffset(f24_one);              // 40105a30 / 40105a2c
        // 40105a34/40105a3c: reloc name 'UnitMatrix' (sym.addr 0x32fc0 is +0x10 stale)
        ::glLoadMatrixf(::UnitMatrix);  // 40105a38
        ::kernel::iosDlPushLayer(23);   // 40105a44 / 40105a40
        ::manager::glBegin(8);          // 40105a4c / 40105a48
        ::manager::glBlendFunc(6, 1);   // 40105a50/40105a58 / 40105a54
        ::glEnd();                      // 40105a5c

        // ================= 40105a68..40105ba8 : pass 1 — the 6x6x6 marker lattice ============
        for (std::int32_t gridX = -3; gridX < 3; ++gridX) {          // 40105974 / 40105b9c..40105ba4
            const float fx = static_cast<float>(gridX);              // 40105a68/40105a6c
            for (std::int32_t gridY = -3; gridY < 3; ++gridY) {      // 40105a70 / 40105b8c..40105b94
                const float fy = static_cast<float>(gridY);          // 40105a78/40105a7c
                for (std::int32_t gridZ = -3; gridZ < 3; ++gridZ) {  // 40105a80 / 40105b6c..40105b84
                    const float fz = static_cast<float>(gridZ);      // 40105a88/40105a8c
                    // 40105a90/40105a94: the SAME cell as gridWidth, re-read and cvt.s.w'd here
                    const float fgw = static_cast<float>(*::gamecore::getGpsGridWidth());
                    gridOfs[0] = fx;    // 40105a98
                    gridOfs[1] = fy;    // 40105a9c
                    gridOfs[3] = 0.0f;  // 40105aa0 sw zero,476(sp)
                    gridOfs[2] = fz;    // 40105aa4
                    {
                        vec4f o = vu0::load(gridOfs);  // 40105aac
                        vec4f g{};
                        g.x = fgw;  // 40105aa8/40105ab0 mfc1+qmtc2
                        o.x *= g.x;
                        o.y *= g.x;
                        o.z *= g.x;                          // 40105ab4 vmulbc.xyz.x
                        vu0::store(gridOfs, o);              // 40105ab8
                        vec4f p = vu0::load(basePos);        // 40105abc
                        const vec4f q = vu0::load(gridOfs);  // 40105ac0
                        p.x += q.x;
                        p.y += q.y;
                        p.z += q.z;             // 40105ac4 vadd.xyz (w kept)
                        vu0::store(gridPt, p);  // 40105ac8
                    }
                    {
                        const vec4f v = vu0::load(gridPt);                  // 40105ad0
                        const vec4f m0 = vu0::load(camMat + 0);             // 40105ad4
                        const vec4f m1 = vu0::load(camMat + 4);             // 40105ad8
                        const vec4f m2 = vu0::load(camMat + 8);             // 40105adc
                        const vec4f m3 = vu0::load(camMat + 12);            // 40105ae0
                        vec4f acc = vu0::vmulabc_x(m0, v);                  // 40105ae4
                        acc = vu0::vmaddabc_y(acc, m1, v);                  // 40105ae8
                        acc = vu0::vmaddabc_z(acc, m2, v);                  // 40105aec
                        vu0::store(gridPtCam, vu0::vmaddbc_w(acc, m3, v));  // 40105af0/40105af4
                    }
                    ::manager::glBegin(2);                            // 40105af8 / 40105afc
                    ::glColor4f(f22_one, f22_one, f22_one, f22_one);  // 40105b04..40105b14
                    ::glVertex3fv(gridPt);                            // 40105b18 (a0 = s4 = sp+480)
                    for (std::int32_t blurPassesLeft = 1; blurPassesLeft >= 0;
                         --blurPassesLeft) {                                 // 40105b00 / 40105b5c..40105b64
                        const int mi = 1 - blurPassesLeft;                   // s0 walks sp+64 then sp+128
                        const vec4f v = vu0::load(gridPt);                   // 40105b28/40105b2c
                        const vec4f m0 = vu0::load(blurMat[mi] + 0);         // 40105b30
                        const vec4f m1 = vu0::load(blurMat[mi] + 4);         // 40105b34
                        const vec4f m2 = vu0::load(blurMat[mi] + 8);         // 40105b38
                        const vec4f m3 = vu0::load(blurMat[mi] + 12);        // 40105b3c
                        vec4f acc = vu0::vmulabc_x(m0, v);                   // 40105b40
                        acc = vu0::vmaddabc_y(acc, m1, v);                   // 40105b44
                        acc = vu0::vmaddabc_z(acc, m2, v);                   // 40105b48
                        vu0::store(gridPtBlur, vu0::vmaddbc_w(acc, m3, v));  // 40105b4c/40105b50
                        ::glVertex3fv(gridPtBlur);                           // 40105b54/40105b58
                    }
                    ::glVertex3fv(gridPtCam);  // 40105b68/40105b70
                    ::glEnd();                 // 40105b78
                }
            }
        }

        // ================= 40105bac..40105d40 : pass 2 — same lattice, blend 5, +0.01f on Y ===
        const float f23_bias = 0.01f;                                // 40105bac/b0/b4 0x3C23D70A
        ::manager::glBegin(8);                                       // 40105bbc / 40105bb8
        const float f20_one = 1.0f;                                  // 40105bc4/c8 0x3F800000
        ::manager::glBlendFunc(5, 1);                                // 40105bc0/d0 / 40105bcc
        ::glEnd();                                                   // 40105bd4
        for (std::int32_t gridX = -3; gridX < 3; ++gridX) {          // 40105bd8 / 40105d34..40105d3c
            const float fx = static_cast<float>(gridX);              // 40105bf8/40105bfc
            for (std::int32_t gridY = -3; gridY < 3; ++gridY) {      // 40105c00 / 40105d24..40105d2c
                const float fy = static_cast<float>(gridY);          // 40105c08/40105c0c
                for (std::int32_t gridZ = -3; gridZ < 3; ++gridZ) {  // 40105c10 / 40105d04..40105d1c
                    const float fz = static_cast<float>(gridZ);      // 40105c18/40105c1c
                    const float fgw = static_cast<float>(*::gamecore::getGpsGridWidth());  // 40105c20/24
                    gridOfs2[0] = fx;                                                      // 40105c28
                    gridOfs2[1] = fy;                                                      // 40105c2c
                    gridOfs2[3] = 0.0f;                                                    // 40105c30 sw zero,540(sp)
                    gridOfs2[2] = fz;                                                      // 40105c34
                    {
                        vec4f o = vu0::load(gridOfs2);  // 40105c3c
                        vec4f g{};
                        g.x = fgw;  // 40105c38/40105c40
                        o.x *= g.x;
                        o.y *= g.x;
                        o.z *= g.x;                            // 40105c44 vmulbc.xyz.x
                        vu0::store(gridOfs2, o);               // 40105c48
                        gridOfs2[1] = gridOfs2[1] + f23_bias;  // 40105c4c/50/54  (AFTER the scale)
                        vec4f p = vu0::load(basePos);          // 40105c58
                        const vec4f q = vu0::load(gridOfs2);   // 40105c5c
                        p.x += q.x;
                        p.y += q.y;
                        p.z += q.z;              // 40105c60 vadd.xyz (w kept)
                        vu0::store(gridPt2, p);  // 40105c64
                    }
                    {
                        const vec4f v = vu0::load(gridPt2);                  // 40105c6c
                        const vec4f m0 = vu0::load(camMat + 0);              // 40105c70
                        const vec4f m1 = vu0::load(camMat + 4);              // 40105c74
                        const vec4f m2 = vu0::load(camMat + 8);              // 40105c78
                        const vec4f m3 = vu0::load(camMat + 12);             // 40105c7c
                        vec4f acc = vu0::vmulabc_x(m0, v);                   // 40105c80
                        acc = vu0::vmaddabc_y(acc, m1, v);                   // 40105c84
                        acc = vu0::vmaddabc_z(acc, m2, v);                   // 40105c88
                        vu0::store(gridPtCam2, vu0::vmaddbc_w(acc, m3, v));  // 40105c8c/40105c90
                    }
                    ::manager::glBegin(2);                            // 40105c94 / 40105c98
                    ::glColor4f(f20_one, f20_one, f20_one, f20_one);  // 40105ca0..40105cb0
                    ::glVertex3fv(gridPt2);                           // 40105cb4/40105cb8
                    for (std::int32_t blurPassesLeft = 1; blurPassesLeft >= 0;
                         --blurPassesLeft) {                                  // 40105c9c / 40105cf4..40105cfc
                        const int mi = 1 - blurPassesLeft;                    // s0 walks sp+64 then sp+128
                        const vec4f v = vu0::load(gridPt2);                   // 40105cc0/40105cc4
                        const vec4f m0 = vu0::load(blurMat[mi] + 0);          // 40105cc8
                        const vec4f m1 = vu0::load(blurMat[mi] + 4);          // 40105ccc
                        const vec4f m2 = vu0::load(blurMat[mi] + 8);          // 40105cd0
                        const vec4f m3 = vu0::load(blurMat[mi] + 12);         // 40105cd4
                        vec4f acc = vu0::vmulabc_x(m0, v);                    // 40105cd8
                        acc = vu0::vmaddabc_y(acc, m1, v);                    // 40105cdc
                        acc = vu0::vmaddabc_z(acc, m2, v);                    // 40105ce0
                        vu0::store(gridPtBlur2, vu0::vmaddbc_w(acc, m3, v));  // 40105ce4/40105ce8
                        ::glVertex3fv(gridPtBlur2);                           // 40105cec/40105cf0
                    }
                    ::glVertex3fv(gridPtCam2);  // 40105d00/40105d08
                    ::glEnd();                  // 40105d10
                }
            }
        }

        ::kernel::iosDlPopLayer();  // 40105d44
        ::gamecore::scrRun();       // 40105d4c
    }  // 40105d54 back to 40105470
}

}  // namespace gamecore
