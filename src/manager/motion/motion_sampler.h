#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/kernel_decls.h"
#include "../../kernel/math/ios_math_constants.h"
#include "anim_obj_def_struct.h"
#include "motion_ik_struct.h"
#include "motion_kind_struct.h"

namespace manager {

void extractMotionPositionVec3(float* out, int16_t* descriptor, int frameIdx);
uint32_t getBlendBaseMotion(const uint32_t* ref);
// getBlendLastMotion (0x40233cf0): the last motion of a blend chain.
uint32_t getBlendLastMotion(const uint32_t* blendRef);
// GetMotionResourceOriginalFrames (0x40234ed8): total keyframe count (int32 form).
int32_t GetMotionResourceOriginalFrames(int32_t motionPtr);
// GetObjectAnimationFloatFrame (0x40232a78): non-leaf object-anim float sampler
// ((float f12, float f13, uint32_t* out, short* res, int node)).
struct ObjectAnimationFrame;
struct AnimObjResource;
uint64_t GetObjectAnimationFloatFrame(float frame, float frame2, ::manager::ObjectAnimationFrame* out,
                                      const ::manager::AnimObjResource* res, int node);
void GetTRS_Onake_From_ObjectAnimation(int32_t kf, int32_t T, int32_t R, int32_t S, int32_t E);
// MultiGlobalQuaternionToRootSkeleton (0x402389a0): apply a quat to every bone
// (animation/animation_class.h).
inline void MultiGlobalQuaternionToRootSkeleton(float* quatArray, const float* globalQuat, int32_t skelInfo);
// GetMotionMatrix (0x402333e8): 6-arg int form.
void GetMotionMatrix(int32_t qdata, int32_t pdata, int32_t motion, int32_t param, uint8_t* pos, uint8_t* rot);
// GetMultiLocalizeMatrix (0x402acd28): (float* out, const float* in, int32_t count)
// (geometry_pointer.h).
void GetMultiLocalizeMatrix(float* outMatrices, const float* inMatrices, int32_t count);

}  // namespace manager

// decodeAnimKeyframeQuat (0x4022e1a0): per-node compressed-quat keyframe decode
// (extern "C" inline, animation/anim_keyframe_decode.h).
extern "C" std::int32_t decodeAnimKeyframeQuat(float* out, std::int32_t type, void* motionData, std::int32_t frameIdx);

// KERNEL leaf callees (C linkage).
//   GetMotionFloatFrameNoCaribration (MANAGER 0x4022ec88) — the
//   per-node compressed-quat decoder GetMotionFloatFrame tail-calls.
extern "C" void GetMotionFloatFrameNoCaribration(std::uint8_t* quatBuffer, std::uint8_t* nodeStruct, int nodeCount,
                                                 float frame);
//   getMotionRootDirInfoFloatFrame (MANAGER 0x4022eef0) — the leaf tail-call of
//   GetMotionRootDirInfo (extern "C" (void*,void*,float)->void*).
extern "C" void* getMotionRootDirInfoFloatFrame(void* outBuf, void* motionRes, float frame);

namespace manager {

namespace motion_sampler_detail {

using vu0::vec4f;
using vu0::load;
using vu0::store;

}  // namespace motion_sampler_detail

// Exact port of GetMotionResourceRotAngle (PREVIEW MANAGER 0x40238960)
// UPGRADED: mods -- GetMotionResourceRotAngle is hookable
inline int32_t GetMotionResourceRotAngle(int32_t rotType) {
    AOM_MOD_HOOK(GetMotionResourceRotAngle, rotType);
    int32_t angle = 0;
    if (rotType == 1)
        angle = 16384;
    else if (rotType == 2)
        angle = -16384;
    else if (rotType == 3)
        angle = 16384;
    return angle;
}

// Exact port of GetMotionRootIntFrame (PREVIEW MANAGER 0x402353C0)
// UPGRADED: mods -- GetMotionRootIntFrame is hookable
inline void GetMotionRootIntFrame(uintptr_t out, uint32_t motionRes, int32_t frameIdx) {
    AOM_MOD_HOOK(GetMotionRootIntFrame, out, motionRes, frameIdx);
    using ::kernel::ps2mem::ps2ptr;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(motionRes);
    const std::uint32_t n = tag.back() != 0 ? *ps2ptr<std::uint32_t>(motionRes - tag.back()) : 0u;
    const std::uint32_t base = (n != 0 && n != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n : 0u;
    if (static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->type.addr) ==
        static_cast<std::int32_t>(::kernel::xff_import::resolveImport("_AnimObjDef"))) {
        const std::uint32_t n2 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(motionRes - tag.back()) : 0u;
        const std::uint32_t entry = (n2 != 0 && n2 != static_cast<std::uint32_t>(DldSysUndefSymbol))
                                        ? ps2ptr<::kernel::SheetHeader>(n2)->dataAdrs +
                                              tag.index() * ps2ptr<::kernel::SheetHeader>(n2)->type->recordSize
                                        : 0u;
        AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
        if (objDef->moduleObj == 0)
            ::kernel::iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                static_cast<std::uintptr_t>(objDef->name));
        const std::uint32_t res = objDef->moduleObj;
        extractMotionPositionVec3(reinterpret_cast<float*>(out),
                                  ps2ptr<int16_t>(ps2ptr<::manager::AnimObjModule>(res)->resource), frameIdx);
        return;
    }
    const std::uint32_t n3 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(motionRes - tag.back()) : 0u;
    const std::uint32_t base2 = (n3 != 0 && n3 != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n3 : 0u;
    if (static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base2)->type.addr) ==
        static_cast<std::int32_t>(::kernel::xff_import::resolveImport("_BlendMotionDef")))
        GetMotionRootIntFrame(out, getBlendBaseMotion(ps2ptr<std::uint32_t>(motionRes)), frameIdx);
}

