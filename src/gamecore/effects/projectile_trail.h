#pragma once
#include "../math/geom_vu0_decls.h"
#include "../../manager/input/pad_manager_data.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../player/weapon/arrow_node_struct.h"

namespace manager {
struct CameraContext;
inline CameraContext* iosgluGetCameraContext();
inline void modelResetSurface(int32_t index);
}

namespace gamecore {

// Exact port of stageCameraLookatForGS (PREVIEW GAMECORE 0x401E9530)
// Name invented: not in the binary
// UPGRADED: mods -- stageCameraLookatForGS is hookable
inline void stageCameraLookatForGS() {
    AOM_MOD_HOOK(stageCameraLookatForGS);
    using namespace vu0;

    // padManagerData + 8; the vec4 below is the gaze-tool position
    // .bss+0x21460 = 0x40230E60 (initGazeTool and getGazeToolPos form the same cell).
    if (!(::manager::padManagerData()->state.pressed & ::kernel::kIosPadCircle))
        return;
    uint8_t* const lookat = reinterpret_cast<uint8_t*>(::gazeToolPos());

    const ::manager::CameraContext* ptr = ::manager::iosgluGetCameraContext();  // 0x401e9548

    // 0x401e9564 mfc1 a1,f0 / 0x401e956c qmtc2 a1,vf6: only vf6.x is loaded with
    // 15.0f (the upper 96 bits of the 128-bit a1 are zero), and vmulbc.xyz.x
    // reads vf6.x alone.
    vec4f vf5 = load(ptr->direction);
    vec4f vf6 = {15.0f, 0.0f, 0.0f, 0.0f};
    // 0x401e9570 is vmulbc.XYZ.x -- dest mask xyz, so .w must NOT be scaled.
    // (vmulbc_x is the .xyzw helper and would also multiply w: the whole-vector-
    // broadcast-where-single-lane-dest misport class.)
    vf5 = vmulbc_xyz_x(vf5, vf6);  // 0x401e9570 vmulbc.xyz.x
    store(lookat, vf5);            // 0x401e9574 sqc2 -> .bss+0x21460

    vec4f vf5b = load(ptr->position);
    vec4f vf6b = load(lookat);
    vf5b = vadd_xyz(vf5b, vf6b);  // 0x401e9584 vadd.xyz
    store(lookat, vf5b);          // 0x401e9588 sqc2

    *reinterpret_cast<float*>(lookat + 12) = 1.0f;  // 0x401e9594 swc1 f0,12(v1)
}

inline int32_t iosDlPopLayer();
inline void iosDlPushLayer(int);
// Exact port of renderProjectileTrail (RETAIL GAMECORE 0x40133A08), unnamed FUN_40133a08
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012F300 -- the layout object's +0xD4 pre-draw hook (ctx, obj, node), drawn once per +0xAA request; a harpoon's ends sit 0.65 back along its Z axis
// UPGRADED: mods -- renderProjectileTrail is hookable
inline int32_t renderProjectileTrail(int32_t ctx, int32_t obj, uint32_t nodeW) {
    AOM_MOD_HOOK(renderProjectileTrail, ctx, obj, nodeW);
    using namespace vu0;

    // int32_t, not void: KERNEL 0x400128D0 returns the popped stack word (400129a8 `lw v0,0(v1)`).

    ArrowNode* const node = ::kernel::ps2mem::ps2ptr<ArrowNode>(nodeW);
    ::manager::LayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        reinterpret_cast<uintptr_t>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(node->layoutObj))));
    if (node->trailDisp == 0)
        return 0;

    ::kernel::iosDlPushLayer(18);
    ::manager::modelResetSurface(18);

    uint8_t* const posP = ::kernel::ps2mem::ps2ptr<uint8_t>(lc->posPtr.addr);
    uint8_t* const pastP = ::kernel::ps2mem::ps2ptr<uint8_t>(lc->prevPosPtr.addr);
    vec4f head, tail;  // sp+64, sp+80
    if (node->kind == ::gamecore::kArrowKindHarpoon) {
        const vec4f back = vmulbc_xyz_x(quat_axis_z(load(::kernel::ps2mem::ps2ptr<uint8_t>(lc->quatPtr.addr))),
                                        qmtc2(-0x1.4cccccp-1f));
        head = vadd_xyz(load(posP), back);
        tail = vadd_xyz(load(pastP), back);
    } else {
        head = load(posP);
        tail = load(pastP);
    }

    uint8_t* const matCtx = reinterpret_cast<uint8_t*>(::manager::iosgluGetCameraContext()->viewMatrix);

    // sp+144: inverse of the camera matrix -- 3x3 transposed, translation -row3 through it, w = 1.
    vec4f inv3;
    {
        const vec4f m0 = load(matCtx), m1 = load(matCtx + 16), m2 = load(matCtx + 32);
        vec4f negT = vmulbc_xyz_x(load(matCtx + 48), vsubbc_w(VF00, VF00));
        negT.w = vsub(negT, negT).w;
        const vec4f i0 = {m0.x, m1.x, m2.x, VF00.x};
        const vec4f i1 = {m0.y, m1.y, m2.y, VF00.y};
        const vec4f i2 = {m0.z, m1.z, m2.z, VF00.z};
        inv3 = mat4_mul_vec4(i0, i1, i2, VF00, negT);
        inv3.w = vsub(inv3, inv3).w;
        inv3.w = vadd(inv3, VF00).w;
    }

    alignas(16) float toEye[4];  // sp+208
    store(toEye, normalize3(vmove_xyz(inv3, vsub(inv3, head))));

    alignas(16) float dir[4];  // sp+112
    {
        const vec4f d = vsub(head, tail);
        store(dir, vmulbc_x(d, qmtc2(ps2_div(1.0f, vsqrt(dot3(d, d))))));
    }

    alignas(16) float quat[4];  // sp+128
    ::kernel::GetQuaternionByAxisDirZY(quat, dir, toEye);

    alignas(16) float worldMat[16];  // sp+0
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quat), r0, r1, r2);
        store(&worldMat[0], r0);
        store(&worldMat[4], r1);
        store(&worldMat[8], r2);
        store(&worldMat[12], vmove_w(tail, VF00));
    }

    ::glLoadMatrixf(worldMat);
    glEnable(3);
    glEnable(7);
    glEnable(8);
    glDisable(0);
    ::manager::glBegin(8);
    ::manager::glBlendFunc(5, 6);
    ::glEnd();
    ::manager::glBegin(5);

    // sp+224: inverse of sp+0; sp+288 maps the head through it.
    alignas(16) float outPos[4];
    {
        const vec4f m0 = load(&worldMat[0]), m1 = load(&worldMat[4]), m2 = load(&worldMat[8]);
        vec4f negT = vmulbc_xyz_x(load(&worldMat[12]), vsubbc_w(VF00, VF00));
        negT.w = vsub(negT, negT).w;
        const vec4f i0 = {m0.x, m1.x, m2.x, VF00.x};
        const vec4f i1 = {m0.y, m1.y, m2.y, VF00.y};
        const vec4f i2 = {m0.z, m1.z, m2.z, VF00.z};
        vec4f i3 = mat4_mul_vec4(i0, i1, i2, VF00, negT);
        i3.w = vsub(i3, i3).w;
        i3.w = vadd(i3, VF00).w;
        store(outPos, mat4_mul_vec4(i0, i1, i2, i3, head));
    }

    const float grey = 0x1.666666p-1f;   // 0.7
    const float left = -0x1.47ae14p-7f;  // -0.01
    const float right = 0x1.47ae14p-7f;
    ::glColor4f(grey, grey, grey, 0.0f);
    ::glVertex3f(left, 0.0f, 0.0f);
    ::glVertex3f(right, 0.0f, 0.0f);
    ::glColor4f(grey, grey, grey, 1.0f);
    ::glVertex3f(left, 0.0f, outPos[2]);
    ::glVertex3f(right, 0.0f, outPos[2]);
    ::glEnd();
    const int32_t popped = ::kernel::iosDlPopLayer();
    node->trailDisp = 0;
    return popped;
}

