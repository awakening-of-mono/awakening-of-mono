#pragma once

#include <cstdint>
#include "../collision/collision_finder_hit_struct.h"
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../character/character_class_struct.h"
#include "lying_still_backend.h"

namespace kernel {
void StabilizeToYRotQuaternion(float* quat);  // 1-arg, in-place (0x40010168)
}  // namespace kernel

namespace manager {

void charrootdyn_getInterpVector(float t, vu0::vec4f* out, const vu0::vec4f& a, const vu0::vec4f& b);

std::int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass* charClass,
                                                            const float* posOffset, const float* localOffset);

void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);

int charrootdyn_addWindDynamicsToRoot(::manager::CharacterClass* obj, float windMoveScale, float deltaTime);

const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);

void charrootdyn_getPlaneYFittingVector(vu0::vec4f* outVec, const float* plane, const vu0::vec4f* inVec);

int charrootdyn_addSlideElement(uint8_t* out_result, uint8_t* outPos, const uint8_t* in_vec, uint8_t* addend,
                                uint8_t* base_struct, float param_f12, float param_f13, float param_f14,
                                float param_f15);

void charrootdyn_getRegularColFinderPosition(float* output, uint8_t* obj, const float* quat, const float* pos);

inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius);

inline void charrootdyn_acceptMotionRootOffset(float* outOffset, ::manager::CharacterClass* charClass,
                                               float deltaTime);  // 0x402545D8

int64_t GetCollisionEdgeLinkDBVWallFinder(int32_t finder, int32_t* edgeInfo);

// FlushCollisionEdgeLinkDBVWallFinder (0x402a4408).
// 2-insn body *(finder+0x20)=0, verified against the raw disasm of image 0x400F4408.
// (0x40274e28, cited by the old banner, is GameLightCalcImpact -- a mis-anchor, not a dup.)
void FlushCollisionEdgeLinkDBVWallFinder(int32_t finder);

std::int32_t charrootdyn_slidecollision(std::uint8_t* outBuf, const std::uint8_t* startPos, const std::uint8_t* endPos,
                                        const float* offset, std::uint8_t* collParams, std::uint8_t* collFinder,
                                        std::int32_t callback, std::int32_t callbackParam, float radius,
                                        float slideThreshold);

inline void charrootdyn_setkeepcolhitstatus(uint8_t* charClass, const int32_t* parentObjPtr, const float* basePos,
                                            const float* hitVec, const uint8_t* keepRec, float scale);

void charrootdyn_restoreposition(std::uint8_t* out, std::uint8_t* obj, std::uint8_t* quat, std::uint8_t* pos,
                                 std::uint8_t* vec, int flag);  // 0x4025DD08

int charrootdyn_getLandingSurface(std::uint8_t* result, std::int32_t* collDB, const float* rayStart, const float* pos,
                                  float negInput);

void charrootdyn_setHColFindStatus(::manager::CharacterClass* charClass, ::manager::GeometryPointer* sp0, float zero);

std::int32_t charrootdyn_getWaterStatus(::manager::CharacterClass* charClass, float* outPos, float zero,
                                        std::int32_t waterEntry, std::int32_t* collDB, const float* pos);

void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);

std::int32_t ClipCollisionFinderWithKeep(std::uint8_t* out, const float* endPos, const std::uint8_t* startPos,
                                         const std::int32_t* finder, float limit);

int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);

void ForceUnparentLayoutObj(std::int32_t obj);

void charrootdyn_getGPPlaneInfo(::manager::CharacterClass* charClass, ::manager::GeometryPointer* planeOut);

// ClipCollisionFinder (0x402a0af8) (no float — verified:
// zero f12 refs in the callee body). v0 tested non-null.
inline int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos, int32_t* finder);

std::int32_t charrootdyn_detectCharEdge(std::int32_t edgeWork, std::int32_t geoDB, std::uint8_t* geoPos,
                                        std::int32_t finder, std::int32_t t0_zero, std::uint8_t* invMatrix,
                                        float f12_range);

int32_t charrootdyn_getNipPlaneStatus(float* out, ::manager::CharacterClass* charClass,
                                      ::manager::GeometryPointer* geoPtr);

int32_t GetCharaVCollisionStatus(uint8_t* charClass);

void charrootdyn_getChainStatus(std::int32_t charaObj);

