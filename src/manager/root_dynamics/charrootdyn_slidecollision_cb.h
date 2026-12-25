#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../geometry/layout_class_struct.h"
#include "../collision/collision_finder_hit_struct.h"
#include "../collision/layout_collision_work_struct.h"

namespace manager {

int32_t ClipCollisionFinderWithKeep4DSlopeLimit(float slope, uint8_t* outResult, const float* startPos,
                                                const uint8_t* rayCtx, const float* endPos, const int32_t* finder);

int32_t ClipCollisionFinderWithKeep4DSlopeLimitCB(uint8_t* outHit, uint8_t* a1_endPos, const uint8_t* srcQuad,
                                                  const int32_t* collFinder, uint8_t* volList, int32_t filterCB,
                                                  int32_t hitCB, uint8_t* userData, float limit);

int32_t SlideCollisionFinder4DCB(uint8_t* workCtx, const float* startPosPtr, const float* endPosPtr, uint8_t* params,
                                 uint8_t* collObjList, void* callback, int32_t callbackParam, float radius,
                                 float slideThreshold);

inline int32_t SlideCollisionFinder4D(uint8_t* workCtx, const float* startPosPtr, const float* endPosPtr,
                                      uint8_t* params, uint8_t* collObjList, float radius, float slideThreshold);

inline void getBossDBInfo(uint8_t* out, const uint8_t* in);
float GetPointDistanceFromPlane(const float* plane, const float* point);

// Exact port of charrootdyn_slidecollisionCB (RETAIL MANAGER 0x4025C2A8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40256F00 -- the record grows to 0x88: the hit block at +0x40 (flag
// +0x70), the order pair at +0x80/+0x84; a start behind the hit plane is pushed onto it; callback is a code word
// UPGRADED: mods -- charrootdyn_slidecollisionCB is hookable
inline int32_t charrootdyn_slidecollisionCB(uint8_t* outBuf, const uint8_t* startPos, const uint8_t* endPos,
                                            const float* offset, uint8_t* collParams, uint8_t* collFinder,
                                            void* callback, int32_t callbackParam, float radius, float slideThreshold) {
    AOM_MOD_HOOK(charrootdyn_slidecollisionCB, outBuf, startPos, endPos, offset, collParams, collFinder, callback,
                 callbackParam, radius, slideThreshold);
    using namespace vu0;

    alignas(16) float shiftedEnd[4] = {};
    alignas(16) float shiftedStart[4] = {};
    alignas(16) uint8_t keepRecord[0x50] = {};
    alignas(16) float startCopy[4] = {};
    alignas(16) float endCopy[4] = {};
    alignas(16) float normalOfs[4] = {};
    alignas(16) uint8_t workCtx[0x78] = {};
    alignas(16) float planePush[4] = {};
    ::manager::HslideCollisionResult* const res = reinterpret_cast<::manager::HslideCollisionResult*>(outBuf);
    const ::manager::CollisionFinderHit* const keepHit =
        reinterpret_cast<const ::manager::CollisionFinderHit*>(keepRecord);
    const ::manager::SlideCollisionResult* const slideRes =
        reinterpret_cast<const ::manager::SlideCollisionResult*>(workCtx);
    uint8_t* const hitBlock = reinterpret_cast<uint8_t*>(&res->bossInfo);
    const uint32_t callbackWord = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(callback));

    res->bossInfo.found = 0;
    std::memcpy(startCopy, startPos, 16);
    std::memcpy(endCopy, endPos, 16);
    const vec4f vOffset = load(offset);
    store(shiftedEnd, vadd_xyz(load(endCopy), vOffset));
    store(shiftedStart, vadd_xyz(load(startPos), vOffset));

