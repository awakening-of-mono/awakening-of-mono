#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/quaternion.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../character/control_def_rec_struct.h"
#include "../motion/motion_ik_struct.h"

namespace manager {
void GetMotionRootIntFrame(std::uintptr_t out, std::uint32_t motionRes, std::int32_t frameIdx);
std::int32_t GetMotionResourceRotAngle(std::int32_t type);
void GetMotionRootInfo(std::uint32_t scratch, std::uint32_t outDelta, std::uint32_t motionRes, float frame,
                       float prevFrame, float scale);
void computeBoneDelta(std::uint32_t outArr, std::uint32_t motionRes1, std::uint32_t structA, std::uint32_t motionRes2,
                      std::uint32_t structB, std::uint32_t boneData, std::int32_t frameParam);
void GetMotionFloatFrame(std::uint32_t out, std::uint32_t motionRes, std::uint32_t chainData, float frame);
void MultiGlobalQuaternionToRootSkeleton(float* quatArray, const float* globalQuat, std::int32_t skelInfo);
void GetMotionMatrix(std::int32_t qdata, std::int32_t pdata, std::int32_t motion, std::int32_t param, std::uint8_t* pos,
                     std::uint8_t* rot);
void GetMultiLocalizeMatrix(float* outMatrices, const float* inMatrices, std::int32_t count);
}  // namespace manager
namespace kernel {
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle, const float* axis);
inline void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);
}  // namespace kernel

