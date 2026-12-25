#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

#include "../../kernel/math/ios_math_constants.h"  // ZeroVector, by reloc name
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../collision/collision_finder_hit_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "lying_still_backend.h"

extern "C" int32_t aomcc_avgNormal_execPlaneJudge(uint32_t ps2CodeWord,
                                                  ::manager::GeometryPointer* a0);  // link_bridges.h

namespace manager {

extern int DldSysUndefSymbol;

std::int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass* charClass,
                                                            const float* posOffset, const float* localOffset);

// charrootdyn_getForceNoLimitMode (0x4025e0d0)
inline void charrootdyn_getForceNoLimitMode(uint32_t* result, uint8_t* charClass);
// charrootdyn_getLimitMode (0x4025e0e8)
inline void charrootdyn_getLimitMode(uint8_t* out, uint8_t* cc);

void charrootdyn_getCompleteFittingYQFromYDir(float* out, const void* in1,
                                              const float* ydir);  // 0x4025ce68

int charrootdyn_getCompleteFittingPlaneFromStabGPWithSlopeLimit(uint8_t* outPlane, uint8_t* outDiff,
                                                                ::manager::GeometryPointer* geomPt,
                                                                uint8_t* collisionDB, float radiusXY, float radiusZ,
                                                                uint8_t* srcQuat, uint8_t* dirParams);

// charrootdyn_getGPRelativePositionWithQ (0x4025d7d0) — TRUE 4-arg ABI
// (out, geo, quat, vec); the binary forwards a1 (geo) untouched to
// GetGeometryPointerPosition(a0, a1) at callee 0x400ad85c.  See WIRING NOTES.
void charrootdyn_getGPRelativePositionWithQ(uint8_t* output, std::int32_t geo, const uint8_t* quatPtr,
                                            const uint8_t* vecPtr);

int charrootdyn_addWindDynamicsToRoot(::manager::CharacterClass* obj, float windMoveScale, float deltaTime);

int charrootdyn_addSlideElement(uint8_t* out_result, uint8_t* outPos, const uint8_t* in_vec, uint8_t* addend,
                                uint8_t* base_struct, float param_f12, float param_f13, float param_f14,
                                float param_f15);

void charrootdyn_getRegularColFinderPosition(float* output, uint8_t* obj, const float* quat, const float* pos);

inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius);

void SetCollisionEdgeLinkDBFinderVWallDirectionStatus(float* dst, const float* src);

int64_t GetCollisionEdgeLinkDBVWallFinder(int32_t finder, int32_t* edgeInfo);

void FlushCollisionEdgeLinkDBVWallFinder(int32_t finder);

// charrootdyn_slidecollision (0x4025bdf8 dispatcher)
// xzfit sets all 9 caller registers (t3/callbackParam is forced to 0 by the
// dispatcher anyway).
std::int32_t charrootdyn_slidecollision(std::uint8_t* outBuf, const std::uint8_t* startPos, const std::uint8_t* endPos,
                                        const float* offset, std::uint8_t* collParams, std::uint8_t* collFinder,
                                        std::int32_t callback, std::int32_t callbackParam, float radius,
                                        float slideThreshold);

inline void charrootdyn_setkeepcolhitstatus(uint8_t* charClass, const int32_t* parentObjPtr, const float* basePos,
                                            const float* hitVec, const uint8_t* keepRec, float scale);  // 0x4025C050

void charrootdyn_restoreposition(std::uint8_t* out, std::uint8_t* obj, std::uint8_t* quat, std::uint8_t* pos,
                                 std::uint8_t* vec, int flag);  // 0x4025DD08

void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);

std::int32_t charrootdyn_clipNoStopCollisionFinder(std::uint8_t* a0_out, const float* a1_start,
                                                   const std::int32_t* a2_end, std::int32_t* a3_collParams);

inline int32_t charrootdyn_checkSlopeLimit(::manager::GeometryPointer* geo, const float* quat, const float* pos,
                                           const int32_t* limit);  // 0x402638B8

void charrootdyn_getGPPlaneInfo(::manager::CharacterClass* charClass, ::manager::GeometryPointer* planeOut);

int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);

void charrootdyn_getOffsetGlobalPos(float* out, std::int32_t charClass_addr, float offsetZ, float offsetX);

std::int32_t charrootdyn_checkIYplane4D(std::uint8_t* outHit, ::manager::CharacterClass* charClass, float offsetZ,
                                        float offsetX);

std::int32_t charrootdyn_detectCharClimbableWall(std::uint32_t edgeDistance, std::uint32_t edgeHeight,
                                                 std::uint32_t minNormalYBits, std::uint32_t minPlaneDistBits,
                                                 std::uint8_t* outResult, const void* surface, int pointCount,
                                                 const void* posStart, const void* posEnd, std::int32_t* collisionDB);

int charrootdyn_getLandingSurface(std::uint8_t* result, std::int32_t* collDB, const float* rayStart, const float* pos,
                                  float negInput);

void charrootdyn_getInterpVector(float t, vu0::vec4f* out, const vu0::vec4f& a, const vu0::vec4f& b);

void charrootdyn_setHColFindStatus(::manager::CharacterClass* a0_charClass, ::manager::GeometryPointer* a1_sp80,
                                   float f12_zero);

