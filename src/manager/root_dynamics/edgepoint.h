#pragma once

#include <cstdint>
#include "../collision/collision_finder_hit_struct.h"
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../geometry/script_obj_def_struct.h"

extern "C" const float YUnitVector[4];
namespace kernel {
void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle, const float* axis);
inline float iosGetACosfExact(float val);
}  // namespace kernel

namespace manager {

uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);
void computeCameraTransform(std::uint8_t* out, float radiusX, float radiusY, float radiusZ, std::uint8_t* plane,
                            std::uint8_t* hitRecords, std::uint8_t* hitResults, std::uint8_t* charClass,
                            std::int32_t noUpFlip, std::int32_t otherSide, std::int32_t rawEdgeQuat);
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
void GetCollisionEdgePointerVertexPoint(int32_t* out, const int32_t* edgeInfo);
void charrootdyn_getRegularColFinderPosition(float* output, uint8_t* obj, const float* quat, const float* pos);
inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius);
void charrootdyn_getInterpVector(float t, vu0::vec4f* out, const vu0::vec4f& a, const vu0::vec4f& b);
int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass* charClass, const float* posOffset,
                                                       const float* localOffset);
inline std::int32_t charrootdyn_slidecollision(std::uint8_t* outBuf, const std::uint8_t* startPos,
                                               const std::uint8_t* endPos, const float* offset,
                                               std::uint8_t* collParams, std::uint8_t* collFinder,
                                               std::int32_t callback, std::int32_t callbackParam, float radius,
                                               float slideThreshold);
inline void charrootdyn_setkeepcolhitstatus(uint8_t* charClass, const int32_t* parentObjPtr, const float* basePos,
                                            const float* hitVec, const uint8_t* keepRec, float scale);
void ForceUnparentLayoutObj(int32_t obj);
inline void charrootdyn_getGPPlaneInfoWithVPlane(::manager::CharacterClass* obj, ::manager::GeometryPointer* unused,
                                                 void* plane);
inline void charrootdyn_getLocalOffsetFromParentGP(float* outputVec, const float* quatPtr, const float* inputVec,
                                                   const float* helperParam);
std::uint8_t* GetCollisionDBPlane(std::uint8_t* collResult);
inline int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);
inline void GetCollisionDBSurfBoundary(float* out, const int32_t* collResult);
inline void GetPlaneFittingPoint(vu0::vec4f* out, const vu0::vec4f& plane, const vu0::vec4f& point);
inline float GetPointDistanceFromPlane(const float* plane, const float* point);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
int32_t charrootdyn_detectCharClimbableWall(std::uint32_t edgeDistance, std::uint32_t edgeHeight,
                                            std::uint32_t minNormalYBits, std::uint32_t minPlaneDistBits,
                                            std::uint8_t* outResult, const void* surface, int pointCount,
                                            const void* posStart, const void* posEnd, std::int32_t* collisionDB);
void charrootdyn_getParentedEdgeInfo(::manager::CharacterClass* obj, const float* plane);
inline std::int32_t* charrootdyn_checkZplane(uint8_t* arg0, ::manager::CharacterClass* charClass, float liftHeight);
inline void charrootdyn_setHColFindStatus(::manager::CharacterClass* charClass, ::manager::GeometryPointer* sp0,
                                          float zero);
inline int charrootdyn_getLandingSurface(std::uint8_t* result, std::int32_t* collDB, const float* rayStart,
                                         const float* pos, float negInput);
inline int32_t charrootdyn_getWaterStatus(::manager::CharacterClass* charClass, float* outPos, float zero,
                                          int32_t waterEntry, int32_t* collDB, const float* pos);
inline void charrootdyn_getvelocity(float* out, const float* cur, const float* prev, float scale);