namespace manager {

void concatBoneMatricesRecursive(std::uint8_t* p480, std::uint8_t* flagArr, std::uint8_t* skel, std::int32_t boneIdx,
                                 std::uint8_t* s3mat, std::uint8_t* s0mat);
void fitSkeletonBoneRecursive(std::uint8_t* skel, std::int32_t boneIdx, std::uint8_t* xforms, std::uint8_t* flags,
                              std::uint8_t* quats, std::uint8_t* posArr, std::uint8_t* yAxisArr,
                              std::uint8_t* deltaQuats, std::uint8_t* frameQuats, std::uint8_t* refQuats,
                              std::int32_t walkParents);

// ---------------------------------------------------------------------------
// VU0 micro-ops reproduced verbatim from the disasm (broadcast fields restored).
// ---------------------------------------------------------------------------
namespace skelbone_detail {
using vu0::vec4f;
using vu0::vec4i;
using vu0::load;
using vu0::store;
using vu0::load_i;
using vu0::store_i;
using vu0::VF00;

}  // namespace skelbone_detail

// Exact port of skelBoneHierarchyTransform (RETAIL MANAGER 0x4024AC80)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40245BB8 -- the per-bone fit moves to fitSkeletonBoneRecursive (a tree walk from bone 0); flags are bytes
// UPGRADED: mods -- skelBoneHierarchyTransform is hookable
inline void skelBoneHierarchyTransform(float f12, float f13, float f14, std::uint8_t* a0, std::uint8_t* a1,
                                       std::uint8_t* a2, std::uint8_t* a3, std::uint8_t* unusedT0, std::uint8_t* t1,
                                       std::uint8_t** t2, std::uint8_t* t3, std::uint8_t* unusedSp736,
                                       std::uint8_t* sp744, std::int32_t sp752) {
    AOM_MOD_HOOK(skelBoneHierarchyTransform, f12, f13, f14, a0, a1, a2, a3, unusedT0, t1, t2, t3, unusedSp736, sp744,
                 sp752);
    using namespace skelbone_detail;
    using vu0::vec4f;
    using vu0::vec4i;
    using vu0::load;
    using vu0::store;
    using vu0::load_i;
    using vu0::store_i;

    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(768, 0x10);
    std::uint8_t* const frame = reinterpret_cast<std::uint8_t*>(s_frame);
    std::memset(frame, 0, 768);
    // The binary's variable-length stack arrays, kept in the arena (grown, never shrunk) so each
    // address fits a word.
    static thread_local std::uintptr_t s_arr[7] = {};
    static thread_local std::size_t s_arrCap[7] = {};
    std::uint8_t* stack = frame;
    std::uint8_t *sl480 = nullptr, *sl484 = nullptr, *sl488 = nullptr, *sl492 = nullptr;
    std::uint8_t *sl496 = nullptr, *sl500 = nullptr;

    sl496 = reinterpret_cast<std::uint8_t*>(t2);
    // t2 is &AdditionMotion::curAnimation of the caller's slot.
    const ::manager::AdditionMotion* const addMot =
        reinterpret_cast<const ::manager::AdditionMotion*>(sl496 - offsetof(::manager::AdditionMotion, curAnimation));
    std::uint8_t* curAnim =
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(*::kernel::ps2mem::ps2ptr<std::uint32_t>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(t2)))));  // lw s4,0(t2)
    sl480 = a0;
    sl484 = a1;
    sl488 = a3;
    sl492 = t1;
    std::uint8_t* skel = a2;
    std::uint8_t* rootDelta = t3;
    const float rootDeltaWeight = f12;
    const float blendWeight = f13;
    const float scaleFactor = f14;
    const float one = 1.0f;

    // ---- resolve s5 (additional-motion source) ----
    std::uint8_t* srcAnim = nullptr;
    std::uint8_t* curMotionRes = curAnim + 80;
    {
        using ::kernel::ps2mem::ps2ptr;
        extern int32_t DldSysUndefSymbol;
        const std::uint32_t ref = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(curAnim)) + 40u;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            srcAnim = reinterpret_cast<std::uint8_t*>(
                static_cast<std::uintptr_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                            tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize));
    }

    std::uint8_t* s5p80 = (srcAnim != nullptr) ? (srcAnim + 80) : nullptr;
    sl500 = s5p80;
    std::uint8_t* s3 = nullptr;
    std::uint8_t* s1 = nullptr;

    // ---- first / alternate root-quat block ----
    if (s5p80 != nullptr) {
        ::manager::GetMotionRootIntFrame(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(stack + 16)),
                                         static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(s5p80)), 0);
        std::uint8_t* rotType = reinterpret_cast<std::uint8_t*>(
            static_cast<std::uintptr_t>(*reinterpret_cast<const std::uint32_t*>(srcAnim + 52)));
        s1 = stack + 16;
        std::int32_t rotAngle =
            ::manager::GetMotionResourceRotAngle(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(rotType)));
        if (rotType != nullptr) {
            store(stack + 32, VF00);
            std::int32_t negAngle = -(rotAngle << 16) >> 16;
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(stack + 112),
                                                                 static_cast<std::int16_t>(negAngle), ::XUnitVector);
            store(stack + 32, vu0::quat_mul(load(stack + 112), load(stack + 32)));
            vec4f r0, r1, r2;
            vu0::quat_matrix_rows(load(stack + 32), r0, r1, r2);
            store(stack + 48, r0);
            store(stack + 48 + 16, r1);
            store(stack + 48 + 32, r2);
            store(stack + 96, VF00);
            store(s1, vu0::mat4_mul_vec4(load(stack + 48), load(stack + 48 + 16), load(stack + 48 + 32),
                                         load(stack + 48 + 48), load(s1)));
        }
    } else {
        ::manager::GetMotionRootIntFrame(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(stack + 16)),
                                         static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(curMotionRes)), 0);
        std::uint8_t* rotType = reinterpret_cast<std::uint8_t*>(
            static_cast<std::uintptr_t>(*reinterpret_cast<const std::uint32_t*>(curAnim + 52)));
        s1 = stack + 16;
        std::int32_t rotAngle =
            ::manager::GetMotionResourceRotAngle(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(rotType)));
        if (rotType != nullptr) {
            store(stack + 32, VF00);
            std::int32_t negAngle = -(rotAngle << 16) >> 16;
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(stack + 112),
                                                                 static_cast<std::int16_t>(negAngle), ::XUnitVector);
            store(stack + 32, vu0::quat_mul(load(stack + 112), load(stack + 32)));
            vec4f r0, r1, r2;
            vu0::quat_matrix_rows(load(stack + 32), r0, r1, r2);
            store(stack + 48, r0);
            store(stack + 48 + 16, r1);
            store(stack + 48 + 32, r2);
            store(stack + 96, VF00);
            store(s1, vu0::mat4_mul_vec4(load(stack + 48), load(stack + 48 + 16), load(stack + 48 + 32),
                                         load(stack + 48 + 48), load(s1)));
        }
    }

    // ---- third root block ----
    {
        float rfx = addMot->animationFrame;
        float rfy = addMot->pastAnimationFrame;
        s3 = stack + 32;
        s1 = stack + 48;
        ::manager::GetMotionRootInfo(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(stack + 32)),
                                     static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(stack + 48)),
                                     static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(curMotionRes)), rfx,
                                     rfy, one);
        std::uint8_t* rotType = reinterpret_cast<std::uint8_t*>(
            static_cast<std::uintptr_t>(*reinterpret_cast<const std::uint32_t*>(curAnim + 52)));
        std::int32_t rotAngle =
            ::manager::GetMotionResourceRotAngle(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(rotType)));
        if (rotType != nullptr) {
            store(stack + 128, VF00);
            std::int32_t negAngle = -(rotAngle << 16) >> 16;
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(stack + 208),
                                                                 static_cast<std::int16_t>(negAngle), ::XUnitVector);
            store(stack + 128, vu0::quat_mul(load(stack + 208), load(stack + 128)));
            vec4f r0, r1, r2;
            vu0::quat_matrix_rows(load(stack + 128), r0, r1, r2);
            store(stack + 144, r0);
            store(stack + 144 + 16, r1);
            store(stack + 144 + 32, r2);
            store(stack + 192, VF00);
            store(s3, vu0::mat4_mul_vec4(load(stack + 144), load(stack + 144 + 16), load(stack + 144 + 32),
                                         load(stack + 144 + 48), load(s3)));
            store(s1, vu0::mat4_mul_vec4(load(stack + 144), load(stack + 144 + 16), load(stack + 144 + 32),
                                         load(stack + 144 + 48), load(s1)));
        }
    }

    // ---- blend root delta ----
    {
        vec4f vf5 = load(stack + 32);
        vec4f vf6 = load(stack + 16);
        vec4f vf7 = vu0::vsub(vf5, vf6);
        store(stack, vf7);
        if (blendWeight < one) {
            vf7.x = blendWeight;
            vec4f a = load(stack);
            vec4f b = load(rootDelta);
            float w8 = VF00.w - vf7.x;  // 1 - f20
            vec4f r;
            r.x = a.x * vf7.x + b.x * w8;
            r.y = a.y * vf7.x + b.y * w8;
            r.z = a.z * vf7.x + b.z * w8;
            r.w = a.w;
            store(rootDelta, r);
            store(stack, r);
        } else {
            store(rootDelta, vf7);
        }
        if (rootDeltaWeight < one) {
            vec4f vf5b = load(rootDelta);
            vf5b.x *= rootDeltaWeight;
            vf5b.y *= rootDeltaWeight;
            vf5b.z *= rootDeltaWeight;
            store(stack, vf5b);
        }
        vec4f vf5c = load(stack);
        vec4f vf6c = load(sl488);
        vf5c.x *= vf6c.x;
        vf5c.y *= vf6c.y;
        vf5c.z *= vf6c.z;
        store(stack, vf5c);
    }

    // early exit
    if (reinterpret_cast<std::intptr_t>(curAnim) == -80)
        return;

    // ---- per-bone arrays (the binary's variable-length stack arrays) ----
    const std::int32_t boneCount =
        reinterpret_cast<const ::manager::SkeletonRec*>(skel)->nodeCount;  // 4024b1c4 lw s1,4(s6)
    auto arena = [](int k, std::size_t bytes) -> std::uint8_t* {
        if (bytes < 16)
            bytes = 16;
        if (bytes > s_arrCap[k]) {
            s_arr[k] = ::kernel::ps2mem::createPartition(bytes, 0x10);
            s_arrCap[k] = bytes;
        }
        std::memset(reinterpret_cast<void*>(s_arr[k]), 0, bytes);
        return reinterpret_cast<std::uint8_t*>(s_arr[k]);
    };
    std::uint8_t* const array1 = arena(0, static_cast<std::size_t>(boneCount > 0 ? boneCount : 0) * 16);  // 284(s8)
    ::manager::computeBoneDelta(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(array1)),
                                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(sl500)),
                                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(srcAnim)),
                                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(curMotionRes)),
                                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(curAnim)),
                                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(skel)), boneCount);
    std::uint8_t* const array2 = arena(1, static_cast<std::size_t>(boneCount > 0 ? boneCount : 0) * 16);  // s5
    ::manager::GetMotionFloatFrame(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(array2)),
                                   static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(curMotionRes)),
                                   static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(skel)),
                                   addMot->animationFrame);
    const std::int32_t s2count = boneCount - 1;

    {
        std::uint8_t* rotType = reinterpret_cast<std::uint8_t*>(
            static_cast<std::uintptr_t>(*reinterpret_cast<const std::uint32_t*>(curAnim + 52)));
        std::int32_t rotAngle =
            ::manager::GetMotionResourceRotAngle(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(rotType)));
        if (rotType != nullptr) {
            store(stack + 16, VF00);
            std::int32_t negAngle = -(rotAngle << 16) >> 16;
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(stack + 32),
                                                                 static_cast<std::int16_t>(negAngle), ::XUnitVector);
            store(stack + 16, vu0::quat_mul(load(stack + 32), load(stack + 16)));
            ::manager::MultiGlobalQuaternionToRootSkeleton(  // 4024b29c a0 = s5, the sampled frame
                reinterpret_cast<float*>(array2), reinterpret_cast<const float*>(stack + 16),
                static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(skel))));
        }
    }

    if (blendWeight < one) {
        // Blend the incoming pose (sp744) toward the sampled frame, writing both back.
        std::uint8_t* inQuat = sp744;
        std::uint8_t* sampledQuat = array2;
        std::uint8_t* const tmp = stack + 48;
        for (std::int32_t i = s2count; i != -1; --i) {
            store_i(tmp, load_i(reinterpret_cast<void*>(inQuat)));
            vec4f vf14 = load(sampledQuat);
            vec4f vf15 = load(tmp);
            float dot = vf14.x * vf15.x + vf14.y * vf15.y + vf14.z * vf15.z + vf14.w * vf15.w;
            *reinterpret_cast<float*>(stack + 520) = dot;
            if (*reinterpret_cast<std::int32_t*>(stack + 520) < 0) {
                vec4f n = load(tmp);
                n.x = -n.x;
                n.y = -n.y;
                n.z = -n.z;
                n.w = -n.w;
                store(tmp, n);
            }
            float w8 = VF00.w - blendWeight;
            vec4f vf5 = load(sampledQuat);
            vec4f vf6 = load(tmp);
            vec4f vf9 = {vf5.x * blendWeight + vf6.x * w8, vf5.y * blendWeight + vf6.y * w8,
                         vf5.z * blendWeight + vf6.z * w8, vf5.w * blendWeight + vf6.w * w8};
            store(inQuat, vf9);
            store(inQuat, vu0::vmulq(vf9, ::vu0::vrsqrt(1.0f, vu0::dot4(vf9, vf9))));
            store_i(sampledQuat, load_i(reinterpret_cast<void*>(inQuat)));
            inQuat += 16;
            sampledQuat += 16;
        }
    } else {
        // 4024b390..a8: copy the sampled frame into sp744.
        std::uint8_t* v1src = array2;
        std::uint8_t* a0dst = sp744;
        for (std::int32_t i = boneCount - 1; i != -1; --i) {
            store_i(a0dst, load_i(v1src));
            v1src += 16;
            a0dst += 16;
        }
    }

    // ---- matrix arrays + global-transform passes ----
    const std::int32_t finalCount =
        reinterpret_cast<const ::manager::SkeletonRec*>(skel)->nodeCount;  // 4024b3ac lw s0,4(s6)
    const std::size_t fc = static_cast<std::size_t>(finalCount > 0 ? finalCount : 0);
    std::uint8_t* const array3 = arena(2, fc * 16);  // s4: bone origins
    std::uint8_t* const array4 = arena(3, fc * 16);  // s3: bone Y axes
    std::uint8_t* const motMat = arena(5, fc * 64);  // s1
    const std::int32_t s1count = finalCount - 1;

    {
        vec4f vf5 = load(sl488);
        vf5.x *= scaleFactor;
        vf5.y *= scaleFactor;
        vf5.z *= scaleFactor;
        store(stack + 48, vf5);
    }
    ::manager::GetMotionMatrix(  // 4024b40c: a3 = the sampled frame, t0 = the root delta, t1 = the scale
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(motMat))), 0,
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(skel))),
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(array2))), stack,
        stack + 48);

    {
        std::uint8_t* originOut = array3;
        std::uint8_t* yAxisOut = array4;
        std::uint8_t* boneMat = motMat;
        for (std::int32_t i = s1count; i != -1; --i) {
            store(originOut, vu0::mat4_mul_vec4(load(boneMat), load(boneMat + 16), load(boneMat + 32),
                                                load(boneMat + 48), load(::ZeroPoint)));
            store(yAxisOut, vu0::mat4_mul_vec4(load(boneMat), load(boneMat + 16), load(boneMat + 32),
                                               load(boneMat + 48), load(::YUnitVector)));
            originOut += 16;
            yAxisOut += 16;
            boneMat += 64;
        }
    }

    ::manager::GetMotionMatrix(  // 4024b4cc: the delta pose at the origin
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(motMat))), 0,
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(skel))),
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(array1))),
        reinterpret_cast<std::uint8_t*>(const_cast<float*>(::ZeroPoint)), stack + 48);
    ::manager::GetMultiLocalizeMatrix(reinterpret_cast<float*>(motMat), reinterpret_cast<const float*>(motMat),
                                      finalCount);

    {
        std::uint8_t* originOut = array3;
        std::uint8_t* yAxisOut = array4;
        std::uint8_t* boneMat = motMat;
        for (std::int32_t i = s1count; i != -1; --i) {
            store(originOut, vu0::mat4_mul_vec4(load(boneMat), load(boneMat + 16), load(boneMat + 32),
                                                load(boneMat + 48), load(originOut)));
            store(yAxisOut, vu0::mat4_mul_vec4(load(boneMat), load(boneMat + 16), load(boneMat + 32),
                                               load(boneMat + 48), load(yAxisOut)));
            originOut += 16;
            yAxisOut += 16;
            boneMat += 64;
        }
    }

    // ---- per-bone byte flags, then the tree walk from bone 0 ----
    std::uint8_t* const flags = arena(6, static_cast<std::size_t>(((finalCount + 15) >> 4) << 4));
    for (std::int32_t i = 0; i < finalCount; ++i)
        flags[i] = 1;
    fitSkeletonBoneRecursive(skel, 0, sl480, flags, sl484, array3, array4, array1, array2, sl492, sp752);  // 4024b5d0
}