// Exact port of GetMotionIntFrame (PREVIEW MANAGER 0x402351C0)
// UPGRADED: mods -- GetMotionIntFrame is hookable
inline void GetMotionIntFrame(uint32_t out, uint32_t motionRes, int32_t animState, uint32_t count) {
    AOM_MOD_HOOK(GetMotionIntFrame, out, motionRes, animState, count);
    using ::kernel::ps2mem::ps2ptr;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(motionRes);
    const std::uint32_t n = tag.back() != 0 ? *ps2ptr<std::uint32_t>(motionRes - tag.back()) : 0u;
    const std::uint32_t base = (n != 0 && n != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n : 0u;
    if (static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->type.addr) !=
        static_cast<std::int32_t>(::kernel::xff_import::resolveImport("_AnimObjDef")))
        return;
    {
        const std::uint32_t n2 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(motionRes - tag.back()) : 0u;
        const std::uint32_t entry = (n2 != 0 && n2 != static_cast<std::uint32_t>(DldSysUndefSymbol))
                                        ? ps2ptr<::kernel::SheetHeader>(n2)->dataAdrs +
                                              tag.index() * ps2ptr<::kernel::SheetHeader>(n2)->type->recordSize
                                        : 0u;
        AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
        if (objDef->moduleObj == 0)
            ::kernel::iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                static_cast<std::uintptr_t>(objDef->name));
        const std::uint32_t animResAddr = ps2ptr<::manager::AnimObjModule>(objDef->moduleObj)->resource;
        AnimObjResource* const animRes = ps2ptr<AnimObjResource>(animResAddr);
        std::int32_t nodeTotal = static_cast<std::int32_t>(count);
        if (animRes->nodeTypes != 0) {
            const std::int32_t cap = animRes->nodeCount;
            if (nodeTotal != cap && cap < nodeTotal)
                nodeTotal = cap;
            for (std::int32_t i = 0; i < nodeTotal; ++i) {
                const std::uint8_t nodeType = *ps2ptr<std::uint8_t>(animRes->nodeTypes + i);
                const std::uint32_t nodeData = *ps2ptr<std::uint32_t>(animRes->nodeRecs + i * 4);
                decodeAnimKeyframeQuat(ps2ptr<float>(out + i * 16), nodeType, ps2ptr<std::uint8_t>(nodeData),
                                       animState);
            }
            return;
        }
        if (nodeTotal <= 0)
            return;
        {
            float fanim = static_cast<float>(animState);
            auto* outp = ps2ptr<std::uint8_t>(out);
            static thread_local const std::uintptr_t s_spbuf = ::kernel::ps2mem::createPartition(160, 0x10);
            std::uint8_t* const spbuf = reinterpret_cast<std::uint8_t*>(s_spbuf);
            std::memset(spbuf, 0, 160);
            const std::int32_t spBase =
                static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(spbuf)));
            for (std::int32_t i = 0; i < nodeTotal; ++i) {
                GetObjectAnimationFloatFrame(
                    fanim, fanim, reinterpret_cast<::manager::ObjectAnimationFrame*>(spbuf + 64),
                    reinterpret_cast<const ::manager::AnimObjResource*>(ps2ptr<short>(animResAddr)), i);
                GetTRS_Onake_From_ObjectAnimation(spBase + 64, spBase + 0, spBase + 16, spBase + 32, spBase + 48);
                std::memcpy(outp + i * 16, spbuf + 16, 16);
            }
            return;
        }
    }
}

// Exact port of GetMotionFloatFrame (RETAIL MANAGER 0x4023A2A8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40236158 -- a one-frame motion wraps by the integer part of the frame instead of dividing by 0
// UPGRADED: mods -- GetMotionFloatFrame is hookable
inline void GetMotionFloatFrame(uint32_t out, uint32_t motionRes, uint32_t chainData, float frame) {
    AOM_MOD_HOOK(GetMotionFloatFrame, out, motionRes, chainData, frame);
    using ::kernel::ps2mem::ps2ptr;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(motionRes);
    const std::uint32_t n = tag.back() != 0 ? *ps2ptr<std::uint32_t>(motionRes - tag.back()) : 0u;
    const std::uint32_t base = (n != 0 && n != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n : 0u;
    if (static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->type.addr) ==
        static_cast<std::int32_t>(::kernel::xff_import::resolveImport("_AnimObjDef"))) {
        const std::uint32_t n2 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(motionRes - tag.back()) : 0u;
        const std::uint32_t entry = (n2 != 0 && n2 != static_cast<std::uint32_t>(DldSysUndefSymbol))
                                        ? ps2ptr<::kernel::SheetHeader>(n2)->dataAdrs +
                                              tag.index() * ps2ptr<::kernel::SheetHeader>(n2)->type->recordSize
                                        : 0u;
        AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
        if (objDef->moduleObj == 0)
            ::kernel::iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                static_cast<std::uintptr_t>(objDef->name));
        const std::uint32_t descriptor = ps2ptr<::manager::AnimObjModule>(objDef->moduleObj)->resource;
        if (AOM_DBG_ON(DiagSchar)) {
            static int gl = 0;
            if (gl < 4) {
                ++gl;
                std::fprintf(
                    stderr,
                    "[gmf-leaf] LEAF base=0x%08x entry=0x%08x res(entry[3])=0x%08x descriptor(res+0x20)=0x%08x "
                    "entry[0](anbPathRef)=0x%08x\n",
                    base, entry, objDef->moduleObj, descriptor, objDef->name);
                std::fflush(stderr);
            }
        }
        const std::int32_t frames = static_cast<std::int32_t>(ps2ptr<AnimObjResource>(descriptor)->frameCount);
        std::int32_t wrap;
        if (frames == 1) {
            wrap = ::vu0::ps2_cvt_w_s(frame);
        } else {
            const std::int32_t totalFrames = frames - 1;
            wrap = totalFrames * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(frame, static_cast<float>(totalFrames)));
        }
        float wrapped = frame - static_cast<float>(wrap);
        if (wrapped == 0.0f && 0.0f < frame)
            wrapped = static_cast<float>(ps2ptr<AnimObjResource>(descriptor)->frameCount - 1);
        GetMotionFloatFrameNoCaribration(ps2ptr<std::uint8_t>(out), ps2ptr<std::uint8_t>(descriptor),
                                         ps2ptr<::manager::SkeletonRec>(chainData)->nodeCount, wrapped);
        return;
    }
    const std::uint32_t n3 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(motionRes - tag.back()) : 0u;
    const std::uint32_t base2 = (n3 != 0 && n3 != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n3 : 0u;
    if (static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base2)->type.addr) !=
        static_cast<std::int32_t>(::kernel::xff_import::resolveImport("_BlendMotionDef")))
        return;
    const std::uint32_t n4 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(motionRes - tag.back()) : 0u;
    const std::uint32_t blend = (n4 != 0 && n4 != static_cast<std::uint32_t>(DldSysUndefSymbol))
                                    ? ps2ptr<::kernel::SheetHeader>(n4)->dataAdrs +
                                          tag.index() * ps2ptr<::kernel::SheetHeader>(n4)->type->recordSize
                                    : 0u;
    motionFloatFrameSkeletonFocus(frame, static_cast<uint64_t>(out), static_cast<std::int32_t>(blend),
                                  static_cast<uint64_t>(chainData));
}