// Exact port of setEdgePointRootQuaternion (RETAIL MANAGER 0x40267F28)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40262AD0 -- a1 receives the edge plane; the yaw limit is read through
// +0x1140, and record bit 4 reaches computeCameraTransform
// UPGRADED: mods -- setEdgePointRootQuaternion is hookable
inline int setEdgePointRootQuaternion(uint8_t* charClass, uint8_t* plane) {
    AOM_MOD_HOOK(setEdgePointRootQuaternion, charClass, plane);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    using namespace vu0;
    extern int32_t DldSysUndefSymbol;

    alignas(16) float quat[4] = {};
    alignas(16) std::uint8_t sp10[0xA0] = {};
    alignas(16) std::uint8_t spB0[0x8] = {};
    alignas(16) float edgeZDir[4] = {};
    alignas(16) float halfTurnQuat[4] = {};
    alignas(16) float edgeDir[4] = {};
    alignas(16) std::uint32_t edgeVerts[2] = {};
    ::manager::CharacterClass* const cc = charClassObj;
    std::uint8_t* const edge = reinterpret_cast<std::uint8_t*>(&charClassObj->layout.geometryPointer);

    const std::uint32_t refAddr = cc->animation.curAnimation.addr + 12;
    const std::uint32_t flags = *::kernel::ps2mem::ps2ptr<std::uint32_t>(refAddr);
    const std::uint32_t mask = flags & ::kernel::ps2mem::kBackRefOffsetMask;
    const std::uint32_t res = mask ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(refAddr - mask) : 0;
    std::uint32_t rec = 0;
    if (res != 0 && res != static_cast<std::uint32_t>(DldSysUndefSymbol)) {
        rec = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(res)->dataAdrs +
              ((flags >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                  ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(res)->type->recordSize;
    }

    const float stabDist =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(charClassObj->classDef)->edgeStabDistance;
    const float negStabDist = -stabDist;
    bool set = false;

    if (rec != 0) {
        const std::uint32_t cf = *::kernel::ps2mem::ps2ptr<std::uint32_t>(rec);
        const std::int32_t halfTurn = static_cast<std::int32_t>((cf >> 3) & 1);
        const std::int32_t noUpFlip = static_cast<std::int32_t>((cf >> 1) & 1);
        const std::int32_t useEdgeDir = static_cast<std::int32_t>((cf >> 2) & 1);
        const std::int32_t rawEdgeQuat = static_cast<std::int32_t>((cf >> 4) & 1);
        const std::int32_t otherSide = static_cast<std::int32_t>(cf & 1);
        if (charClassObj->layout.geometryPointer.state == ::manager::kGeoPtrCollisionEdge) {
            if (plane != nullptr)
                std::memcpy(plane, GetCollisionDBPlane(edge), 16);
            if (useEdgeDir != 0) {
                GetCollisionEdgePointerVertexPoint(reinterpret_cast<int32_t*>(edgeVerts),
                                                   reinterpret_cast<const int32_t*>(edge));
                const vec4f p1 = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(edgeVerts[1]));
                const vec4f p0 = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(edgeVerts[0]));
                store(edgeDir, vmove_xyz(p1, vsub(p1, p0)));
                const vec4f e = load(edgeDir);
                const vec4f y = load(::YUnitVector);
                vec4f n = vopmsub(vopmula(e, y), y, e);
                n.w = n.w - n.w;
                store(edgeZDir, n);
                const vec4f v = load(edgeZDir);
                store(edgeZDir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
                ::kernel::GetQuaternionByAxisDirZY(quat, edgeZDir, ::YUnitVector);
            } else {
                computeCameraTransform(reinterpret_cast<std::uint8_t*>(quat), stabDist, stabDist, negStabDist, plane,
                                       sp10, spB0, charClass, noUpFlip, otherSide, rawEdgeQuat);
            }
            if (halfTurn != 0) {
                ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(halfTurnQuat, static_cast<std::int16_t>(-32768),
                                                                     ::YUnitVector);
                store(quat, quat_mul(load(halfTurnQuat), load(quat)));
            }
            set = true;
        }
    } else if (charClassObj->layout.geometryPointer.state == ::manager::kGeoPtrCollisionEdge) {
        if (plane != nullptr)
            std::memcpy(plane, GetCollisionDBPlane(edge), 16);
        computeCameraTransform(reinterpret_cast<std::uint8_t*>(quat), stabDist, stabDist, negStabDist, plane, sp10,
                               spB0, charClass, 1, 0, 0);
        set = true;
    }

    if (set) {
        SetLayoutClassRootQuaternion(charClass, quat);
        return 1;
    }
    return 0;
}

// NOT inline: this header is included exactly once (link_bridges.h, the single main.cpp TU),
// and its caller in get_chara_root_dynamics_subtree.h precedes it.
// Exact port of edgepoint (RETAIL MANAGER 0x40268208)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40262D08 -- local offset recomputed every frame; the edge plane
// feeds the climbable-wall pass, which now sets the slope angle and attribute of a found wall
// UPGRADED: mods -- edgepoint is hookable
void edgepoint(int32_t obj, uint8_t* rootOffset, float interpRatio, float deltaTime, float invDeltaTime,
               int32_t rootDynMove, int32_t useCollFinder, int32_t windFlag) {
    AOM_MOD_HOOK(edgepoint, obj, rootOffset, interpRatio, deltaTime, invDeltaTime, rootDynMove, useCollFinder,
                 windFlag);
    using namespace vu0;

    alignas(16) std::uint8_t slideRecord[0x88] = {};

    const ::manager::HslideCollisionResult* const slideRecordRes =
        reinterpret_cast<const ::manager::HslideCollisionResult*>(slideRecord);
    alignas(16) float plane[4] = {};
    alignas(16) float geometryPointerPos[4] = {};
    alignas(16) float surfBoundary[4] = {};
    alignas(16) std::uint8_t hcolRecord[0x50] = {};
    alignas(16) float outPos[4] = {};
    alignas(16) float slideStart[4] = {};
    alignas(16) float slideEnd[4] = {};
    alignas(16) float sphereOfs[4] = {};

    const float f20 = interpRatio;
    const float f22 = invDeltaTime;

    ::manager::CharacterClass* const ccObj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    ::manager::CharacterClass* const ccClass = reinterpret_cast<::manager::CharacterClass*>(cc);
    ::manager::CharacterClass* const chara = ccObj;
    const std::uint32_t posAddr = chara->layout.posPtr.addr;
    const std::uint32_t quatAddr = chara->layout.quatPtr.addr;
    const float collRadius = ccObj->collisionRadius;
    const std::uint32_t curAnimAddr = chara->animation.curAnimation.addr;
    std::uint8_t* const finder = ccObj->collisionFinder;
    const std::uint32_t prevPosAddr = chara->layout.prevPosPtr.addr;
    ::manager::GeometryPointer* const geoPtr =
        reinterpret_cast<::manager::GeometryPointer*>(&ccObj->layout.geometryPointer);
    std::uint8_t* const rootOfs = reinterpret_cast<uint8_t*>(&ccObj->motionInterpRootOfs[0]);

    charrootdyn_getRegularColFinderPosition(&ccObj->collisionFinderPos[0], cc,
                                            ::kernel::ps2mem::ps2ptr<const float>(quatAddr),
                                            ::kernel::ps2mem::ps2ptr<const float>(posAddr));

    // a1 is the ADDRESS of the table entry (addu, no load).
    const std::uint32_t entry = static_cast<const std::uint32_t>(ccObj->characterTypeGroups) +
                                static_cast<std::uint32_t>(static_cast<std::int32_t>(ccObj->characterType) * 4);
    charrootdyn_getCollisionDB(reinterpret_cast<std::uint32_t*>(finder), static_cast<int32_t>(entry), obj,
                               &ccObj->collisionFinderPos[0], &ccObj->prevCollisionFinderPos[0],
                               curAnimAddr != 0 ? ::kernel::ps2mem::ps2ptr<const std::uint8_t>(curAnimAddr) : nullptr,
                               collRadius);

    charrootdyn_getInterpVector(f20, reinterpret_cast<vec4f*>(rootOfs), *reinterpret_cast<const vec4f*>(rootOffset),
                                *reinterpret_cast<const vec4f*>(rootOfs));
    (void)charrootdyn_updateCharacterClassParentGeometry(ccObj, ::ZeroPoint, reinterpret_cast<const float*>(rootOfs));

    // Rotate *(cc+0xE00) by the quaternion at s1 into sp+0xB0.
    {
        vec4f vf8 = load(ccObj->collisionSphere);
        vec4f vf12 = vaddbc_w(VF00, VF00);
        vec4f vf11 = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(quatAddr));
        vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f acc = vopmula(vf11, vf12);
        vf11 = {acc.x, acc.y, acc.z, vf11.w};
        vec4f vf10 = vmadd_xyz(acc, vf11, vf12);
        vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
        acc = vopmula(vf11, vf10);
        vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w, vf15.w};
        vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w, vf16.w};
        acc = vopmula(vf13, vf12);
        vec4f vf17 = vmadd_xyz(acc, vf13, vf12);
        acc = vopmula(vf15, vf12);
        vf15 = {acc.x, acc.y, acc.z, vf15.w};
        vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);
        acc = vmulabc_x(vf14, vf8);
        acc = vmaddabc_y(acc, vf15, vf8);
        acc = vmaddabc_z(acc, vf16, vf8);
        vf10 = vmaddbc_w(acc, VF00, vf8);
        store(sphereOfs, vf10);
    }

    store(slideStart, vadd_xyz(load(::kernel::ps2mem::ps2ptr<std::uint8_t>(prevPosAddr)), load(sphereOfs)));
    store(slideEnd, vadd_xyz(load(::kernel::ps2mem::ps2ptr<std::uint8_t>(posAddr)), load(sphereOfs)));

    const std::uint32_t epsBits = 0x3C23D70Au;
    float eps;
    std::memcpy(&eps, &epsBits, 4);
    const int hit = charrootdyn_slidecollision(
        slideRecord, reinterpret_cast<const std::uint8_t*>(slideStart), reinterpret_cast<const std::uint8_t*>(slideEnd),
        ::ZeroVector, finder, nullptr, static_cast<int32_t>(curAnimAddr), 0, ccObj->collisionSphere[3], eps);
    bool unparented = false;
    if (hit != 0) {
        charrootdyn_setkeepcolhitstatus(
            cc, slideRecordRes->collResult, reinterpret_cast<const float*>(slideRecord), slideRecordRes->plane,
            reinterpret_cast<const std::uint8_t*>(&slideRecordRes->bossInfo), ccObj->collisionSphereRadius);
        const vec4f o = load(sphereOfs);
        store(::kernel::ps2mem::ps2ptr<std::uint8_t>(prevPosAddr),
              vmove_xyz(load(slideRecordRes->prevPos), vsub(load(slideRecordRes->prevPos), o)));
        store(::kernel::ps2mem::ps2ptr<std::uint8_t>(posAddr),
              vmove_xyz(load(slideRecord), vsub(load(slideRecord), o)));
        if (ccObj->layout.hasGeometryPointer != 0) {
            const std::uint8_t* const db = GetGeometryPointerCollisionDB(geoPtr);
            ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(*reinterpret_cast<const std::uint32_t*>(db)));
            const std::int32_t limit = static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->collisionDepth);
            if (limit < slideRecordRes->maxCollisionDepth) {
                ForceUnparentLayoutObj(obj);
                unparented = true;
            }
        }
    }

    if (unparented) {
        ccClass->lostParent = 1;
        ccClass->edgeLost = 1;
    } else {
        charrootdyn_getLocalOffsetFromParentGP(
            reinterpret_cast<float*>(rootOfs), ::kernel::ps2mem::ps2ptr<const float>(ccObj->layout.quatPtr.addr),
            ::kernel::ps2mem::ps2ptr<const float>(ccObj->layout.posPtr.addr), reinterpret_cast<const float*>(geoPtr));
        if (ccObj->layout.hasGeometryPointer == 0) {
            ccClass->lostParent = 1;
            ccClass->edgeLost = 1;
        } else if (setEdgePointRootQuaternion(cc, reinterpret_cast<uint8_t*>(plane)) == 0) {
            ccClass->edgeLost = 1;
        } else {
            charrootdyn_getGPPlaneInfoWithVPlane(ccObj, geoPtr, plane);
            GetGeometryPointerPosition(geometryPointerPos, geoPtr);
            std::uint8_t* const wall = reinterpret_cast<std::uint8_t*>(&ccObj->parentEdgeSearch);
            std::uint32_t f21Bits;
            std::memcpy(&f21Bits, &collRadius, 4);
            // f12..f15 = 100.0, f21, 0.5, 0.
            if (charrootdyn_detectCharClimbableWall(0x42C80000u, f21Bits, 0x3F000000u, 0u, wall, geoPtr, 1,
                                                    geometryPointerPos, ::kernel::ps2mem::ps2ptr<std::uint8_t>(posAddr),
                                                    reinterpret_cast<std::int32_t*>(finder)) != 0 &&
                reinterpret_cast<const ::manager::EdgeSearchResult*>(wall)->hasUpperPlane != 0) {
                std::uint8_t* const wallHit = reinterpret_cast<uint8_t*>(&ccObj->parentEdgeSearch.upperPlaneHit);
                float* const slope = &ccObj->parentEdgeSearch.upperPlaneSlope;
                const float* const wallPlane = reinterpret_cast<const float*>(GetCollisionDBPlane(wallHit));
                const std::uint32_t degBits = 0x42652EE0u, twoPiBits = 0x40C90FDAu;
                float deg, twoPi;
                std::memcpy(&deg, &degBits, 4);
                std::memcpy(&twoPi, &twoPiBits, 4);
                const float cosAngle = dot3(load(plane), load(wallPlane));
                *slope = ::vu0::ps2_fmul(::kernel::iosGetACosfExact(cosAngle), deg);
                const std::uint32_t attr = static_cast<std::uint32_t>(GetCollisionDBAttributeAdr(wallHit));
                std::memcpy(&ccObj->parentEdgeSearch.upperPlaneAttr, ::kernel::ps2mem::ps2ptr<std::uint8_t>(attr), 8);
                GetCollisionDBSurfBoundary(surfBoundary,
                                           reinterpret_cast<const int32_t*>(GetGeometryPointerCollisionDB(geoPtr)));
                const vec4f gpPlane = load(plane);
                const vec4f boundary = load(surfBoundary);
                GetPlaneFittingPoint(reinterpret_cast<vec4f*>(surfBoundary), gpPlane, boundary);
                if (0.0f <= GetPointDistanceFromPlane(wallPlane, surfBoundary))
                    *slope = ::vu0::ps2_fsub(twoPi, *slope);
                *slope = -::vu0::ps2_fsub(*slope, 90.0f);
            }
            charrootdyn_getParentedEdgeInfo(ccObj, plane);
        }
    }

    if (charrootdyn_checkZplane(hcolRecord, ccObj, 0.0f) != nullptr)
        charrootdyn_setHColFindStatus(ccObj, reinterpret_cast<::manager::GeometryPointer*>(hcolRecord), 0.0f);
    const float landingProbe =
        ::vu0::ps2_fsub(-*reinterpret_cast<const float*>(rootOffset + 8), ccObj->collisionSphereRadius);
    if (charrootdyn_getLandingSurface(hcolRecord, reinterpret_cast<std::int32_t*>(finder),
                                      ::kernel::ps2mem::ps2ptr<const float>(prevPosAddr),
                                      ::kernel::ps2mem::ps2ptr<const float>(posAddr), landingProbe) != 0)
        charrootdyn_setHColFindStatus(ccObj, reinterpret_cast<::manager::GeometryPointer*>(hcolRecord), 0.0f);

    if (((ccObj->animation.curAnimation->motionFlags >> 24) & 1u) !=
        0) {  // 0x40268644 lbu v0,107(v1): a narrowed bit test
        const std::uint32_t entry2 = static_cast<const std::uint32_t>(ccObj->characterTypeGroups) +
                                     static_cast<std::uint32_t>(static_cast<std::int32_t>(ccObj->characterType) * 4);
        charrootdyn_getWaterStatus(ccObj, outPos, -ccObj->rootHeight, static_cast<int32_t>(entry2),
                                   reinterpret_cast<std::int32_t*>(finder),
                                   ::kernel::ps2mem::ps2ptr<const float>(posAddr));
    }

    charrootdyn_getvelocity(&ccObj->layout.velocity[0], ::kernel::ps2mem::ps2ptr<const float>(posAddr),
                            ::kernel::ps2mem::ps2ptr<const float>(prevPosAddr), f22);
}

}  // namespace manager
