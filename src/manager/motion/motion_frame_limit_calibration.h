#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>

#include "../manager_decls.h"
#include "anim_obj_def_struct.h"
#include "motion_ik_struct.h"

// ---- real ported bodies (already in main.cpp's TU when this header is included;
//      forward-declared here to avoid re-including cascade-prone headers). ----
namespace manager {
// GetMotionResourceFrames — exact port of 0x40237528; declared by ../manager_decls.h
void SetGeometryPointerNodePosState(::manager::GeometryPointer*, int32_t, int32_t, void*, void*);
void getMotionNodeQuatIntFrame(uintptr_t out, uint32_t motionRes, int32_t frame,
                               uint32_t count);  // (0x402394e0)
void GetMotionFloatFrame(uint32_t out, uint32_t motionRes, uint32_t chainData,
                         float frame);  // (0x40236158)
void GetMotionNodeBaseQuaternion(float* outQuat, const uint8_t* skelData, const float* quatArray,
                                 int32_t nodeIdx);  // (0x402382c0)
}  // namespace manager

extern "C" void GetMotionFloatFrameNoCaribration(uint8_t* quatBuffer, uint8_t* nodeStruct, int nodeCount, float frame);

namespace kernel {
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, int16_t angle, const float* axis);  // 0x4000f9d8
void SetQuaternionByAxisRotate(float* q, float ax, float ay, float az, int16_t angle);        // 0x4000f8b8
void DivQuaternion(float* out, const float* a, const float* b);                               // 0x4000fa40
int32_t isysGroupForFirst(int32_t group);                                                     // 0x40019690
int32_t isysGroupForNext(int32_t node);                                                       // 0x40019c50
void isysGroupForExit(int32_t obj);                                                           // 0x40019d38
inline int32_t isysAddGroupWithLinkParam(int32_t a, int32_t b, int c, int32_t d);             // 0x40018ad0
}  // namespace kernel

namespace manager {

// ================= GROUP (a): forward-only bridges =================

// Exact port of GetMotionFloatFrameWithLimitCaribration (PREVIEW MANAGER 0x40237640). Call 0x400a1c78:
// UPGRADED: mods -- GetMotionFloatFrameWithLimitCaribration is hookable
void GetMotionFloatFrameWithLimitCaribration(int32_t a, int32_t b, int32_t c, int32_t d) {
    AOM_MOD_HOOK(GetMotionFloatFrameWithLimitCaribration, a, b, c, d);
    using ::kernel::ps2mem::ps2ptr;
    float frame;
    std::memcpy(&frame, &a, 4);
    const uint32_t out = static_cast<uint32_t>(b), chain = static_cast<uint32_t>(c),
                   skeleton = static_cast<uint32_t>(d);
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(chain);
    const uint32_t n = tag.back() != 0 ? *ps2ptr<uint32_t>(chain - tag.back()) : 0u;
    const uint32_t base = (n != 0 && n != static_cast<uint32_t>(DldSysUndefSymbol)) ? n : 0u;
    if (static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type.addr) !=
        static_cast<int32_t>(::kernel::xff_import::resolveImport("_AnimObjDef")))
        return;
    const uint32_t n2 = tag.back() != 0 ? *ps2ptr<uint32_t>(chain - tag.back()) : 0u;
    const uint32_t entry = (n2 != 0 && n2 != static_cast<uint32_t>(DldSysUndefSymbol))
                               ? ps2ptr<::kernel::SheetHeader>(n2)->dataAdrs +
                                     tag.index() * ps2ptr<::kernel::SheetHeader>(n2)->type->recordSize
                               : 0u;
    AnimObjDef* const objDef = ps2ptr<AnimObjDef>(entry);
    if (objDef->moduleObj == 0)
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
            static_cast<std::uintptr_t>(objDef->name));
    const uint32_t motionRes = ps2ptr<::manager::AnimObjModule>(objDef->moduleObj)->resource;
    const int32_t count = static_cast<int32_t>(ps2ptr<::manager::AnimObjResource>(motionRes)->frameCount);
    const int32_t pcount = ps2ptr<::manager::SkeletonRec>(skeleton)->nodeCount;
    if (static_cast<float>(count) <= frame) {
        getMotionNodeQuatIntFrame(out, motionRes, count, static_cast<uint32_t>(pcount));
    } else {
        GetMotionFloatFrameNoCaribration(ps2ptr<uint8_t>(out), ps2ptr<uint8_t>(motionRes), pcount, frame);
    }
}