// Exact port of getMotionNodeQuatIntFrame (PREVIEW MANAGER 0x402394E0), unnamed FUN_402394e0
// Name invented: not in the binary
// UPGRADED: mods -- getMotionNodeQuatIntFrame is hookable
inline void getMotionNodeQuatIntFrame(uintptr_t out, uint32_t motionRes, int32_t frame, uint32_t count) {
    AOM_MOD_HOOK(getMotionNodeQuatIntFrame, out, motionRes, frame, count);
    using namespace motion_sampler_detail;
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t res = motionRes;  // s3
    AnimObjResource* const resObj = ps2ptr<AnimObjResource>(res);
    std::int32_t nodeTotal = static_cast<std::int32_t>(count);  // node count (a3)
    if (resObj->nodeTypes != 0) {
        const std::int32_t cap = resObj->nodeCount;
        if (nodeTotal != cap && cap < nodeTotal)
            nodeTotal = cap;  // movn s1,a0
        if (nodeTotal <= 0)
            return;
        auto* outp = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(out));
        for (std::int32_t i = 0; i < nodeTotal; ++i) {
            const std::uint32_t typeArr = resObj->nodeTypes;  // v1, reloaded per node
            const std::uint32_t dataArr = resObj->nodeRecs;
            const std::uint8_t nodeType = *ps2ptr<std::uint8_t>(typeArr + static_cast<std::uint32_t>(i));
            const std::uint32_t nodeData = *ps2ptr<std::uint32_t>(dataArr + static_cast<std::uint32_t>(i) * 4u);
            decodeAnimKeyframeQuat(reinterpret_cast<float*>(outp + i * 16), nodeType, ps2ptr<std::uint8_t>(nodeData),
                                   frame);
        }
        return;
    }
    // ---- non-leaf: per-node object-animation TRS (0x40089590..0x400895fc) ----
    if (nodeTotal <= 0)
        return;
    float fanim = static_cast<float>(frame);  // cvt.s.w f20
    auto* outp = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(out));
    static thread_local const std::uintptr_t s_stackBuf = ::kernel::ps2mem::createPartition(160, 0x10);
    std::uint8_t* const stackBuf = reinterpret_cast<std::uint8_t*>(s_stackBuf);
    std::memset(stackBuf, 0, 160);
    const std::int32_t spBase =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(stackBuf)));
    for (std::int32_t i = 0; i < nodeTotal; ++i) {
        GetObjectAnimationFloatFrame(fanim, fanim, reinterpret_cast<::manager::ObjectAnimationFrame*>(stackBuf + 64),
                                     reinterpret_cast<const ::manager::AnimObjResource*>(ps2ptr<short>(res)), i);
        GetTRS_Onake_From_ObjectAnimation(spBase + 64, spBase + 0, spBase + 16, spBase + 32, spBase + 48);
        std::memcpy(outp + i * 16, stackBuf + 16, 16);  // lq 16(sp) ; sq -> out
    }
}

extern "C" void GetMotionFloatFrameNoCaribration(std::uint8_t* quatBuffer, std::uint8_t* nodeStruct, int nodeCount,
                                                 float frame) {
    std::int32_t frameInt = static_cast<std::int32_t>(frame);  // cvt.w.s
    float frac = frame - static_cast<float>(frameInt);         // f20
    std::int32_t frameNext = frameInt + 1;                     // s4
    std::int32_t count = nodeCount;                            // s0
    std::uint32_t resU =
        static_cast<std::uint32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(nodeStruct)));

    if (frac == 0.0f) {  // c.eq.s f20,0
        getMotionNodeQuatIntFrame(reinterpret_cast<std::uintptr_t>(quatBuffer), resU, frameInt,
                                  static_cast<std::uint32_t>(count));
        return;
    }
    if (count <= 0)
        return;

    // Two count*16 scratch buffers (bufA = frame v1, bufB = frame v1+1).
    std::vector<std::uint8_t> bufA(static_cast<std::size_t>(count) * 16, 0);
    std::vector<std::uint8_t> bufB(static_cast<std::size_t>(count) * 16, 0);
    bool ge_half = !(frac < 0.5f);  // c.olt.s f20,0.5 ; bc1t

    getMotionNodeQuatIntFrame(reinterpret_cast<std::uintptr_t>(bufA.data()), resU, frameInt,
                              static_cast<std::uint32_t>(count));
    getMotionNodeQuatIntFrame(reinterpret_cast<std::uintptr_t>(bufB.data()), resU, frameNext,
                              static_cast<std::uint32_t>(count));

    float* qA = reinterpret_cast<float*>(bufA.data());
    float* qB = reinterpret_cast<float*>(bufB.data());
    float* qOut = reinterpret_cast<float*>(quatBuffer);
    float wScan = ge_half ? frac : (1.0f - frac);  // weight applied to first scan (f0/f7)
    float wOther = ge_half ? (1.0f - frac) : frac;
    for (std::int32_t i = 0; i < count; ++i) {
        float* a = qA + i * 4;
        float* b = qB + i * 4;
        float* o = qOut + i * 4;
        // primary lane = bufA for frac<0.5, bufB for frac>=0.5 (the qmtc2 src order).
        float* prim = ge_half ? b : a;
        float* sec = ge_half ? a : b;
        // dot of sec with prim; if negative, negate sec (shortest-path).
        float dot = sec[0] * prim[0] + sec[1] * prim[1] + sec[2] * prim[2] + sec[3] * prim[3];
        float sign = (dot < 0.0f) ? -1.0f : 1.0f;
        for (int k = 0; k < 4; ++k)
            o[k] = prim[k] * wScan + sec[k] * sign * wOther;
    }
}

inline void GetMotionRootFloatFrame(float, uint64_t, uint64_t);
// Exact port of GetMotionRootInfo (PREVIEW MANAGER 0x402378F8)
// UPGRADED: mods -- GetMotionRootInfo is hookable
inline void GetMotionRootInfo(uint32_t scratch, uint32_t outDelta, uint32_t motionRes, float frame, float prevFrame,
                              float scale) {
    AOM_MOD_HOOK(GetMotionRootInfo, scratch, outDelta, motionRes, frame, prevFrame, scale);
    using namespace motion_sampler_detail;
    // GetMotionRootFloatFrame has sig (float, uint64_t, uint64_t).

    std::uint8_t* out = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(outDelta));
    std::uint8_t* scr = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(scratch));
    alignas(16) float prevRoot[4];
    alignas(16) float rootStart[4];
    alignas(16) float rootEnd[4];
    alignas(16) float endToPrev[4];
    std::uint64_t mr = static_cast<std::uint64_t>(static_cast<std::uint32_t>(motionRes));

    // floatFrame(frame) -> scratch ; floatFrame(prevFrame) -> sp
    GetMotionRootFloatFrame(frame, reinterpret_cast<std::uint64_t>(scr), mr);
    GetMotionRootFloatFrame(prevFrame, reinterpret_cast<std::uint64_t>(prevRoot), mr);

    if (prevFrame <= frame) {
        // delta.xyz = scratch - sp  (vsub.xyz)
        vec4f vf5 = load(scr);
        vec4f vf6 = load(prevRoot);
        store(out, {vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w});
    } else {
        // wraparound: rootInt(0)->sp+16 ; frames=ResourceFrames ; rootInt(frames)->sp+32
        GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(rootStart), motionRes, 0);
        int32_t frames = GetMotionResourceOriginalFrames(static_cast<int32_t>(motionRes)) - 1;
        GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(rootEnd), motionRes, frames);
        // sp+48 = (sp+32) - sp   (vsub.xyzw: rootInt(end) - prevFloat)
        vec4f a = load(rootEnd);
        vec4f b = load(prevRoot);
        store(endToPrev, vu0::vsub(a, b));
        vec4f c = load(scr);
        vec4f d = load(rootStart);
        vec4f e = vu0::vsub(c, d);  // (sp+64)
        vec4f f = load(endToPrev);
        store(out, vu0::vadd(f, e));
    }

    // delta *= scale (vmulbc.xyz.x) ; delta.w = 0
    vec4f vf5 = load(out);
    store(out, {vf5.x * scale, vf5.y * scale, vf5.z * scale, vf5.w});
    *reinterpret_cast<std::uint32_t*>(out + 0xc) = 0;
}