int32_t charrootdyn_getNipPlaneStatus(float* out, ::manager::CharacterClass* charClass,
                                      ::manager::GeometryPointer* geoPtr);

std::int32_t charrootdyn_getWaterStatus(::manager::CharacterClass* charClass, float* outPos, float zero,
                                        std::int32_t waterEntry, std::int32_t* collDB, const float* pos);

void charrootdyn_getvelocity(float* out, const float* cur, const float* prev, float scale);

std::int32_t DeleteTwoWayLink(std::int32_t ptr);
int32_t AddTwoWayLinkNext(int32_t headAddr, int32_t nodeAddr);
void GetGeometryPointerSurfaceAttribute(std::uint64_t* out, const ::manager::GeometryPointer* geo);
float GetGeometryPointerSurfaceSlopeDegree(::manager::GeometryPointer* geo);
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);

inline uint32_t ClipCollisionFinderWithKeep_VWallOnly(float scaleLimit, uint32_t* outResult, const uint32_t* endPos,
                                                      const uint32_t* startPos, uint8_t* finder);  // 0x402AD468
inline int32_t charrootdyn_getCyclicCollisionDetectZY(uint8_t* out_hit, uint8_t* motion_data, uint8_t* quat_ptr,
                                                      int32_t count, uint8_t* collDB, float arcRadius);  // 0x40261048
inline int32_t UnlinkSecureParentInfo(int32_t info);                                                     // 0x40248030
inline int32_t LinkSecureParentInfoByGP(int32_t info, ::manager::GeometryPointer* gp);                   // 0x40248068
inline void CompletePlaneD(float* plane, const float* point);                                            // 0x402BB3D0
inline void GetPlaneFittingPoint(vu0::vec4f* out, const vu0::vec4f& plane, const vu0::vec4f& point);     // 0x402BB580
inline ::manager::AnimationClass* GetAnimationClass(uint8_t* obj);                                       // 0x4023FA78
inline void charrootdyn_getNoLimitMode(int32_t* out, int32_t cc);                                        // 0x40263848
inline uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);                          // 0x402B9E70
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);                                                    // 0x40276F48
void ForceUnparentLayoutObj(std::int32_t obj);                                                           // 0x402774E8
inline void charrootdyn_getLocalOffsetFromParentGP(float* outputVec, const float* quatPtr, const float* inputVec,
                                                   const float* helperParam);  // 0x402624B0

// Exact port of charrootdyn_getUpperEdgeEffectiveHeight (RETAIL MANAGER 0x402618D0)
// UPGRADED: mods -- charrootdyn_getUpperEdgeEffectiveHeight is hookable
inline void charrootdyn_getUpperEdgeEffectiveHeight(std::uint8_t* edgeResult) {
    AOM_MOD_HOOK(charrootdyn_getUpperEdgeEffectiveHeight, edgeResult);
    reinterpret_cast<::manager::EdgeSearchResult*>(edgeResult)->edgeEffectiveHeight = 0.0f;
}

// Exact port of charrootdyn_setVColFindFlag (RETAIL MANAGER 0x40263300)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025DB48 -- class offsets; the found geometry pointer is also copied to +0xEF0
// UPGRADED: mods -- charrootdyn_setVColFindFlag is hookable
inline void charrootdyn_setVColFindFlag(std::uint8_t* charClass, ::manager::GeometryPointer* geoPtr,
                                        float vColDistance) {
    AOM_MOD_HOOK(charrootdyn_setVColFindFlag, charClass, geoPtr, vColDistance);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    ::manager::CharacterClass* const s0 = charClassObj;
    const std::int32_t charClassPtr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(charClass));

    if (s0->vColFindInfo.linked != 0) {
        s0->vColFindInfo.linked = 0;
        (void)DeleteTwoWayLink(charClassPtr + static_cast<int>(offsetof(::manager::CharacterClass, vColFindInfo.link)));
    }

    std::int32_t parentObj = ::manager::GetGeometryPointerObject(geoPtr);
    uint8_t* layout = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj))));
    (void)::manager::AddTwoWayLinkNext(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(layout + offsetof(::manager::LayoutClass, vColLinks))),
        charClassPtr + static_cast<int>(offsetof(::manager::CharacterClass, vColFindInfo.link)));
    CopyGeometryPointer(&s0->vColFindInfo.geometryPointer, geoPtr);
    s0->vColFindInfo.linked = 1;

    std::uint64_t attr[2];
    GetGeometryPointerSurfaceAttribute(attr, geoPtr);
    std::memcpy(&s0->vColPlaneAttr, &attr[0], 8);

    // a1 is loaded with a constant's address before this call; the callee does not read it.
    float slope = GetGeometryPointerSurfaceSlopeDegree(geoPtr);

    s0->vColDistance = vColDistance;
    s0->vColPlaneSlopeDegree = slope;
}