// Exact port of stageCameraLookatTrail (PREVIEW GAMECORE 0x40161C50)
// Name invented: not in the binary
// UPGRADED: mods -- stageCameraLookatTrail is hookable
inline void stageCameraLookatTrail(std::int32_t objId) {
    AOM_MOD_HOOK(stageCameraLookatTrail, objId);
    using namespace vu0;

    ::manager::LayoutClass* targetLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
    std::uint8_t* camMat = reinterpret_cast<std::uint8_t*>(::manager::iosgluGetCameraContext()->viewMatrix);

    // ---- 0x40161c80-cf4: invCamMat = inverse(camMat) ----
    alignas(16) float invCamMat[16];
    {
        vec4f camRow3 = load(camMat + 48);                   // 40161c84 lqc2 vf24,48(v0)
        vec4f negOne = {VF00.x - VF00.w, 0.0f, 0.0f, 0.0f};  // 40161c88 vsubbc.x.w vf25,vf0,vf0 -> vf25.x=-1
        vec4f negTrans = vmulbc_xyz_x(camRow3, negOne);      // 40161c8c vmulbc.xyz.x vf28,vf24,vf25
        negTrans.w = 0.0f;                                   // 40161c90 vsub.w vf28,vf28,vf28

        // 40161c94-cc4: lq/qmfc2 + pextlw/pextuw/pcpyld/pcpyud transpose idiom.
        //   invRow(i) = { camRow0[i], camRow1[i], camRow2[i], 0 }.
        vec4f camRow0 = load(camMat + 0);
        vec4f camRow1 = load(camMat + 16);
        vec4f camRow2 = load(camMat + 32);
        vec4f invRow0 = {camRow0.x, camRow1.x, camRow2.x, 0.0f};  // qmtc2 t0,vf24
        vec4f invRow1 = {camRow0.y, camRow1.y, camRow2.y, 0.0f};  // qmtc2 t1,vf25
        vec4f invRow2 = {camRow0.z, camRow1.z, camRow2.z, 0.0f};  // qmtc2 t2,vf26

        // 40161cd0-e4: vf29 = invRow0*negTrans.x + invRow1*negTrans.y + invRow2*negTrans.z
        //   + vf0*negTrans.w; then vf29.w = 0, then vf29.w += vf0.w -> 1.
        vec4f invRow3 = mat4_mul_vec4(invRow0, invRow1, invRow2, VF00, negTrans);
        invRow3.w = 1.0f;

        store(invCamMat + 0, invRow0);
        store(invCamMat + 4, invRow1);
        store(invCamMat + 8, invRow2);
        store(invCamMat + 12, invRow3);
    }

    std::uint8_t* targetPosPtr =
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(targetLayout->posPtr.addr));
    vec4f invCamTrans = load(invCamMat + 12);
    vec4f targetPos = load(targetPosPtr);
    // 40161d0c vsub.xyz vf5,vf5,vf6: vfd==vfs==vf5(invCamTrans), so the preserved
    // w is invCamTrans's own w (=1.0) -- written out by hand (not vu0::vsub_xyz,
    // which is a `static` per-file symbol elsewhere and not reliably visible here).
    vec4f yDirV = {invCamTrans.x - targetPos.x, invCamTrans.y - targetPos.y, invCamTrans.z - targetPos.z,
                   invCamTrans.w};
    float yLenSq = dot3(yDirV, yDirV);  // 40161d18-24 vmul.xyz + w-lane accumulate
    float Qy = vrsqrt(VF00.w, yLenSq);  // 40161d28 vrsqrt Q,vf0w,vf7w
    yDirV.x *= Qy;                      // 40161d30 vmulq.xyz vf5,vf5,Q (w untouched)
    yDirV.y *= Qy;
    yDirV.z *= Qy;

    targetPosPtr =
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(targetLayout->posPtr.addr));  // reloaded (40161d3c)
    std::uint8_t* posBPtr =
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(targetLayout->prevPosPtr.addr));  // 40161d40
    vec4f targetPos2 = load(targetPosPtr);
    vec4f posB = load(posBPtr);
    vec4f zDirV = vsub(targetPos2, posB);           // 40161d4c vsub.xyzw vf7,vf5,vf6
    float zLenSq = dot3(zDirV, zDirV);              // 40161d58-64
    float zLength = vsqrt(zLenSq);                  // 40161d68 vsqrt Q,vf7w
    float invZLen = ::vu0::ps2_div(1.0f, zLength);  // 40161d70-88 cfc2/mtc1/div.s
    zDirV = vmulq(zDirV, invZLen);                  // 40161d98 vmulbc.xyzw.x vf5,vf5,vf6 (full vector)

    // ---- 0x40161da0-a8: GetQuaternionByAxisDirZY(quatOut, zDir, yDir) ----
    alignas(16) float quatOut[4];
    alignas(16) float zDirBuf[4];
    alignas(16) float yDirBuf[4];
    store(zDirBuf, zDirV);
    store(yDirBuf, yDirV);
    ::kernel::GetQuaternionByAxisDirZY(quatOut, zDirBuf, yDirBuf);

    // ---- 0x40161dac-e28: outMat = { rotation-from-quatOut rows 0-2, posB row 3 } ----
    posBPtr = reinterpret_cast<std::uint8_t*>(
        static_cast<std::uintptr_t>(targetLayout->prevPosPtr.addr));  // reloaded (40161dac)

    alignas(16) float outMat[16];
    {
        vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};  // 40161db4 vaddbc.xyz.w
        vec4f vf11 = load(quatOut);                                              // 40161db8 lqc2 vf11,0(s0)
        vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};  // 40161dbc vmr32.w (xyz overwritten below, inert seed)
        vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};  // 40161dc0
        vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};  // 40161dc4

        // 40161dc8/cc: vf11.xyz = ACC.xyz + vf0.xyz*vf0.xyz = ACC.xyz (vf11.w unchanged)
        vec4f ACC = vopmula(vf11, vf12);
        vf11.x = ACC.x + VF00.x * VF00.x;
        vf11.y = ACC.y + VF00.y * VF00.y;
        vf11.z = ACC.z + VF00.z * VF00.z;

        vec4f vf10;
        vf10.x = ACC.x + vf11.x * vf12.x;
        vf10.y = ACC.y + vf11.y * vf12.y;
        vf10.z = ACC.z + vf11.z * vf12.z;
        vf10.w = 0.0f;

        vec4f vf13 = vmul(vf11, vf10);  // 40161dd4

        ACC = vopmula(vf11, vf10);         // 40161dd8
        vf15.x = ACC.x + vf10.x * vf11.w;  // 40161ddc vmaddbc.xyz.w
        vf15.y = ACC.y + vf10.y * vf11.w;
        vf15.z = ACC.z + vf10.z * vf11.w;
        vf16.x = ACC.x - vf10.x * vf11.w;  // 40161de0 vmsubbc.xyz.w
        vf16.y = ACC.y - vf10.y * vf11.w;
        vf16.z = ACC.z - vf10.z * vf11.w;

        ACC = vopmula(vf13, vf12);  // 40161de4
        vec4f vf17 = {0.0f, 0.0f, 0.0f, 0.0f};
        vf17.x = ACC.x + vf13.x * vf12.x;  // 40161de8
        vf17.y = ACC.y + vf13.y * vf12.y;
        vf17.z = ACC.z + vf13.z * vf12.z;

        ACC = vopmula(vf15, vf12);         // 40161dec
        vf15.x = ACC.x + VF00.x * VF00.x;  // 40161df0
        vf15.y = ACC.y + VF00.y * VF00.y;
        vf15.z = ACC.z + VF00.z * VF00.z;

        vf14.x = vf12.x - vf17.x;  // 40161df4 vsub.xyz
        vf14.y = vf12.y - vf17.y;
        vf14.z = vf12.z - vf17.z;

        vec4f vf17_copy = vf17;
        vf17_copy.y = vf14.y;  // 40161df8 vmove.yz vf17,vf14
        vf17_copy.z = vf14.z;

        vf14.y = vf16.y;       // 40161dfc vmove.y vf14,vf16
        vf16.y = vf15.y;       // 40161e00 vmove.y vf16,vf15
        vf15.y = vf17_copy.y;  // 40161e04 vmove.y vf15,vf17

        vf14.z = vf15.z;       // 40161e08 vmove.z vf14,vf15
        vf15.z = vf16.z;       // 40161e0c vmove.z vf15,vf16
        vf16.z = vf17_copy.z;  // 40161e10 vmove.z vf16,vf17

        store(outMat + 0, vf14);  // 40161e14
        store(outMat + 4, vf15);  // 40161e18
        store(outMat + 8, vf16);  // 40161e1c

        vec4f posBVec = load(posBPtr);  // 40161e20 lqc2 vf4,0(v1)
        posBVec.w = VF00.w;             // 40161e24 vmove.w vf4,vf0
        store(outMat + 12, posBVec);    // 40161e28
    }

    // ---- 0x40161e2c-e58: apply matrix, draw-state setup ----
    //   40161e30 `daddu a0,sp,zero` is the delay slot of the 40161e2c jal, and sp+0
    //   is outMat, so the argument is the matrix just built.
    ::glLoadMatrixf(outMat);
    ::glEnable(3);
    ::manager::glBegin(8);
    ::manager::glBlendFunc(5, 6);
    ::glEnd();
    ::manager::glBegin(5);

    // ---- 0x40161e64-ed4: invOutMat = inverse(outMat) -- same construction as invCamMat ----
    alignas(16) float invOutMat[16];
    {
        // The disasm offsets here are BYTES off sp (= outMat); outMat is a float*,
        // so each divides by 4.  40161e64 lqc2 vf24,48(sp) is the last 16 bytes of
        // the 64-byte matrix, i.e. element 12 -- not element 48.
        vec4f row3 = load(outMat + 12);                      // 40161e64 lqc2 48(sp)
        vec4f negOne = {VF00.x - VF00.w, 0.0f, 0.0f, 0.0f};  // 40161e68
        vec4f negTrans = vmulbc_xyz_x(row3, negOne);         // 40161e6c
        negTrans.w = 0.0f;                                   // 40161e70

        vec4f row0 = load(outMat + 0);  // 40161e74 lq 0(sp)
        vec4f row1 = load(outMat + 4);  // 40161e78 lq 16(sp)
        vec4f row2 = load(outMat + 8);  // 40161e7c lq 32(sp)
        vec4f invRow0 = {row0.x, row1.x, row2.x, 0.0f};
        vec4f invRow1 = {row0.y, row1.y, row2.y, 0.0f};
        vec4f invRow2 = {row0.z, row1.z, row2.z, 0.0f};
        vec4f invRow3 = mat4_mul_vec4(invRow0, invRow1, invRow2, VF00, negTrans);
        invRow3.w = 1.0f;

        store(invOutMat + 0, invRow0);
        store(invOutMat + 4, invRow1);
        store(invOutMat + 8, invRow2);
        store(invOutMat + 12, invRow3);
    }

    // ---- 0x40161ed8-f04: localTargetPos = invOutMat * targetPos ----
    targetPosPtr =
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(targetLayout->posPtr.addr));  // reloaded (40161ed8)
    vec4f targetPos3 = load(targetPosPtr);
    vec4f invRow0v = load(invOutMat + 0);
    vec4f invRow1v = load(invOutMat + 4);
    vec4f invRow2v = load(invOutMat + 8);
    vec4f invRow3v = load(invOutMat + 12);
    vec4f localTargetPos = mat4_mul_vec4(invRow0v, invRow1v, invRow2v, invRow3v, targetPos3);  // 40161ef4-f00

    // ---- 0x40161f08-9c: draw the debug crosshair -- two colored line segments ----
    //   Bit-exact hex-float: 0x3f333333=0.7f, 0xbc23d70a=-0.01f, 0x3c23d70a=0.01f.
    const float c07 = 0x1.666666p-1f;    // 0.7f
    const float cM01 = -0x1.47ae14p-7f;  // -0.01f
    const float cP01 = 0x1.47ae14p-7f;   // 0.01f

    ::glColor4f(c07, c07, c07, 0.0f);            // 40161f3c
    ::glVertex3f(cM01, 0.0f, 0.0f);              // 40161f4c
    ::glVertex3f(cP01, 0.0f, 0.0f);              // 40161f5c
    ::glColor4f(c07, c07, c07, 1.0f);            // 40161f74
    ::glVertex3f(cM01, 0.0f, localTargetPos.z);  // 40161f84
    ::glVertex3f(cP01, 0.0f, localTargetPos.z);  // 40161f94
    ::glEnd();                                   // 40161f9c
}
}  // namespace gamecore
