#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/kernel.h"  // kernel:: quaternion + math bodies
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // IdentityQuaternion, YUnitVector
#include "../math/move_angle_quaternion.h"         // gamecore:: adjustAngleForLimit / adjustAnglePI /
#include "../../manager/character/character_class_struct.h"
#include "../../manager/character/control_def_rec_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"
//            getTurnAndPitchFromDir

namespace manager {
::manager::CharacterClass* GetCharacterClass(uint8_t* objPtr);  // 0x402419E0
void GetMotionMatrixOfTargetFromRoot(float* outMatrices, float* outQuats, int32_t skelInfo, const float* quatArray,
                                     const float* rootPos, const float* globalScale,
                                     uint32_t targetNode);  // 0x40238AA8
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId,
                                int32_t flags);                        // 0x40237578
void ExchangeLWQuaternion(uint8_t* output, const uint8_t* quatInput);  // 0x402AF6D0
float getRatioFromInterp(float total, float current);                  // 0x40253650
}  // namespace manager

namespace gamecore {

extern int32_t DldSysUndefSymbol;

// Exact port of nico_aimIK (RETAIL GAMECORE 0x40223A28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40200C40 -- the limits and speed scale by one multiply by pi/180
// UPGRADED: mods -- nico_aimIK is hookable
inline void nico_aimIK(uint8_t* ikParam) {
    AOM_MOD_HOOK(nico_aimIK, ikParam);
    using namespace vu0;

    // --- stack frame (528 bytes; sp+432..sp+527 hold the saved registers) -------------------
    alignas(16) float boneQuat[4];
    alignas(16) float bonePos[4];
    alignas(16) float targetPos[4];
    alignas(16) float targetQuat[4];
    alignas(16) float deltaQuat[4];
    alignas(16) float aimDir[4];
    alignas(16) float fwdDir[4];
    alignas(16) float eulerYXZQuat[4];  // quaternion from the clamped Euler pair
    alignas(16) float fwdYQuat[4];
    alignas(16) float localAimDir[4];
    alignas(16) float invFwdMtx[16];
    alignas(16) float fwdMtx[16];
    alignas(16) float yDir[4];  // bone up direction
    alignas(16) float curQuat[4];
    alignas(16) float aimedQuat[4];
    alignas(16) float relQuat[4];
    alignas(16) float limitedDelta[4];
    alignas(16) float blendSrc[4];
    float turnAngle;
    float pitchAngle;
    // sp+408 holds the resolved aim-parameter pointer (`aimParam` below); sp+412 and sp+416 are
    // the float-bit scratch cells that the two `bgez` sign tests read back as integers.

    ::manager::MotIkCtrlWork* const s6 = reinterpret_cast<::manager::MotIkCtrlWork*>(ikParam);

    uint8_t* c40_v1 =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(s6->typeParameterRef));  // 40200c80 lw v1,24(s6)
    uint32_t c40_a2 = *reinterpret_cast<uint32_t*>(c40_v1);                        // 40200c84 lw a2,0(v1)
    uint8_t* charaObj = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(s6->characterObj));
    uint32_t c40_off = c40_a2 & ::kernel::ps2mem::kBackRefOffsetMask;
    ::kernel::SheetHeader* c40_a0 = nullptr;
    if (c40_off != 0) {
        c40_a0 = reinterpret_cast<::kernel::SheetHeader*>(
            static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(c40_v1 - c40_off)));  // 40200c94/9c subu+lw
    }
    uint8_t* aimParam = nullptr;                     // 40200cd8 sw zero,408(sp)
    if (c40_a0 != nullptr &&                         // 40200ca4 beq a0,zero
        reinterpret_cast<std::uintptr_t>(c40_a0) !=  // 40200cb0 beq a0,v1
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(DldSysUndefSymbol))) {
        uint32_t idx = (c40_a2 >> ::kernel::ps2mem::kBackRefIndexShift) &
                       ::kernel::ps2mem::kBackRefIndexMask;  // 40200cb4/bc srl+andi
        uint32_t stride = c40_a0->type->recordSize;          // 40200cb8 lw a1,8(a0), 40200cc4 lw v1,12(a1)
        aimParam = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(c40_a0->dataAdrs))  // 40200cc0 lw a0,16(a0)
                   + idx * stride;                                                       // 40200cc8/cc mult+addu
    }  // 40200cd4 sw a0,408(sp)
    // sp+408 is never null-tested (0x40200CF8, 0x4020107C..): an unresolved ref reads page 0.
    aimParam = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(aimParam)));
    ::manager::MotionIkTypeParameterSegment* const aimRec =
        reinterpret_cast<::manager::MotionIkTypeParameterSegment*>(aimParam);

    // === 0x40200CDC..0x40200CF4 : character class + the IK work block =========================
    ::manager::CharacterClass* cc0 =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));  // 40200cdc jal, a0 = s2 (delay)
    ::manager::CharacterClass* s0char = cc0;                                 // 40200cec s0 = v0 (delay)
    ::manager::CharacterClass* cc1 =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));  // 40200ce8 jal, a0 = s2
    ::manager::CharacterClass* cc1p = cc1;
    ::manager::AimIKRec* aimWork =
        ::kernel::ps2mem::ps2ptr<::manager::AimIKRec>(static_cast<std::uint32_t>(cc1p->workModules[1]));

    // === 0x40200CF8..0x40200D5C : resolve the tagged reference at aimParam+0x10 ===============
    uint8_t* d00_a0 = reinterpret_cast<uint8_t*>(&aimRec->aimTargetNodeRef);
    uint32_t d00_a2 = *reinterpret_cast<uint32_t*>(d00_a0);
    uint32_t d00_off = d00_a2 & ::kernel::ps2mem::kBackRefOffsetMask;
    ::kernel::SheetHeader* d00_obj = nullptr;
    if (d00_off != 0) {
        d00_obj = reinterpret_cast<::kernel::SheetHeader*>(
            static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(d00_a0 - d00_off)));  // 40200d10/18 subu+lw
    }
    uint8_t* s1target = nullptr;                      // 40200d58 daddu s1,zero,zero
    if (d00_obj != nullptr &&                         // 40200d24 beq a0,zero
        reinterpret_cast<std::uintptr_t>(d00_obj) !=  // 40200d30 beq a0,v1
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(DldSysUndefSymbol))) {
        uint32_t idx = (d00_a2 >> ::kernel::ps2mem::kBackRefIndexShift) &
                       ::kernel::ps2mem::kBackRefIndexMask;  // 40200d34/3c srl+andi
        uint32_t stride = d00_obj->type->recordSize;         // 40200d38 lw a1,8(a0), 40200d44 lw v1,12(a1)
        s1target = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(d00_obj->dataAdrs))  // 40200d40 lw a0,16(a0)
                   + idx * stride;                                                        // 40200d48/50 mult+addu
    }
    // s1 is never null-tested either (0x40200E14, 0x40200E7C, 0x40200EE0).
    s1target = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(s1target)));

    // === 0x40200D5C..0x40200DD8 : is the aim active this frame? ===============================
    ::manager::MotionKind* stateBlock = s0char->animation.curAnimation.get();  // 40200d5c lw v1,448(s0)
    ::manager::AdditionMotion* subFirst =
        ::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(static_cast<uint32_t>(s0char->additionMotions));
    bool aimActive;
    if (((stateBlock->motionFlags >> 1) & 1) != 0) {  // 40200d60..6c
        aimActive = true;                             // 40200d78 addiu v0,zero,1
    } else {
        int32_t count = s0char->additionMotionCount;
        aimActive = false;  // 40200dd4 daddu v0,zero,zero
        if (count > 0) {    // 40200d84 blez v0
            int32_t i = 0;  // 40200d88 daddu a1,zero,zero
            ::manager::AdditionMotion* e = subFirst;
            for (;;) {
                ::manager::MotionKind* sub = reinterpret_cast<::manager::MotionKind*>(
                    static_cast<uintptr_t>(static_cast<uint32_t>(e->curAnimation)));  // 40200d98 lw v1,4(a0)
                if (sub == nullptr) {                                                 // 40200d9c beql v1,zero
                    ++i;                                                              //   (LIKELY delay slot)
                } else if (e->state == ::manager::kAdditionMotionFree) {              // 40200da4/a8 lw+beql
                    ++i;                                                              //   (LIKELY delay slot)
                } else if (((sub->motionFlags >> 1) & 1) != 0) {                      // 40200db0..bc
                    aimActive = true;                                                 // 40200dc0 (delay, always)
                    break;
                } else {
                    ++i;  // 40200dc4 addiu a1,a1,1
                }
                ++e;  // 40200dd0 (delay, always)
                if (!(i < count))
                    break;  // 40200dc8/cc slt+bne
            }
        }
    }

    if (aimActive) {
        // ===================== ACTIVE AIM (0x40200DE0 .. 0x402014D8) =========================

        // --- 0x40200DE0..0x40200E0C : rebuild the chain matrices for THIS node ---------------
        const ::manager::SkeletonRec* e10 = reinterpret_cast<const ::manager::SkeletonRec*>(
            static_cast<uintptr_t>(s6->skeleton));  // 40200de0 lw a2,16(s6)
        uint32_t nodeIdx = s6->nodeIndex;           // 40200de4 lw v0,20(s6)
        uint8_t* nodeTable =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(e10->nodes));  // 40200de8 lw v1,8(a2)
        const ::manager::SkeletonNode* nodeEntry =
            reinterpret_cast<const ::manager::SkeletonNode*>(nodeTable + (nodeIdx << 6));  // 40200dec/f4 sll+addu
        ::manager::GetMotionMatrixOfTargetFromRoot(                                        // 40200e08 jal
            reinterpret_cast<float*>(static_cast<uintptr_t>(s6->matrices)),                // 40200df0 lw a0,8(s6)
            reinterpret_cast<float*>(static_cast<uintptr_t>(s6->quats)),                   // 40200df8 lw a1,12(s6)
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(e10)),
            reinterpret_cast<const float*>(static_cast<uintptr_t>(s6->localQuats)),
            reinterpret_cast<const float*>(static_cast<uintptr_t>(s6->rootTrans)),
            reinterpret_cast<const float*>(static_cast<uintptr_t>(s6->scale)),
            static_cast<uint32_t>(nodeEntry->parent));

        // --- 0x40200E10..0x40200E48 : and for the AIM TARGET node ---------------------------
        const ::manager::SkeletonRec* e10b = reinterpret_cast<const ::manager::SkeletonRec*>(
            static_cast<uintptr_t>(s6->skeleton));  // 40200e10 lw a2,16(s6)
        uint32_t tgtNode =
            static_cast<uint32_t>(
                reinterpret_cast<const ::manager::SkelFocusDef*>(s1target)->focusNode)  // 40200e14 lw v1,8(s1)
            & ~::manager::kMotionOptionNode;                                            // 40200e18/1c/24 lui+ori+and
        uint8_t* tgtTable =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(e10b->ikNodes));  // 40200e20 lw a1,36(a2)
        const ::manager::SkeletonOptionNode* tgtEntry =
            reinterpret_cast<const ::manager::SkeletonOptionNode*>(tgtTable + (tgtNode << 6));  // 40200e2c/34 sll+addu
        ::manager::GetMotionMatrixOfTargetFromRoot(                                             // 40200e44 jal
            reinterpret_cast<float*>(static_cast<uintptr_t>(s6->matrices)),                     // 40200e30 lw a0,8(s6)
            reinterpret_cast<float*>(static_cast<uintptr_t>(s6->quats)),                        // 40200e38 lw a1,12(s6)
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(e10b)),
            reinterpret_cast<const float*>(static_cast<uintptr_t>(s6->localQuats)),
            reinterpret_cast<const float*>(static_cast<uintptr_t>(s6->rootTrans)),
            reinterpret_cast<const float*>(static_cast<uintptr_t>(s6->scale)),
            static_cast<uint32_t>(tgtEntry->parentId));

        // --- 0x40200E4C..0x40200E94 : world quaternion + position of both nodes -------------
        const ::manager::SkeletonRec* e10c = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(
            static_cast<std::uint32_t>(s6->skeleton));  // 40200e4c lw v1,16(s6)
        uint32_t nodeIdx2 = s6->nodeIndex;              // 40200e50 lw v0,20(s6)
        uint8_t* nodeTable2 =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(e10c->nodes));  // 40200e58 lw a3,8(v1)
        const ::manager::SkeletonNode* nodeEntry2 =
            reinterpret_cast<const ::manager::SkeletonNode*>(nodeTable2 + (nodeIdx2 << 6));  // 40200e60/68 sll+addu
        ::manager::GetMotionNodeQuaternionPos(                                               // 40200e70 jal
            boneQuat, bonePos, charaObj,                                                     // 40200e54/5c/64
            nodeEntry2->parent,                                                              // 40200e74 lw a3,56(v0)
            1);                                                                              // 40200e6c addiu t0,zero,1
        int32_t tgtNodeId =
            reinterpret_cast<const ::manager::SkelFocusDef*>(s1target)->focusNode;  // 40200e7c lw a3,8(s1)
        ::manager::GetMotionNodeQuaternionPos(                                      // 40200e90 jal
            targetQuat, targetPos, charaObj, tgtNodeId, 1);                         // 40200e78..94

        store(fwdDir, quat_axis_z(load(targetQuat)));

        {
            vec4f vf5 = load(aimWork->aimPoint);
            vec4f vf6 = load(targetPos);
            vec4f vf7 = vsub(vf5, vf6);
            store(aimDir, vf7);
            vf5 = load(aimDir);
            vf7 = vmove_xyz(vf7, vmul(vf5, vf5));
            vec4f acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7 = vmaddbc_z(acc, VF00, vf7);
            vf5 = vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w)));
            store(aimDir, vf5);
        }

        aimDir[3] = 1.0f;
        ::kernel::GetQuaternionByAxisDirZY(fwdYQuat, fwdDir, ::YUnitVector);

        {
            vec4f vf14, vf15, vf16;
            quat_matrix_rows(load(fwdYQuat), vf14, vf15, vf16);  // 40200f34..f90
            store(&fwdMtx[0], vf14);
            store(&fwdMtx[4], vf15);
            store(&fwdMtx[8], vf16);
        }
        store(&fwdMtx[12], VF00);  // 40200fa4 sqc2 vf0,0(v0)

        {
            vec4f vf24f = load(&fwdMtx[12]);
            vec4f vf28 = vmulbc_xyz_x(vf24f, vsubbc_w(VF00, VF00));
            vf28.w = vsub(vf28, vf28).w;
            vec4i t0 = load_i(&fwdMtx[0]);
            vec4i t1 = load_i(&fwdMtx[4]);
            vec4i t2 = load_i(&fwdMtx[8]);
            vec4i t3;
            {
                vec4f z = VF00;
                std::memcpy(&t3, &z, 16);
            }
            vec4i t4 = pextlw(t1, t0);
            vec4i t5 = pextuw(t1, t0);
            vec4i t6 = pextlw(t3, t2);
            vec4i t7 = pextuw(t3, t2);
            vec4i n0 = pcpyld(t6, t4);
            vec4i n1 = pcpyud(t4, t6);
            vec4i n2 = pcpyld(t7, t5);
            vec4f vf24, vf25, vf26;
            std::memcpy(&vf24, &n0, 16);
            std::memcpy(&vf25, &n1, 16);
            std::memcpy(&vf26, &n2, 16);
            vec4f acc = vmulabc_x(vf24, vf28);
            acc = vmaddabc_y(acc, vf25, vf28);
            acc = vmaddabc_z(acc, vf26, vf28);
            vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
            vf29.w = vsub(vf29, vf29).w;
            vf29.w = vadd(vf29, VF00).w;
            store(&invFwdMtx[0], vf24);
            store(&invFwdMtx[4], vf25);
            store(&invFwdMtx[8], vf26);
            store(&invFwdMtx[12], vf29);
        }

        {
            vec4f vf8 = load(aimDir);
            vec4f vf14 = load(&invFwdMtx[0]);
            vec4f vf15 = load(&invFwdMtx[4]);
            vec4f vf16 = load(&invFwdMtx[8]);
            vec4f vf17 = load(&invFwdMtx[12]);
            vec4f acc = vmulabc_x(vf14, vf8);
            acc = vmaddabc_y(acc, vf15, vf8);
            acc = vmaddabc_z(acc, vf16, vf8);
            store(localAimDir, vmaddbc_w(acc, vf17, vf8));
        }

        // --- 0x40201054..0x402010D4 : turn/pitch, clamp to the aim limits, rebuild -----------
        const float f20_degToRad = 0x1.1df46ap-6f;                     // 0x3C8EFA35, 40223e3c
        const float kPi = 3.1415925f;                                  // 0x40490FDA, 402240e8
        getTurnAndPitchFromDir(localAimDir, &turnAngle, &pitchAngle);  // 40201070 jal
        {
            float limitTurn = aimRec->turnLimit;                                         // 4020107c lwc1 f13,0(v0)
            limitTurn = ps2_fmul(limitTurn, f20_degToRad);                               // 40223e68
            turnAngle = adjustAngleForLimit(turnAngle, limitTurn);                       // 40201090 jal /98 swc1
            float limitPitch = aimRec->pitchLimit;                                       // 402010a0 lwc1 f13,4(v1)
            limitPitch = ps2_fmul(limitPitch, f20_degToRad);                             // 40223e80
            float pitchAdj = adjustAngleForLimit(pitchAngle, limitPitch);                // 402010b4 jal
            pitchAngle = pitchAdj;                                                       // 402010d4 (delay slot)
            ::kernel::GetQuaternionByEulerYXZ(eulerYXZQuat, pitchAdj, turnAngle, 0.0f);  // 402010d0 jal
        }

        // --- 0x402010D8..0x40201110 : the clamped quaternion's forward direction -------------
        //   Byte-identical to the block at 0x40200E9C (same eleven VU0 words), reading sp+128
        //   and storing to sp+160.
        store(localAimDir, quat_axis_z(load(eulerYXZQuat)));

        // --- 0x40201114..0x40201138 : back to world space with the FORWARD matrix ------------
        {
            vec4f vf8 = load(localAimDir);
            vec4f vf14 = load(&fwdMtx[0]);
            vec4f vf15 = load(&fwdMtx[4]);
            vec4f vf16 = load(&fwdMtx[8]);
            vec4f vf17 = load(&fwdMtx[12]);
            vec4f acc = vmulabc_x(vf14, vf8);
            acc = vmaddabc_y(acc, vf15, vf8);
            acc = vmaddabc_z(acc, vf16, vf8);
            store(aimDir, vmaddbc_w(acc, vf17, vf8));
        }

        // --- 0x4020113C..0x40201158 : LW fix-up of both world quaternions --------------------
        ::manager::ExchangeLWQuaternion(reinterpret_cast<uint8_t*>(boneQuat),  // 40201144 jal
                                        reinterpret_cast<const uint8_t*>(boneQuat));
        ::manager::ExchangeLWQuaternion(reinterpret_cast<uint8_t*>(targetQuat),  // 40201154 jal
                                        reinterpret_cast<const uint8_t*>(targetQuat));

        store(yDir, quat_axis_y(load(targetQuat)));

        {
            vec4f vf5 = load(fwdDir);
            vec4f vf6 = qmtc2(-1.0f);
            vf5 = vmulbc_xyz_x(vf5, vf6);
            store(fwdDir, vf5);
            vf5 = load(aimDir);
            vf6 = qmtc2(-1.0f);
            vf5 = vmulbc_xyz_x(vf5, vf6);
            store(aimDir, vf5);
        }

        // --- 0x402011C0..0x402011F4 : current vs aimed orientation, and their difference -----
        ::kernel::GetQuaternionByAxisDirZY(curQuat, fwdDir, yDir);    // 402011c8 jal
        ::kernel::GetQuaternionByAxisDirZY(aimedQuat, aimDir, yDir);  // 402011dc jal
        ::kernel::DivQuaternion(deltaQuat, aimedQuat, curQuat);       // 402011f0 jal

        {
            vec4f vf14 = load(deltaQuat);
            vec4f vf15 = vmul(vf14, vf14);
            vf15.x = vaddbc_y(vf15, vf15).x;
            vf15.x = vaddbc_z(vf15, vf15).x;
            vf15.x = vaddbc_w(vf15, vf15).x;
            float Q = vrsqrt(VF00.w, vf15.x);
            store(deltaQuat, vmulq(vf14, Q));
        }

        // --- 0x4020121C..0x40201260 : relQuat = targetQuat / boneQuat ; deltaQuat = relQuat (x) deltaQuat ------------
        ::kernel::DivQuaternion(relQuat, targetQuat, boneQuat);  // 40201228 jal
        {
            vec4f vf11 = load(relQuat);
            vec4f vf12 = load(deltaQuat);
            vec4f vf13 = quat_mul(vf12, vf11);
            store(deltaQuat, vf13);
        }

        {
            vec4f vf11 = load(relQuat);
            vf11 = vmulbc_xyz_x(vf11, vsubbc_w(VF00, VF00));
            store(relQuat, vf11);
        }

        // --- 0x40201274..0x402012A4 : deltaQuat = relQuat(conj) (x) deltaQuat ----------------------------
        {
            vec4f vf11 = load(deltaQuat);
            vec4f vf12 = load(relQuat);
            vec4f vf13 = quat_mul(vf12, vf11);
            store(deltaQuat, vf13);
        }
        // --- 0x402012A8..0x402012C8 : normalize sp+80 ----------------------------------------
        {
            vec4f vf14 = load(deltaQuat);
            vec4f vf15 = vmul(vf14, vf14);
            vf15.x = vaddbc_y(vf15, vf15).x;
            vf15.x = vaddbc_z(vf15, vf15).x;
            vf15.x = vaddbc_w(vf15, vf15).x;
            float Q = vrsqrt(VF00.w, vf15.x);
            store(deltaQuat, vmulq(vf14, Q));
        }

        // --- 0x402012CC..0x40201304 : the delta from the IK work quaternion at s7+0x10 -------
        float* ikQuat = aimWork->ikQuat;                  // 402012d0 addiu s2,s7,16
        ::kernel::DivQuaternion(limitedDelta, deltaQuat,  // 402012dc jal
                                ikQuat);
        {
            vec4f vf14 = load(limitedDelta);
            vec4f vf15 = vmul(vf14, vf14);
            vf15.x = vaddbc_y(vf15, vf15).x;
            vf15.x = vaddbc_z(vf15, vf15).x;
            vf15.x = vaddbc_w(vf15, vf15).x;
            float Q = vrsqrt(VF00.w, vf15.x);
            store(limitedDelta, vmulq(vf14, Q));
        }

        {
            float halfAngle = ::kernel::iosGetACosfExact(limitedDelta[3]);
            float angle = adjustAnglePI(ps2_fadd(halfAngle, halfAngle));                 // 40201314 add.s
            const int32_t asInt = ps2_cvt_w_s(ps2_div(ps2_fmul(angle, 32768.0f), kPi));  // 40201328..38
            int32_t sh = static_cast<int32_t>(static_cast<uint32_t>(asInt) << 16);       // 40201340
            int16_t angle16 = static_cast<int16_t>(sh >> 16);                            // 40201348 sra
            ::kernel::SetQuaternionByAxisRotateV(limitedDelta, angle16, limitedDelta);
        }
        {
            vec4f vf14 = load(limitedDelta);
            vec4f vf15 = vmul(vf14, vf14);
            vf15.x = vaddbc_y(vf15, vf15).x;
            vf15.x = vaddbc_z(vf15, vf15).x;
            vf15.x = vaddbc_w(vf15, vf15).x;
            float Q = vrsqrt(VF00.w, vf15.x);
            store(limitedDelta, vmulq(vf14, Q));
        }

        float ratio;
        {
            float halfAngle = ::kernel::iosGetACosfExact(limitedDelta[3]);  // 40201370 jal
            float angle = ps2_fadd(halfAngle, halfAngle);                   // 4020137c add.s f0,f0,f0
            float speed = aimRec->rotateSpeed;                              // 40201380 lwc1 f12,8(v0)
            speed = ps2_fmul(speed, f20_degToRad);                          // 4022415c
            float total = ps2_div(angle, speed);                            // 402013a0 div.s f12,f0,f12
            float frameDelta = gcGlobal()->animeDelta;                      // 402013a8 (delay)
            ratio = ::manager::getRatioFromInterp(total, frameDelta);       // 402013a4 jal
            if (0.5f < ratio) {                                             // 402013b4/b8 c.olt.s+bc1tl
                ratio = 0.5f;                                               // 402013bc (LIKELY delay)
            }
        }

        {
            std::memcpy(blendSrc, ikQuat, 16);
            vec4f vf14 = load(deltaQuat);
            vec4f vf15 = load(blendSrc);
            vf15 = vmul(vf14, vf15);
            vf15.x = vaddbc_y(vf15, vf15).x;
            vf15.x = vaddbc_z(vf15, vf15).x;
            vf15.x = vaddbc_w(vf15, vf15).x;
            int32_t dotBits;
            std::memcpy(&dotBits, &vf15.x, 4);  // qmfc2/mtc1/swc1/lw
            if (dotBits < 0) {                  // 402013fc bgez
                vec4f vf5 = load(blendSrc);
                vec4f vf6 = qmtc2(-1.0f);
                store(blendSrc, vmulbc_x(vf5, vf6));
            }
            vec4f vf7 = qmtc2(ratio);  // 40201414/18 mfc1+qmtc2
            vec4f vf5 = load(deltaQuat);
            vec4f vf6 = load(blendSrc);
            vec4f vf8 = vsubbc_x(VF00, vf7);
            vec4f acc = vmulabc_x(vf5, vf7);
            store(ikQuat, vmaddbc_w(acc, vf6, vf8));
        }
        // --- 0x40201434..0x40201454 : normalize the IK work quaternion -----------------------
        {
            vec4f vf14 = load(ikQuat);
            vec4f vf15 = vmul(vf14, vf14);
            vf15.x = vaddbc_y(vf15, vf15).x;
            vf15.x = vaddbc_z(vf15, vf15).x;
            vf15.x = vaddbc_w(vf15, vf15).x;
            float Q = vrsqrt(VF00.w, vf15.x);
            store(ikQuat, vmulq(vf14, Q));
        }

        // --- 0x40201458..0x402014CC : fold it into the skeleton quaternion array -------------
        {
            uint32_t node = s6->nodeIndex;  // 40201458 lw v0,20(s6)
            uint8_t* quatArray =
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s6->localQuats));  // 4020145c lw v1,4(s6)
            uint8_t* slot = quatArray + (node << 4);                                            // 40201460/64 sll+addu
            vec4f vf11 = load(ikQuat);
            vec4f vf12 = load(slot);
            vec4f vf13 = quat_mul(vf12, vf11);
            store(slot, vf13);  // 40201498 sqc2 vf13,0(v0)

            uint32_t node2 = s6->nodeIndex;  // 4020149c lw v1,20(s6)
            uint8_t* quatArray2 =
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s6->localQuats));  // 402014a0 lw v0,4(s6)
            uint8_t* slot2 = quatArray2 + (node2 << 4);                                         // 402014a4/a8 sll+addu
            vec4f n14 = load(slot2);
            vec4f n15 = vmul(n14, n14);
            n15.x = vaddbc_y(n15, n15).x;
            n15.x = vaddbc_z(n15, n15).x;
            n15.x = vaddbc_w(n15, n15).x;
            float Q = vrsqrt(VF00.w, n15.x);
            store(slot2, vmulq(n14, Q));  // 402014cc sqc2 vf15,0(v1)
        }
        aimWork->aiming = 1;  // 402014d0/d8
        return;               // 402014d4 b 0x402016a0
    }

    // ===================== FADE-OUT (0x402014E0 .. 0x4020169C) ===============================
    int32_t wasAiming = aimWork->aiming;  // 40200ddc (beql delay)
    float fade;
    if (wasAiming == 0) {      // 402014e0 beql v0,zero
        fade = aimWork->fade;  // 402014e4 (LIKELY delay)
    } else {
        aimWork->fade = 1.0f;     // 402014e8..f0 (0x3F800000)
        aimWork->fadeOutTime =    // 402014fc swc1 f1,40(s7)
            aimRec->fadeOutTime;  // 402014f8 lwc1 f1,12(v1)
        fade = aimWork->fade;     // 40201500 lwc1 f1,36(s7)
    }
    float* ikQuat = aimWork->ikQuat;  // 40201510/68 (bc1f delays)
    if (!(0.0f < fade)) {             // 40201508/0c c.olt.s+bc1f
        store(ikQuat, VF00);          // 40201698 sqc2 vf0,0(v0)
        aimWork->aiming = 0;          // 4020169c sw zero,32(s7)
        return;
    }
    float fadeTime = aimWork->fadeOutTime;     // 40201514 lwc1 f2,40(s7)
    if (0.0f < fadeTime) {                     // 40201518/1c c.olt.s+bc1fl
        float step = gcGlobal()->animeDelta;   // 40201524/28
        step = ps2_div(step, fadeTime);        // 40201534 div.s
        aimWork->fade = ps2_fsub(fade, step);  // 40201538/3c sub.s+swc1
    } else {
        aimWork->fade = 0.0f;  // 40201520 (LIKELY delay)
    }
    float fade2 = aimWork->fade;  // 40201540 lwc1 f0,36(s7)
    if (!(0.0f <= fade2)) {       // 40201548/4c c.ole.s+bc1fl
        fade2 = 0.0f;             // 40201550 (LIKELY delay)
    }
    aimWork->fade = fade2;    // 40201554 swc1 f0,36(s7)
    if (!(0.0f < fade2)) {    // 40201560/64 c.olt.s+bc1f
        store(ikQuat, VF00);  // 40201698 sqc2 vf0,0(v0)
        aimWork->aiming = 0;  // 4020169c sw zero,32(s7)
        return;
    }

    {
        std::memcpy(blendSrc, ::IdentityQuaternion, 16);
        vec4f vf14 = load(ikQuat);
        vec4f vf15 = load(blendSrc);
        vf15 = vmul(vf14, vf15);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        int32_t dotBits;
        std::memcpy(&dotBits, &vf15.x, 4);  // qmfc2/mtc1/swc1/lw
        if (dotBits < 0) {                  // 402015b0 bgez
            vec4f vf5 = load(blendSrc);
            vec4f vf6 = qmtc2(-1.0f);  // 402015b8/bc/c0/c8
            store(blendSrc, vmulbc_x(vf5, vf6));
        }
        vec4f vf7 = qmtc2(fade2);  // 402015d4/d8 mfc1+qmtc2
        vec4f vf5 = load(ikQuat);
        vec4f vf6 = load(blendSrc);
        vec4f vf8 = vsubbc_x(VF00, vf7);          // 402015e4
        vec4f acc = vmulabc_x(vf5, vf7);          // 402015e8
        store(ikQuat, vmaddbc_w(acc, vf6, vf8));  // 402015ec/f0
    }
    // --- 0x402015F4..0x40201614 : normalize it -----------------------------------------------
    {
        vec4f vf14 = load(ikQuat);
        vec4f vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        float Q = vrsqrt(VF00.w, vf15.x);
        store(ikQuat, vmulq(vf14, Q));
    }
    // --- 0x40201618..0x4020168C : fold it into the skeleton quaternion array -----------------
    {
        uint32_t node = s6->nodeIndex;  // 40201618 lw v0,20(s6)
        uint8_t* quatArray =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s6->localQuats));  // 4020161c lw v1,4(s6)
        uint8_t* slot = quatArray + (node << 4);                                            // 40201620/24 sll+addu
        vec4f vf11 = load(ikQuat);
        vec4f vf12 = load(slot);
        vec4f vf13 = quat_mul(vf12, vf11);
        store(slot, vf13);  // 40201658 sqc2 vf13,0(v0)

        uint32_t node2 = s6->nodeIndex;  // 4020165c lw v1,20(s6)
        uint8_t* quatArray2 =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s6->localQuats));  // 40201660 lw v0,4(s6)
        uint8_t* slot2 = quatArray2 + (node2 << 4);                                         // 40201664/68 sll+addu
        vec4f n14 = load(slot2);
        vec4f n15 = vmul(n14, n14);
        n15.x = vaddbc_y(n15, n15).x;
        n15.x = vaddbc_z(n15, n15).x;
        n15.x = vaddbc_w(n15, n15).x;
        float Q = vrsqrt(VF00.w, n15.x);
        store(slot2, vmulq(n14, Q));  // 4020168c sqc2 vf15,0(v1)
    }
    aimWork->aiming = 0;  // 40201694 (delay of the
                          // 40201690 b to the epilogue)
}

}  // namespace gamecore