// Exact port of xzfitFitToSecureParent (RETAIL MANAGER 0x4026EAA0)
// Name invented: not in the binary
// UPGRADED: mods -- xzfitFitToSecureParent is hookable
// UNRECOVERABLE: where the two floats sit among the eleven integer arguments (eight in a0..t3, three on the
// stack); PS2 EABI draws the GPR and FP pools independently. CHOICE: floats last; the only caller is
// xzfitRootDynamics, written to match.
inline void xzfitFitToSecureParent(uint8_t* pos, uint8_t* quat, const uint8_t* basePos, const uint8_t* offset,
                                   uint8_t* fitVec, float* progress, int32_t target, int32_t secureInfo,
                                   int32_t vwallFinder, int32_t collFinder, uint32_t judgeWord, float upOffset,
                                   float progressStep) {
    AOM_MOD_HOOK(xzfitFitToSecureParent, pos, quat, basePos, offset, fitVec, progress, target, secureInfo, vwallFinder,
                 collFinder, judgeWord, upOffset, progressStep);
    using namespace vu0;
    alignas(16) float clipEnd[4] = {};
    alignas(16) float clipStart[4] = {};
    alignas(16) float fitPoint[4] = {};
    alignas(16) float secureOfs[4] = {};
    alignas(16) float worldFit[4] = {};
    alignas(16) float worldSecureOfs[4] = {};
    alignas(16) uint8_t clipRecord[0x30] = {};
    alignas(16) uint8_t cyclicRecord[0x50] = {};
    alignas(16) float upVec[4] = {};
    alignas(16) float detectPos[4] = {};
    alignas(16) float planePoint[4] = {};
    alignas(16) float goalVec[4] = {};
    alignas(16) float axisPlane[4] = {};
    alignas(16) float spF0_1[4] = {};

    auto rotate = [&](const vec4f& v, const vec4f& row3) {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quat), r0, r1, r2);
        vec4f acc = vmulabc_x(r0, v);
        acc = vmaddabc_y(acc, r1, v);
        acc = vmaddabc_z(acc, r2, v);
        return vmaddbc_w(acc, row3, v);
    };

    std::memcpy(fitPoint, fitVec, 16);
    fitPoint[3] = 1.0f;
    store(clipStart, rotate(load(fitPoint), vmove_w(load(offset), VF00)));
    store(worldFit, rotate(load(fitPoint), VF00));
    store(clipEnd, vadd_xyz(load(basePos), load(worldFit)));
    if (ClipCollisionFinderWithKeep_VWallOnly(
            *reinterpret_cast<const float*>(fitVec + 0xC), reinterpret_cast<uint32_t*>(clipRecord),
            reinterpret_cast<const uint32_t*>(clipStart), reinterpret_cast<const uint32_t*>(clipEnd),
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(vwallFinder))) != 0) {
        store(pos, vmove_xyz(load(clipRecord), vsub(load(clipRecord), load(worldFit))));
    } else {
        std::memmove(pos, basePos, 16);
    }

    if (judgeWord != 0) {
        bool relinked = false;
        store(upVec, quat_axis_y(load(quat)));
        store(upVec, vmulbc_xyz_x(load(upVec), qmtc2(upOffset)));
        store(detectPos, vmove_xyz(load(pos), vsub(load(pos), load(upVec))));
        if (charrootdyn_getCyclicCollisionDetectZY(cyclicRecord, reinterpret_cast<uint8_t*>(detectPos), quat, 4,
                                                   ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collFinder)),
                                                   fitPoint[2]) != 0 &&
            aomcc_avgNormal_execPlaneJudge(judgeWord, reinterpret_cast<::manager::GeometryPointer*>(cyclicRecord)) !=
                0) {
            relinked = true;
            UnlinkSecureParentInfo(secureInfo);
            LinkSecureParentInfoByGP(secureInfo, reinterpret_cast<::manager::GeometryPointer*>(cyclicRecord));
        }
        if (!relinked &&
            ::kernel::ps2mem::ps2ptr<::manager::SecureParentInfo>(static_cast<uint32_t>(secureInfo))->linked != 0) {
            const float down = -*reinterpret_cast<const float*>(fitVec + 0x8);
            secureOfs[1] = upOffset;
            secureOfs[3] = 0.0f;
            secureOfs[0] = 0.0f;
            secureOfs[2] = down;
            store(worldSecureOfs, rotate(load(secureOfs), VF00));
            GetGeometryPointerPosition(
                planePoint, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(secureInfo)));
            store(planePoint, vadd_xyz(load(planePoint), load(worldSecureOfs)));

            // The quaternion's X axis: no shared spelling of this sequence exists.
            {
                const vec4f q = load(quat);
                const vec4f sq = vmul(q, q);
                vec4f vf6 = vmr32(q);
                const vec4f vf7 = vmul(vf6, q);
                vf6 = vmr32(vf6);
                const vec4f vf8 = vmul(vf6, q);
                vf6.x = vsubbc_z(vf7, vf7).x;
                vf6.y = vaddbc_x(VF00, vf6).y;
                vf6.x = vsubbc_y(VF00, sq).x;
                vf6.x = vsubbc_z(vf6, sq).x;
                vf6.z = vaddbc_w(vf8, vf8).z;
                vf6.w = vsub(VF00, VF00).w;
                vf6 = vmulbc_xyz_w(vf6, vadd(VF00, VF00));
                vf6.x = vaddbc_w(vf6, VF00).x;
                store(axisPlane, vf6);
            }
            CompletePlaneD(axisPlane, planePoint);
            GetPlaneFittingPoint(reinterpret_cast<vec4f*>(pos), *reinterpret_cast<const vec4f*>(axisPlane),
                                 *reinterpret_cast<const vec4f*>(pos));
            store(axisPlane, quat_axis_z(load(quat)));
            CompletePlaneD(axisPlane, planePoint);
            GetPlaneFittingPoint(reinterpret_cast<vec4f*>(pos), *reinterpret_cast<const vec4f*>(axisPlane),
                                 *reinterpret_cast<const vec4f*>(pos));
        }
    }

    if (*progress < 1.0f) {
        const float next = *progress + progressStep;
        if (next <= 1.0f) {
            *progress = next;
        } else {
            *progress = 1.0f;
        }
        const float* const goal =
            ::kernel::ps2mem::ps2ptr<::manager::MotRootDynXzFitSetupParam>(static_cast<uint32_t>(target))->fitVec;
        spF0_1[0] = goal[0];
        spF0_1[1] = goal[1];
        spF0_1[2] = goal[2];
        spF0_1[3] = goal[3];
        std::memcpy(goalVec, spF0_1, 16);
        const vec4f t = qmtc2(*progress);
        const vec4f acc = vmulabc_x(load(goalVec), t);
        store(fitVec, vmaddbc_w(acc, load(fitVec), vsubbc_x(VF00, t)));
    }
}

