#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../geometry/layout_class_struct.h"
#include "collision_edge_link_db_struct.h"
#include "collision_finder_hit_struct.h"
#include "layout_collision_work_struct.h"

extern "C" std::int32_t aomcc_clip_keep4dFilter(std::uint32_t ps2CodeWord, std::int32_t record, std::uint8_t* userData);

namespace manager {

// ---- callees with faithful in-tree bodies, fwd-declared by exact ABI ----
void GetPlaneFittingPointForUnnormalizedPlane(float* output, const float* plane,  // 0x402ae348
                                              const float* point);
int32_t GetVirtualVerticalPlane(float* out, const float* vec1,  // 0x402add00
                                const float* vec2, const float* vec3, int32_t param);
uint32_t collisionMultiDepSurfBoundary(float scaleLimit, uint8_t* hitOutA,
                                       uint8_t* outB,  // 0x40299028
                                       uint8_t* basis, uint8_t* rayDesc, uint8_t* entry, uint8_t* keyDB);
uint64_t testSegmentGeometryIntersection(float margin, int32_t* outHit, int32_t* outPlane, const float* segStart,
                                         const float* segEnd, uint64_t surface);
std::uint32_t collConstraintSolver(float scale, std::uint32_t* out, std::uint32_t* outPlane, const float* segStart,
                                   std::uint32_t* state, std::uint64_t surface);

inline void getBossDBInfo(std::uint8_t* out, const std::uint8_t* in);  // clip_finder/slide_collision_finder.h

// Exact port of collisionSegmentBspTraverse (RETAIL MANAGER 0x402A6830)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029A608 -- the slope list runs from a working point that codes 5/6
// move; each accepted pass fills the +0x30 hit block; the order pair moves to +0x70/+0x74; t1 is a PS2 code word
// UPGRADED: mods -- collisionSegmentBspTraverse is hookable
// The +0x30 block is the binary's inline expansion of getBossDBInfo.
inline std::uint32_t collisionSegmentBspTraverse(float radius, float slideThreshold, std::uint8_t* out,
                                                 std::uint8_t* in, std::uint8_t* basis, std::uint8_t* finder,
                                                 std::uint8_t* slope, std::uint32_t filterWord,
                                                 std::int32_t filterArg) {
    AOM_MOD_HOOK(collisionSegmentBspTraverse, radius, slideThreshold, out, in, basis, finder, slope, filterWord,
                 filterArg);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    ::manager::SlideCollisionResult* const res = reinterpret_cast<::manager::SlideCollisionResult*>(out);
    const ::manager::CollisionFinderHit* const inHit = reinterpret_cast<const ::manager::CollisionFinderHit*>(in);
    const ::manager::CollisionEdgeLinkDB* const slopeDB =
        reinterpret_cast<const ::manager::CollisionEdgeLinkDB*>(slope);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) float sp0[4] = {};
    alignas(16) float sp10[4] = {};
    alignas(16)::manager::CollisionFinderHit sp20 = {};
    alignas(16) float sp50[4] = {};
    alignas(16) float sp60[4] = {};
    alignas(16) float sp70[4] = {};
    alignas(16) float sp80[4] = {};
    alignas(16) float sp90[4] = {};
    const float f20 = radius;
    const float f21 = slideThreshold;
    std::uint32_t ret = 1;