// Exact port of concatBoneMatricesRecursive (RETAIL MANAGER 0x4024BCF0), unnamed FUN_40247588
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40247588 -- the visited flags are bytes (preview words)
// UPGRADED: mods -- concatBoneMatricesRecursive is hookable
void concatBoneMatricesRecursive(std::uint8_t* p480, std::uint8_t* flagArr, std::uint8_t* skel, std::int32_t boneIdx,
                                 std::uint8_t* s3mat, std::uint8_t* s0mat) {
    AOM_MOD_HOOK(concatBoneMatricesRecursive, p480, flagArr, skel, boneIdx, s3mat, s0mat);
    using namespace skelbone_detail;
    std::uint8_t* boneTab = ::kernel::ps2mem::ps2ptr<std::uint8_t>(
        reinterpret_cast<const ::manager::SkeletonRec*>(skel)->nodes);  // lw v1,8(s5)
    std::int32_t off = boneIdx << 6;                                    // sll v0,t2,6
    std::uint8_t* entry = boneTab + off;                                // v1 = v0 + boneTab
    std::uint8_t* mat = p480 + off;                                     // v0 = v0 + s3(p480)

    // sp0 = s3mat * mat ; mat = s0mat * sp0   (column-major 4x4 concat)
    alignas(16) float sp0[4][4];
    store(sp0[0], vu0::mat4_mul_vec4(load(s3mat), load(s3mat + 16), load(s3mat + 32), load(s3mat + 48), load(mat + 0)));
    store(sp0[1],
          vu0::mat4_mul_vec4(load(s3mat), load(s3mat + 16), load(s3mat + 32), load(s3mat + 48), load(mat + 16)));
    store(sp0[2],
          vu0::mat4_mul_vec4(load(s3mat), load(s3mat + 16), load(s3mat + 32), load(s3mat + 48), load(mat + 32)));
    store(sp0[3],
          vu0::mat4_mul_vec4(load(s3mat), load(s3mat + 16), load(s3mat + 32), load(s3mat + 48), load(mat + 48)));
    store(mat + 0, vu0::mat4_mul_vec4(load(s0mat), load(s0mat + 16), load(s0mat + 32), load(s0mat + 48), load(sp0[0])));
    store(mat + 16,
          vu0::mat4_mul_vec4(load(s0mat), load(s0mat + 16), load(s0mat + 32), load(s0mat + 48), load(sp0[1])));
    store(mat + 32,
          vu0::mat4_mul_vec4(load(s0mat), load(s0mat + 16), load(s0mat + 32), load(s0mat + 48), load(sp0[2])));
    store(mat + 48,
          vu0::mat4_mul_vec4(load(s0mat), load(s0mat + 16), load(s0mat + 32), load(s0mat + 48), load(sp0[3])));

    std::int32_t childA = reinterpret_cast<const ::manager::SkeletonNode*>(entry)->firstChild;   // s2
    std::int32_t childB = reinterpret_cast<const ::manager::SkeletonNode*>(entry)->nextSibling;  // t3
    flagArr[boneIdx] = 0;  // 4024be2c sb zero,0(t2)

    if (childB >= 0)                                                             // bltz t3 -> skip
        concatBoneMatricesRecursive(p480, flagArr, skel, childB, s3mat, s0mat);  // jal (a3=t3)
    if (childA >= 0)                                                             // bltz s2 -> skip
        concatBoneMatricesRecursive(p480, flagArr, skel, childA, s3mat, s0mat);  // jal (a3=s2)
}