// Exact port of xzfitRootDynamics (RETAIL MANAGER 0x4026FC40)
// Name invented: not in the binary
// UPGRADED: lying_still -- a player knocked out or dead keeps x and z through the probes' VU0 rounding
inline void xzfitRootDynamics(int32_t obj, int32_t rootParams, float interp, float dt, float velScale, int32_t moveVec,
                              int32_t keepCol, int32_t windFlag) {
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    alignas(16) float rootOfsGoal[4] = {};
    alignas(16) float rootOfsGoalSrc[4] = {};
    alignas(16) float liftOfs[4] = {};
    alignas(16) float dropOfs[4] = {};
    alignas(16) float waterPos[4] = {};
    alignas(16) float sp50[4] = {};
    alignas(16) uint8_t limitMode[0xC] = {};
    alignas(16) float fitPlane[4] = {};
    alignas(16) float quatDelta[4] = {};
    alignas(16) float frameX[4] = {};
    alignas(16) uint8_t landingRecord[0x50] = {};
    alignas(16) float frameY[4] = {};
    alignas(16) float frameZ[4] = {};
    alignas(16) float frameW[4] = {};
    alignas(16) float nextPos[4] = {};
    alignas(16) float startPos[4] = {};
    alignas(16) uint8_t slideRecord[0x88] = {};
    const ::manager::HslideCollisionResult* const slideRes =
        reinterpret_cast<const ::manager::HslideCollisionResult*>(slideRecord);
    alignas(16) float localMove[4] = {};
    alignas(16) float probeDrop[4] = {};
    alignas(16) float hitLift[4] = {};
    alignas(16) float moveStep[4] = {};
    alignas(16) float probeStart[4] = {};
    alignas(16) float probeEnd[4] = {};
    alignas(16) uint8_t sp1B0_0[0x50] = {};
    alignas(16) float slideStart[4] = {};
    alignas(16) float parentProbeStart[4] = {};
    alignas(16) float slideEnd[4] = {};
    alignas(16) float parentProbeEnd[4] = {};
    alignas(16) float sphereOfs[4] = {};
    alignas(16) float parentProbeDrop[4] = {};
    alignas(16) float vwallDir[4] = {};
    alignas(16) float parentGeoPos[4] = {};
    alignas(16) float rotatedVecB30[4] = {};
    alignas(16) uint8_t parentHit[0x50] = {};
    alignas(16) float sp200_1[8] = {};
    alignas(16) float offsetGlobalPos[4] = {};

    ::manager::CharacterClass* const ccObj = GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    ::manager::CharacterClass* const ccClass = reinterpret_cast<::manager::CharacterClass*>(cc);
    const int32_t cci = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(cc));
    const uint32_t layout = ccObj->animation.curAnimation.addr;
    uint8_t* const pos = ps2ptr<uint8_t>(ccObj->layout.posPtr.addr);
    uint8_t* const quat = ps2ptr<uint8_t>(ccObj->layout.quatPtr.addr);
    uint8_t* const rootOffset = reinterpret_cast<uint8_t*>(&ccObj->motionInterpRootOfs[0]);
    uint8_t* const collFinder = ccObj->collisionFinder;
    ::manager::GeometryPointer* const parentGeo =
        reinterpret_cast<::manager::GeometryPointer*>(&ccObj->layout.geometryPointer);
    uint8_t* const prevPos = ps2ptr<uint8_t>(ccObj->layout.prevPosPtr.addr);
    uint8_t* const colFinderPos = reinterpret_cast<uint8_t*>(&ccObj->collisionFinderPos[0]);
    const int32_t vwallFinder = ccObj->collisionEdgeLinkDB;
    const float radius = ccObj->collisionRadius;
    const float slopeLimit = ccObj->fitSlopeLimit;

    const uint32_t layoutKey = static_cast<uint32_t>(ps2ptr<::manager::MotionKind>(layout)->layoutRef);
    const uint32_t keyOffset = layoutKey & ::kernel::ps2mem::kBackRefOffsetMask;
    const int32_t owner =
        keyOffset != 0 ? *ps2ptr<int32_t>(layout + offsetof(::manager::MotionKind, layoutRef) - keyOffset) : 0;
    uint32_t entry = 0;
    if (owner != 0 && owner != DldSysUndefSymbol) {
        const uint32_t table = ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner))->type.addr;
        const uint32_t base = ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner))->dataAdrs;
        entry = base + ((layoutKey >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                           ps2ptr<::kernel::SheetType>(table)->recordSize;
    }
    auto layoutBit = [&](int bit) { return ((ps2ptr<::manager::MotionKind>(layout)->motionFlags >> bit) & 1u) != 0; };
    auto quatRotate = [&](const vec4f& v) {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quat), r0, r1, r2);
        vec4f acc = vmulabc_x(r0, v);
        acc = vmaddabc_y(acc, r1, v);
        acc = vmaddabc_z(acc, r2, v);
        return vmaddbc_w(acc, VF00, v);
    };
    auto frameRotate = [&](const vec4f& v) {
        vec4f acc = vmulabc_x(load(frameX), v);
        acc = vmaddabc_y(acc, load(frameY), v);
        acc = vmaddabc_z(acc, load(frameZ), v);
        return vmaddbc_w(acc, load(frameW), v);
    };

    std::memset(rootOfsGoalSrc, 0, 16);
    rootOfsGoalSrc[1] = *ps2ptr<float>(static_cast<uint32_t>(rootParams) + 4);
    std::memcpy(&rootOfsGoal[2], &rootOfsGoalSrc[2], 8);
    std::memcpy(rootOfsGoal, rootOfsGoalSrc, 8);
    charrootdyn_getInterpVector(interp, reinterpret_cast<vec4f*>(rootOffset),
                                *reinterpret_cast<const vec4f*>(rootOfsGoal),
                                *reinterpret_cast<const vec4f*>(rootOffset));
    charrootdyn_getInterpVector(interp, reinterpret_cast<vec4f*>(&ccObj->xzFitWork.fitOffset[0]),
                                *reinterpret_cast<const vec4f*>(::ZeroVector),
                                *reinterpret_cast<const vec4f*>(&ccClass->xzFitWork.fitOffset));
    charrootdyn_getInterpVector(interp, reinterpret_cast<vec4f*>(&ccObj->rootGlobalXZOffset[0]),
                                *reinterpret_cast<const vec4f*>(::ZeroVector),
                                *reinterpret_cast<const vec4f*>(&ccClass->rootGlobalXZOffset));

    bool unparented = ccObj->layout.hasGeometryPointer == 0;
    if (!unparented) {
        float lift = *reinterpret_cast<const float*>(rootOffset + 4);
        int32_t wind = 0;
        if (!(0.00999999977648258209228515625f <= lift)) {  // 0x3C23D70A
            lift = 0.00999999977648258209228515625f;
        }
        std::memset(liftOfs, 0, 16);
        liftOfs[1] = lift;
        std::memset(sp50, 0, 16);
        const float drop = ccObj->groundProbeDepth + liftOfs[1];
        std::memcpy(&dropOfs[2], &sp50[2], 8);
        sp50[1] = -drop;
        std::memcpy(dropOfs, sp50, 8);
        charrootdyn_updateCharacterClassParentGeometry(ccObj, ::ZeroPoint, ::ZeroPoint);

        {
            const vec4f q = load(quat);
            vec4f sq = vmul(q, q);
            sq.x = vaddbc_y(sq, sq).x;
            sq.x = vaddbc_z(sq, sq).x;
            sq.x = vaddbc_w(sq, sq).x;
            store(quat, vmulq(q, vrsqrt(VF00.w, sq.x)));
        }

        charrootdyn_getLimitMode(limitMode, cc);
        if (entry != 0) {
            uint32_t entryBits = *ps2ptr<uint32_t>(entry);
            if ((entryBits & 1u) != 0) {
                charrootdyn_getForceNoLimitMode(reinterpret_cast<uint32_t*>(limitMode), cc);
                entryBits = *ps2ptr<uint32_t>(entry);
            }
            if (((entryBits >> 1) & 1u) != 0) {
                charrootdyn_getNoLimitMode(reinterpret_cast<int32_t*>(limitMode), cci);
                entryBits = *ps2ptr<uint32_t>(entry);
            }
            if (((entryBits >> 2) & 1u) != 0) {
                const uint32_t judge = ccObj->parentPlaneDiscontinuousJudgeFunc;
                if (judge != 0 && ccObj->layout.hasGeometryPointer != 0 &&
                    aomcc_avgNormal_execPlaneJudge(judge, parentGeo) == 0) {
                    charrootdyn_getForceNoLimitMode(reinterpret_cast<uint32_t*>(limitMode), cc);
                }
            }
        }
        charrootdyn_getCompleteFittingPlaneFromStabGPWithSlopeLimit(
            reinterpret_cast<uint8_t*>(fitPlane), reinterpret_cast<uint8_t*>(sp50), parentGeo, collFinder, slopeLimit,
            slopeLimit, reinterpret_cast<uint8_t*>(&ccObj->rootQuaternion[0]), limitMode);
        store(quatDelta, load(quat));
        charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(quat), fitPlane,
                                                 reinterpret_cast<const float*>(quat));
        store(quatDelta, vmulbc_xyz_x(load(quatDelta), vsubbc_w(VF00, VF00)));
        store(quatDelta, quat_mul(load(quat), load(quatDelta)));
        store(quatDelta, vmulbc_xyz_x(load(quatDelta), vsubbc_w(VF00, VF00)));
        {
            const vec4f v = load(rootOffset);
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quatDelta), r0, r1, r2);
            vec4f acc = vmulabc_x(r0, v);
            acc = vmaddabc_y(acc, r1, v);
            acc = vmaddabc_z(acc, r2, v);
            store(rootOffset, vmaddbc_w(acc, VF00, v));
        }
        charrootdyn_getGPRelativePositionWithQ(pos, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(parentGeo)),
                                               quat, reinterpret_cast<const uint8_t*>(liftOfs));
        store(pos, vadd_xyz(load(pos), load(sp50)));
        if (windFlag != 0) {
            wind = charrootdyn_addWindDynamicsToRoot(ccObj, ccObj->windMoveScale, dt);
        }
        int32_t slid = 0;
        int32_t slideElement = 0;
        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quat), r0, r1, r2);
            store(frameX, r0);
            store(frameY, r1);
            store(frameZ, r2);
        }
        store(frameW, VF00);
        std::memcpy(nextPos, pos, 16);
        std::memcpy(startPos, pos, 16);
        if (static_cast<int8_t>(ccClass->slipRequest) != ::manager::kSlipRequestNoClimbable) {
            const float* const move = ps2ptr<float>(static_cast<uint32_t>(moveVec));
            const float z = move[2] * dt;
            const float x = move[0] * dt;
            reinterpret_cast<int32_t&>(moveStep[1]) = 0;
            reinterpret_cast<int32_t&>(moveStep[3]) = 0;
            moveStep[2] = z;
            moveStep[0] = x;
            std::memcpy(&localMove[2], &moveStep[2], 8);
            std::memcpy(localMove, moveStep, 8);
            store(moveStep, frameRotate(load(localMove)));
            store(nextPos, vadd_xyz(load(nextPos), load(moveStep)));
        }
        if (layoutBit(21)) {
            uint8_t* const layoutp = ps2ptr<uint8_t>(layout);
            slideElement = charrootdyn_addSlideElement(
                reinterpret_cast<uint8_t*>(&ccObj->slideVector[0]), reinterpret_cast<uint8_t*>(nextPos),
                reinterpret_cast<uint8_t*>(&ccObj->slideVector[0]), reinterpret_cast<uint8_t*>(nextPos), cc,
                reinterpret_cast<const ::manager::MotionKind*>(layoutp)->slidePowBaseLow,
                reinterpret_cast<const ::manager::MotionKind*>(layoutp)->slidePowBaseHigh,
                0.699999988079071044921875f,  // 0x3F333333
                dt);
        }
        std::memcpy(probeStart, nextPos, 16);
        store(probeDrop, frameRotate(load(dropOfs)));
        store(probeEnd, vadd_xyz(load(probeStart), load(probeDrop)));
        if (charrootdyn_clipNoStopCollisionFinder(sp1B0_0, probeStart, reinterpret_cast<const int32_t*>(probeEnd),
                                                  reinterpret_cast<int32_t*>(collFinder)) != 0) {
            store(hitLift, frameRotate(load(liftOfs)));
            store(nextPos, vadd_xyz(load(sp1B0_0 + 0x40), load(hitLift)));
        }
        charrootdyn_getRegularColFinderPosition(reinterpret_cast<float*>(colFinderPos), cc,
                                                reinterpret_cast<const float*>(quat), nextPos);
        charrootdyn_getCollisionDB(reinterpret_cast<uint32_t*>(collFinder),
                                   ccObj->characterTypeGroups + (static_cast<int32_t>(ccObj->characterType) << 2), obj,
                                   reinterpret_cast<const float*>(colFinderPos), &ccObj->prevCollisionFinderPos[0],
                                   layout != 0 ? ps2ptr<const uint8_t>(layout) : nullptr, radius);

        if (keepCol != 0) {
            bool holdSecureParent = false;
            store(sphereOfs, quatRotate(load(ccObj->collisionSphere)));
            store(slideStart, vadd_xyz(load(prevPos), load(sphereOfs)));
            store(slideEnd, vadd_xyz(load(nextPos), load(sphereOfs)));
            if (vwallFinder != 0) {
                bool flush = ccClass->xzFitVWallFinderEnable == 0;
                if (!flush && entry != 0 && ((*ps2ptr<uint32_t>(entry) >> 3) & 1u) != 0) {
                    flush = true;
                }
                if (flush) {
                    FlushCollisionEdgeLinkDBVWallFinder(vwallFinder);
                } else {
                    if (ccClass->xzFitVWallDirEnable != 0) {
                        store(vwallDir, quat_axis_y(load(quat)));
                        SetCollisionEdgeLinkDBFinderVWallDirectionStatus(
                            ps2ptr<float>(static_cast<uint32_t>(vwallFinder)), vwallDir);
                    }
                    GetCollisionEdgeLinkDBVWallFinder(vwallFinder, reinterpret_cast<int32_t*>(collFinder));
                    if (entry != 0 &&
                        ((ps2ptr<::manager::MotRootDynXzFitSetupParam>(entry)->fitFlags >> 1) & 1u) != 0) {
                        holdSecureParent = true;
                    }
                }
            }
            slid = charrootdyn_slidecollision(slideRecord, reinterpret_cast<const uint8_t*>(slideStart),
                                              reinterpret_cast<const uint8_t*>(slideEnd), ::ZeroVector, collFinder,
                                              holdSecureParent ? nullptr
                                                               : reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(
                                                                     static_cast<uint32_t>(vwallFinder))),
                                              static_cast<int32_t>(layout), 0, ccObj->collisionSphere[3],
                                              0.00999999977648258209228515625f);  // 0x3C23D70A
            if (slid != 0) {
                charrootdyn_setkeepcolhitstatus(cc, slideRes->collResult, slideRes->pos, slideRes->plane,
                                                reinterpret_cast<const uint8_t*>(&slideRes->bossInfo),
                                                ccObj->collisionSphereRadius);
                store(prevPos, vmove_xyz(load(slideRes->prevPos), vsub(load(slideRes->prevPos), load(sphereOfs))));
                store(pos, vmove_xyz(load(slideRecord), vsub(load(slideRecord), load(sphereOfs))));
                const uint32_t gpDB =
                    static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(GetGeometryPointerCollisionDB(parentGeo)));
                ::manager::LayoutClass* const parentLayout =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(
                        reinterpret_cast<std::uintptr_t>(GetLayoutClass(ps2ptr<uint8_t>(*ps2ptr<uint32_t>(gpDB))))));
                const int32_t order =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(parentLayout->collisionWork)
                        ->collisionDepth;
                if (order < slideRes->maxCollisionDepth) {
                    ForceUnparentLayoutObj(obj);
                    ccClass->lostParent = 1;
                    unparented = true;
                }
            } else {
                std::memcpy(pos, nextPos, 16);
            }
            ::manager::lying_still::place(ccObj, reinterpret_cast<float*>(pos), nextPos, probeStart, probeEnd);
            if (!unparented && holdSecureParent) {
                xzfitFitToSecureParent(
                    pos, quat, pos, reinterpret_cast<const uint8_t*>(startPos),
                    reinterpret_cast<uint8_t*>(&ccObj->xzFitWork.fitVec[0]), &ccObj->xzFitWork.fitProgress,
                    static_cast<int32_t>(entry),
                    cci + static_cast<int>(offsetof(::manager::CharacterClass, xzFitSecureParent)), vwallFinder,
                    cci + static_cast<int>(offsetof(::manager::CharacterClass, collisionFinderCount)),
                    ccObj->parentPlaneDiscontinuousJudgeFunc, ccObj->motionInterpRootOfs[1], dt);
            }
        }

        if (!unparented) {
            bool restoreFlag = false;
            if (ccObj->layout.hasGeometryPointer != 0 && slid == 0 && slideElement == 0) {
                restoreFlag = wind == 0;
            }
            charrootdyn_restoreposition(pos, ps2ptr<uint8_t>(static_cast<uint32_t>(obj)), quat, pos,
                                        reinterpret_cast<uint8_t*>(&ccObj->memoryPosition[0]), restoreFlag);
            std::memcpy(parentProbeStart, pos, 16);
            store(parentProbeDrop, frameRotate(load(dropOfs)));
            store(parentProbeEnd, vadd_xyz(load(parentProbeStart), load(parentProbeDrop)));
            GetGeometryPointerPosition(parentGeoPos, parentGeo);
            if (charrootdyn_clipNoStopCollisionFinder(parentHit, parentProbeStart,
                                                      reinterpret_cast<const int32_t*>(parentProbeEnd),
                                                      reinterpret_cast<int32_t*>(collFinder)) != 0 &&
                charrootdyn_checkSlopeLimit(reinterpret_cast<::manager::GeometryPointer*>(parentHit),
                                            reinterpret_cast<const float*>(quat), parentGeoPos,
                                            reinterpret_cast<const int32_t*>(limitMode)) != 0) {
                ParentLayoutObj(obj, reinterpret_cast<::manager::GeometryPointer*>(parentHit));
                ::manager::lying_still::linked(ccObj, parentProbeStart, parentProbeEnd);
            } else if (*reinterpret_cast<const int32_t*>(limitMode) != 0) {
                ccClass->lostGround = 1;
            }
            charrootdyn_getGPPlaneInfo(ccObj, parentGeo);
            charrootdyn_getLocalOffsetFromParentGP(
                reinterpret_cast<float*>(rootOffset), ps2ptr<float>(ccObj->layout.quatPtr.addr),
                reinterpret_cast<const float*>(pos), reinterpret_cast<const float*>(parentGeo));
            *reinterpret_cast<int32_t*>(rootOffset) = 0;
            reinterpret_cast<int32_t&>(ccObj->motionInterpRootOfs[2]) = 0;
            store(rotatedVecB30, frameRotate(load(ccObj->xzFitWork.fitOffset)));
            store(pos, vadd_xyz(load(pos), load(rotatedVecB30)));
            if (layoutBit(22)) {
                charrootdyn_setVColFindFlag(cc, parentGeo, *reinterpret_cast<const float*>(rootOffset + 4));
            }
            if (layoutBit(23)) {
                const float reach = 0x1.333332p-2f;  // 0x3E999999
                const float zero = 0.0f;
                charrootdyn_getOffsetGlobalPos(offsetGlobalPos, cci, reach, zero);
                bool climbable = false;
                store(sp200_1, vadd_xyz(load(pos), load(offsetGlobalPos)));
                if (charrootdyn_checkIYplane4D(sp1B0_0, ccObj, reach, zero) != 0) {
                    std::memcpy(&sp200_1[4], sp1B0_0 + 0x40, 16);
                    climbable = charrootdyn_detectCharClimbableWall(
                                    __builtin_bit_cast(uint32_t, 100.0f), __builtin_bit_cast(uint32_t, radius),
                                    __builtin_bit_cast(uint32_t, 0.5f), __builtin_bit_cast(uint32_t, zero),
                                    reinterpret_cast<uint8_t*>(&ccObj->vColEdgeSearch), sp1B0_0, 2, sp200_1, pos,
                                    reinterpret_cast<int32_t*>(collFinder)) != 0;
                }
                if (climbable) {
                    float height = ccObj->vColEdgeSearch.edgeHeight;
                    if (0.0999999940395355224609375f < height) {  // 0x3DCCCCCC
                        charrootdyn_getUpperEdgeEffectiveHeight(reinterpret_cast<uint8_t*>(&ccObj->vColEdgeSearch));
                        height = ccObj->vColEdgeSearch.edgeHeight;
                    } else {
                        ccObj->vColEdgeSearch.edgeEffectiveHeight = zero;
                    }
                    ccObj->vColEdgeSearch.edgeHeight = height + 0x1.333332p-2f;  // 0x3E999999
                    charrootdyn_setVColFindFlag(cc, &ccObj->vColEdgeSearch.geometryPointer,
                                                ccObj->vColEdgeSearch.edgeDistance);
                }
            }
            if (layoutBit(22) && keepCol != 0) {
                const float depth = -ccObj->scaledRootOffset[1] - ccObj->groundProbeDepth;
                if (charrootdyn_getLandingSurface(sp1B0_0, reinterpret_cast<int32_t*>(collFinder),
                                                  reinterpret_cast<const float*>(slideRecord),
                                                  reinterpret_cast<const float*>(slideRecord), depth) == 0) {
                    ccClass->lostGround = 1;
                }
            }
        }
    } else {
        ccClass->lostParent = 1;
    }

    if (layoutBit(22)) {
        const float depth = -*ps2ptr<float>(static_cast<uint32_t>(rootParams) + 4) - ccObj->collisionSphereRadius;
        if (charrootdyn_getLandingSurface(landingRecord, reinterpret_cast<int32_t*>(collFinder),
                                          reinterpret_cast<const float*>(pos), reinterpret_cast<const float*>(pos),
                                          depth) != 0) {
            charrootdyn_setHColFindStatus(ccObj, reinterpret_cast<::manager::GeometryPointer*>(landingRecord), 0.0f);
            charrootdyn_getNipPlaneStatus(reinterpret_cast<float*>(&ccObj->nipPlaneFindFlag), ccObj,
                                          reinterpret_cast<::manager::GeometryPointer*>(landingRecord));
        }
    }
    if (layoutBit(24)) {
        charrootdyn_getWaterStatus(ccObj, waterPos, -ccObj->rootHeight,
                                   ccObj->characterTypeGroups + (static_cast<int32_t>(ccObj->characterType) << 2),
                                   reinterpret_cast<int32_t*>(collFinder), reinterpret_cast<const float*>(pos));
    }
    charrootdyn_getvelocity(&ccObj->layout.velocity[0], reinterpret_cast<const float*>(pos),
                            reinterpret_cast<const float*>(prevPos), velScale);
}