inline void GetMotionRootFloatFrame(float, uint64_t, uint64_t);
inline void GetMotionRootShiftInfo(uint32_t scratch, uint32_t outDelta, uint32_t motionRes1, uint32_t motionRes2,
                                   uint32_t blendQuat, float frame1, float prevFrame1, float frame2, float prevFrame2,
                                   float scale) {
    using namespace motion_sampler_detail;

    std::uint8_t* out = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(outDelta));
    std::uint8_t* scr = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(scratch));
    std::uint64_t mr1 = static_cast<std::uint64_t>(static_cast<std::uint32_t>(motionRes1));
    std::uint64_t mr2 = static_cast<std::uint64_t>(static_cast<std::uint32_t>(motionRes2));
    // 352-byte stack frame (addiu sp,sp,-352).  Zero-init: the wraparound paths
    // read sp+48 / sp+128 (binary leftover stack); a deterministic zero is the
    // faithful model and the boot props (single-frame motion) take the simple path.
    alignas(16) float curRoot2[4] = {};
    alignas(16) float rootDelta2[4] = {};
    alignas(16) float prevRoot1[4] = {};
    alignas(16) float rootStart1[4] = {};
    alignas(16) float rootEnd1[4] = {};
    alignas(16) float endToPrev1[4] = {};
    alignas(16) float curToStart1[4] = {};
    alignas(16) float prevRoot2[4] = {};
    alignas(16) float rootStart2[4] = {};
    alignas(16) float rootEnd2[4] = {};
    alignas(16) float endToPrev2[4] = {};
    alignas(16) float curToStart2[4] = {};
    alignas(16) float blendMat[16] = {};

    // ---- Part 1: delta1 from motionRes1 (frame1 vs prevFrame1) -> outDelta (s0) ----
    GetMotionRootFloatFrame(frame1, reinterpret_cast<std::uint64_t>(scr), mr1);            // -> scratch
    GetMotionRootFloatFrame(prevFrame1, reinterpret_cast<std::uint64_t>(prevRoot1), mr1);  // -> sp+32
    if (prevFrame1 <= frame1) {
        // 0x40087aa0: outDelta.xyz = scratch - (sp+32)  (vsub.xyz)
        vec4f a = load(scr), b = load(prevRoot1);
        store(out, vu0::vmove_xyz(a, vu0::vsub(a, b)));
    } else {
        GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(rootStart1), motionRes1, 0);
        int32_t frames = GetMotionResourceOriginalFrames(static_cast<int32_t>(motionRes1)) - 1;
        GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(rootEnd1), motionRes1, frames);
        store(endToPrev1, vu0::vsub(load(rootEnd1), load(prevRoot1)));  // rootInt(end) - prevFrame1
        store(curToStart1, vu0::vsub(load(scr), load(rootStart1)));     // scratch - rootInt(0)
        store(out, vu0::vadd(load(endToPrev1), load(curToStart1)));
    }

    // ---- Part 2: delta2 from motionRes2 (frame2 vs prevFrame2) -> sp+16 ----
    GetMotionRootFloatFrame(frame2, reinterpret_cast<std::uint64_t>(curRoot2), mr2);       // -> sp+0
    GetMotionRootFloatFrame(prevFrame2, reinterpret_cast<std::uint64_t>(prevRoot2), mr2);  // -> sp+112
    if (prevFrame2 <= frame2) {
        // 0x40087b5c: (sp+16).xyz = (sp+0) - (sp+112)  (vsub.xyz)
        vec4f a = load(curRoot2), b = load(prevRoot2);
        store(rootDelta2, vu0::vmove_xyz(a, vu0::vsub(a, b)));
    } else {
        GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(rootStart2), motionRes2, 0);
        int32_t frames2 = GetMotionResourceOriginalFrames(static_cast<int32_t>(motionRes2)) - 1;
        GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(rootEnd2), motionRes2, frames2);
        store(endToPrev2, vu0::vsub(load(rootEnd2), load(prevRoot2)));    // rootInt(end) - prevFrame2
        store(curToStart2, vu0::vsub(load(curRoot2), load(rootStart2)));  // frame2 - rootInt(0)
        store(rootDelta2, vu0::vadd(load(endToPrev2), load(curToStart2)));
    }

    // ---- Part 3: VU0 quat->matrix (0x40087be0..c4c). blendQuat (t0=s4) -> 3x4
    //   rotation matrix into sp+192/208/224, row 4 = vf0 at sp+240. ----
    {
        vec4f r0, r1, r2;
        vu0::quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(blendQuat))), r0,
                              r1, r2);
        store(blendMat, r0);
        store(&blendMat[4], r1);
        store(&blendMat[8], r2);
        store(&blendMat[12], vu0::VF00);
    }

    // ---- Part 4 (0x40087c54..c70): set current matrix = R, transform sp+0 (dead)
    //   then sp+16 (delta2) in place. ----
    ::kernel::iosSetCurrentMatrix(*reinterpret_cast<const ::kernel::Mat4*>(blendMat));
    ::kernel::iosApplyCurrentMatrix(curRoot2,
                                    curRoot2);  // apply to sp+0 (faithful; unused)
    ::kernel::iosApplyCurrentMatrix(rootDelta2,
                                    rootDelta2);  // delta2 = R * delta2

    // ---- Part 5 (0x40087c74..ca8): outDelta = delta1 + delta2 ; *= scale ; w=0 ----
    // 40087c8c is vadd.XYZ (not xyzw, unlike the wraparound pairs above), so outDelta.w
    // survives the add; it is zeroed outright by `sw zero,12(s0)` at 40087ca8 anyway.
    store(out, vu0::vadd_xyz(load(out), load(rootDelta2)));  // vadd.xyz vf5,vf5,vf6
    {
        vec4f v5 = load(out);
        store(out, {v5.x * scale, v5.y * scale, v5.z * scale, v5.w});  // vmulbc.xyz.x
    }
    *reinterpret_cast<std::uint32_t*>(out + 0xc) = 0;  // sw zero,12(s0)
}

