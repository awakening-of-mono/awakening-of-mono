#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../character/character_class_struct.h"
#include "../motion/motion_ik_struct.h"

namespace manager {

void GetMotionRootIntFrame(uintptr_t out, uint32_t motionRes, int32_t frameIdx);  // 0x402353c0
//   GetMotionResourceRotAngle (0x40238960): a0=*(skelState+0x34) -> int angle/idx.
int32_t GetMotionResourceRotAngle(int32_t skelStateField);
//   GetMotionRootInfo (0x402378f8): TRUE 3-GPR ABI (prologue 0x400878f8: s2=a0,
//     s0=a1, s1=a2; f21=f12, f20=f13, f22=f14). a0=in16B, a1=out16B, a2=skel/mode.
//     (byte-identical to process_animation_ik.h's reconciled decl — shared-TU redecl.)
void GetMotionRootInfo(uint32_t a0, uint32_t a1, uint32_t a2, float f12, float f13, float f14);
void GetMotionFloatFrame(uint32_t mot, uint32_t s4, uint32_t s354, float f12);
void MultiGlobalQuaternionToRootSkeleton(float* quatArray, const float* globalQuat, int32_t skelInfo);
//   computeBoneDelta (0x40244ca0): bone-delta compute. a0=outDeltas, a1=skel1off, a2=skel1,
//     a3=skel2off, t0=skel2, t1=boneData, t2=boneCount.
void computeBoneDelta(uint32_t outDeltas, uint32_t skel1off, uint32_t skel1, uint32_t skel2off, uint32_t skel2,
                      uint32_t boneData, int32_t boneCount);
void advancedBoneBlend(uint32_t boneData, uint32_t spTop, uint32_t boneDeltaArr, uint32_t callerFrame,
                       uint32_t framePtr);

}  // namespace manager

