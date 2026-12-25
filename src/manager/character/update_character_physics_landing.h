#pragma once

#include <cstdint>
#include "../collision/collision_finder_hit_struct.h"
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "character_class_struct.h"
#include "../motion/motion_kind_struct.h"

extern "C" std::int64_t charrootdyn_slideExceptionJudgeCB(std::int32_t* entry, std::int32_t param);
extern "C" std::int64_t CheckUnderVariableXZSurface(std::uint8_t*, const std::uint8_t*, const std::uint8_t*,
                                                    const std::uint8_t*);  // 0x402A1E58

namespace manager {
void ForceUnparentLayoutObj(std::int32_t obj);
inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius);
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);  // 0x402AC758
inline void GetPlaneFittingVector(float* out, const float* a, const float* b);        // 0x402AE550
inline std::uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);  // 0x402ACBD0
inline void charrootdyn_setLandingStatus(std::uint8_t* obj, ::manager::GeometryPointer* geom_point,
                                         float time_scale);      // 0x40257F38
inline float GetDistanceSquare(const float* a, const float* b);  // 0x402AFAA0
std::int32_t* ClipCollisionFinderCallBack(std::uint8_t* rayCtx, const float* rayParams, const std::int32_t* raySegment,
                                          std::int32_t* collDB, void* filterCB,
                                          std::int32_t filterParam);  // 0x402A09F0
inline std::int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos,
                                         std::int32_t* finder);  // 0x402A0AF8
inline void GetCollisionDBLastPointOnCurrentPlane(float* outPoint, std::uint8_t* collisionDB,
                                                  const float* refPoint);        // 0x402A30F0
inline std::uint8_t* GetCollisionDBPlane(std::uint8_t* collResultPtr);           // 0x402A04D0
inline float GetPointDistanceFromPlane(const float* plane, const float* point);  // 0x402AE0A0
inline std::int32_t charrootdyn_HslidecollisionCB(std::uint8_t* outResult, std::uint8_t* rayStart, std::uint8_t* rayEnd,
                                                  std::uint8_t* offset, float slopeLimit, float moveScale,
                                                  std::uint8_t* finder, std::uint8_t* t1_cbMode, std::uint8_t* t2_cb1,
                                                  std::uint8_t* t3_cb2,
                                                  std::uint32_t sp0_secondHitJudge);  // 0x4025B770
}  // 0x4026F6D0
namespace manager {
inline void charrootdyn_acceptMotionRootOffset(float* outOffset, ::manager::CharacterClass* charClass,
                                               float deltaTime);  // 0x402545D8
void charrootdyn_getRegularColFinderPosition(float* output, std::uint8_t* obj, const float* quat,
                                             const float* pos);         // 0x4025DF08
inline std::int32_t GetCharaVCollisionStatus(std::uint8_t* charClass);  // 0x402560D0
inline void charrootdyn_getChainStatus(std::int32_t charaObj);          // 0x40255E30
inline void charrootdyn_setkeepcolhitstatus(uint8_t* charClass, const int32_t* parentObjPtr, const float* basePos,
                                            const float* hitVec, const uint8_t* keepRec, float scale);
namespace landing_status_detail {}
}  // namespace manager::landing_status_detail
namespace manager {
using namespace landing_status_detail;
}