    std::uint8_t* const userData =
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(filterArg)));
    const auto filtered = [&](const std::uint8_t* elem) {
        return filterWord != 0 && aomcc_clip_keep4dFilter(filterWord,
                                                          static_cast<std::int32_t>(static_cast<std::uint32_t>(
                                                              reinterpret_cast<std::uintptr_t>(elem))),
                                                          userData) == 0;
    };
    const auto layoutOrder = [](const std::uint8_t* entry) {
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(
            ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(*reinterpret_cast<const std::int32_t*>(entry))));
        return ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->collisionDepth;
    };
    std::int32_t* const lo = &res->minCollisionDepth;
    std::int32_t* const hi = &res->maxCollisionDepth;
    const auto widen = [&](const std::uint8_t* entry) {
        const std::int32_t v = layoutOrder(entry);
        if (v < *lo)
            *lo = v;
        if (*hi < v)
            *hi = v;
    };
    const auto offsetAlong = [&](const void* v) {
        const vec4f n = load(v);
        return vmulbc_xyz_x(vmove_xyz(n, vmulq(n, vrsqrt(VF00.w, dot3(n, n)))), qmtc2(f21));
    };

    // One pass: the slope list through collisionMultiDepSurfBoundary from a working copy of start, then the
    // finder list through the segment test and the constraint solver. best is the {point, normal, entry} triple.
    // blk keeps the binary's relative layout: work +0x00, hit +0x10, hitA +0x20, segEnd +0x60 (= hitA+0x40).
    const auto runPass = [&](const float* start, std::uint8_t* best) {
        alignas(16) std::uint8_t blk[0x100] = {};
        std::uint8_t* const work = blk;
        std::uint8_t* const hit = blk + 0x10;
        std::uint8_t* const hitA = blk + 0x20;
        std::uint8_t* const segEnd = blk + 0x60;
        std::uint32_t result = 0;
        if (slope != nullptr) {
            const std::int32_t n = slopeDB->entryCount;
            if (n != 0) {
                std::memcpy(work, start, 16);
                std::uint8_t* elem = ps2ptr<std::uint8_t>(slopeDB->entries.addr);
                for (std::int32_t i = n - 1; i != -1; --i, elem += 20) {
                    if (filtered(elem))
                        continue;
                    const std::uint32_t code = collisionMultiDepSurfBoundary(f20, hitA, hit, work, best, elem, slope);
                    if (code == 0)
                        continue;
                    if (code - 5 < 2)
                        std::memcpy(work, hitA + 0x40, 16);
                    result = code;
                    std::memcpy(best, hitA + 0x40, 16);
                    std::memcpy(best + 0x10, hit, 16);
                    std::memcpy(best + 0x20, elem, 8);
                }
            }
        }
        std::int32_t count = finderObj->entryCount;
        if (finderObj->capacity < count)
            count = finderObj->capacity;
        if (count == 0)
            return result;
        std::uint8_t* elem =
            ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(static_cast<std::int32_t>(finderObj->entryArray.addr)));
        for (std::int32_t i = count - 1; i != -1; --i, elem += 8) {
            if (*reinterpret_cast<const std::int32_t*>(elem) == 0)
                continue;
            if (filtered(elem))
                continue;
            std::memcpy(segEnd, best, 16);
            const std::int32_t r = static_cast<std::int32_t>(testSegmentGeometryIntersection(
                f20, reinterpret_cast<std::int32_t*>(hit), reinterpret_cast<std::int32_t*>(work), start,
                reinterpret_cast<const float*>(segEnd), *reinterpret_cast<const std::uint64_t*>(elem)));
            bool accepted = false;
            if (r == 1) {
                accepted = true;
                std::memcpy(segEnd, hit + 0x40, 16);
            }
            if (r == 0 &&
                collConstraintSolver(f20, reinterpret_cast<std::uint32_t*>(hit), reinterpret_cast<std::uint32_t*>(work),
                                     start, reinterpret_cast<std::uint32_t*>(segEnd),
                                     static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(elem))) != 0)
                accepted = true;
            if (!accepted)
                continue;
            result = accepted;
            std::memcpy(best, hit + 0x40, 16);
            std::memcpy(best + 0x10, work, 16);
            std::memcpy(best + 0x20, elem, 8);
        }
        return result;
    };

    *lo = layoutOrder(reinterpret_cast<const std::uint8_t*>(inHit->collResult));
    *hi = *lo;
    std::memcpy(res->plane, inHit->plane, 16);
    std::memcpy(res->collResult, inHit->collResult, 8);
    GetPlaneFittingPointForUnnormalizedPlane(sp10, inHit->plane, reinterpret_cast<const float*>(basis));
    store(sp50, offsetAlong(reinterpret_cast<const std::uint8_t*>(inHit->plane)));
    store(sp10, vadd_xyz(load(sp10), load(sp50)));
    store(sp0, vadd_xyz(load(in + 0x00), load(sp50)));

    std::memcpy(sp20.hitPos, sp10, 16);
    if (runPass(sp0, reinterpret_cast<std::uint8_t*>(&sp20)) == 0) {
        std::memcpy(out, sp10, 16);
        return ret;
    }
    getBossDBInfo(reinterpret_cast<std::uint8_t*>(&res->bossInfo), reinterpret_cast<const std::uint8_t*>(&sp20));
    widen(reinterpret_cast<const std::uint8_t*>(sp20.collResult));

    if (GetVirtualVerticalPlane(sp80, sp20.plane, inHit->plane, sp20.hitPos, 0) == 0) {
        const vec4f pl = load(sp80);
        const vec4f pt = load(basis);
        const float d =
            ps2_fadd(ps2_fadd(ps2_fadd(ps2_fmul(pl.x, pt.x), ps2_fmul(pl.y, pt.y)), ps2_fmul(pl.z, pt.z)), pl.w);
        if (d < 0.0f && GetVirtualVerticalPlane(sp80, inHit->plane, sp20.plane, sp20.hitPos, 0) == 0) {
            GetPlaneFittingPointForUnnormalizedPlane(sp70, sp80, sp10);
            store(sp90, offsetAlong(sp80));
            store(sp70, vadd_xyz(load(sp70), load(sp90)));
            store(sp60, vadd_xyz(load(sp20.hitPos), load(sp90)));
            ret = 2;
        }
    }
    if (ret != 2) {
        GetPlaneFittingPointForUnnormalizedPlane(sp70, sp20.plane, reinterpret_cast<const float*>(basis));
        store(sp90, offsetAlong(sp20.plane));
        store(sp70, vadd_xyz(load(sp70), load(sp90)));
        store(sp60, vadd_xyz(load(sp20.hitPos), load(sp90)));
    }

    alignas(16) std::uint8_t best2[0x30] = {};
    std::memcpy(best2, sp70, 16);
    if (runPass(sp60, best2) == 0) {
        std::memcpy(out, sp70, 16);
        return ret;
    }
    std::memcpy(out, best2, 16);
    getBossDBInfo(reinterpret_cast<std::uint8_t*>(&res->bossInfo), best2);
    widen(best2 + 0x20);
    return ret;
}

}  // namespace manager