// Exact port of getMotionFloatFrameWithLimitCaribration (PREVIEW MANAGER 0x402384B8), image 0x400884b8:
// UPGRADED: mods -- getMotionFloatFrameWithLimitCaribration is hookable
void getMotionFloatFrameWithLimitCaribration(int32_t a, int32_t b, int32_t c, int32_t d) {
    AOM_MOD_HOOK(getMotionFloatFrameWithLimitCaribration, a, b, c, d);
    float frame;
    std::memcpy(&frame, &a, 4);
    int32_t out = b, anim = c, p4 = d;
    int16_t cnt = ::kernel::ps2mem::ps2ptr<::manager::AnimObjResource>(static_cast<uint32_t>(anim))->frameCount;
    if (static_cast<float>(cnt) <= frame) {
        getMotionNodeQuatIntFrame(static_cast<uint32_t>(out), static_cast<uint32_t>(anim), cnt,
                                  static_cast<uint32_t>(p4));
    } else {
        GetMotionFloatFrameNoCaribration(
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(out))),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(anim))), p4, frame);
    }
}

// Exact port of GetRootRotStatus (PREVIEW MANAGER 0x4025EC58)
// UPGRADED: mods -- GetRootRotStatus is hookable
uint8_t GetRootRotStatus(float thresh, float* outp, const float* quat) {
    AOM_MOD_HOOK(GetRootRotStatus, thresh, outp, quat);
    float angle = ::kernel::iosGetACosfExact(quat[3]);
    angle = angle + angle;
    float scaled = angle * thresh;
    outp[4] = scaled;
    float dotxyz = quat[0] * quat[0] + quat[1] * quat[1] + quat[2] * quat[2];  // vmul.xyz + vaddbc.x.y + .z
    if (dotxyz == 0.0f)
        return 0;  // c.eq.s f0,0 ; bc1t (v0=0)
    if (scaled == 0.0f)
        return 0;                             // c.eq.s f2,0 ; bc1t (v0=0)
    float inv = ::vu0::vrsqrt(1.0f, dotxyz);  // vrsqrt Q,vf0w,vf7w
    outp[0] = quat[0] * inv;                  // vmulq.xyz vf5,vf5,Q
    outp[1] = quat[1] * inv;
    outp[2] = quat[2] * inv;
    outp[3] = 0.0f;  // swc1 f1(=0),12(s1)
    return 1;        // v0 = 1
}

}  // namespace manager

namespace kernel {
void iosGetStabXZVector(float* out, const float* in);  // 0x400117a0
float iosGetATan2fExact(float x, float z);             // 0x40011480
}  // namespace kernel

namespace manager {
void* getAnimObjResource(unsigned int* h);
bool EntryJudgeVolumeClassObjectGroup(uint8_t* volClass, int32_t groupId, int64_t obj);
}  // namespace manager

namespace manager {

// ================= GROUP (1): body-binding forward bridges =================

// Exact port of SetGeometryPointerNodePosState (PREVIEW MANAGER 0x402ACB68)
// UPGRADED: mods -- SetGeometryPointerNodePosState is hookable
//   `out` is a full host pointer: callers pass host stack blocks that can sit above 4 GB.
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat, void* vec) {
    AOM_MOD_HOOK(SetGeometryPointerNodePosState, out, obj, zero, quat, vec);
    out->object = obj;
    out->state = 1;
    out->parentNodeId = zero;
    std::memcpy(out->position, quat, 16);
    std::memcpy(out->localOffset, vec, 16);
}

}  // namespace manager

namespace manager {

extern volatile const void* _motion_subtree_force_emit_sink;
volatile const void* _motion_subtree_force_emit_sink = nullptr;
void _motionSubtreeForceEmit() {
    _motion_subtree_force_emit_sink =
        reinterpret_cast<const void*>(static_cast<void (*)(void*, void*, void*, void*)>(&isysAddGroupWithLinkParam));
    _motion_subtree_force_emit_sink = reinterpret_cast<const void*>(
        static_cast<bool (*)(uint8_t*, int32_t, int64_t)>(&EntryJudgeVolumeClassObjectGroup));
    _motion_subtree_force_emit_sink = reinterpret_cast<const void*>(
        static_cast<void (*)(float*, const void*, const float*)>(&charrootdyn_getCompleteFittingYQFromYDir));
}

}  // namespace manager