namespace manager {

// Exact port of updateCharacterPhysics (RETAIL MANAGER 0x4025D7B8), unnamed FUN_40258158
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40258158 -- water-mode probe offset, five-byte H-slide state and judge word, setkeepcolhitstatus, PS2-addressed judge flag pair for the landing clips
inline std::int32_t updateCharacterPhysics(std::int32_t obj, std::int32_t /*a1_unused*/, std::int32_t rootDynMove,
                                           std::int32_t /*a3_unused*/, std::int32_t windFlag, std::int32_t withMotion,
                                           float deltaTime, float invDeltaTime) {
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    // sp+0x1B0 is the judge's flag pair and must be PS2-addressable.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x340, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    float* const refPoint10 = reinterpret_cast<float*>(sp + 0x10);
    float* const forceStep = reinterpret_cast<float*>(sp + 0x20);
    float* const moveDelta = reinterpret_cast<float*>(sp + 0x30);
    float* const windStep = reinterpret_cast<float*>(sp + 0x30);
    std::uint8_t* const rayCtx40 = sp + 0x40;
    float* const waterFinderPos = reinterpret_cast<float*>(sp + 0x90);
    float* const waterPrevFinderPos = reinterpret_cast<float*>(sp + 0xa0);
    std::uint8_t* const slideResult = sp + 0xb0;
    ::manager::HslideCollisionResult* const slideResultRes =
        reinterpret_cast<::manager::HslideCollisionResult*>(slideResult);
    std::uint8_t* const sp140 = sp + 0x140;
    std::uint8_t* const motionRootOffset = sp + 0x150;
    std::uint8_t* const slideStart = sp + 0x160;
    std::uint8_t* const lastPlanePoint = sp + 0x160;
    std::uint8_t* const slideEnd = sp + 0x170;
    std::uint8_t* const fallDelta = sp + 0x170;
    std::uint8_t* const slideFlagsArg = sp + 0x180;
    std::uint8_t* const slideFlags = sp + 0x190;
    std::uint8_t* const sp1A0 = sp + 0x1a0;
    std::uint8_t* const judgeFlags = sp + 0x1b0;
    std::uint8_t* const velRayEnd = sp + 0x1c0;
    std::uint8_t* const surfaceProbeEnd = sp + 0x1c0;
    std::uint8_t* const downRayEnd = sp + 0x1d0;
    std::uint8_t* const surfaceResult = sp + 0x1d0;
    float* const velStep = reinterpret_cast<float*>(sp + 0x1e0);
    float* const lastPoint = reinterpret_cast<float*>(sp + 0x1f0);
    float* const refPoint200 = reinterpret_cast<float*>(sp + 0x200);
    float* const hitOffset = reinterpret_cast<float*>(sp + 0x210);
    float* const surfacePos = reinterpret_cast<float*>(sp + 0x210);
    std::uint8_t* const underProbeEnd = sp + 0x220;
    std::uint8_t* const underResult = sp + 0x230;
    std::uint8_t* const rayCtx280 = sp + 0x280;
    std::uint8_t* const underRayEnd = sp + 0x2d0;
    std::uint8_t* const rayCtx2E0 = sp + 0x2e0;
    std::uint8_t* const surfaceRayEnd = sp + 0x330;

    void* const kSlideExceptionJudge = reinterpret_cast<void*>(&charrootdyn_slideExceptionJudgeCB);
    const float kSlideEps = __builtin_bit_cast(float, 0x3C23D70Au);

    const float f21 = invDeltaTime;
    float f20 = deltaTime;

    const std::int32_t cc = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    ::manager::CharacterClass* const ccObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(cc));
    std::uint8_t* const dbSlotA = ccObj->collisionFinder;
    const std::int32_t waterPtr = ccObj->characterTypeGroups + static_cast<std::int32_t>(ccObj->characterType) * 4;
    float* const dbSlotB = ccObj->collisionFinderPos;
    const std::int32_t prevPos = static_cast<std::int32_t>(ccObj->layout.prevPosPtr.addr);
    float* const vel = ccObj->layout.velocity;
    const std::int32_t quatPtr = static_cast<std::int32_t>(ccObj->layout.quatPtr.addr);
    const std::int32_t pos = static_cast<std::int32_t>(ccObj->layout.posPtr.addr);
    const std::int32_t curAnimAddr = static_cast<std::int32_t>(ccObj->animation.curAnimation.addr);
    const ::manager::MotionKind* const curAnim = ccObj->animation.curAnimation.get();
    const float collRadius = ccObj->collisionRadius;