    int32_t firstHit;
    if (callbackWord != 0)
        firstHit = ClipCollisionFinderWithKeep4DSlopeLimitCB(
            keepRecord, reinterpret_cast<uint8_t*>(startCopy), reinterpret_cast<const uint8_t*>(shiftedEnd),
            reinterpret_cast<const int32_t*>(collParams), collFinder, static_cast<int32_t>(callbackWord), 0,
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(callbackParam))), radius);
    else
        firstHit = ClipCollisionFinderWithKeep4DSlopeLimit(
            radius, keepRecord, startCopy, reinterpret_cast<const uint8_t*>(shiftedEnd),
            reinterpret_cast<const float*>(collParams), reinterpret_cast<const int32_t*>(collFinder));
    const auto miss = [&] {
        std::memcpy(res->prevPos, shiftedStart, 16);
        std::memcpy(res->pos, shiftedEnd, 16);
        return 0;
    };
    if (firstHit == 0)
        return miss();

    const uint8_t* const normal = reinterpret_cast<const uint8_t*>(keepHit->plane);
    const vec4f one = vaddbc_w(VF00, VF00);
    const vec4f no = vmove_xyz(vOffset, vmul(load(normal), vOffset));
    const float dotNO = vmaddbc_z(vmaddabc_y(vaddabc_x(VF00, no), one, no), one, no).x;
    const auto normalSq = [&] {
        vec4f nn = load(normal);
        nn = vmove_xyz(nn, vmul(nn, nn));
        nn.x = vaddbc_y(nn, nn).x;
        nn.x = vaddbc_z(nn, nn).x;
        return nn.x;
    };
    const float ratio = ps2_div(dotNO, normalSq());
    store(normalOfs, vmulbc_xyz_x(load(normal), qmtc2(ratio)));
    store(shiftedEnd, vadd_xyz(load(endPos), load(normalOfs)));
    store(shiftedStart, vadd_xyz(load(startPos), load(normalOfs)));

    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(keepHit->collResult[0])));
    const int32_t order = ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->collisionDepth;
    res->minCollisionDepth = order;
    res->maxCollisionDepth = order;
    getBossDBInfo(hitBlock, keepRecord);

    int32_t slid;
    if (callbackWord != 0)
        slid = SlideCollisionFinder4DCB(workCtx, reinterpret_cast<const float*>(startPos), shiftedEnd, collParams,
                                        collFinder, callback, callbackParam, radius, slideThreshold);
    else
        slid = SlideCollisionFinder4D(workCtx, reinterpret_cast<const float*>(startPos), shiftedEnd, collParams,
                                      collFinder, radius, slideThreshold);
    if (slid == 0)
        return miss();

    const float d =
        GetPointDistanceFromPlane(reinterpret_cast<const float*>(normal), reinterpret_cast<const float*>(startPos));
    if (d < 0.0f) {
        store(planePush, vmulbc_xyz_x(load(normal), qmtc2(-ps2_div(d, normalSq()))));
        store(reinterpret_cast<uint8_t*>(res->prevPos), vadd_xyz(load(startPos), load(planePush)));
        store(reinterpret_cast<uint8_t*>(res->prevPos), vadd_xyz(load(res->prevPos), load(normalOfs)));
    } else {
        store(reinterpret_cast<uint8_t*>(res->prevPos), vadd_xyz(load(startPos), load(normalOfs)));
    }
    std::memcpy(res->pos, slideRes->pos, 16);
    std::memcpy(res->collResult, keepHit->collResult, 8);
    const int32_t slideMin = slideRes->minCollisionDepth;
    const int32_t slideMax = slideRes->maxCollisionDepth;
    if (slideMin < res->minCollisionDepth)
        res->minCollisionDepth = slideMin;
    if (res->maxCollisionDepth < slideMax)
        res->maxCollisionDepth = slideMax;
    std::memcpy(res->plane, normal, 16);
    if (res->bossInfo.found == 0 && slideRes->bossInfo.found != 0)
        std::memcpy(hitBlock, &slideRes->bossInfo, 0x40);
    return slid;
}

}  // namespace manager