// Exact port of GetAnimObjResource (PREVIEW MANAGER 0x402341C8)
// UPGRADED: mods -- GetAnimObjResource is hookable
inline void* GetAnimObjResource(std::uint32_t refPtr) {
    AOM_MOD_HOOK(GetAnimObjResource, refPtr);
    using ::kernel::ps2mem::ps2ptr;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(refPtr);
    const std::uint32_t n = tag.back() != 0 ? *ps2ptr<std::uint32_t>(refPtr - tag.back()) : 0u;
    const std::uint32_t base = (n != 0 && n != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n : 0u;
    std::uint32_t entry;
    if (static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->type.addr) ==
        static_cast<std::int32_t>(::kernel::xff_import::resolveImport("_AnimObjDef"))) {
        const std::uint32_t n2 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(refPtr - tag.back()) : 0u;
        entry = (n2 != 0 && n2 != static_cast<std::uint32_t>(DldSysUndefSymbol))
                    ? ps2ptr<::kernel::SheetHeader>(n2)->dataAdrs +
                          tag.index() * ps2ptr<::kernel::SheetHeader>(n2)->type->recordSize
                    : 0u;
    } else {
        const std::uint32_t n3 = tag.back() != 0 ? *ps2ptr<std::uint32_t>(refPtr - tag.back()) : 0u;
        const std::uint32_t base2 = (n3 != 0 && n3 != static_cast<std::uint32_t>(DldSysUndefSymbol)) ? n3 : 0u;
        if (static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base2)->type.addr) !=
            static_cast<std::int32_t>(::kernel::xff_import::resolveImport("_BlendMotionDef")))
            return nullptr;
        const std::uint32_t last = getBlendLastMotion(ps2ptr<std::uint32_t>(refPtr));
        const ::kernel::ps2mem::BackRef<void> lt = *ps2ptr<::kernel::ps2mem::BackRef<void>>(last);
        const std::uint32_t ln = lt.back() != 0 ? *ps2ptr<std::uint32_t>(last - lt.back()) : 0u;
        entry = (ln != 0 && ln != static_cast<std::uint32_t>(DldSysUndefSymbol))
                    ? ps2ptr<::kernel::SheetHeader>(ln)->dataAdrs +
                          lt.index() * ps2ptr<::kernel::SheetHeader>(ln)->type->recordSize
                    : 0u;
    }
    AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
    if (objDef->moduleObj == 0)
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
            static_cast<std::uintptr_t>(objDef->name));
    // 0x40234334 returns the word itself; ps2ptr of it would turn a 0 into a non-null shadow pointer.
    return reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(ps2ptr<::manager::AnimObjModule>(objDef->moduleObj)->resource));
}

// Exact port of resourceRot (PREVIEW MANAGER 0x40239298)
// UPGRADED: mods -- resourceRot is hookable
inline void resourceRot(int32_t a, void* quat, int32_t c, uint32_t d, int32_t e) {
    AOM_MOD_HOOK(resourceRot, a, quat, c, d, e);
    using namespace motion_sampler_detail;
    std::uint32_t boneArr = static_cast<std::uint32_t>(a);
    std::uint32_t vec1 = static_cast<std::uint32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(quat)));
    std::uint32_t vec2 = static_cast<std::uint32_t>(c);
    int32_t axis_mode = static_cast<int32_t>(d);
    std::uint32_t boneData = static_cast<std::uint32_t>(e);
    if (axis_mode == 0)
        return;  // 0x400892cc beq s2,zero

    static thread_local const std::uintptr_t s_sp = ::kernel::ps2mem::createPartition(176, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_sp);
    std::memset(sp, 0, 176);
    float* const globalQuat = reinterpret_cast<float*>(sp);
    float* const rotRow0 = reinterpret_cast<float*>(sp + 0x10);
    float* const rotRow1 = reinterpret_cast<float*>(sp + 0x20);
    float* const rotRow2 = reinterpret_cast<float*>(sp + 0x30);
    float* const rotRow3 = reinterpret_cast<float*>(sp + 0x40);
    float* const quat50 = reinterpret_cast<float*>(sp + 0x50);
    float* const quat60 = reinterpret_cast<float*>(sp + 0x60);

    // 0x400892d4..40089300: angle by mode (1->16384, 2/3->-16384/-32768 paths).
    std::int32_t angle = 0;
    if (axis_mode == 1)
        angle = 16384;
    else if (axis_mode == 2)
        angle = -16384;
    else if (axis_mode == 3)
        angle = 16384;  // mode 3: first quat = +90 (a1=16384)
    // 0x40089314: a1 = -a1 ; sign-extend to 16 bits.
    std::uint32_t ang16 = static_cast<std::uint32_t>(static_cast<std::int16_t>(0 - angle));

    store(globalQuat, vu0::VF00);  // sqc2 vf0,0(sp)
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quat50, static_cast<std::int16_t>(ang16),
                                                         ::XUnitVector);  // 4008932c, a0=sp+80 (40089320)
    store(globalQuat, vu0::quat_mul(load(quat50), load(globalQuat)));

    if (axis_mode == 3) {
        // 0x40089378..400893c8: second quat = YUnitVector at -32768 (180deg), multiplied into sp+0.
        std::uint32_t ang16b = static_cast<std::uint32_t>(static_cast<std::int16_t>(-32768));  // 40089384, no negate
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quat60, static_cast<std::int16_t>(ang16b),
                                                             ::YUnitVector);  // 4008938c, a0=sp+96 (4008937c)
        store(globalQuat, vu0::quat_mul(load(quat60), load(globalQuat)));
    }

    // 0x400893d0..40089440: quat (sp+0) -> 3x4 rotation matrix into sp+16/32/48, row 4 = vf0 at sp+64.
    {
        vec4f r0, r1, r2;
        vu0::quat_matrix_rows(load(globalQuat), r0, r1, r2);
        store(rotRow0, r0);
        store(rotRow1, r1);
        store(rotRow2, r2);
        store(rotRow3, vu0::VF00);
    }

    // 0x40089444..400894a0: transform vec1 (s3) and vec2 (s4) by the matrix
    //   (column-broadcast mat4*vec4) in place.
    vec4f mr0 = load(rotRow0), mr1 = load(rotRow1), mr2 = load(rotRow2), mr3 = load(rotRow3);
    if (vec1 != 0) {
        std::uint8_t* p = ::kernel::ps2mem::ps2ptr<std::uint8_t>(vec1);
        vec4f v8 = load(p);
        vec4f acc = vu0::vmulabc_x(mr0, v8);
        acc = vu0::vmaddabc_y(acc, mr1, v8);
        acc = vu0::vmaddabc_z(acc, mr2, v8);
        acc = vu0::vmaddbc_w(acc, mr3, v8);
        store(p, acc);
    }
    if (vec2 != 0) {
        std::uint8_t* p = ::kernel::ps2mem::ps2ptr<std::uint8_t>(vec2);
        vec4f v8 = load(p);
        vec4f acc = vu0::vmulabc_x(mr0, v8);
        acc = vu0::vmaddabc_y(acc, mr1, v8);
        acc = vu0::vmaddabc_z(acc, mr2, v8);
        acc = vu0::vmaddbc_w(acc, mr3, v8);
        store(p, acc);
    }

    // 0x400894a4..400894b4: if boneArr != 0, MultiGlobalQuaternionToRootSkeleton(
    //   a0=boneArr, a1=sp+0 (the quat), a2=boneData).
    if (boneArr != 0)
        MultiGlobalQuaternionToRootSkeleton(::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(boneArr)),
                                            globalQuat, static_cast<int32_t>(boneData));
}