namespace manager {

// Exact port of skelAnimTransformBlend (PREVIEW MANAGER 0x40244EE8), unnamed FUN_40244ee8
// Name invented: not in the binary
// UPGRADED: mods -- skelAnimTransformBlend is hookable
inline void skelAnimTransformBlend(std::uint32_t srcPos1,      // a0  (s5)
                                   float rootMotionScale,      // f12 (-> f22)
                                   float blendWeight,          // f13 (-> f20)
                                   float crossfadeRatio,       // f14 (-> f21)
                                   std::uint32_t srcPos2,      // a1  (s6)
                                   std::uint32_t outQuatArr,   // a2  (*(s8+0xf0))
                                   std::uint32_t motRes,       // a3  (*(s8+0xf4))
                                   std::uint32_t boneData,     // t0  (*(s8+0xf8))
                                   std::uint32_t scaleVec,     // t1  (*(s8+0xfc))
                                   std::uint32_t quatP10,      // t2  (*(s8+0x100))
                                   std::uint32_t skel2,        // t3
                                   std::uint32_t skel1,        // stk0 (-> skel1off)
                                   std::uint32_t outPosDelta,  // stk1 (s4)
                                   std::uint32_t outPos,       // stk2
                                   std::uint32_t refQuatArr,   // stk3
                                   std::int32_t modeFlag)      // stk4
{
    AOM_MOD_HOOK(skelAnimTransformBlend, srcPos1, rootMotionScale, blendWeight, crossfadeRatio, srcPos2, outQuatArr,
                 motRes, boneData, scaleVec, quatP10, skel2, skel1, outPosDelta, outPos, refQuatArr, modeFlag);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    // s7 = (skel2 ? skel2+0x50 : 0)  (40094eec/f04/f2c movn).
    std::uint32_t skel2off = (skel2 != 0) ? (skel2 + 0x50) : 0;
    // skel1off = (skel1 ? skel1+0x50 : 0)  (40094f50/f58 movz on the stk0 arg).
    std::uint32_t skel1off = (skel1 != 0) ? (skel1 + 0x50) : 0;

    // 432-byte frame (s8), in the low-4GB arena: its slots go out as 4-byte words
    // (GetMotionRootInfo, MultiGlobalQuaternionToRootSkeleton, advancedBoneBlend's a3).
    static thread_local const std::uintptr_t s_fr = ::kernel::ps2mem::createPartition(432, 0x10);
    std::uint8_t* const fr = reinterpret_cast<std::uint8_t*>(s_fr);
    std::memset(fr, 0, 432);
    float* const posDelta = reinterpret_cast<float*>(fr);
    std::uint8_t* const rootDelta = fr + 0x10;
    std::uint8_t* const rootQuat = fr + 0x10;
    std::uint8_t* const refSnapshot = fr + 0x10;
    std::uint8_t* const identityCopy = fr + 0x10;
    std::uint8_t* const rootStartPos = fr + 0x20;
    std::uint8_t* const quatP10Mtx = fr + 0x20;
    std::uint8_t* const angleScratch = fr + 0x20;
    std::uint8_t* const rootAngleQuat = fr + 0x30;
    std::uint8_t* const rootFramePos = fr + 0x30;
    std::uint8_t* const invBoneDelta = fr + 0x30;
    std::uint8_t* const rootAngleMtx = fr + 0x40;
    float* const rotatedDelta = reinterpret_cast<float*>(fr + 0x60);
    float* const quat80 = reinterpret_cast<float*>(fr + 0x80);
    float* const skel2AngleQuat = reinterpret_cast<float*>(fr + 0x90);
    std::uint8_t* const skel2AngleMtx = fr + 0xa0;
    float* const skel2AngleMtxRow1 = reinterpret_cast<float*>(fr + 0xb0);
    float* const skel2AngleMtxRow2 = reinterpret_cast<float*>(fr + 0xc0);
    float* const quatE0 = reinterpret_cast<float*>(fr + 0xe0);

    bool srcPos1nz = (srcPos1 != 0);  // s5
    bool srcPos2nz = (srcPos2 != 0);  // s6

    // 40094f6c..f7c: if (!s5 && !s6 && modeFlag==0) skip position phases.
    if (!(!(srcPos1nz || srcPos2nz || modeFlag != 0))) {
        // 40094f84: if (s7==0) zero the deltas (s8+0 and s8+0x10); else compute.
        if (skel2off == 0) {
            store(posDelta, vec4f{0, 0, 0, 0});   // 40095368 sq zero,0(s8)
            store(rootDelta, vec4f{0, 0, 0, 0});  // 40095370 sq zero,0(s3)
        } else {
            // Path A (skel1off != 0) reads skel1; path B (40095098) reads skel2.  Both build the
            // angle-axis quaternion at s8+0x30 (SetQuat scratch s8+0x80) and transform s8+0x20.
            const std::uint32_t rootSkel = (skel1off != 0) ? skel1off : skel2off;
            const std::uint32_t angleSkel = (skel1off != 0) ? skel1 : skel2;
            GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(rootStartPos), rootSkel, 0);
            int32_t fld =
                static_cast<int32_t>(ps2ptr<const ::manager::MotionKind>(static_cast<std::uint32_t>(angleSkel))
                                         ->rootRotMode);  // lw s0,52(..)
            int32_t ang = GetMotionResourceRotAngle(fld);
            if (fld != 0) {                  // beq s0,zero -> 951d4
                store(rootAngleQuat, VF00);  // sqc2 vf0,0(qOut)
                ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
                    quat80,
                    static_cast<std::int16_t>(static_cast<std::int16_t>(0 - (ang << 16 >> 16))),  // subu; sra 16
                    ::XUnitVector);                                                               // jal 0x0000f9d8
                store(rootAngleQuat, quat_mul(load(quat80), load(rootAngleQuat)));                // 40094fc4 / 40094fd4
                {
                    vec4f r0, r1, r2;
                    quat_matrix_rows(load(rootAngleQuat), r0, r1, r2);
                    store(rootAngleMtx + 0x00, r0);
                    store(rootAngleMtx + 0x10, r1);
                    store(rootAngleMtx + 0x20, r2);
                    store(rootAngleMtx + 0x30, VF00);
                    store(rootStartPos, mat4_mul_vec4(r0, r1, r2, VF00, load(rootStartPos)));
                }
            }

            // 400951d4..40095200: a0=s8+0x30, a1=s8+0x10, a2=s7, f12=*(motRes+8),
            //   f13=*(motRes+0xc), f14=f22 (our f12).
            float mf12 = ps2ptr<const ::manager::AnimationClass>(static_cast<std::uint32_t>(motRes))->animationFrame;
            float mf13 =
                ps2ptr<const ::manager::AnimationClass>(static_cast<std::uint32_t>(motRes))->pastAnimationFrame;
            GetMotionRootInfo(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(rootFramePos)),
                              static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(rootDelta)), skel2off, mf12, mf13,
                              rootMotionScale);

            // 40095204..40095340: skel2's root angle; quaternion s8+0x90 (scratch s8+0xe0), rows at
            //   s8+0xa0, applied to s8+0x30 and then s8+0x10.
            int32_t fld2 = static_cast<int32_t>(
                ps2ptr<const ::manager::MotionKind>(static_cast<std::uint32_t>(skel2))->rootRotMode);
            int32_t ang2 = GetMotionResourceRotAngle(fld2);
            if (fld2 != 0) {
                store(skel2AngleQuat, VF00);  // sqc2 vf0,0(qOut)
                ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
                    quatE0,
                    static_cast<std::int16_t>(static_cast<std::int16_t>(0 - (ang2 << 16 >> 16))),  // subu; sra 16
                    ::XUnitVector);                                                                // jal 0x0000f9d8
                store(skel2AngleQuat, quat_mul(load(quatE0), load(skel2AngleQuat)));
                {
                    vec4f r0, r1, r2;
                    quat_matrix_rows(load(skel2AngleQuat), r0, r1, r2);
                    store(skel2AngleMtx + 0x00, r0);
                    store(skel2AngleMtx + 0x10, r1);
                    store(skel2AngleMtx + 0x20, r2);
                    store(skel2AngleMtx + 0x30, VF00);
                    store(rootFramePos, mat4_mul_vec4(r0, r1, r2, VF00, load(rootFramePos)));
                }
                vec4f r0 = load(skel2AngleMtx), r1 = load(skel2AngleMtxRow1), r2 = load(skel2AngleMtxRow2);
                store(rootDelta, mat4_mul_vec4(r0, r1, r2, VF00, load(rootDelta)));
            }

            // 40095344..40095358: delta = s8+0x30 - s8+0x20 -> s8+0 (full xyzw).
            store(posDelta, vsub(load(rootFramePos), load(rootStartPos)));
        }

        // 40095374..400953b8: if (f21<1.0) lerp delta into outPosDelta; else copy.
        {
            if (crossfadeRatio < 1.0f) {          // c.olt.s f21,1.0
                vec4f w = qmtc2(crossfadeRatio);  // f21 broadcast
                vec4f d = load(posDelta);
                vec4f od = load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(outPosDelta)));
                vec4f om = vsubbc_x(VF00, w);  // .w = 1 - f21
                // 4009539C/A0 vmulabc.xyz.x / vmaddbc.xyz.w: xyz blended, vf5.w keeps d.w.
                vec4f acc = vmulabc_x(d, w);
                vec4f res = vmaddbc_w(acc, od, om);
                res.w = d.w;
                store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(outPosDelta)), res);  // sqc2 vf5,0(s4)
                store(posDelta,
                      load(ps2ptr<std::uint8_t>(
                          static_cast<std::uint32_t>(outPosDelta))));  // sq v0,0(s8) (refresh local)
            } else {
                store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(outPosDelta)), load(posDelta));  // sq v0,0(s4)
            }
        }

        // 400953bc..40095420: outPos <- s8+0x10 (delay slot, both arms); if (f20<1.0) scale
        //   outPosDelta -> s8+0 and outPos -> s8+0x10 by f20 then by scaleVec (xyz; w kept).
        {
            std::uint8_t* sv = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(scaleVec));
            store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(outPos)), load(rootDelta));  // 400953d4 sq v0,0(a0)
            if (blendWeight < 1.0f) {                                                          // c.olt.s f20,1.0
                vec4f w = qmtc2(blendWeight);
                const vec4f s = load(sv);
                vec4f d = load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(outPosDelta)));
                d = {d.x * w.x * s.x, d.y * w.x * s.y, d.z * w.x * s.z, d.w};
                store(posDelta, d);
                vec4f p = load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(outPos)));
                p = {p.x * w.x * s.x, p.y * w.x * s.y, p.z * w.x * s.z, p.w};
                store(rootDelta, p);
            }
        }

        // 40095420..400954a0: rows of quatP10 at s8+0x20..0x50; then srcPos1 += M*(s8+0) and
        //   srcPos2 += M*(s8+0x10), each through s8+0x60 (vadd.xyz).
        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatP10))), r0, r1, r2);
            store(quatP10Mtx, r0);
            store(quatP10Mtx + 0x10, r1);
            store(quatP10Mtx + 0x20, r2);
            store(quatP10Mtx + 0x30, VF00);
            if (srcPos1nz) {
                store(rotatedDelta, mat4_mul_vec4(r0, r1, r2, VF00, load(posDelta)));
                store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(srcPos1)),
                      vadd_xyz(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(srcPos1))),
                               load(rotatedDelta)));  // 400954DC
            }
            if (srcPos2nz) {
                store(rotatedDelta, mat4_mul_vec4(r0, r1, r2, VF00, load(rootDelta)));
                store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(srcPos2)),
                      vadd_xyz(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(srcPos2))),
                               load(rotatedDelta)));  // 40095520
            }
        }
    }
    // 40095528..: if (outQuatArr==0) return (no bone output).
    if (outQuatArr == 0) {
        return;  // beq v0,zero -> 4009592c
    }

    int32_t boneCount =
        ps2ptr<const ::manager::SkeletonRec>(static_cast<std::uint32_t>(boneData))->nodeCount;  // lw s1,4(v1)
    // This frame's bone arrays: 0x40095540 `subu sp,sp,boneCount*16` (boneArr) and, on the skel2 path,
    // 0x40095558 a second one below it (boneDeltaArr). Their addresses leave as 4-byte words, so the
    // frame lives in the low-4GB arena, grown to the largest bone count seen.
    static thread_local std::uintptr_t s_boneFrame = 0;
    static thread_local std::size_t s_boneFrameBytes = 0;
    const std::size_t boneFrameBytes = boneCount > 0 ? static_cast<std::size_t>(boneCount) * 32 : 0;
    if (boneFrameBytes > s_boneFrameBytes) {
        s_boneFrame = ::kernel::ps2mem::createPartition(boneFrameBytes, 0x10);
        s_boneFrameBytes = boneFrameBytes;
    }
    std::uint8_t* const boneStorage = reinterpret_cast<std::uint8_t*>(s_boneFrame);  // sp after both subtractions
    std::uint8_t* boneArr = nullptr;
    std::uint8_t* boneDeltaArr = nullptr;

    if (skel2off == 0) {
        // 40095544 `beq s7,zero` -> 400956c0..400956ec: identity (sqc2 vf0) per bone.
        if (boneCount > 0) {
            boneArr = boneStorage + static_cast<size_t>(boneCount) * 16;  // s2 = sp after the first subtraction
            for (int32_t i = 0; i < boneCount; ++i)
                store(boneArr + i * 16, VF00);
        }
    } else {
        // 40095548..4009566c: compute deltas + apply skeleton transforms.
        if (boneCount > 0) {
            boneDeltaArr = boneStorage;                                   // sp -= boneCount*16 (second)
            boneArr = boneStorage + static_cast<size_t>(boneCount) * 16;  // s2, above it
        }
        std::uint32_t bdArr = boneDeltaArr ? static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(boneDeltaArr)) : 0;
        std::uint32_t bArr = boneArr ? static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(boneArr)) : 0;

        // 4009554c..4009556c: a1 = skel1off, a2 = skel1, a3 = s7 (skel2off), t0 = skel2.
        computeBoneDelta(bdArr, skel1off, skel1, skel2off, skel2, boneData, boneCount);
        // 40095574..40095588: GetMotionFloatFrame(a0 = boneArr, a1 = s7, a2 = boneData).
        float gf12 = ps2ptr<const ::manager::AnimationClass>(static_cast<std::uint32_t>(motRes))->animationFrame;
        GetMotionFloatFrame(bArr, skel2off, boneData, gf12);
        // 4009558c `lw v1,260(s8)`: the root-angle quaternion is skel2's.
        int32_t fld3 =
            static_cast<int32_t>(ps2ptr<const ::manager::MotionKind>(static_cast<std::uint32_t>(skel2))->rootRotMode);
        int32_t ang3 = GetMotionResourceRotAngle(fld3);
        if (fld3 != 0) {
            store(rootQuat, VF00);  // sqc2 vf0,0(qOut)
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
                reinterpret_cast<float*>(angleScratch),
                static_cast<std::int16_t>(static_cast<std::int16_t>(0 - (ang3 << 16 >> 16))),  // subu; sra 16
                ::XUnitVector);                                                                // jal 0x0000f9d8
            store(rootQuat, quat_mul(load(angleScratch), load(rootQuat)));  // s8+0x10 quat, s8+0x20 scratch
            MultiGlobalQuaternionToRootSkeleton(::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(bArr)),
                                                reinterpret_cast<const float*>(rootQuat),
                                                static_cast<int32_t>(boneData));
        }

        if (modeFlag == 0) {
            // 40095638..400956b4: direct per-bone quat multiply.
            if (boneCount > 0) {
                for (int32_t i = 0; i < boneCount; ++i) {
                    // 40095660/64 vsubbc.x.w + vmulbc.xyz.x: conjugate (xyz * -1, w kept) -> s8+0x30.
                    vec4f bd = load(boneDeltaArr + i * 16);
                    vec4f neg = {-bd.x, -bd.y, -bd.z, bd.w};
                    store(invBoneDelta, neg);
                    // boneArr[i] = quat_mul(boneArr[i], neg).
                    store(boneArr + i * 16, quat_mul(load(boneArr + i * 16), load(invBoneDelta)));
                }
            }
        } else {
            // 4009561c..4009562c: a1 = sp (the delta array, lowest), a2 = s2 (the bone array),
            //   a3 = s8 (this frame), t0 = outQuatArr.
            advancedBoneBlend(boneData, bdArr, bArr, static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(fr)),
                              outQuatArr);
        }
    }

    // 400956ec..400957ec: quaternion slerp (f21<1.0) or copy (>=1.0) into refQuatArr.
    {
        std::uint8_t* ref = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(refQuatArr));
        if (crossfadeRatio < 1.0f) {  // c.olt.s f21,1.0  (400956f4)
            if (boneCount > 0) {
                for (int32_t i = 0; i < boneCount; ++i) {
                    std::uint8_t* bptr = boneArr + i * 16;  // a1 = boneArr cursor
                    std::uint8_t* rptr = ref + i * 16;      // a0 = refQuatArr cursor
                    std::memcpy(refSnapshot, rptr, 16);     // 40095720/24 lq ref -> sq 16(s8)
                    // dot4(bone, snapshot); the sign test is bgez on its BITS (40095748..50).
                    vec4f bq = load(bptr);
                    vec4f rq = load(refSnapshot);
                    float dot = bq.x * rq.x + bq.y * rq.y + bq.z * rq.z + bq.w * rq.w;
                    std::uint32_t dotBits;
                    std::memcpy(&dotBits, &dot, 4);
                    if (static_cast<std::int32_t>(dotBits) < 0) {
                        rq = {-rq.x, -rq.y, -rq.z, -rq.w};  // vmulbc.xyzw.x by -1
                        store(refSnapshot, rq);             // 40095764 sqc2 vf5,0(a2)
                    }
                    // blend = bone*f21 + ref*(1-f21) -> ref  (40095768..40095784)
                    vec4f w = qmtc2(crossfadeRatio);
                    vec4f om = vsubbc_x(VF00, w);  // .w = 1 - f21
                    vec4f acc = vmulabc_x(bq, w);
                    vec4f res = vmaddbc_w(acc, rq, om);
                    // normalize  (40095788..400957a8)
                    float len2 = res.x * res.x + res.y * res.y + res.z * res.z + res.w * res.w;
                    float q = vrsqrt(1.0f, len2);
                    res = {res.x * q, res.y * q, res.z * q, res.w * q};
                    store(rptr, res);         // sqc2 vf15,0(a0=ref)
                    store(bptr, load(rptr));  // sq v0,0(a1=bone)
                }
            }
        } else {
            // 400957c8..400957e8: copy boneArr[i] -> refQuatArr[i].
            for (int32_t i = 0; i < boneCount; ++i) {
                std::memcpy(ref + i * 16, boneArr + i * 16, 16);
            }
        }
    }

    // 400957ec..400958c8: if (f20<1.0) blend each refQuat toward the identity by f20,
    //   normalize, into boneArr (40095828 a1 = ref source, 4009582c a0 = bone dest).
    if (blendWeight < 1.0f && boneCount > 0) {
        const std::uint8_t* up = reinterpret_cast<const std::uint8_t*>(::IdentityQuaternion);  // t2
        std::uint8_t* ref = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(refQuatArr));
        for (int32_t i = 0; i < boneCount; ++i) {
            std::uint8_t* bptr = ref + i * 16;      // a1 cursor (source)
            std::uint8_t* rptr = boneArr + i * 16;  // a0 cursor (destination)
            std::memcpy(identityCopy, up, 16);      // sq v1,16(s8) (axis snapshot)
            vec4f axis = load(identityCopy);
            vec4f bq = load(bptr);
            float dot = bq.x * axis.x + bq.y * axis.y + bq.z * axis.z + bq.w * axis.w;
            std::uint32_t dotBits;
            std::memcpy(&dotBits, &dot, 4);  // 40095858 lw / 5c bgez
            if (static_cast<std::int32_t>(dotBits) < 0) {
                axis = {-axis.x, -axis.y, -axis.z, -axis.w};  // vmulbc.x by -1 (t1=0xbf80)
                store(identityCopy, axis);
            }
            vec4f w = qmtc2(blendWeight);
            vec4f om = vsubbc_x(VF00, w);
            vec4f acc = vmulabc_x(bq, w);
            vec4f res = vmaddbc_w(acc, axis, om);
            float len2 = res.x * res.x + res.y * res.y + res.z * res.z + res.w * res.w;
            float q = vrsqrt(1.0f, len2);
            res = {res.x * q, res.y * q, res.z * q, res.w * q};
            store(rptr, res);
        }
    }

    // 400958c8..40095928: final per-bone quat multiply outQuatArr[i] = quat_mul(boneArr[i], outQuatArr[i]).
    if (boneCount > 0) {
        std::uint8_t* out = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(outQuatArr));
        for (int32_t i = 0; i < boneCount; ++i) {
            store(out + i * 16, quat_mul(load(boneArr + i * 16), load(out + i * 16)));
        }
    }
}

}  // namespace manager
