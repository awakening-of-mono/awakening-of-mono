#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include <bit>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

namespace gamecore {
extern std::uint8_t* const gcGlobalVar;  // GAMECORE sect 5, 0x40209000 (link_globals.cpp)
inline void aom_sheathedSwordStep(std::uint32_t sheath);  // link/bridges/sheathed_sword.h
}

namespace kernel {
int GetLimitationQuaternion(float* out, const float* q,
                            float maxAngle);  // KERNEL 0x400108F0, 0 = copied through / 1 = clamped
inline void SetQuaternionByAxisRotateV(float* q, int16_t angle, const float* axis);  // KERNEL 0x4000F990
}

// Exact port of nico_sheathScript (RETAIL GAMECORE 0x40196268)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40188D40 -- a second ground probe, the pull toward the body and the left-shin
// limit on foot; the retail angle constants; the loop waits while the frame time is 0
// UPGRADED: sheathed_sword -- the equipped sword's resting copy is placed after the sheath
// UPGRADED: mods -- nico_sheathScript is hookable
inline void nico_sheathScript() {
    AOM_MOD_HOOK(nico_sheathScript);
    using namespace vu0;

    alignas(16) float prevAnchorPos[4];
    alignas(16) float anchorVel[4];
    alignas(16) float prevQuat[4];
    alignas(16) float scaledZAxis[4];
    alignas(16) float targetPos[4];
    alignas(16) float invRigidMtx[16];
    alignas(16) float rigidMtx[16];
    alignas(16) float localPrevAnchor[4];
    alignas(16) uint8_t clipRecord[0x50];
    alignas(16) float sp130[4];
    alignas(16) float sp140[4];
    alignas(16) float sheathOffset[4];
    alignas(16) float zDir[4];
    alignas(16) float nodePos[4];
    alignas(16) float nodeQuat[4];
    alignas(16) float sp190[4];
    alignas(16) float dampedVel[4];
    alignas(16) float dirToTarget[4];
    alignas(16) float rayEnd[4];
    alignas(16) float rayStart[4];
    alignas(16) float dirFromTarget[4];
    alignas(16) float riderYAxis[4];
    alignas(16) float xDir[4];
    alignas(16) float scaledYAxis[4];
    alignas(16) float turnQuat[4];
    alignas(16) uint8_t directRecord[0x50];
    alignas(16) float pullOffset[4];
    alignas(16) float eulerXYZ[4];
    alignas(16) float shinPos[4];
    alignas(16) float frameDeltaQuat[4];
    alignas(16) float shinQuat[4];
    alignas(16) float sheathNodePos[4];
    alignas(16) float riderMtx[16];
    alignas(16) float sheathNodeQuat[4];
    alignas(16) float horseRayStart[4];
    alignas(16) float alignedSheathQuat[4];
    alignas(16) float anchorPos[4];
    alignas(16) float riderXAxis[4];
    alignas(16) float zAxisOffset[4];
    alignas(16) float invRiderMtx[16];
    alignas(16) float localTarget[4];
    uint32_t charClassAddr;
    bool hitFlag;

    // Saved registers (f20..f24, s0..s8 in the prologue map to locals here)
    float f20 = 0.0f, f21 = 0.0f, f22 = 0.0f, f23 = 0.0f, f24 = 0.0f;
    int32_t s4 = 0;  // "had weapon last frame" sticky flag

    // ---- 0x40188d40-d90: prologue, fetch context + entity ----
    using ::kernel::ps2mem::ps2ptr;

    // The rigid-transform helpers the binary inlines at 0x40196420 / 0x401964a0 / 0x40196530 and again at
    // 0x40196a24 / 0x40196aa4 / 0x40196b34 (same instruction sequences as the blocks below).
    const auto rigidFromQuatPos = [](const void* quatSrc, const void* posSrc, float* out) {
        vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};
        vec4f vf11 = load(quatSrc);
        vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f acc = vopmula(vf11, vf12);
        vf11 = vmove_xyz(vf11, vmadd(acc, VF00, VF00));
        vec4f vf10 = vmove_xyz({}, vmadd(acc, vf11, vf12));
        vec4f vf13 = vmove_xyz({}, vmul(vf11, vf10));
        acc = vopmula(vf11, vf10);
        vf15 = vmove_xyz(vf15, vmaddbc_w(acc, vf10, vf11));
        vf16 = vmove_xyz(vf16, vmsubbc_w(acc, vf10, vf11));
        acc = vopmula(vf13, vf12);
        vec4f vf17 = vmove_xyz({}, vmadd(acc, vf13, vf12));
        acc = vopmula(vf15, vf12);
        vf15 = vmove_xyz(vf15, vmadd(acc, VF00, VF00));
        vf14 = vmove_xyz(vf14, vsub(vf12, vf17));
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);
        store(out, vf14);
        store(out + 4, vf15);
        store(out + 8, vf16);
        vec4f vf4 = load(posSrc);
        vf4 = vmove_w(vf4, VF00);
        store(out + 12, vf4);
    };
    const auto invertRigid = [](const float* M00, float* out) {
        vec4f vf24 = {M00[0], M00[4], M00[8], 0.0f};
        vec4f vf25 = {M00[1], M00[5], M00[9], 0.0f};
        vec4f vf26 = {M00[2], M00[6], M00[10], 0.0f};
        vec4f row3 = load(M00 + 12);
        vec4f vf28 = {-row3.x, -row3.y, -row3.z, 0.0f};
        vec4f acc = vmulabc_x(vf24, vf28);
        acc = vmaddabc_y(acc, vf25, vf28);
        acc = vmaddabc_z(acc, vf26, vf28);
        vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
        vf29 = vmove_w(vf29, vsub(vf29, vf29));
        vf29 = vmove_w(vf29, vadd(vf29, VF00));
        store(out, vf24);
        store(out + 4, vf25);
        store(out + 8, vf26);
        store(out + 12, vf29);
    };
    const auto xform = [](const float* m, const float* v, float* out) {
        vec4f vf8 = load(v);
        vec4f acc = vmulabc_x(load(m), vf8);
        acc = vmaddabc_y(acc, load(m + 4), vf8);
        acc = vmaddabc_z(acc, load(m + 8), vf8);
        store(out, vmaddbc_w(acc, load(m + 12), vf8));
    };

    const uint32_t thr = static_cast<uint32_t>(::kernel::isysGetThisSubThread());

    ::manager::LayoutClass* const lcObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thr)));
    uint8_t* const lc = reinterpret_cast<uint8_t*>(lcObj);
    f21 = 0.0f;  // mtc1 zero,f21

    // ---- 0x40188da0-de4: build forward axis vector from player quat ----
    // v0 = sp+0x30, a1 = sp+0x00
    uint8_t* quatPtr_init = ps2ptr<uint8_t>(lcObj->quatPtr.addr);
    uint8_t* posPtr_init = ps2ptr<uint8_t>(lcObj->posPtr.addr);

    {
        vec4f vf4 = load(quatPtr_init);
        vec4f vf5 = vmul(vf4, vf4);
        vec4f vf6 = vmr32(vf4);
        vec4f vf7 = vmul(vf6, vf4);
        vf6 = vmr32(vf6);
        vec4f vf8 = vmul(vf6, vf4);

        // Build Z column of rotation matrix from quaternion
        vf6 = vmove_z(vf6, vsubbc_x(VF00, vf5));   // vsubbc.z.x vf6,vf0,vf5
        vf6 = vmove_z(vf6, vsubbc_y(vf6, vf5));    // vsubbc.z.y vf6,vf6,vf5
        vf6 = vmove_y(vf6, vaddbc_w(vf7, vf7));    // vaddbc.y.w vf6,vf7,vf7
        vf6 = vmove_x(vf6, vsubbc_y(vf8, vf8));    // vsubbc.x.y vf6,vf8,vf8
        vf6 = vmove_w(vf6, vsub(VF00, VF00));      // vsub.w vf6,vf0,vf0
        vf5 = vmove_w(vf5, vadd(VF00, VF00));      // vadd.w vf5,vf0,vf0
        vf6 = vmove_xyz(vf6, vmulbc_w(vf6, vf5));  // vmulbc.xyz.w vf6,vf6,vf5
        vf6 = vmove_z(vf6, vaddbc_w(vf6, VF00));   // vaddbc.z.w vf6,vf6,vf0
        store(scaledZAxis, vf6);
    }

    // ---- 0x40188de8-e04: scale forward axis by 0.6 ----
    {
        const float k0p6 = 0x1.3333320000000p-1;  // 0x3f199999
        vec4f vf5 = load(scaledZAxis);
        vec4f vf6 = qmtc2(k0p6);
        vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
        store(scaledZAxis, vf5);
    }

    // ---- 0x40188e08-e14: sp+0x00 = position - scaled-forward ----
    {
        vec4f vf5 = load(posPtr_init);
        vec4f vf6 = load(scaledZAxis);
        vec4f vf7 = vsub(vf5, vf6);
        store(prevAnchorPos, vf7);
    }

    // ---- 0x40188e18-e28: stash w=1 at sp+0x0c, copy quat to sp+0x20 ----
    prevAnchorPos[3] = 1.0f;
    {
        // lq v0, 0(quatPtr); sq v0, 32(sp) — copy 16 bytes
        std::memcpy(prevQuat, quatPtr_init, 16);
        store(anchorVel, VF00);  // sqc2 vf0,0(sp+0x10)
    }

    // ---- 0x40188e38-e60: load constants, set scratch pointers ----
    f24 = -1.0f;                                       // 0xbf800000
    f22 = std::bit_cast<float>(uint32_t{0x3f199999});  // 0x40188e40 mov.s f22,f1: f1 is still the 0.6 from 0x40188df0
    f23 = std::bit_cast<float>(uint32_t{0x3ffae147});  // ≈ 1.95984530 rad (~112.27°)

    // ---- 0x40188e64 (LOOP TOP) ----
    while (true) {
        // ---- 0x40188e64-ec8: per-frame setup ----
        uint8_t* const tmp_v0 = reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thr))));
        hitFlag = false;  // sw zero,712(sp)  — clear collision flag

        const uint32_t s1_sub = static_cast<uint32_t>(::manager::GetLayoutParentObj(tmp_v0));
        uint32_t* s0_ptr_raw =
            ps2ptr<uint32_t>(reinterpret_cast<uintptr_t>(::manager::GetAnimationClass(ps2ptr<uint8_t>(s1_sub))));
        charClassAddr = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s1_sub)))));

        ::manager::UpdateLayoutClassParentGeometry(lcObj, 0, 0);
        ::manager::UpdateLayoutClassPastSimpleGeometry(lcObj);

        // s0 = *s0 (lw s0,0(s0)); branch if zero -> no-weapon path
        const uint32_t s0_obj = *s0_ptr_raw;
        bool goto_no_weapon = (s0_obj == 0);
        if (!goto_no_weapon) {
            uint32_t flagWord = ps2ptr<::manager::MotionKind>(s0_obj)->motionFlags;
            uint32_t bit3 = (flagWord >> 3) & 1u;
            if (bit3 == 0)
                goto_no_weapon = true;
        }

        if (!goto_no_weapon) {
            // ================================================================
            // 0x40188ecc-0x40189978 : WEAPON-EQUIPPED PATH
            // ================================================================

            // ---- 0x40188ecc-ed4: nico_GetPlayerCharacterRidingHorseObject ----
            s4 = static_cast<int32_t>(::gamecore::nico_GetPlayerCharacterRidingHorseObject(s1_sub));

            uint8_t* quatPtr2 = ps2ptr<uint8_t>(lcObj->quatPtr.addr);
            uint8_t* posPtr2 = ps2ptr<uint8_t>(lcObj->posPtr.addr);

            {
                vec4f vf12 = {0, 0, 0, 0};
                vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w,
                        vf12.w};  // vaddbc.xyz.w vf12,vf0,vf0 -> (1,1,1,*)
                vec4f vf11 = load(quatPtr2);

                vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};  // vmr32.w vf14,vf0  (vf14.w = vf0.x = 0)
                vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
                vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

                vec4f acc = vopmula(
                    vf11, vf12);  // ACC.xyz = (q.y*1, q.z*1, q.x*1) ... actually depends on vf12 — it's (1,1,1,?)
                vf11 = vmove_xyz(vf11, vmadd(acc, VF00, VF00));  // vmadd.xyz vf11,vf0,vf0  (ACC unchanged effectively)
                vec4f vf10 = vmove_xyz({}, vmadd(acc, vf11, vf12));  // vmadd.xyz vf10,vf11,vf12
                vec4f vf13 = vmove_xyz({}, vmul(vf11, vf10));        // vmul.xyz vf13,vf11,vf10

                acc = vopmula(vf11, vf10);                           // vopmula.xyz ACC,vf11,vf10
                vf15 = vmove_xyz(vf15, vmaddbc_w(acc, vf10, vf11));  // vmaddbc.xyz.w vf15,vf10,vf11
                vf16 = vmove_xyz(vf16, vmsubbc_w(acc, vf10, vf11));  // vmsubbc.xyz.w vf16,vf10,vf11

                acc = vopmula(vf13, vf12);                           // vopmula.xyz ACC,vf13,vf12
                vec4f vf17 = vmove_xyz({}, vmadd(acc, vf13, vf12));  // vmadd.xyz vf17,vf13,vf12

                acc = vopmula(vf15, vf12);                       // vopmula.xyz ACC,vf15,vf12
                vf15 = vmove_xyz(vf15, vmadd(acc, VF00, VF00));  // vmadd.xyz vf15,vf0,vf0

                vf14 = vmove_xyz(vf14, vsub(vf12, vf17));
                vf17 = vmove_yz(vf17, vf14);
                vf14 = vmove_y(vf14, vf16);
                vf16 = vmove_y(vf16, vf15);
                vf15 = vmove_y(vf15, vf17);
                vf14 = vmove_z(vf14, vf15);
                vf15 = vmove_z(vf15, vf16);
                vf16 = vmove_z(vf16, vf17);

                store(rigidMtx, vf14);
                store(&rigidMtx[4], vf15);
                store(&rigidMtx[8], vf16);

                vec4f vf4 = load(posPtr2);
                vf4 = vmove_w(vf4, VF00);  // vmove.w vf4,vf0 -> vf4.w = 1
                store(&rigidMtx[12], vf4);
            }

            // ---- 0x40188f60-fd8: inverse of the rigid transform into sp+0x50..0x8f ----
            // The transpose takes rows 0..2 plus t3 = qmfc2 vf0 = (0,0,0,1), so the w lane of
            // vf24..26 is t3.x/y/z = 0, never the position. Row 3 = -R^T * pos, w = 1.
            {
                const float* M00 = rigidMtx;

                vec4f vf24 = {M00[0], M00[4], M00[8], 0.0f};
                vec4f vf25 = {M00[1], M00[5], M00[9], 0.0f};
                vec4f vf26 = {M00[2], M00[6], M00[10], 0.0f};

                // Build vf28 = (-pos.x, -pos.y, -pos.z, 0)
                vec4f row3 = load(&rigidMtx[12]);
                vec4f vf28 = {-row3.x, -row3.y, -row3.z, 0.0f};

                vec4f acc = vmulabc_x(vf24, vf28);
                acc = vmaddabc_y(acc, vf25, vf28);
                acc = vmaddabc_z(acc, vf26, vf28);
                vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
                vf29 = vmove_w(vf29, vsub(vf29, vf29));  // vf29.w = 0
                vf29 = vmove_w(vf29, vadd(vf29, VF00));  // vf29.w = 1

                store(invRigidMtx, vf24);
                store(&invRigidMtx[4], vf25);
                store(&invRigidMtx[8], vf26);
                store(&invRigidMtx[12], vf29);
            }

            // ---- 0x40188fdc-0x40189008: world transform of (sp+0x00) → sp+0xd0 ----
            {
                vec4f vf8 = load(prevAnchorPos);
                vec4f vf14 = load(invRigidMtx);
                vec4f vf15 = load(&invRigidMtx[4]);
                vec4f vf16 = load(&invRigidMtx[8]);
                vec4f vf17 = load(&invRigidMtx[12]);
                vec4f acc = vmulabc_x(vf14, vf8);
                acc = vmaddabc_y(acc, vf15, vf8);
                acc = vmaddabc_z(acc, vf16, vf8);
                vec4f vf10 = vmaddbc_w(acc, vf17, vf8);
                store(localPrevAnchor, vf10);
            }

            // 0x4018900c/10 HI16/LO16 sect 8 +0x3590 = 0x4020E130, a .data vec4 (0,0,-1,1).
            std::memcpy(zDir,
                        ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::gamecore::sheathNegZDir)),
                        8);
            std::memcpy(
                &zDir[2],
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::gamecore::sheathNegZDir + 0x8u)),
                8);

            if (s4 != 0) {
                // ---- 0x40189028-0x401890b8: horse-mounted branch ----
                //   Get sheath bone pose from horse motion, build forward direction, transform into world
                // 0x40189028/30 HI16/LO16 on the DATA import SkelFocusDef_PLAYER_SHEATH3, then lw a3,8(v0)
                const uint32_t a7_arg = ::kernel::xff_import::importedRecordField(
                    "SkelFocusDef_PLAYER_SHEATH3", offsetof(::manager::SkelFocusDef, focusNode));

                ::manager::GetMotionNodeQuaternionPos(nodeQuat, nodePos,
                                                      reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(s1_sub)),
                                                      static_cast<int32_t>(a7_arg), 1);

                // Rebuild Z axis from bone quaternion at sp+0x180
                {
                    vec4f vf4 = load(nodeQuat);
                    vec4f vf5 = vmul(vf4, vf4);
                    vec4f vf6 = vmr32(vf4);
                    vec4f vf7 = vmul(vf6, vf4);
                    vf6 = vmr32(vf6);
                    vec4f vf8 = vmul(vf6, vf4);

                    vf6 = vmove_z(vf6, vsubbc_x(VF00, vf5));
                    vf6 = vmove_z(vf6, vsubbc_y(vf6, vf5));
                    vf6 = vmove_y(vf6, vaddbc_w(vf7, vf7));
                    vf6 = vmove_x(vf6, vsubbc_y(vf8, vf8));
                    vf6 = vmove_w(vf6, vsub(VF00, VF00));
                    vf5 = vmove_w(vf5, vadd(VF00, VF00));
                    vf6 = vmove_xyz(vf6, vmulbc_w(vf6, vf5));
                    vf6 = vmove_z(vf6, vaddbc_w(vf6, VF00));
                    store(zDir, vf6);
                }

                // sp+0x190 = sp+0x160 + position
                {
                    vec4f vf5 = load(zDir);
                    vec4f vf6 = load(ps2ptr<uint8_t>(lcObj->posPtr.addr));
                    vec4f vf7 = vadd(vf5, vf6);
                    store(sp190, vf7);
                }

                // 0x401890b4: a0 = a2 = sp+0x160, a1 = sp+0x50 (the inverse): bone Z into local space
                ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(zDir),
                                            *reinterpret_cast<const ::kernel::Mat4*>(invRigidMtx),
                                            *reinterpret_cast<const ::kernel::Mat4*>(zDir));
            }

            // ---- 0x401890bc-0x401890d4: sp+0x130 = sp+0xd0 * f24 (= -1.0) ----
            {
                vec4f vf5 = load(localPrevAnchor);
                vec4f vf6 = qmtc2(f24);
                vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
                store(sp130, vf5);
            }
            // ---- 0x401890d8-0x401890ec: sp+0x130 *= f23 (~1.96) ----
            {
                vec4f vf5 = load(sp130);
                vec4f vf6 = qmtc2(f23);
                vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
                store(sp130, vf5);
            }
            // ---- 0x401890f0-0x40189104: sp+0x140 = sp+0x160 * f23 ----
            {
                vec4f vf5 = load(zDir);
                vec4f vf6 = qmtc2(f23);
                vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
                store(sp140, vf5);
            }
            // ---- 0x40189108-0x40189118: sp+0x150 (s6) = sp+0x130 + sp+0x140 ----
            {
                vec4f vf5 = load(sp130);
                vec4f vf6 = load(sp140);
                vf5 = vmove_xyz(vf5, vadd(vf5, vf6));
                store(sheathOffset, vf5);
            }
            // ---- 0x4018911c-0x40189128: sp+0x150 = matrix(sp+0x90) * sp+0x150 ----
            ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(sheathOffset),
                                        *reinterpret_cast<const ::kernel::Mat4*>(rigidMtx),
                                        *reinterpret_cast<const ::kernel::Mat4*>(sheathOffset));

            // ---- 0x4018912c-0x40189150: sp+0x1a0 = sp+0x10 * 0.85 (0x3f599999) ----
            {
                const float k0p85 = std::bit_cast<float>(uint32_t{0x3f599999});
                vec4f vf5 = load(anchorVel);
                vec4f vf6 = qmtc2(k0p85);
                vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
                store(dampedVel, vf5);
            }
            // ---- 0x40189154-0x40189164: sp+0x150 += sp+0x1a0 ----
            {
                vec4f vf5 = load(sheathOffset);
                vec4f vf6 = load(dampedVel);
                vf5 = vmove_xyz(vf5, vadd(vf5, vf6));
                store(sheathOffset, vf5);
            }
            // ---- 0x40189168-0x40189184: sp+0x150 *= gcGlobalVar[0x190] ----
            {
                vec4f vf5 = load(sheathOffset);
                vec4f vf6 = qmtc2(gcGlobal()->animeDelta);
                vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
                store(sheathOffset, vf5);
            }
            // ---- 0x40189188-0x40189198: sp+0x40 = sp+0x150 + sp+0x00 ----
            {
                vec4f vf5 = load(sheathOffset);
                vec4f vf6 = load(prevAnchorPos);
                vf5 = vmove_xyz(vf5, vadd(vf5, vf6));
                store(targetPos, vf5);
            }
            // ---- 0x4018919c-0x401891b4: sp+0x1b0 = sp+0x40 - position ----
            {
                uint8_t* posPtr3 = ps2ptr<uint8_t>(lcObj->posPtr.addr);
                vec4f vf5 = load(targetPos);
                vec4f vf6 = load(posPtr3);
                vec4f vf7 = vsub(vf5, vf6);
                store(dirToTarget, vf7);
            }
            // ---- 0x401891b8-0x401891dc: normalize sp+0x1b0 ----
            {
                vec4f vf5 = load(dirToTarget);
                vec4f vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
                vec4f acc = vmulabc_x(VF00, vf7);
                acc = vmaddabc_y(acc, VF00, vf7);
                vf7 = vmove_w(vf7, vmaddbc_z(acc, VF00, vf7));
                float Q = vu0::vrsqrt(VF00.w, vf7.w);
                vf5 = vmove_xyz(vf5, vmulq(vf5, Q));
                store(dirToTarget, vf5);
            }
            // ---- 0x401891e0-0x401891f4: sp+0x1c0 (s7) = sp+0x1b0 * f22 (0.6) ----
            {
                vec4f vf5 = load(dirToTarget);
                vec4f vf6 = qmtc2(f22);
                vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
                store(rayEnd, vf5);
            }
            // ---- 0x401891f8-0x40189208: sp+0x1c0 += position ----
            {
                uint8_t* posPtr4 = ps2ptr<uint8_t>(lcObj->posPtr.addr);
                vec4f vf5 = load(rayEnd);
                vec4f vf6 = load(posPtr4);
                vf5 = vmove_xyz(vf5, vadd(vf5, vf6));
                store(rayEnd, vf5);
            }
            // ---- 0x4018920c-0x40189218: f20 = 1.0; sp+0x1cc = f20 ; branch on s4 ----
            f20 = 1.0f;
            rayEnd[3] = f20;

            if (s4 == 0) {
                // ============ 0x4018921c-0x40189388 : not-on-horse sub-branch =============
                // Re-fetch entity, build Y-direction vector
                ::manager::LayoutClass* const v0_re =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s1_sub)))));
                uint8_t* quatPtr5 = ps2ptr<uint8_t>(v0_re->quatPtr.addr);

                {
                    vec4f vf4 = load(quatPtr5);
                    vec4f vf5 = vmul(vf4, vf4);
                    vec4f vf6 = vmr32(vf4);
                    vec4f vf7 = vmul(vf6, vf4);

                    // This sequence builds the Y column of rotation matrix
                    vf6 = vmove_z(vf6, vaddbc_y(VF00, vf7));   // vaddbc.z.y vf6,vf0,vf7
                    vf6 = vmove_z(vf6, vsubbc_w(vf6, vf7));    // vsubbc.z.w vf6,vf6,vf7
                    vf6 = vmove_y(vf6, vsubbc_x(VF00, vf5));   // vsubbc.y.x vf6,vf0,vf5
                    vf6 = vmove_y(vf6, vsubbc_z(vf6, vf5));    // vsubbc.y.z vf6,vf6,vf5
                    vf6 = vmove_x(vf6, vaddbc_z(vf7, vf7));    // vaddbc.x.z vf6,vf7,vf7
                    vf6 = vmove_w(vf6, vsub(VF00, VF00));      // vsub.w
                    vf5 = vmove_w(vf5, vadd(VF00, VF00));      // vadd.w  vf5.w = 2
                    vf6 = vmove_xyz(vf6, vmulbc_w(vf6, vf5));  // xyz *= 2
                    vf6 = vmove_y(vf6, vaddbc_w(vf6, VF00));   // y += 1
                    store(riderYAxis, vf6);
                }

                {
                    vec4f vf5 = load(riderYAxis);
                    vec4f vf6 = qmtc2(f22);
                    vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
                    store(rayStart, vf5);  // sp+0x1d0 (s5)
                }
                {
                    vec4f vf5 = load(rayStart);
                    vec4f vf6 = load(rayEnd);
                    vec4f vf7 = vadd(vf5, vf6);
                    store(rayStart, vf7);
                }

                // ---- 0x4018928c-0x401892ac: collision raycast ----
                const uint32_t s0_arg =
                    charClassAddr + static_cast<int>(offsetof(::manager::CharacterClass,
                                                              collisionFinderCount));  // the class collision finder
                rayStart[3] = f20;
                int32_t* hit1 = ::manager::ClipCollisionFinder(clipRecord, rayStart, rayEnd, ps2ptr<int32_t>(s0_arg));

                if (hit1 != nullptr) {
                    // ---- 0x401892b4-0x40189360: ground-collision response ----
                    ::manager::LayoutClass* const v0_h =
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thr)))));
                    uint8_t* quatPtr6 = ps2ptr<uint8_t>(v0_h->quatPtr.addr);

                    // Y-axis rotation vector from script-context quaternion
                    {
                        vec4f vf4 = load(quatPtr6);
                        vec4f vf5 = vmul(vf4, vf4);
                        vec4f vf6 = vmr32(vf4);
                        vec4f vf7 = vmul(vf6, vf4);

                        vf6 = vmove_z(vf6, vaddbc_y(VF00, vf7));
                        vf6 = vmove_z(vf6, vsubbc_w(vf6, vf7));
                        vf6 = vmove_y(vf6, vsubbc_x(VF00, vf5));
                        vf6 = vmove_y(vf6, vsubbc_z(vf6, vf5));
                        vf6 = vmove_x(vf6, vaddbc_z(vf7, vf7));
                        vf6 = vmove_w(vf6, vsub(VF00, VF00));
                        vf5 = vmove_w(vf5, vadd(VF00, VF00));
                        vf6 = vmove_xyz(vf6, vmulbc_w(vf6, vf5));
                        vf6 = vmove_y(vf6, vaddbc_w(vf6, VF00));
                        store(scaledYAxis, vf6);  // s3 = sp+0x1f0
                    }

                    // Distance s7 -> sp+0x120 (length3)
                    float dist;
                    {
                        vec4f vf5 = load(rayEnd);
                        vec4f vf6 = load(clipRecord + 0x40);
                        vec4f vf7 = vsub(vf5, vf6);
                        vec4f sq = vmove_xyz(vf7, vmul(vf7, vf7));
                        vec4f acc = vmulabc_x(VF00, sq);
                        acc = vmaddabc_y(acc, VF00, sq);
                        sq = vmove_w(sq, vmaddbc_z(acc, VF00, sq));
                        dist = vu0::vsqrt(sq.w);
                    }
                    // neg.s f0,f0  -> a0 = -dist
                    float negDist = -dist;
                    {
                        vec4f vf5 = load(scaledYAxis);
                        vec4f vf6 = qmtc2(negDist);
                        vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
                        store(scaledYAxis, vf5);
                    }
                    // sp+0x40 += sp+0x1f0
                    {
                        vec4f vf5 = load(targetPos);
                        vec4f vf6 = load(scaledYAxis);
                        vf5 = vmove_xyz(vf5, vadd(vf5, vf6));
                        store(targetPos, vf5);
                    }
                    hitFlag = true;  // iStack_88 = 1
                    // 0x40196898..0x40196934: re-aim the probe from the corrected point and cast again.
                    {
                        uint8_t* posP = ps2ptr<uint8_t>(lcObj->posPtr.addr);
                        vec4f d = vsub(load(targetPos), load(posP));
                        vec4f sq = vmove_xyz(d, vmul(d, d));
                        vec4f acc = vmulabc_x(VF00, sq);
                        acc = vmaddabc_y(acc, VF00, sq);
                        sq = vmove_w(sq, vmaddbc_z(acc, VF00, sq));
                        d = vmove_xyz(d, vmulq(d, vu0::vrsqrt(VF00.w, sq.w)));
                        store(dirToTarget, d);
                        vec4f s = vmove_xyz(d, vmulbc_x(d, qmtc2(f22)));
                        s = vmove_xyz(s, vadd(s, load(posP)));
                        store(rayStart, s);
                    }
                    rayStart[3] = f20;
                    if (::manager::ClipCollisionFinder(clipRecord, rayStart, rayEnd, ps2ptr<int32_t>(s0_arg)) !=
                        nullptr)
                        std::memcpy(targetPos, clipRecord + 0x40, 16);  // 0x40196934
                } else {
                    // ---- 0x40189368-0x4018938c: alternate raycast, position -> sp+0x00 ----
                    uint8_t* posPtr5 = ps2ptr<uint8_t>(lcObj->posPtr.addr);
                    int32_t* hit2 =
                        ::manager::ClipCollisionFinder(clipRecord, posPtr5, prevAnchorPos, ps2ptr<int32_t>(s0_arg));
                    if (hit2 != nullptr) {
                        // Copy lq sp+0x00 -> sp+0x40 (16 bytes)
                        std::memcpy(targetPos, prevAnchorPos, 16);
                        hitFlag = true;
                    }
                }

                // ---- 0x40196960-0x40196bd8: pull the sheath point 0.4 toward the body, then keep it
                // 0.05 behind the left-shin node in the rider's local x ----
                {
                    uint8_t* posP = ps2ptr<uint8_t>(lcObj->posPtr.addr);
                    vec4f d = vsub(load(targetPos), load(posP));
                    vec4f sq = vmove_xyz(d, vmul(d, d));
                    vec4f acc = vmulabc_x(VF00, sq);
                    acc = vmaddabc_y(acc, VF00, sq);
                    sq = vmove_w(sq, vmaddbc_z(acc, VF00, sq));
                    d = vmove_xyz(d, vmulq(d, vu0::vrsqrt(VF00.w, sq.w)));
                    const float k0p4 = std::bit_cast<float>(uint32_t{0x3ecccccc});
                    d = vmove_xyz(d, vmulbc_x(d, qmtc2(k0p4)));
                    store(pullOffset, d);
                    store(targetPos, vmove_xyz(d, vadd(d, load(posP))));
                }
                targetPos[3] = 1.0f;  // swc1 f25,76(sp)
                {
                    ::manager::LayoutClass* const rider = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s1_sub)))));
                    const uint32_t node = ::kernel::xff_import::importedRecordField(
                        "SkelFocusDef_PLAYER_SUNE_L", offsetof(::manager::SkelFocusDef, focusNode));
                    ::manager::GetMotionNodeQuaternionPos(shinQuat, shinPos,
                                                          reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(s1_sub)),
                                                          static_cast<int32_t>(node), 1);
                    rigidFromQuatPos(ps2ptr<uint8_t>(rider->quatPtr.addr), ps2ptr<uint8_t>(rider->posPtr.addr),
                                     riderMtx);
                    invertRigid(riderMtx, invRiderMtx);
                    xform(invRiderMtx, shinPos, shinPos);
                    xform(invRiderMtx, targetPos, localTarget);
                    const float k0p05 = std::bit_cast<float>(uint32_t{0x3d4ccccc});
                    const float limitX = ::vu0::ps2_fsub(shinPos[0], k0p05);
                    shinPos[0] = limitX;  // the bc1f delay slot: always
                    if (limitX < localTarget[0]) {
                        localTarget[0] = limitX;
                        xform(riderMtx, localTarget, targetPos);
                    }
                }

            } else {
                // ============ 0x40189390-0x40189444 : on-horse sub-branch ==============
                ::manager::LayoutClass* const v0_h2 =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s1_sub)))));
                uint8_t* quatPtr7 = ps2ptr<uint8_t>(v0_h2->quatPtr.addr);

                // Build X column of rotation matrix from quaternion
                {
                    vec4f vf4 = load(quatPtr7);
                    vec4f vf5 = vmul(vf4, vf4);
                    vec4f vf6 = vmr32(vf4);
                    vec4f vf7 = vmul(vf6, vf4);
                    vf6 = vmr32(vf6);
                    vec4f vf8 = vmul(vf6, vf4);

                    vf6 = vmove_x(vf6, vsubbc_z(vf7, vf7));
                    vf6 = vmove_y(vf6, vaddbc_x(VF00, vf6));
                    vf6 = vmove_x(vf6, vsubbc_y(VF00, vf5));
                    vf6 = vmove_x(vf6, vsubbc_z(vf6, vf5));
                    vf6 = vmove_z(vf6, vaddbc_w(vf8, vf8));
                    vf6 = vmove_w(vf6, vsub(vf6, vf6));
                    vf6 = vmove_w(vf6, vsub(VF00, VF00));
                    vf5 = vmove_w(vf5, vadd(VF00, VF00));
                    vf6 = vmove_xyz(vf6, vmulbc_w(vf6, vf5));
                    vf6 = vmove_x(vf6, vaddbc_w(vf6, VF00));
                    store(riderXAxis, vf6);  // s8 = sp+0x250
                }

                // Scale by -0.6 (0xbf199999)
                {
                    const float kNeg0p6 = std::bit_cast<float>(uint32_t{0xbf199999});
                    vec4f vf5 = load(riderXAxis);
                    vec4f vf6 = qmtc2(kNeg0p6);
                    vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
                    store(horseRayStart, vf5);
                }
                // sp+0x240 += sp+0x1c0
                {
                    vec4f vf5 = load(horseRayStart);
                    vec4f vf6 = load(rayEnd);
                    vec4f vf7 = vadd(vf5, vf6);
                    store(horseRayStart, vf7);
                }

                horseRayStart[3] = f20;  // swc1 f20,588(sp)
                const std::int64_t hit3 = ::manager::ClipCollisionDirectCallBackOneObj(
                    directRecord, horseRayStart, rayEnd, static_cast<unsigned long long>(static_cast<std::int64_t>(s4)),
                    0, 0, 0, 0);
                if (hit3 != 0) {
                    std::memcpy(targetPos, directRecord + 0x40, 16);
                }
            }

            // ============ 0x40189448-0x40189728: combined-final block ============

            // sp+0x1d0 (s5) = position - sp+0x40, sp+0x1dc = 1.0
            {
                uint8_t* posPtr6 = ps2ptr<uint8_t>(lcObj->posPtr.addr);
                vec4f vf5 = load(posPtr6);
                vec4f vf6 = load(targetPos);
                vec4f vf7 = vsub(vf5, vf6);
                store(dirFromTarget, vf7);
                dirFromTarget[3] = 1.0f;
            }
            // Normalize s5
            {
                vec4f vf5 = load(dirFromTarget);
                vec4f vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
                vec4f acc = vmulabc_x(VF00, vf7);
                acc = vmaddabc_y(acc, VF00, vf7);
                vf7 = vmove_w(vf7, vmaddbc_z(acc, VF00, vf7));
                float Q = vu0::vrsqrt(VF00.w, vf7.w);
                vf5 = vmove_xyz(vf5, vmulq(vf5, Q));
                store(dirFromTarget, vf5);
            }

            // Build X-axis quaternion-derived vector from player quat -> sp+0x1e0
            uint8_t* quatPtrX = ps2ptr<uint8_t>(lcObj->quatPtr.addr);
            {
                vec4f vf4 = load(quatPtrX);
                vec4f vf5 = vmul(vf4, vf4);
                vec4f vf6 = vmr32(vf4);
                vec4f vf7 = vmul(vf6, vf4);
                vf6 = vmr32(vf6);
                vec4f vf8 = vmul(vf6, vf4);

                vf6 = vmove_x(vf6, vsubbc_z(vf7, vf7));
                vf6 = vmove_y(vf6, vaddbc_x(VF00, vf6));
                vf6 = vmove_x(vf6, vsubbc_y(VF00, vf5));
                vf6 = vmove_x(vf6, vsubbc_z(vf6, vf5));
                vf6 = vmove_z(vf6, vaddbc_w(vf8, vf8));
                vf6 = vmove_w(vf6, vsub(vf6, vf6));
                vf6 = vmove_w(vf6, vsub(VF00, VF00));
                vf5 = vmove_w(vf5, vadd(VF00, VF00));
                vf6 = vmove_xyz(vf6, vmulbc_w(vf6, vf5));
                vf6 = vmove_x(vf6, vaddbc_w(vf6, VF00));
                store(xDir, vf6);
            }

            // GetQuaternionByAxisDirZX(s3=sp+0x1f0, s5=sp+0x1d0, sp+0x1e0)
            ::kernel::GetQuaternionByAxisDirZX(turnQuat, dirFromTarget, xDir);

            // DivQuaternion(s3, s3, quat)
            ::kernel::DivQuaternion(turnQuat, turnQuat, ps2ptr<float>(lcObj->quatPtr.addr));

            // Normalize s3 quat
            {
                vec4f vf14 = load(turnQuat);
                vec4f vf15 = vmul(vf14, vf14);
                vf15 = vmove_x(vf15, vaddbc_y(vf15, vf15));
                vf15 = vmove_x(vf15, vaddbc_z(vf15, vf15));
                vf15 = vmove_x(vf15, vaddbc_w(vf15, vf15));
                float Q = vu0::vrsqrt(VF00.w, vf15.x);
                vf15 = vmulq(vf14, Q);
                store(turnQuat, vf15);
            }

            // VecToRadian(sp+0x200, s3)
            ::kernel::GetEulerXYZFromQuaternion(eulerXYZ, turnQuat);

            // adjustAngleForLimit(sp+0x200, 0x3fdf66f1)
            {
                float val = eulerXYZ[0];
                float limit = std::bit_cast<float>(uint32_t{0x3fdf66f2});  // ~1.7453 (100°)
                float adj = ::gamecore::adjustAngleForLimit(val, limit);
                eulerXYZ[0] = adj;
            }

            // Clamp sp+0x204 ∈ [-0.349066, 0.174533] (=[-20°, 10°])
            {
                float v = eulerXYZ[1];
                float lo = std::bit_cast<float>(uint32_t{0xbeb2b8c2});
                float hi = std::bit_cast<float>(uint32_t{0x3e32b8c2});
                if (v < lo)
                    v = lo;
                else if (hi < v)
                    v = hi;
                eulerXYZ[1] = v;
            }

            // 0x40189598: a0 = s3, f12 = sp+0x200, f13 = clamped sp+0x204, f14 = 0
            ::kernel::GetQuaternionByEulerXYZ(turnQuat, eulerXYZ[0], eulerXYZ[1], 0.0f);

            {
                uint8_t* qP = ps2ptr<uint8_t>(lcObj->quatPtr.addr);
                vec4f vf11 = load(qP);
                vec4f vf12 = load(turnQuat);
                vec4f vf13 = quat_mul(vf12, vf11);
                store(qP, vf13);
            }

            // Normalize quat
            {
                uint8_t* qP = ps2ptr<uint8_t>(lcObj->quatPtr.addr);
                vec4f vf14 = load(qP);
                vec4f vf15 = vmul(vf14, vf14);
                vf15 = vmove_x(vf15, vaddbc_y(vf15, vf15));
                vf15 = vmove_x(vf15, vaddbc_z(vf15, vf15));
                vf15 = vmove_x(vf15, vaddbc_w(vf15, vf15));
                float Q = vu0::vrsqrt(VF00.w, vf15.x);
                vf15 = vmulq(vf14, Q);
                store(qP, vf15);
            }

            // DivQuaternion(sp+0x210, quat, sp+0x20)
            {
                uint8_t* qP = ps2ptr<uint8_t>(lcObj->quatPtr.addr);
                ::kernel::DivQuaternion(frameDeltaQuat, reinterpret_cast<const float*>(qP), prevQuat);
            }
            // Normalize sp+0x210
            {
                vec4f vf14 = load(frameDeltaQuat);
                vec4f vf15 = vmul(vf14, vf14);
                vf15 = vmove_x(vf15, vaddbc_y(vf15, vf15));
                vf15 = vmove_x(vf15, vaddbc_z(vf15, vf15));
                vf15 = vmove_x(vf15, vaddbc_w(vf15, vf15));
                float Q = vu0::vrsqrt(VF00.w, vf15.x);
                vf15 = vmulq(vf14, Q);
                store(frameDeltaQuat, vf15);
            }

            // angle = adjustAnglePI(2 * acos(sp+0x21c))
            float angle_scaled;
            {
                float w = frameDeltaQuat[3];
                float ac = ::kernel::iosGetACosfExact(w);  // iosGetACosfExact
                float doubled = ::gamecore::adjustAnglePI(::vu0::ps2_fadd(ac, ac));
                const float k32768 = std::bit_cast<float>(uint32_t{0x47000000});
                const float kPi = std::bit_cast<float>(uint32_t{0x40490fda});
                angle_scaled = ::vu0::ps2_div(::vu0::ps2_fmul(doubled, k32768), kPi);
            }
            {
                int32_t asInt = ::vu0::ps2_cvt_w_s(angle_scaled);
                int16_t a16 = static_cast<int16_t>(asInt & 0xFFFF);
                // MIPS does sll a1,a1,16 then sra a1,a1,16 to sign-extend low 16; same as int16 cast.
                ::kernel::SetQuaternionByAxisRotateV(frameDeltaQuat, a16, frameDeltaQuat);
            }
            // GetLimitationQuaternion(sp+0x210, sp+0x210, gcGlobalVar[0x190] * 4pi)
            int32_t limOk;
            {
                const float kFourPi = std::bit_cast<float>(uint32_t{0x41490fda});
                float maxAng = ::vu0::ps2_fmul(gcGlobal()->animeDelta, kFourPi);
                limOk = ::kernel::GetLimitationQuaternion(frameDeltaQuat, frameDeltaQuat, maxAng);
            }
            if (limOk != 0) {
                uint8_t* qP = ps2ptr<uint8_t>(lcObj->quatPtr.addr);
                vec4f vf11 = load(prevQuat);
                vec4f vf12 = load(frameDeltaQuat);
                vec4f vf13 = quat_mul(vf12, vf11);
                store(qP, vf13);

                // Normalize quat
                vec4f vf14n = load(qP);
                vec4f vf15n = vmul(vf14n, vf14n);
                vf15n = vmove_x(vf15n, vaddbc_y(vf15n, vf15n));
                vf15n = vmove_x(vf15n, vaddbc_z(vf15n, vf15n));
                vf15n = vmove_x(vf15n, vaddbc_w(vf15n, vf15n));
                float Q = vu0::vrsqrt(VF00.w, vf15n.x);
                vf15n = vmulq(vf14n, Q);
                store(qP, vf15n);
            }

            // Set sticky flag and fall through to common epilogue (line 0x40189870)
            s4 = 1;
        } else {
            // ================================================================
            // 0x40189730-0x4018986c : NO-WEAPON PATH (lerp toward script sheath pose)
            // ================================================================

            // 0x40188eb4/0x40189734 HI16/LO16 on the DATA import SkelFocusDef_PLAYER_SHEATH, then lw a3,8(v0)
            const uint32_t a7_arg = ::kernel::xff_import::importedRecordField(
                "SkelFocusDef_PLAYER_SHEATH", offsetof(::manager::SkelFocusDef, focusNode));
            ::manager::GetMotionNodeQuaternionPosToolCoord(sheathNodeQuat, sheathNodePos, static_cast<int>(s1_sub),
                                                           static_cast<int32_t>(a7_arg), 1);

            if (s4 != 0) {
                f21 = 1.0f;
            }
            if (0.0f < f21) {
                float dt = gcGlobal()->animeDelta;
                dt = dt + dt;
                f21 = ::vu0::ps2_fsub(f21, dt);
                if (!(0.0f <= f21))
                    f21 = 0.0f;  // c.ole.s + bc1fl: -0.0 survives
            }

            if (0.0f < f21) {
                // ---- 0x401897a8-0x40189824: lerp branch ----
                uint8_t* quatPtrN = ps2ptr<uint8_t>(lcObj->quatPtr.addr);
                std::memcpy(alignedSheathQuat, sheathNodeQuat, 16);  // sq v1,576(sp) from lq v1,560(sp)

                // dot product (sp+0x20) · (sp+0x240) -> .x via aaa→ aaaw fold
                vec4f vf14 = load(prevQuat);
                vec4f vf15 = load(alignedSheathQuat);
                vf15 = vmul(vf14, vf15);
                vf15 = vmove_x(vf15, vaddbc_y(vf15, vf15));
                vf15 = vmove_x(vf15, vaddbc_z(vf15, vf15));
                vf15 = vmove_x(vf15, vaddbc_w(vf15, vf15));
                float dot = vf15.x;
                int32_t dotBits = std::bit_cast<int32_t>(dot);
                if (dotBits < 0) {
                    // Negate sp+0x240 entirely
                    vec4f vf5 = load(alignedSheathQuat);
                    vec4f vf6 = qmtc2(f24);
                    vec4f neg = {vf5.x * vf6.x, vf5.y * vf6.x, vf5.z * vf6.x, vf5.w * vf6.x};
                    store(alignedSheathQuat, neg);
                }

                // vmulabc.xyzw.x ACC = vf5 * f21, vmaddbc.xyzw.w vf9 = ACC + vf6 * (1 - f21)
                vec4f vf7 = qmtc2(f21);
                vec4f vf5 = load(prevQuat);
                vec4f vf6 = load(alignedSheathQuat);
                vec4f vf8 = vmove_w(VF00, vsubbc_x(VF00, vf7));  // vf8.w = vf0.w - vf7.x = 1 - f21
                vec4f acc = vmulabc_x(vf5, vf7);
                vec4f vf9 = vmaddbc_w(acc, vf6, vf8);
                store(quatPtrN, vf9);

                // Normalize quat
                vec4f vf14n = load(quatPtrN);
                vec4f vf15n = vmul(vf14n, vf14n);
                vf15n = vmove_x(vf15n, vaddbc_y(vf15n, vf15n));
                vf15n = vmove_x(vf15n, vaddbc_z(vf15n, vf15n));
                vf15n = vmove_x(vf15n, vaddbc_w(vf15n, vf15n));
                float Q = vu0::vrsqrt(VF00.w, vf15n.x);
                vf15n = vmulq(vf14n, Q);
                store(quatPtrN, vf15n);
            } else {
                // ---- 0x40189858-0x40189864: hard copy ----
                uint8_t* quatPtrN = ps2ptr<uint8_t>(lcObj->quatPtr.addr);
                std::memcpy(quatPtrN, sheathNodeQuat, 16);
            }

            // ---- 0x40189864-0x4018986c: clear s4, copy sp+0x220 into position slot ----
            s4 = 0;
            uint8_t* posPtrN = ps2ptr<uint8_t>(lcObj->posPtr.addr);
            std::memcpy(posPtrN, sheathNodePos, 16);
        }

        // ================================================================
        // 0x40189870-0x40189978 : SHARED EPILOGUE (executed both branches)
        // ================================================================

        // Build Z-axis vector at sp+0x250 from final quat
        {
            uint8_t* qP = ps2ptr<uint8_t>(lcObj->quatPtr.addr);

            vec4f vf4 = load(qP);
            vec4f vf5 = vmul(vf4, vf4);
            vec4f vf6 = vmr32(vf4);
            vec4f vf7 = vmul(vf6, vf4);
            vf6 = vmr32(vf6);
            vec4f vf8 = vmul(vf6, vf4);

            vf6 = vmove_z(vf6, vsubbc_x(VF00, vf5));
            vf6 = vmove_z(vf6, vsubbc_y(vf6, vf5));
            vf6 = vmove_y(vf6, vaddbc_w(vf7, vf7));
            vf6 = vmove_x(vf6, vsubbc_y(vf8, vf8));
            vf6 = vmove_w(vf6, vsub(VF00, VF00));
            vf5 = vmove_w(vf5, vadd(VF00, VF00));
            vf6 = vmove_xyz(vf6, vmulbc_w(vf6, vf5));
            vf6 = vmove_z(vf6, vaddbc_w(vf6, VF00));
            store(zAxisOffset, vf6);
        }

        // sp+0x250 *= f22 (0.6)
        {
            vec4f vf5 = load(zAxisOffset);
            vec4f vf6 = qmtc2(f22);
            vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
            store(zAxisOffset, vf5);
        }

        // sp+0x240 = position - sp+0x250
        {
            uint8_t* posPtrF = ps2ptr<uint8_t>(lcObj->posPtr.addr);
            vec4f vf5 = load(posPtrF);
            vec4f vf6 = load(zAxisOffset);
            vec4f vf7 = vsub(vf5, vf6);
            store(anchorPos, vf7);
        }

        // sp+0x24c = 1.0
        anchorPos[3] = 1.0f;

        if (!hitFlag) {
            vec4f vf5 = load(anchorPos);
            vec4f vf6 = load(prevAnchorPos);
            vec4f vf7 = vmove_xyz(vf5, vsub(vf5, vf6));
            store(anchorVel, vf7);
            vec4f vf5b = load(anchorVel);
            vec4f vf6b = qmtc2(gcGlobal()->animeDeltaInv);
            vf5b = vmove_xyz(vf5b, vmulbc_x(vf5b, vf6b));
            store(anchorVel, vf5b);
        } else {
            store(anchorVel, VF00);  // sqc2 vf0, 0(sp+0x10)
        }

        // sp+0x00 = sp+0x240  (16 bytes)
        std::memcpy(prevAnchorPos, anchorPos, 16);
        // sp+0x20 = *quatPtr  (16 bytes)
        {
            uint8_t* qP = ps2ptr<uint8_t>(lcObj->quatPtr.addr);
            std::memcpy(prevQuat, qP, 16);
        }

        ::manager::UpdateLayoutClassSimpleGeometry(lc, gcGlobal()->gameDeltaInv);
        ::manager::FlushCollisionWork(static_cast<int32_t>(thr));
        ::gamecore::aom_sheathedSwordStep(thr);
        ::gamecore::scrRun();
        // 0x401971d0..0x40197208: while the frame time gcGlobalVar+0x180 is 0, keep yielding.
        while (gcGlobal()->gameDelta == 0.0f)
            ::gamecore::scrRun();
    }
}