// Exact port of computeBoneDelta (PREVIEW MANAGER 0x40244CA0), unnamed FUN_40244ca0
// Name invented: not in the binary
// UPGRADED: mods -- computeBoneDelta is hookable
inline void computeBoneDelta(uint32_t outArr, uint32_t motionRes1, uint32_t structA, uint32_t motionRes2,
                             uint32_t structB, uint32_t boneData, int32_t frameParam) {
    AOM_MOD_HOOK(computeBoneDelta, outArr, motionRes1, structA, motionRes2, structB, boneData, frameParam);
    using namespace motion_sampler_detail;
    using ::kernel::ps2mem::ps2ptr;
    // sp+0 quat, sp+16 rot scratch, in the low-4GB arena.
    static thread_local const std::uintptr_t s_sp = ::kernel::ps2mem::createPartition(32, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_sp);

    // The binary repeats this block for each arm (0x40094D10.. for motionRes1, 0x40094E20.. for
    // motionRes2); only one runs.
    const uint32_t motionRes = motionRes1 != 0 ? motionRes1 : motionRes2;
    const uint32_t structPtr = motionRes1 != 0 ? structA : structB;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(motionRes);
    std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(motionRes - tag.back()) : 0u;
    if (base == static_cast<std::uint32_t>(::manager::DldSysUndefSymbol))
        base = 0;
    std::int32_t rotMode;
    if (static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->type.addr) ==
        static_cast<std::int32_t>(
            ::kernel::xff_import::resolveImport("_BlendMotionDef"))) {  // 40094d10..18 bne against &_BlendMotionDef
        // 40094d20..40094d34 (2nd half 40094e20..40094e34): a0=s2(out), a1=motionRes,
        //   a2=s3(boneData), a3=t2(frameParam, unread by the callee), f12=0.0.
        GetMotionFloatFrame(outArr, motionRes, boneData, 0.0f);
        rotMode =
            static_cast<std::int32_t>(ps2ptr<::manager::MotionKind>(structPtr)->rootRotMode);  // 40094d34 lw s0,52(s1)
    } else {
        // 40094d38..40094d44: a0=s2(out), a1=motionRes, a2=0 (delay slot 40094d40),
        //   a3=t2(frameParam, set at 40094d1c).  animState=0, count=frameParam.
        GetMotionIntFrame(outArr, motionRes, 0, frameParam);
        rotMode =
            static_cast<std::int32_t>(ps2ptr<::manager::MotionKind>(structPtr)->rootRotMode);  // 40094d44 lw s0,52(s1)
    }
    int32_t ang = GetMotionResourceRotAngle(rotMode);
    if (rotMode == 0)
        return;
    store(sp, vu0::VF00);
    // 40094d60..70: sll 16 ; negate ; sra 16 -- the low half of -angle.
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
        reinterpret_cast<float*>(sp + 16), static_cast<std::int16_t>(-static_cast<std::int16_t>(ang)), ::XUnitVector);
    store(sp, vu0::quat_mul(load(sp + 16), load(sp)));
    MultiGlobalQuaternionToRootSkeleton(::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(outArr)),
                                        reinterpret_cast<const float*>(sp), static_cast<int32_t>(boneData));
}