void charrootdyn_getvelocity(float* out, const float* cur, const float* prev, float scale);

// Exact port of xz (RETAIL MANAGER 0x4026CB38)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40267040 -- 0x88 slide record; a parent record drops the landing
// UPGRADED: lying_still -- a player collapsed at the end of a fight is not pushed downhill by the ground he lies on
// UPGRADED: mods -- xz is hookable
// probe's foot offset, a kept landing is re-clipped from the found point, and the layout flag bits moved up by two
inline void xz(int32_t obj, int32_t rootOffset, float interpRatio, float deltaTime, float invDeltaTime,
               int32_t rootDynMove, int32_t useCollFinder, int32_t windFlag) {
    AOM_MOD_HOOK(xz, obj, rootOffset, interpRatio, deltaTime, invDeltaTime, rootDynMove, useCollFinder, windFlag);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    extern int32_t DldSysUndefSymbol;

    alignas(16) float sphereOfs[4] = {};
    alignas(16) float rootOfsGoal[4] = {};
    alignas(16) float moveVec[4] = {};
    alignas(16) float motionRootOffset[4] = {};
    alignas(16) float slideStart[4] = {};
    alignas(16) uint8_t sp40_1[0x50] = {};
    alignas(16) float waterPos[4] = {};
    alignas(16) float slideEnd[4] = {};
    alignas(16) uint8_t slideRecord[0x88] = {};
    const ::manager::HslideCollisionResult* const slideRecordRes =
        reinterpret_cast<const ::manager::HslideCollisionResult*>(slideRecord);
    alignas(16) float geometryPointerPos[4] = {};
    alignas(16) float landPos[4] = {};
    alignas(16) uint8_t keepRecord[0x28] = {};
    alignas(16) float downOfs[4] = {};
    alignas(16) float geoEdgePos[4] = {};
    alignas(16) float downProbeEnd[4] = {};
    alignas(16) float parentGeoPos[4] = {};
    alignas(16) float invMat[16] = {};
    alignas(16) uint8_t clipRecord[0x50] = {};
    alignas(16) float endPos[4] = {};
    alignas(16) float startPos[4] = {};
    alignas(16) uint8_t keptLanding[0x50] = {};
    alignas(16) float rootRow0[4] = {};
    alignas(16) float rootRow1[4] = {};
    alignas(16) float rootRow2[4] = {};
    alignas(16) float rootRow3[4] = {};
    alignas(16) float keptPos[4] = {};
    alignas(16) uint8_t keepRecord2[0x28] = {};

    const float f23 = deltaTime;
    const float f27 = invDeltaTime;

    ::manager::CharacterClass* const ccObj = ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    ::manager::CharacterClass* const ccClass = reinterpret_cast<::manager::CharacterClass*>(cc);
    const uint32_t layout = ccObj->animation.curAnimation.addr;
    ::manager::GeometryPointer* const geo =
        reinterpret_cast<::manager::GeometryPointer*>(&ccObj->layout.geometryPointer);
    uint8_t* const rootOfs = reinterpret_cast<uint8_t*>(&ccObj->motionInterpRootOfs[0]);
    uint8_t* const finder = ccObj->collisionFinder;
    uint8_t* const finderPos = reinterpret_cast<uint8_t*>(&ccObj->collisionFinderPos[0]);
    uint8_t* const pos = ps2ptr<uint8_t>(ccObj->layout.posPtr.addr);
    uint8_t* const quat = ps2ptr<uint8_t>(ccObj->layout.quatPtr.addr);
    const uint32_t prevAddr = ccObj->layout.prevPosPtr.addr;
    uint8_t* const prev = ps2ptr<uint8_t>(prevAddr);
    const float collRadius = ccObj->collisionRadius;
    int32_t slideHit = 0;
    const int32_t vwall = ccObj->collisionEdgeLinkDB;
    int32_t windHit = 0;

    uint32_t rec = 0;
    {
        const uint32_t refAddr = layout + 12;
        const uint32_t flags = *ps2ptr<uint32_t>(refAddr);
        const uint32_t mask = flags & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t res = mask ? *ps2ptr<uint32_t>(refAddr - mask) : 0;
        if (res != 0 && res != static_cast<uint32_t>(DldSysUndefSymbol))
            rec = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(res)->dataAdrs +
                  ((flags >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(res)->type->recordSize;
    }

    std::memset(rootOfsGoal, 0, 16);
    rootOfsGoal[3] = 1.0f;
    rootOfsGoal[1] = *(ps2ptr<float>(static_cast<uint32_t>(rootOffset)) + 1);
    charrootdyn_getInterpVector(interpRatio, reinterpret_cast<vec4f*>(rootOfs),
                                *reinterpret_cast<const vec4f*>(rootOfsGoal), *reinterpret_cast<const vec4f*>(rootOfs));
    (void)charrootdyn_updateCharacterClassParentGeometry(ccObj, ::ZeroPoint, reinterpret_cast<const float*>(rootOfs));
    ::kernel::StabilizeToYRotQuaternion(reinterpret_cast<float*>(quat));
    SetLayoutClassRootQuaternion(cc, reinterpret_cast<const float*>(quat));
    if (windFlag != 0)
        windHit = charrootdyn_addWindDynamicsToRoot(ccObj, ccObj->windMoveScale, f23);

    if (static_cast<const int8_t>(ccObj->slipRequest) != ::manager::kSlipRequestNoClimbable) {
        std::memcpy(ccObj->rootDynLocalMove, ps2ptr<uint8_t>(static_cast<uint32_t>(rootDynMove)), 16);
        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quat), r0, r1, r2);
            store(moveVec, mat4_mul_vec4(r0, r1, r2, VF00, load(ccObj->rootDynLocalMove)));
        }
        if (ccObj->layout.hasGeometryPointer != 0 &&
            (static_cast<uint32_t>(ps2ptr<::manager::MotionKind>(layout)->playSpeedFlags) & 1) != 0) {
            reinterpret_cast<uint32_t&>(moveVec[1]) = 0;
            const float* const plane = GetGeometryPointerSurfacePlane(geo);
            charrootdyn_getPlaneYFittingVector(reinterpret_cast<vec4f*>(moveVec), plane,
                                               reinterpret_cast<const vec4f*>(moveVec));
        }
        store(moveVec, vmulbc_x(load(moveVec), qmtc2(f23)));
        store(pos, vadd_xyz(load(pos), load(moveVec)));
    }

    const int32_t slideElem = charrootdyn_addSlideElement(
        reinterpret_cast<uint8_t*>(&ccObj->slideVector[0]), pos, reinterpret_cast<uint8_t*>(&ccObj->slideVector[0]),
        pos, cc, ps2ptr<::manager::MotionKind>(layout)->slidePowBaseLow,
        ps2ptr<::manager::MotionKind>(layout)->slidePowBaseHigh, 0.699999988079071044921875f, f23);

    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quat), r0, r1, r2);
        store(sphereOfs, mat4_mul_vec4(r0, r1, r2, VF00, load(ccObj->collisionSphere)));
    }

    const float sphereRadius = ccObj->collisionSphere[3];
    charrootdyn_getRegularColFinderPosition(reinterpret_cast<float*>(finderPos), cc,
                                            reinterpret_cast<const float*>(quat), reinterpret_cast<const float*>(pos));
    {
        const int32_t entry = ccObj->characterTypeGroups + (static_cast<int32_t>(ccObj->characterType) << 2);
        charrootdyn_getCollisionDB(reinterpret_cast<uint32_t*>(finder), entry, obj,
                                   reinterpret_cast<const float*>(finderPos), &ccObj->prevCollisionFinderPos[0],
                                   layout != 0 ? ps2ptr<const uint8_t>(layout) : nullptr, collRadius);
    }
    charrootdyn_acceptMotionRootOffset(motionRootOffset, ccObj, f23);

    if (useCollFinder != 0) {
        const float slideRadius = ccObj->collisionSphere[3];
        store(slideStart, vadd_xyz(load(prev), load(sphereOfs)));
        store(slideEnd, vadd_xyz(load(pos), load(sphereOfs)));
        if (vwall != 0) {
            if (static_cast<const int8_t>(ccObj->xzVWallFinderEnable) != 0)
                (void)GetCollisionEdgeLinkDBVWallFinder(vwall, reinterpret_cast<int32_t*>(finder));
            else
                FlushCollisionEdgeLinkDBVWallFinder(vwall);
        }
        slideHit = charrootdyn_slidecollision(
            slideRecord, reinterpret_cast<const uint8_t*>(slideStart), reinterpret_cast<const uint8_t*>(slideEnd),
            motionRootOffset, finder, vwall != 0 ? ps2ptr<uint8_t>(static_cast<uint32_t>(vwall)) : nullptr,
            static_cast<int32_t>(layout), 0, slideRadius, 0.00999999977648258209228515625f);
        if (slideHit != 0) {
            if (slideHit == 2)
                ccClass->slideCornerHit = 1;
            charrootdyn_setkeepcolhitstatus(
                cc, slideRecordRes->collResult, reinterpret_cast<const float*>(slideRecord), slideRecordRes->plane,
                reinterpret_cast<const std::uint8_t*>(&slideRecordRes->bossInfo), slideRadius);
        }
        store(prev, vmove_xyz(load(slideRecordRes->prevPos), vsub(load(slideRecordRes->prevPos), load(sphereOfs))));
        alignas(16) float unpushed[4];
        store(unpushed, vadd_xyz(load(pos), load(motionRootOffset)));
        store(pos, vmove_xyz(load(slideRecord), vsub(load(slideRecord), load(sphereOfs))));
        ::manager::lying_still::holdOnSlope(ccObj, reinterpret_cast<float*>(pos), unpushed);
    } else {
        store(pos, vadd_xyz(load(pos), load(motionRootOffset)));
    }

    {
        bool idle = false;
        if (ccObj->layout.hasGeometryPointer != 0 && slideHit == 0) {
            idle = (slideElem == 0) ? ((static_cast<uint32_t>(windHit) < 1u) ? true : false) : false;
        }
        charrootdyn_restoreposition(pos, ps2ptr<uint8_t>(static_cast<uint32_t>(obj)), quat, pos,
                                    reinterpret_cast<uint8_t*>(&ccObj->memoryPosition[0]), idle);
    }

    const float rootOfsHeight = *reinterpret_cast<const float*>(rootOfs + 4) + sphereOfs[1];
    const float probe = (rootOfsHeight < sphereRadius) ? sphereRadius : rootOfsHeight;
    const float probeDown = -probe;
    const float foot = (rec != 0) ? 0.0f : ccObj->groundProbeDepth;
    int32_t landed =
        charrootdyn_getLandingSurface(sp40_1, reinterpret_cast<int32_t*>(finder), reinterpret_cast<const float*>(pos),
                                      reinterpret_cast<const float*>(pos), ::vu0::ps2_fsub(probeDown, foot));

    if (landed != 0 && (::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(ccObj->classDef)->charFlags & 1) != 0) {
        const float radiusRatio = ::vu0::ps2_div(sphereRadius, rootOfsHeight);
        const float* const plane =
            GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(sp40_1));
        const float planeNy = plane[1];
        GetGeometryPointerPosition(geometryPointerPos, geo);
        if (slideHit != 0) {
            const float ratioSq = ::vu0::ps2_fmul(radiusRatio, radiusRatio);
            const float planeXZLenSq =
                ::vu0::ps2_fadd(::vu0::ps2_fmul(plane[0], plane[0]), ::vu0::ps2_fmul(plane[2], plane[2]));
            const float slopeRatioSq = ::vu0::ps2_div(::vu0::ps2_fmul(planeNy, planeNy), planeXZLenSq);
            if (slopeRatioSq < ratioSq) {
                const uint32_t gBits = 0xC0EB3332u;
                float g;
                std::memcpy(&g, &gBits, 4);
                const float fall = ::vu0::ps2_fmul(::vu0::ps2_fmul(f23, g), f23);
                const float rise = ::vu0::ps2_fmul(ccObj->xzWork.parentRiseVelocity, f23);
                const float predicted = ::vu0::ps2_fadd(geometryPointerPos[1], ::vu0::ps2_fadd(rise, fall));
                if (*reinterpret_cast<const float*>(sp40_1 + 0x44) < predicted) {
                    landed = 0;
                    ccClass->landingCancelled = 1;
                }
            }
        }
    }

    if (landed != 0) {
        GetGeometryPointerPosition(landPos, reinterpret_cast<::manager::GeometryPointer*>(sp40_1));
        store(landPos, vadd_xyz(load(landPos), load(rootOfs)));
        const int32_t parented = ccObj->layout.hasGeometryPointer;
        if (parented != 0)
            GetGeometryPointerPosition(geometryPointerPos, geo);

        bool kept = false;
        if (useCollFinder != 0) {
            const float limit = (rootOfsHeight < sphereRadius) ? rootOfsHeight : sphereRadius;
            std::memcpy(endPos, pos, 16);
            std::memcpy(startPos, landPos, 16);
            const float dy = sphereOfs[1];
            endPos[1] = ::vu0::ps2_fadd(endPos[1], dy);
            startPos[1] = ::vu0::ps2_fadd(startPos[1], dy);
            const int32_t keep =
                ClipCollisionFinderWithKeep(keepRecord, endPos, reinterpret_cast<const uint8_t*>(startPos),
                                            reinterpret_cast<const int32_t*>(finder), limit);
            if (static_cast<float>(keep) != 0.0f) {
                const float down = ::vu0::ps2_fsub(probeDown, ccObj->groundProbeDepth);
                if (charrootdyn_getLandingSurface(keptLanding, reinterpret_cast<int32_t*>(finder),
                                                  reinterpret_cast<const float*>(keepRecord),
                                                  reinterpret_cast<const float*>(keepRecord), down) != 0) {
                    store(keptPos, vadd_xyz(load(keptLanding + 0x40), load(rootOfs)));
                    const float sy = *reinterpret_cast<const float*>(rootOfs + 4);
                    const float cap = ccObj->collisionSphere[3];
                    const float lim2 = (sy <= cap) ? sy : cap;
                    const int32_t hit2 = ClipCollisionFinderWithKeep(keepRecord2, reinterpret_cast<const float*>(pos),
                                                                     reinterpret_cast<const uint8_t*>(keptPos),
                                                                     reinterpret_cast<const int32_t*>(finder), lim2);
                    std::memcpy(pos, keptPos, 16);
                    if (hit2 != 0)
                        *reinterpret_cast<float*>(pos + 4) =
                            reinterpret_cast<const ::manager::CollisionFinderHit*>(keepRecord2)->hitPos[1];
                    (void)ParentLayoutObj(obj, reinterpret_cast<::manager::GeometryPointer*>(keptLanding));
                    kept = true;
                    charrootdyn_getGPPlaneInfo(ccObj, reinterpret_cast<::manager::GeometryPointer*>(keptLanding));
                }
            }
        }
        if (!kept) {
            const float sy = *reinterpret_cast<const float*>(rootOfs + 4);
            const float cap = ccObj->collisionSphere[3];
            const float lim = (sy <= cap) ? sy : cap;
            const int32_t hit = ClipCollisionFinderWithKeep(keepRecord, reinterpret_cast<const float*>(pos),
                                                            reinterpret_cast<const uint8_t*>(landPos),
                                                            reinterpret_cast<const int32_t*>(finder), lim);
            std::memcpy(pos, landPos, 16);
            if (hit != 0)
                *reinterpret_cast<float*>(pos + 4) =
                    reinterpret_cast<const ::manager::CollisionFinderHit*>(keepRecord)->hitPos[1];
            (void)ParentLayoutObj(obj, reinterpret_cast<::manager::GeometryPointer*>(sp40_1));
            charrootdyn_getGPPlaneInfo(ccObj, reinterpret_cast<::manager::GeometryPointer*>(sp40_1));
            const float* const plane =
                GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(sp40_1));
            store(downOfs, vmulbc_xyz_x(load(plane), qmtc2(-collRadius)));
            store(downProbeEnd, vadd_xyz(load(pos), load(downOfs)));
            if (ClipCollisionFinder(clipRecord, pos, downProbeEnd, reinterpret_cast<int32_t*>(finder)) != nullptr)
                charrootdyn_setHColFindStatus(ccObj, reinterpret_cast<::manager::GeometryPointer*>(clipRecord), 0.0f);
        }
        {
            const float slopeDeg = ccObj->parentPlaneSlopeDegree;
            const float turnYAngle = ccObj->parentPlaneTurnYAngle;
            ccObj->parentPlaneSlopeAverage = slopeDeg;
            ccObj->slopeUpwardAngleAverage = turnYAngle;
        }

        if (((ps2ptr<::manager::MotionKind>(layout)->motionFlags >> 23) & 1u) != 0) {
            GetGeometryPointerPosition(geoEdgePos, geo);
            {
                vec4f r0, r1, r2;
                quat_matrix_rows(load(ps2ptr<uint8_t>(ccObj->layout.quatPtr.addr)), r0, r1, r2);
                store(rootRow0, r0);
                store(rootRow1, r1);
                store(rootRow2, r2);
                store(rootRow3, vmove_w(load(ps2ptr<uint8_t>(ccObj->layout.posPtr.addr)), VF00));
            }
            {
                // Rigid inverse: transpose the rotation (pextlw/pextuw/pcpyld/pcpyud), translation -R^T t.
                const vec4f t = load(rootRow3);
                vec4f nt = vmulbc_xyz_x(t, vec4f{-1.0f, 0.0f, 0.0f, 0.0f});
                nt.w = nt.w - nt.w;
                const vec4f r0 = load(rootRow0);
                const vec4f r1 = load(rootRow1);
                const vec4f r2 = load(rootRow2);
                const vec4f c0 = {r0.x, r1.x, r2.x, VF00.x};
                const vec4f c1 = {r0.y, r1.y, r2.y, VF00.y};
                const vec4f c2 = {r0.z, r1.z, r2.z, VF00.z};
                vec4f acc = vmulabc_x(c0, nt);
                acc = vmaddabc_y(acc, c1, nt);
                acc = vmaddabc_z(acc, c2, nt);
                vec4f it = vmaddbc_w(acc, VF00, nt);
                it.w = it.w - it.w;
                it.w = it.w + VF00.w;
                store(invMat, c0);
                store(&invMat[4], c1);
                store(&invMat[8], c2);
                store(&invMat[12], it);
            }
            (void)charrootdyn_detectCharEdge(
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&ccObj->parentEdgeSearch)),
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(geo)), reinterpret_cast<uint8_t*>(geoEdgePos),
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(finder)), 0, reinterpret_cast<uint8_t*>(invMat),
                100.0f);
        }
        (void)charrootdyn_getNipPlaneStatus(reinterpret_cast<float*>(&ccObj->nipPlaneFindFlag), ccObj, geo);
        if (parented != 0) {
            GetGeometryPointerPosition(parentGeoPos, geo);
            ccObj->xzWork.parentRiseVelocity =
                ::vu0::ps2_fmul(::vu0::ps2_fsub(parentGeoPos[1], geometryPointerPos[1]), f27);
        } else {
            reinterpret_cast<int32_t&>(ccObj->xzWork.parentRiseVelocity) = 0;
        }
    } else {
        ForceUnparentLayoutObj(obj);
        ccClass->lostGround = 1;
        reinterpret_cast<int32_t&>(ccObj->xzWork.parentRiseVelocity) = 0;
    }

    if (useCollFinder != 0) {
        const float head = ccObj->landingProbeOffsetY;
        if (head != 0.0f && charrootdyn_getLandingSurface(sp40_1, reinterpret_cast<int32_t*>(finder),
                                                          reinterpret_cast<const float*>(prev),
                                                          reinterpret_cast<const float*>(pos), head) != 0) {
            ccClass->landingSurfaceHit = 1;
            charrootdyn_setHColFindStatus(ccObj, reinterpret_cast<::manager::GeometryPointer*>(sp40_1), 0.0f);
        }
    }
    if (((ps2ptr<::manager::MotionKind>(layout)->motionFlags >> 22) & 1u) != 0 && GetCharaVCollisionStatus(cc) != 0 &&
        ccObj->vColEdgeSearch.found != 0)
        ccObj->parentEdgeSearch.found = 0;
    charrootdyn_getChainStatus(obj);
    if (((ps2ptr<::manager::MotionKind>(layout)->motionFlags >> 24) & 1u) != 0) {  // 0x4026d590 lbu v0,107(v1)
        const int32_t entry = ccObj->characterTypeGroups + (static_cast<int32_t>(ccObj->characterType) << 2);
        charrootdyn_getWaterStatus(ccObj, reinterpret_cast<float*>(waterPos), -ccObj->rootHeight, entry,
                                   reinterpret_cast<int32_t*>(finder), reinterpret_cast<const float*>(pos));
    }
    charrootdyn_getvelocity(&ccObj->layout.velocity[0], reinterpret_cast<const float*>(pos),
                            reinterpret_cast<const float*>(prev), f27);
}

}  // namespace manager