    std::memcpy(refPoint10, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(prevPos)), 16);
    ::manager::ForceUnparentLayoutObj(obj);

    if (withMotion != 0) {
        store(forceStep, quat_matrix_mul(load(ccObj->motionFallWork.rotation),
                                         load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(rootDynMove)))));
        store(forceStep, vmulbc_x(load(forceStep), qmtc2(f20)));
        store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos)),
              vadd_xyz(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos))), load(forceStep)));
        store(moveDelta, vsub(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos))),
                              load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(prevPos)))));
        store(vel, vmulbc_xyz_x(load(moveDelta), qmtc2(f21)));
        *reinterpret_cast<std::int32_t*>(&vel[3]) = 0;
    } else {
        // 0xC16B3332; s7+0x80 is read with no null test.
        const float gAccel = curAnim->gravityScale * -14.699999f;
        vel[1] = vel[1] + gAccel * f20;
        const float sumFall = ccObj->airDragTime + (curAnimAddr != 0 ? curAnim->airDragTime : 0.0f);
        float damp = 0.0f;
        if (!(sumFall < f20))
            damp = 1.0f - vu0::ps2_div(f20, sumFall);
        vel[0] = vel[0] * damp;
        vel[2] = vel[2] * damp;
        store(moveDelta, vmulbc_xyz_x(load(vel), qmtc2(f20)));
        moveDelta[1] = moveDelta[1] + gAccel * 0.5f * f20 * f20;
        store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos)),
              vadd_xyz(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(prevPos))), load(moveDelta)));
    }

    if (windFlag != 0) {
        float* const windAcc = ccObj->windVelocity;
        if (ccObj->windForceMoveRequest != 0) {
            const float wScale = f20 * ccObj->windScale * curAnim->windScale;
            store(windStep, vmulbc_xyz_x(load(ccObj->layout.geoDynamics->relativeWind), qmtc2(wScale)));
            if (ccObj->layout.hasGeometryPointer != 0) {
                const float* const plane = ::manager::GetGeometryPointerSurfacePlane(&ccObj->layout.geometryPointer);
                ::manager::GetPlaneFittingVector(windStep, plane, windStep);
            }
            ccObj->windForceMoveRequest = 0;
        } else {
            std::memset(windStep, 0, 16);
        }
        float t = f20 + f20;
        if (1.0f <= t)
            t = 1.0f;
        {
            const vec4f vf7 = qmtc2(t);
            const vec4f acc = vmulabc_x(load(windStep), vf7);
            const vec4f vf8inv = vsubbc_x(VF00, vf7);
            store(windAcc, vmaddbc_w(acc, load(windAcc), vf8inv));
        }
        const std::int32_t pp = static_cast<std::int32_t>(ccObj->layout.posPtr.addr);
        store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pp)),
              vadd_xyz(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pp))), load(windAcc)));
    }

    charrootdyn_getRegularColFinderPosition(dbSlotB, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cc)),
                                            ps2ptr<const float>(static_cast<std::uint32_t>(quatPtr)),
                                            ps2ptr<const float>(static_cast<std::uint32_t>(pos)));

    const std::uint8_t* const parentArg = static_cast<std::uint32_t>(curAnimAddr) != 0
                                              ? ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(curAnimAddr))
                                              : nullptr;
    if (ccObj->characterType == ::manager::kCharacterTypePlayer) {
        const float kWaterLift = 0.25f;  // 0x3E800000
        std::memcpy(waterFinderPos, dbSlotB, 16);
        std::memcpy(waterPrevFinderPos, ccObj->prevCollisionFinderPos, 16);
        waterFinderPos[1] = waterFinderPos[1] - kWaterLift;
        waterPrevFinderPos[1] = waterPrevFinderPos[1] - kWaterLift;
        charrootdyn_getCollisionDB(reinterpret_cast<std::uint32_t*>(dbSlotA), waterPtr, obj, waterFinderPos,
                                   waterPrevFinderPos, parentArg, collRadius + kWaterLift);
    } else {
        charrootdyn_getCollisionDB(reinterpret_cast<std::uint32_t*>(dbSlotA), waterPtr, obj, dbSlotB,
                                   &ccObj->prevCollisionFinderPos[0], parentArg, collRadius);
    }

    std::uint8_t* const rootOff = sp140;
    store(rootOff, quat_matrix_mul(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatPtr))),
                                   load(ccObj->collisionSphere)));
    ::manager::charrootdyn_acceptMotionRootOffset(reinterpret_cast<float*>(motionRootOffset), ccObj, f20);
    f20 = ccObj->collisionSphere[3];
    store(slideStart, vadd_xyz(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(prevPos))), load(rootOff)));
    store(slideEnd, vadd_xyz(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos))), load(rootOff)));

    const std::uint32_t edgeMode = (static_cast<std::uint32_t>(static_cast<std::int32_t>(
                                        ps2ptr<::manager::CharacterClassDef>(
                                            static_cast<std::uint32_t>(static_cast<std::int32_t>(ccObj->classDef)))
                                            ->vColProbeFlags)) >>
                                    1) &
                                   1u;
    bool useEdge = false;
    if (edgeMode != 0) {
        const std::uint32_t pf = curAnim->motionFlags;
        const std::uint32_t edgeBits = ((pf >> 8) | (pf >> 11) | (pf >> 9) | (pf >> 6)) & 1u;
        useEdge = ((pf >> 15) & 1u) == 0 || edgeBits != 0;
    }
    std::int32_t slideHit;
    if (useEdge) {
        std::memset(slideFlags, 0, 5);
        slideFlags[0] = static_cast<std::uint8_t>((curAnim->motionFlags >> 11) & 1u);
        slideFlags[1] = static_cast<std::uint8_t>((curAnim->motionFlags >> 15) & 1u);
        std::memcpy(slideFlagsArg, slideFlags, 5);
        slideHit = ::manager::charrootdyn_HslidecollisionCB(
            slideResult, slideStart, slideEnd, motionRootOffset, f20, kSlideEps, dbSlotA,
            ps2ptr<std::uint8_t>(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::collisionSurfTypeStateFilterCB)),
            ps2ptr<std::uint8_t>(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::collisionStateLatchCB)),
            slideFlagsArg,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::hslideHitPairSurfaceJudge));
    } else {
        slideHit = ::manager::charrootdyn_HslidecollisionCB(slideResult, slideStart, slideEnd, motionRootOffset, f20,
                                                            kSlideEps, dbSlotA, nullptr, nullptr, nullptr, 0u);
    }

    store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(prevPos)),
          vmove_xyz(load(slideResultRes->prevPos), vsub(load(slideResultRes->prevPos), load(rootOff))));
    store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos)),
          vmove_xyz(load(slideResult), vsub(load(slideResult), load(rootOff))));

    if (slideHit != 0) {
        ::manager::charrootdyn_setkeepcolhitstatus(
            ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cc)), slideResultRes->collResult,
            ps2ptr<const float>(static_cast<std::uint32_t>(pos)), slideResultRes->plane,
            reinterpret_cast<const std::uint8_t*>(&slideResultRes->bossInfo), ccObj->collisionSphereRadius);
        ::manager::GetCollisionDBLastPointOnCurrentPlane(reinterpret_cast<float*>(lastPlanePoint),
                                                         reinterpret_cast<std::uint8_t*>(slideResultRes->collResult),
                                                         refPoint10);
        const float d = ::manager::GetDistanceSquare(reinterpret_cast<const float*>(lastPlanePoint),
                                                     ps2ptr<const float>(static_cast<std::uint32_t>(pos)));
        if (d < 0.0009999999f) {  // 0x3A83126E
            ccObj->slideBlocked = 1;
            if (vel[1] < -10.0f) {
                store(fallDelta, vsub(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos))), load(refPoint10)));
                store(vel, vmulbc_xyz_x(load(fallDelta), qmtc2(f21)));
                *reinterpret_cast<std::int32_t*>(&vel[3]) = 0;
            }
        }
        charrootdyn_getRegularColFinderPosition(dbSlotB, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cc)),
                                                ps2ptr<const float>(static_cast<std::uint32_t>(quatPtr)),
                                                ps2ptr<const float>(static_cast<std::uint32_t>(pos)));
    }

    std::uint8_t* const prevProbe = sp + 0x170;
    std::uint8_t* const curProbe = sp1A0;
    std::memcpy(prevProbe, refPoint10, 16);
    f20 = ccObj->rootHeight;
    std::memcpy(curProbe, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos)), 16);
    {
        const float offY = *reinterpret_cast<float*>(rootOff + 0x4);
        *reinterpret_cast<float*>(prevProbe + 0x4) = *reinterpret_cast<float*>(prevProbe + 0x4) + offY;
        *reinterpret_cast<float*>(curProbe + 0x4) = *reinterpret_cast<float*>(curProbe + 0x4) + offY;
    }
    {
        std::int32_t* const pair = reinterpret_cast<std::int32_t*>(judgeFlags);
        const std::uint32_t pf = curAnim->motionFlags;
        pair[0] = ((pf >> 11) & 1u) != 0 ? static_cast<std::int32_t>(edgeMode) : 0;
        pair[1] = static_cast<std::int32_t>((pf >> 15) & 1u);
    }
    const std::int32_t judgeArg = static_cast<std::int32_t>(static_cast<std::uint32_t>(s_frame + 0x1b0));

    store(velStep, normalize3(load(vel)));
    store(velStep, vmulbc_xyz_x(load(velStep), qmtc2(f20)));
    store(velRayEnd, vadd_xyz(load(curProbe), load(velStep)));
    std::memcpy(downRayEnd, curProbe, 16);
    *reinterpret_cast<float*>(downRayEnd + 0x4) = *reinterpret_cast<float*>(downRayEnd + 0x4) - f20;

    // s0 is the constant judge word (0x4025DE80), so the ClipCollisionFinder arms at 0x4025DF68/0x4025DFB0
    // are unreachable.
    bool valid = ::manager::ClipCollisionFinderCallBack(rayCtx40, reinterpret_cast<const float*>(curProbe),
                                                        reinterpret_cast<const std::int32_t*>(downRayEnd),
                                                        reinterpret_cast<std::int32_t*>(dbSlotA), kSlideExceptionJudge,
                                                        judgeArg) != nullptr ||
                 ::manager::ClipCollisionFinderCallBack(rayCtx40, reinterpret_cast<const float*>(curProbe),
                                                        reinterpret_cast<const std::int32_t*>(velRayEnd),
                                                        reinterpret_cast<std::int32_t*>(dbSlotA), kSlideExceptionJudge,
                                                        judgeArg) != nullptr;
    if (valid) {
        std::uint8_t* const geom =
            ::manager::GetGeometryPointerCollisionDB(reinterpret_cast<::manager::GeometryPointer*>(rayCtx40));
        store(hitOffset, vmove_xyz(load(rayCtx40 + 0x40), vsub(load(rayCtx40 + 0x40), load(curProbe))));
        store(refPoint200, vadd_xyz(load(prevProbe), load(hitOffset)));
        ::manager::GetCollisionDBLastPointOnCurrentPlane(lastPoint, geom, refPoint200);
        const float* const plane = reinterpret_cast<const float*>(::manager::GetCollisionDBPlane(geom));
        const float dist = ::manager::GetPointDistanceFromPlane(plane, lastPoint);
        valid = (-0.0009999999f <= dist);  // 0xBA83126E
    }

    if (valid) {
        ::manager::charrootdyn_setLandingStatus(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)),
                                                reinterpret_cast<::manager::GeometryPointer*>(rayCtx40), f21);
    } else if (slideHit != 0) {
        if (0.099999994f < slideResultRes->plane[1]) {
            const vec4f v = load(vel);
            if (25.0f < (v.x * v.x + v.y * v.y) + v.z * v.z) {
                store(vel, vmulbc_xyz_x(v, qmtc2(0.90000004f)));
            }
        }
    }

    std::memcpy(surfaceProbeEnd, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos)), 16);
    *reinterpret_cast<float*>(surfaceProbeEnd + 0x4) = *reinterpret_cast<float*>(surfaceProbeEnd + 0x4) - f20;
    if (::CheckUnderVariableXZSurface(surfaceResult, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos)),
                                      surfaceProbeEnd,
                                      ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(waterPtr))) != 0) {
        ccObj->hitWaterSurface = 1;
    }
    f20 = -f20;
    {
        const std::int32_t waterPtr2 =
            (static_cast<std::int32_t>(ccObj->characterType) << 2) + ccObj->characterTypeGroups;
        std::memcpy(underProbeEnd, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos)), 16);
        *reinterpret_cast<float*>(underProbeEnd + 0x4) = *reinterpret_cast<float*>(underProbeEnd + 0x4) + f20;
        bool underFinal = false;
        if (::CheckUnderVariableXZSurface(underResult, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos)),
                                          underProbeEnd,
                                          ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(waterPtr2))) != 0) {
            std::memcpy(underRayEnd, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos)), 16);
            *reinterpret_cast<float*>(underRayEnd + 0x4) = *reinterpret_cast<float*>(underRayEnd + 0x4) + f20;
            const std::int32_t* const h3 = ::manager::ClipCollisionFinderCallBack(
                rayCtx280, ps2ptr<const float>(static_cast<std::uint32_t>(pos)),
                reinterpret_cast<const std::int32_t*>(underRayEnd), reinterpret_cast<std::int32_t*>(dbSlotA),
                kSlideExceptionJudge, 0);
            if (h3 == nullptr || !(reinterpret_cast<const ::manager::CollisionPoint*>(underResult)->hitPoint[1] <
                                   reinterpret_cast<const ::manager::CollisionPoint*>(rayCtx280)->hitPoint[1])) {
                std::memcpy(surfacePos, reinterpret_cast<const ::manager::CollisionPoint*>(underResult)->hitPoint, 16);
                underFinal = true;
            }
        }
        if (underFinal) {
            std::memcpy(surfaceRayEnd, surfacePos, 16);
            *reinterpret_cast<float*>(surfaceRayEnd + 0x4) =
                *reinterpret_cast<float*>(surfaceRayEnd + 0x4) + (f20 + f20);
            const std::int32_t* const h4 = ::manager::ClipCollisionFinderCallBack(
                rayCtx2E0, surfacePos, reinterpret_cast<const std::int32_t*>(surfaceRayEnd),
                reinterpret_cast<std::int32_t*>(dbSlotA), kSlideExceptionJudge, 0);
            ccObj->waterDepth =
                (h4 != nullptr)
                    ? surfacePos[1] - reinterpret_cast<const ::manager::CollisionPoint*>(rayCtx2E0)->hitPoint[1]
                    : -f20 + -f20;
            ccObj->waterIn = 1;
            ccObj->waterSurfaceY = surfacePos[1];
            ccObj->waterIntrusion = surfacePos[1] - (ps2ptr<const vec4f>(static_cast<std::uint32_t>(pos))->y + f20);
        }
    }

    (void)GetCharaVCollisionStatus(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cc)));
    charrootdyn_getChainStatus(obj);
    if (ccObj->fallDownTopPos[1] < *ps2ptr<float>(static_cast<std::uint32_t>(pos) + 4)) {
        std::memcpy(ccObj->fallDownTopPos, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pos)), 16);
    }

    return *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(pos));
}

}  // namespace manager