// Exact port of xzfit (RETAIL MANAGER 0x40270D80)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402687C8 -- the body moved to xzfitRootDynamics, which xzfit
// tail-calls; xzfit also forwards f15, which that body never reads
// UPGRADED: mods -- xzfit is hookable
inline void xzfit(int32_t obj, int32_t rootOffset, float interpRatio, float deltaTime, float invDeltaTime,
                  int32_t rootDynMove, int32_t useCollFinder, int32_t windFlag) {
    AOM_MOD_HOOK(xzfit, obj, rootOffset, interpRatio, deltaTime, invDeltaTime, rootDynMove, useCollFinder, windFlag);
    using ::kernel::ps2mem::ps2ptr;
    // The masked layout word is computed and never read (v0 is dead across the j).
    const AnimationClass* const anim = ps2ptr<AnimationClass>(static_cast<uint32_t>(
        reinterpret_cast<std::uintptr_t>(GetAnimationClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj))))));
    ::manager::MotionKind* layout = anim->curAnimation.get();
    [[maybe_unused]] const uint32_t layoutKey = layout->layoutRef & ::kernel::ps2mem::kBackRefOffsetMask;
    xzfitRootDynamics(obj, rootOffset, interpRatio, deltaTime, invDeltaTime, rootDynMove, useCollFinder, windFlag);
}

}  // namespace manager