// Exact port of blendBoneMatrixPerBone (PREVIEW MANAGER 0x402445B0)
// Name invented: not in the binary
// UPGRADED: mods -- blendBoneMatrixPerBone is hookable
inline void blendBoneMatrixPerBone(uint32_t boneDeltaArr, uint32_t originArr, uint32_t yAxisArr, uint32_t boneData,
                                   uint32_t boneQuats, uint32_t boneIdx) {
    AOM_MOD_HOOK(blendBoneMatrixPerBone, boneDeltaArr, originArr, yAxisArr, boneData, boneQuats, boneIdx);
    using namespace motion_sampler_detail;
    using ::kernel::ps2mem::ps2ptr;
    alignas(16) float sp0[16] = {};
    alignas(16) float invMat[16] = {};
    alignas(16) float boneDir[4] = {};
    alignas(16) float yDir[4] = {};
    alignas(16) float childDir[4] = {};
    alignas(16) float zDir[4] = {};
    std::int32_t siblingIndex = 0;

    // 0x400945f8..40094618: entry = *(s4+8) + s1*0x40 ; sp+0xc0 = *(entry+0x34)
    //   (loaded in the iosPushCurrentMatrix delay slot — NOT an arg). Then
    //   iosPushCurrentMatrix() ; iosTransCurrentMatrix(entry+0x10) ; s2=*(entry+0x30).
    std::int32_t nodeOffset = static_cast<std::int32_t>(boneIdx) << 6;
    const std::uint32_t boneBase = ps2ptr<::manager::SkeletonRec>(boneData)->nodes;
    const std::uint32_t entry0 = boneBase + static_cast<std::uint32_t>(nodeOffset);
    const ::manager::SkeletonNode* const node0 = ps2ptr<::manager::SkeletonNode>(entry0);
    // 0x40094600 `lw v0,52(v0)` / 0x40094608 `sw v0,192(sp)`, read back by
    // `lw v0,192(sp)` at 0x40094934 and compared against -1: an INT sibling index.
    siblingIndex = node0->nextSibling;
    ::kernel::iosPushCurrentMatrix();
    ::kernel::iosTransCurrentMatrix(*reinterpret_cast<const ::kernel::Mat4*>(node0->localOffset));
    const std::int32_t childIdx = node0->firstChild;

    // 0x40094620..4009469c: quat (s8 + s1*16) -> rotation matrix rows into sp+0..0x30.
    {
        vec4f r0, r1, r2;
        vu0::quat_matrix_rows(load(ps2ptr<std::uint8_t>(boneQuats + (boneIdx << 4))), r0, r1, r2);
        store(sp0, r0);
        store(&sp0[4], r1);
        store(&sp0[8], r2);
        store(&sp0[12], vu0::VF00);
    }

    // 0x400946a0..400946a8: current = current * (sp rotation matrix) ; read back to sp.
    ::kernel::iosMulCurrentMatrixR(*reinterpret_cast<const ::kernel::Mat4*>(sp0));
    ::kernel::iosGetCurrentMatrix(*reinterpret_cast<::kernel::Mat4*>(sp0));

    {
        vec4f m0 = load(sp0);
        vec4f m1 = load(&sp0[4]);
        vec4f m2 = load(&sp0[8]);
        vec4f tr = load(&sp0[12]);  // vf24 = translation row
        // transpose 3x3 (the pextlw/pextuw/pcpyld/pcpyud block).
        vec4f invRow0 = {m0.x, m1.x, m2.x, 0.0f};
        vec4f invRow1 = {m0.y, m1.y, m2.y, 0.0f};
        vec4f invRow2 = {m0.z, m1.z, m2.z, 0.0f};
        store(invMat, invRow0);
        store(&invMat[4], invRow1);
        store(&invMat[8], invRow2);
        // vf28 = tr * (-1) (vsubbc.x.w -> -1 broadcast ; vmulbc.xyz.x ; vsub.w -> 0).
        vec4f neg = vu0::vmulbc_xyz_x(tr, vu0::vsubbc_w(vu0::VF00, vu0::VF00));  // vsubbc.x.w -> -1 ; vmulbc.xyz.x
        neg.w = vu0::vsub(neg, neg).w;                                           // vsub.w
        vec4f acc = vu0::vmulabc_x(invRow0, neg);                                // -R^T * t (vmulabc.xyzw.x chain)
        acc = vu0::vmaddabc_y(acc, invRow1, neg);
        acc = vu0::vmaddabc_z(acc, invRow2, neg);
        acc = vu0::vmaddbc_w(acc, vu0::VF00, neg);
        store(&invMat[12], {acc.x, acc.y, acc.z, 1.0f});  // vsub.w then vadd.w vf0 -> w=1
    }

    // 0x40094728..40094788: transform src quats *(s6 + s1*16) and *(s7 + s1*16)
    //   by the localized matrix -> sp+0x80 and sp+0x90.
    std::int32_t bi16 = static_cast<std::int32_t>(boneIdx) << 4;
    vec4f mr0 = load(invMat), mr1 = load(&invMat[4]), mr2 = load(&invMat[8]), mr3 = load(&invMat[12]);
    {
        vec4f v6 = load(ps2ptr<std::uint8_t>(originArr) + bi16);
        vec4f acc = vu0::vmulabc_x(mr0, v6);
        acc = vu0::vmaddabc_y(acc, mr1, v6);
        acc = vu0::vmaddabc_z(acc, mr2, v6);
        acc = vu0::vmaddbc_w(acc, mr3, v6);
        store(boneDir, acc);
    }
    {
        vec4f v7 = load(ps2ptr<std::uint8_t>(yAxisArr) + bi16);
        vec4f acc = vu0::vmulabc_x(mr0, v7);
        acc = vu0::vmaddabc_y(acc, mr1, v7);
        acc = vu0::vmaddabc_z(acc, mr2, v7);
        acc = vu0::vmaddbc_w(acc, mr3, v7);
        store(yDir, acc);
    }

    // 0x4009478c..400947ac: normalize sp+0x80.  `vmul.xyz` and `vmulq.xyz` are
    // THREE-lane: the length is x²+y²+z² (accumulated into vf7.w) and the stored
    // .w lane is the untouched one from the matrix product above.
    {
        vec4f v5 = load(boneDir);
        float Q = vu0::vrsqrt(1.0f, vu0::dot3(v5, v5));  // vrsqrt Q,vf0w,vf7w
        store(boneDir, vu0::vmove_xyz(v5, vu0::vmulq(v5, Q)));
    }

    if (childIdx >= 0) {
        const std::uint32_t childBase = ps2ptr<::manager::SkeletonRec>(boneData)->nodes;
        vec4f v5 =
            load(ps2ptr<::manager::SkeletonNode>(childBase + (static_cast<std::uint32_t>(childIdx) << 6))->localOffset);
        float Q = vu0::vrsqrt(1.0f, vu0::dot3(v5, v5));
        store(childDir, vu0::vmove_xyz(v5, vu0::vmulq(v5, Q)));
    } else {
        store(childDir, load(::ZUnitVector));
    }

    // 0x40094800..40094810: s0 = s5 + s1*16 is both the out buffer and, from here
    //   on, the working quaternion.
    std::uint8_t* workQuat = ps2ptr<std::uint8_t>(boneDeltaArr) + bi16;
    ::kernel::GetDifferencialQuaternionWithNoRegularize(reinterpret_cast<float*>(workQuat), boneDir, childDir,
                                                        ::YUnitVector);

    // 0x40094818..40094850: the quaternion's third basis row into sp+0xb0 —
    //   ( 2(zx - wy), 2(zy + xw), 1 - 2(x² + y²), 0 ), the inlined quat_axis_z sequence.
    store(zDir, vu0::quat_axis_z(load(workQuat)));  // 0x40094818..4009484c

    // 0x40094854..4009485c: a2 = s3 = sp+0x90 (the un-normalized s7 product).
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(workQuat), zDir, yDir);

    // 0x40094860..40094880: FOUR-lane normalize of the result quaternion
    //   (`vmul.xyzw`, the vaddbc.x.{y,z,w} chain, `vmulq.xyzw`).
    {
        vec4f vf14 = load(workQuat);
        vec4f vf15 = vu0::vmul(vf14, vf14);
        float lensq = vu0::ps2_fadd(vu0::ps2_fadd(vu0::ps2_fadd(vf15.x, vf15.y), vf15.z), vf15.w);
        float Q = vu0::vrsqrt(1.0f, lensq);  // vrsqrt Q,vf0w,vf15x
        store(workQuat, vu0::vmulq(vf14, Q));
    }

    // 0x40094884..40094904: rebuild the rotation rows from the new quaternion and
    //   fold them into the current matrix.
    {
        vec4f r0, r1, r2;
        vu0::quat_matrix_rows(load(workQuat), r0, r1, r2);
        store(sp0, r0);
        store(&sp0[4], r1);
        store(&sp0[8], r2);
        store(&sp0[12], vu0::VF00);
    }
    ::kernel::iosMulCurrentMatrixR(*reinterpret_cast<const ::kernel::Mat4*>(sp0));

    // 0x40094908..40094928: descend into the child (t1 = s2) unless s2 == -1.
    //   NOTE this is a SECOND, narrower test than the `bgez s2` above: an s2 < -1
    //   takes the ZUnitVector arm there and still recurses here.
    if (childIdx != -1) {
        blendBoneMatrixPerBone(boneDeltaArr, originArr, yAxisArr, boneData, boneQuats, static_cast<uint32_t>(childIdx));
    }

    // 0x4009492c: the pop that balances 0x40094604.  It sits AFTER the child
    //   recursion and BEFORE the sibling one, so the sibling runs at the parent's
    //   matrix level.
    ::kernel::iosPopCurrentMatrix();

    // 0x40094934..40094954: continue along the sibling chain (t1 = *(sp+0xc0)).
    std::int32_t sib = siblingIndex;
    if (sib != -1) {
        blendBoneMatrixPerBone(boneDeltaArr, originArr, yAxisArr, boneData, boneQuats, static_cast<uint32_t>(sib));
    }
}