// Exact port of fitSkeletonBoneRecursive (RETAIL MANAGER 0x4024A2E8), unnamed FUN_4024a2e8 -- retail-only
// Name invented: not in the binary
// The per-bone fit of skelBoneHierarchyTransform; recurses into the bone's child, then its sibling.
void fitSkeletonBoneRecursive(std::uint8_t* skel, std::int32_t boneIdx, std::uint8_t* xforms, std::uint8_t* flags,
                              std::uint8_t* quats, std::uint8_t* posArr, std::uint8_t* yAxisArr,
                              std::uint8_t* deltaQuats, std::uint8_t* frameQuats, std::uint8_t* refQuats,
                              std::int32_t walkParents) {
    using namespace skelbone_detail;
    using vu0::vec4f;
    alignas(16) std::uint8_t fr[352];
    std::uint8_t* const toBone = fr + 32;   // sp+32
    std::uint8_t* const boneDir = fr + 48;  // sp+48
    std::uint8_t* const q = fr + 64;        // sp+64
    std::uint8_t* const cur = fr + 80;      // sp+80, the bone matrix
    std::uint8_t* const pos = fr + 128;     // sp+128
    std::uint8_t* const orig = fr + 144;    // sp+144, the bone matrix before the fit
    std::uint8_t* const inv = fr + 208;     // sp+208 (s4)
    std::uint8_t* const zAxis = fr + 272;   // sp+272
    alignas(16) std::uint8_t tmpA[64];      // sp+288 (s7)
    alignas(16) std::uint8_t tmpB[64];      // sp+352 (s6)

    auto table = [skel]() {
        return reinterpret_cast<std::uint8_t*>(
            static_cast<std::uintptr_t>(reinterpret_cast<const ::manager::SkeletonRec*>(skel)->nodes));
    };
    auto field = [&](std::int32_t bone, int off) {
        return *reinterpret_cast<const std::int32_t*>(table() + (bone << 6) + off);
    };
    auto normXyz = [](std::uint8_t* v) {
        return vu0::vmove_xyz(load(v), vu0::vmulq(load(v), ::vu0::vrsqrt(1.0f, vu0::dot3(load(v), load(v)))));
    };
    // transpose of the 3x3, translation -R^T*t, w = 1 (pextlw/pcpyld)
    auto inverse = [](const std::uint8_t* m, std::uint8_t* out) {
        vec4f row0 = load(m + 0);
        vec4f row1 = load(m + 16);
        vec4f row2 = load(m + 32);
        vec4f row3 = load(m + 48);
        vec4f vf28 = {-row3.x, -row3.y, -row3.z, 0.0f};
        vec4f tRow0 = {row0.x, row1.x, row2.x, 0.0f};
        vec4f tRow1 = {row0.y, row1.y, row2.y, 0.0f};
        vec4f tRow2 = {row0.z, row1.z, row2.z, 0.0f};
        vec4f vf29;
        vf29.x = tRow0.x * vf28.x + tRow1.x * vf28.y + tRow2.x * vf28.z;
        vf29.y = tRow0.y * vf28.x + tRow1.y * vf28.y + tRow2.y * vf28.z;
        vf29.z = tRow0.z * vf28.x + tRow1.z * vf28.y + tRow2.z * vf28.z;
        vf29.w = 1.0f;
        store(out + 0, tRow0);
        store(out + 16, tRow1);
        store(out + 32, tRow2);
        store(out + 48, vf29);
    };
    // out = a * b, column by column.
    auto matMul = [](const std::uint8_t* a, const std::uint8_t* b, std::uint8_t* out) {
        alignas(16) std::uint8_t r[64];
        for (int c = 0; c < 4; ++c)
            store(r + c * 16, vu0::mat4_mul_vec4(load(a), load(a + 16), load(a + 32), load(a + 48), load(b + c * 16)));
        std::memcpy(out, r, 64);
    };
    auto quatToMatrix = [&](const std::uint8_t* qsrc, std::uint8_t* dst) {
        vec4f r0, r1, r2;
        vu0::quat_matrix_rows(load(qsrc), r0, r1, r2);
        store(dst, r0);
        store(dst + 16, r1);
        store(dst + 32, r2);
        vec4f p = load(pos);
        p.w = VF00.w;
        store(dst + 48, p);
    };

    const std::int32_t curOff = boneIdx << 6;  // 436(sp)
    std::int32_t best = -1;                    // 432(sp)

    // The child whose rest direction is closest to -Z.
    std::int32_t c = field(boneIdx, 48);
    if (c >= 0) {
        float bestAngle = __builtin_bit_cast(float, 0x40490fdau);
        best = c;
        for (; c >= 0; c = field(c, 52)) {
            store(q, normXyz(table() + (c << 6) + 16));
            vec4f tv = load(::ZUnitVectorInv);
            vec4f nv = load(q);
            const float ang = ::kernel::iosGetACosfExact(tv.x * nv.x + tv.y * nv.y + tv.z * nv.z);
            if (ang < bestAngle) {
                bestAngle = ang;
                best = c;
            }
        }
    }

    std::uint8_t* const self = xforms + curOff;  // s2
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(orig), *reinterpret_cast<const ::kernel::Mat4*>(self));
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(cur), *reinterpret_cast<const ::kernel::Mat4*>(self));
    if (flags[boneIdx] != 0)
        store(pos, vu0::mat4_mul_vec4(load(cur), load(cur + 16), load(cur + 32), load(cur + 48),
                                      load(posArr + (boneIdx << 4))));

    if (best >= 0) {
        if (flags[boneIdx] != 0) {
            inverse(cur, inv);
            std::uint8_t* const bm = xforms + (best << 6);
            store(toBone, vu0::mat4_mul_vec4(load(bm), load(bm + 16), load(bm + 32), load(bm + 48),
                                             load(posArr + (best << 4))));
            store(toBone, vu0::mat4_mul_vec4(load(inv), load(inv + 16), load(inv + 32), load(inv + 48), load(toBone)));
            store(toBone, normXyz(toBone));
            store(boneDir, normXyz(table() + (best << 6) + 16));
            ::kernel::GetDifferencialQuaternionWithNoRegularize(reinterpret_cast<float*>(q),
                                                                reinterpret_cast<const float*>(toBone),
                                                                reinterpret_cast<const float*>(boneDir), ::YUnitVector);
            {  // rotated Z axis of the quaternion (vmr32 / vsubbc / vaddbc chain)
                vec4f qq = load(q);
                vec4f vf5 = {qq.x * qq.x, qq.y * qq.y, qq.z * qq.z, qq.w * qq.w};
                vec4f vf6a = {qq.y, qq.z, qq.w, qq.x};
                vec4f vf7 = {vf6a.x * qq.x, vf6a.y * qq.y, vf6a.z * qq.z, vf6a.w * qq.w};
                vec4f vf6 = {vf6a.y, vf6a.z, vf6a.w, vf6a.x};
                vec4f vf8 = {vf6.x * qq.x, vf6.y * qq.y, vf6.z * qq.z, vf6.w * qq.w};
                vf6.z = VF00.z - vf5.x;
                vf6.z = vf6.z - vf5.y;
                vf6.y = vf7.y + vf7.w;
                vf6.x = vf8.x - vf8.y;
                vf6.w = VF00.w - VF00.w;
                const float two = VF00.w + VF00.w;
                vf6.x *= two;
                vf6.y *= two;
                vf6.z *= two;
                vf6.z += VF00.w;
                store(zAxis, vf6);
            }
            ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(q), reinterpret_cast<const float*>(zAxis),
                                               reinterpret_cast<const float*>(yAxisArr + (boneIdx << 4)));
            store(q, vu0::vmulq(load(q), ::vu0::vrsqrt(1.0f, vu0::dot4(load(q), load(q)))));
            std::uint8_t* const qd = quats + (boneIdx << 4);
            store(qd, vu0::quat_mul(load(q), load(qd)));
            quatToMatrix(qd, self);

            if (walkParents != 0) {  // 4024a6f4 lw a0,560(sp)
                // Re-parent the other children under the fitted matrix.
                inverse(orig, inv);
                for (std::int32_t otherChild = field(boneIdx, 48); otherChild >= 0;
                     otherChild = field(otherChild, 52)) {
                    if (otherChild == best)
                        continue;
                    std::uint8_t* const m = xforms + (otherChild << 6);
                    const std::int32_t grandChild = field(otherChild, 48);
                    matMul(inv, m, tmpA);
                    matMul(self, tmpA, m);
                    flags[otherChild] = 0;
                    if (grandChild < 0)
                        continue;
                    const std::int32_t grandChildChild = field(grandChild, 48);
                    const std::int32_t grandChildSibling = field(grandChild, 52);
                    std::uint8_t* const m2 = xforms + (grandChild << 6);
                    matMul(inv, m2, tmpB);
                    matMul(self, tmpB, m2);
                    flags[grandChild] = 0;
                    if (grandChildSibling >= 0)
                        concatBoneMatricesRecursive(xforms, flags, skel, grandChildSibling, inv, self);
                    if (grandChildChild >= 0)
                        concatBoneMatricesRecursive(xforms, flags, skel, grandChildChild, inv, self);
                }
            }
        }
    } else if (flags[boneIdx] != 0) {
        // 4024aa18..4024abb0: no child to aim at -- take the sampled delta.
        const std::int32_t tb = boneIdx << 4;
        {
            vec4f vf11 = load(deltaQuats + tb);
            vf11.x = -vf11.x;
            vf11.y = -vf11.y;
            vf11.z = -vf11.z;
            store(q, vf11);
        }
        store(q, vu0::quat_mul(load(frameQuats + tb), load(q)));
        store(q, vu0::vmulq(load(q), ::vu0::vrsqrt(1.0f, vu0::dot4(load(q), load(q)))));
        store(q, vu0::quat_mul(load(q), load(refQuats + tb)));
        std::uint8_t* const qd = quats + tb;
        store(qd, vu0::quat_mul(load(q), load(quats + (field(boneIdx, 56) << 4))));
        quatToMatrix(qd, self);
    }

    // 4024abb4..4024ac48: the child subtree, then the sibling.
    const std::int32_t child = field(boneIdx, 48);
    if (child >= 0)
        fitSkeletonBoneRecursive(skel, child, xforms, flags, quats, posArr, yAxisArr, deltaQuats, frameQuats, refQuats,
                                 walkParents);
    const std::int32_t sibling = field(boneIdx, 52);
    if (sibling >= 0)
        fitSkeletonBoneRecursive(skel, sibling, xforms, flags, quats, posArr, yAxisArr, deltaQuats, frameQuats,
                                 refQuats, walkParents);
}

}  // namespace manager