// Exact port of advancedBoneBlend (PREVIEW MANAGER 0x40244988), unnamed FUN_40244988
// Name invented: not in the binary
// UPGRADED: mods -- advancedBoneBlend is hookable
inline void advancedBoneBlend(uint32_t boneData, uint32_t spTop, uint32_t boneDeltaArr, uint32_t callerFrame,
                              uint32_t framePtr) {
    AOM_MOD_HOOK(advancedBoneBlend, boneData, spTop, boneDeltaArr, callerFrame, framePtr);
    using namespace motion_sampler_detail;
    std::int32_t boneCount = ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(boneData)->nodeCount;  // 0x402449d0

    // Reloc-named data imports (see banner).  All1Vector is GetMotionMatrix's
    // rot/scale arg on all three calls; ZeroPoint is its pos arg on calls #2/#3.
    // By reloc name (0x402449C8 All1Vector, 0x40244AD8 ZeroPoint), their preview KERNEL cells.
    const std::int32_t rotAll1 = static_cast<std::int32_t>(cell::kernel::All1Vector);
    const std::int32_t posZeroPt = static_cast<std::int32_t>(cell::kernel::ZeroPoint);
    const std::int32_t boneDataA = static_cast<std::int32_t>(boneData);

    const std::size_t n = static_cast<std::size_t>(boneCount > 0 ? boneCount : 0);
    const std::size_t frameBytes = n * (64 + 16 + 16) + 64;
    static thread_local std::uintptr_t s_frameBuf = 0;
    static thread_local std::size_t s_frameCap = 0;
    if (frameBytes > s_frameCap) {
        s_frameBuf = ::kernel::ps2mem::createPartition(frameBytes, 0x10);
        s_frameCap = frameBytes;
    }
    std::uint8_t* const frameBuf = reinterpret_cast<std::uint8_t*>(s_frameBuf);
    std::memset(frameBuf, 0, frameBytes);
    std::uint8_t* matArr = frameBuf;              // arrC, count*64
    std::uint8_t* matBase = matArr;               // 0x40244a18 (same pointer)
    std::uint8_t* yAxisArr = matArr + n * 64;     // arrB, count*16
    std::uint8_t* originArr = yAxisArr + n * 16;  // arrA, count*16

    // 0x40244a14: GetMotionMatrix(a0=arrC, a1=0, a2=boneData, a3=boneDeltaArr,
    //             t0=callerFrame, t1=All1Vector).
    GetMotionMatrix(static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(matArr))), 0,
                    boneDataA, static_cast<std::int32_t>(boneDeltaArr),
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(callerFrame)),
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(rotAll1)));

    {
        const std::uint8_t* cA = reinterpret_cast<std::uint8_t*>(charaOptionNodeDefaultVec());  // sect=10 truetarget
        const std::uint8_t* cB = reinterpret_cast<const std::uint8_t*>(::YUnitVector);
        for (std::int32_t i = 0; i < boneCount; ++i) {
            const std::int32_t off64 = i << 6;
            const std::int32_t off16 = i << 4;
            const std::int32_t parent = static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(boneData)->nodes);  // lw a0,8(s2)
            const std::uint8_t* boneMat = matBase + off64;                           // matrix rows
            const std::int32_t pidx =
                ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(static_cast<std::uint32_t>(parent + off64))
                    ->firstChild;
            const std::uint8_t* src =
                (pidx < 0) ? cA
                           : reinterpret_cast<const std::uint8_t*>(::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
                                                                       static_cast<std::uint32_t>(parent))[pidx]
                                                                       .localOffset);
            vec4f m0 = load(boneMat + 0x00), m1 = load(boneMat + 0x10);
            vec4f m2 = load(boneMat + 0x20), m3 = load(boneMat + 0x30);
            {  // 0x40244a6c..40244a90 -> arrA[i]
                vec4f v8 = load(src);
                vec4f acc = vu0::vmulabc_x(m0, v8);
                acc = vu0::vmaddabc_y(acc, m1, v8);
                acc = vu0::vmaddabc_z(acc, m2, v8);
                acc = vu0::vmaddbc_w(acc, m3, v8);
                store(originArr + off16, acc);
            }
            {  // 0x40244a94..40244abc -> arrB[i]
                vec4f v8 = load(cB);
                vec4f acc = vu0::vmulabc_x(m0, v8);
                acc = vu0::vmaddabc_y(acc, m1, v8);
                acc = vu0::vmaddabc_z(acc, m2, v8);
                acc = vu0::vmaddbc_w(acc, m3, v8);
                store(yAxisArr + off16, acc);
            }
        }
    }

    GetMotionMatrix(static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(matArr))), 0,
                    boneDataA, static_cast<std::int32_t>(spTop),
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(posZeroPt)),
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(rotAll1)));
    // 0x40244af8: GetMultiLocalizeMatrix(a0=arrC, a1=arrC, a2=count).
    GetMultiLocalizeMatrix(reinterpret_cast<float*>(matArr), reinterpret_cast<const float*>(matArr), boneCount);

    // 0x40244b00 `blez s0,0x40244b7c` — skips ONLY this loop.
    // 0x40244b10..40244b78: transform BOTH arrA[i] and arrB[i] in place by the
    // localized matrix arrC[i].
    {
        std::uint8_t* matCursor = matArr;
        for (std::int32_t i = 0; i < boneCount; ++i) {
            const std::int32_t off16 = i << 4;
            vec4f m0 = load(matCursor + 0x00), m1 = load(matCursor + 0x10);
            vec4f m2 = load(matCursor + 0x20), m3 = load(matCursor + 0x30);
            {  // 0x40244b18..40244b3c -> arrA[i]
                vec4f v8 = load(originArr + off16);
                vec4f acc = vu0::vmulabc_x(m0, v8);
                acc = vu0::vmaddabc_y(acc, m1, v8);
                acc = vu0::vmaddabc_z(acc, m2, v8);
                acc = vu0::vmaddbc_w(acc, m3, v8);
                store(originArr + off16, acc);
            }
            {  // 0x40244b40..40244b68 -> arrB[i]   (this half was MISSING)
                vec4f v8 = load(yAxisArr + off16);
                vec4f acc = vu0::vmulabc_x(m0, v8);
                acc = vu0::vmaddabc_y(acc, m1, v8);
                acc = vu0::vmaddabc_z(acc, m2, v8);
                acc = vu0::vmaddbc_w(acc, m3, v8);
                store(yAxisArr + off16, acc);
            }
            matCursor += 64;
        }
    }

    // 0x40244b90: GetMotionMatrix(a0=arrC, a1=0, a2=boneData, a3=framePtr,
    //             t0=ZeroPoint, t1=All1Vector)  — 0x40244b7c `lw a3,8(s8)`.
    GetMotionMatrix(static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(matArr))), 0,
                    boneDataA, static_cast<std::int32_t>(framePtr),
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(posZeroPt)),
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(rotAll1)));

    {
        std::uint8_t* matIt = matArr;
        std::uint8_t* originIt = originArr;
        for (std::int32_t i = 0; i < boneCount; ++i) {
            vec4f v8 = load(originIt);
            vec4f m0 = load(matIt + 0x00), m1 = load(matIt + 0x10);
            vec4f m2 = load(matIt + 0x20), m3 = load(matIt + 0x30);
            vec4f acc = vu0::vmulabc_x(m0, v8);
            acc = vu0::vmaddabc_y(acc, m1, v8);
            acc = vu0::vmaddabc_z(acc, m2, v8);
            acc = vu0::vmaddbc_w(acc, m3, v8);
            store(originIt, acc);
            matIt += 64;
            originIt += 16;
        }
    }

    {
        const std::size_t lastIdx = (boneCount > 0) ? static_cast<std::size_t>(boneCount) : 0u;
        std::uint8_t* lastMat = matArr + (lastIdx << 6);
        std::uint8_t* lastYAxis = yAxisArr + (lastIdx << 4);
        vec4f v8 = load(lastYAxis);
        vec4f m0 = load(lastMat + 0x00), m1 = load(lastMat + 0x10);
        vec4f m2 = load(lastMat + 0x20), m3 = load(lastMat + 0x30);
        vec4f acc = vu0::vmulabc_x(m0, v8);
        acc = vu0::vmaddabc_y(acc, m1, v8);
        acc = vu0::vmaddabc_z(acc, m2, v8);
        acc = vu0::vmaddbc_w(acc, m3, v8);
        store(lastYAxis, acc);
    }

    // 0x40244c2c..40244c44: *(callerFrame+0xc) = 1.0f happens in the DELAY SLOT
    // of the iosUnitCurrentMatrix call, so it lands FIRST; then
    // iosTransCurrentMatrix(a0 = callerFrame).
    *reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(callerFrame) + 0xc) = 1.0f;
    ::kernel::iosUnitCurrentMatrix();
    ::kernel::iosTransCurrentMatrix(
        *reinterpret_cast<const ::kernel::Mat4*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(callerFrame)));

    blendBoneMatrixPerBone(boneDeltaArr, static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(originArr)),
                           static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(yAxisArr)), boneData, framePtr, 0);
}

}  // namespace manager
