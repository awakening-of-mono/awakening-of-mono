#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../character/character_class_struct.h"
#include "../collision/collision_finder_hit_struct.h"
#include "../collision/layout_collision_work_struct.h"
#include "hang_sway_backend.h"

extern "C" {
std::int32_t charrootdyn_checkUnderWater(std::uint8_t* outPos, std::uint8_t* posPtr, std::int32_t surfDB,
                                         std::int32_t clipDB, float hOff);
}
namespace manager {
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);  // 0x402ac6b8
}

namespace kernel {
void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);
void iosGetStabXZVector(float* out, const float* in);
}  // namespace kernel

namespace manager {

bool charrootdyn_isParentToEdge(const ::manager::CharacterClass* layoutClass);

uint8_t* GetCollisionDBPlane(uint8_t* collResultPtr);

bool GetCollisionEdgePointerOtherSideDBData(int32_t* out, const int32_t* edgeInfo);

void GetCollisionEdgePointerVertexPoint(int32_t* out, const int32_t* edgeInfo);

void GetCollisionEdgePointerVertexPoint3(uint32_t* outTri, uint32_t* edgePtr);

bool ExchangeGeometryPointerCollisionEdgeOtherSideInfo(::manager::GeometryPointer* outInfo,
                                                       const ::manager::GeometryPointer* srcInfo);

int charrootdyn_checkHangableEdgeWall(void* obj);

void* charrootdyn_getSlideCollisionJudgeCBArg(void* out, int32_t obj, int flag);

std::int32_t ClipCollisionFinderWithKeep(std::uint8_t* out, const float* endPos, const std::uint8_t* startPos,
                                         const std::int32_t* finder, float limit);

extern int32_t DldSysUndefSymbol;

void CompletePlaneD(float* plane, const float* point);

float GetPointDistanceFromPlane(const float* plane, const float* point);

bool CheckLegalCollisionGP(const ::manager::GeometryPointer* collDB);

// GetGeometryPointerCollisionDB (0x402ACBD0)
inline std::uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);

void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);

void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo);

const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);

uint32_t GetGeometryPointerVirtualSurfacePlane(uint8_t* output, ::manager::GeometryPointer* param1);

void charrootdyn_getRegularColFinderPosition(float* output, uint8_t* obj, const float* quat, const float* pos);

inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius);

// ClipCollisionFinder (0x402A0AF8) — no float (zero f12 refs in the callee body). v0 tested non-null.
inline int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos, int32_t* finder);

inline void GetPlaneFittingPoint(::vu0::vec4f* out, const ::vu0::vec4f& plane, const ::vu0::vec4f& point);

int32_t SlideCollisionFinder4DCB(uint8_t* workCtx, const float* startPosPtr, const float* endPosPtr, uint8_t* params,
                                 uint8_t* collObjList, void* callback, int32_t callbackParam, float radius,
                                 float slideThreshold);

void ForceUnparentLayoutObj(std::int32_t obj);

void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);

void charrootdyn_getInterpVector(float t, vu0::vec4f* out, const vu0::vec4f& a, const vu0::vec4f& b);

void charrootdyn_getParentedEdgeInfo(::manager::CharacterClass* obj, const float* plane);

void charrootdyn_getGPPlaneInfoByCollisionDBData(::manager::CharacterClass* obj, uint8_t* param);

void charrootdyn_getGPPlaneInfo(::manager::CharacterClass* charClass, ::manager::GeometryPointer* planeOut);

int charrootdyn_getLandingSurface(std::uint8_t* result, std::int32_t* collDB, const float* rayStart, const float* pos,
                                  float negInput);

void charrootdyn_setHColFindStatus(::manager::CharacterClass* charClass, ::manager::GeometryPointer* sp0, float zero);

int32_t charrootdyn_getNipPlaneStatus(float* out, ::manager::CharacterClass* charClass,
                                      ::manager::GeometryPointer* geoPtr);

std::int32_t charrootdyn_getWaterStatus(::manager::CharacterClass* charClass, float* outPos, float zero,
                                        std::int32_t waterEntry, std::int32_t* collDB, const float* pos);

void charrootdyn_getvelocity(float* out, const float* cur, const float* prev, float scale);

namespace rootfit_siblings_detail {
float GetCharSuspension1D(float target, float current, float center, float travel, float baseGain, float dropGain,
                          float riseGain, float damping, float* a0vel, float sp0, float sp8);
}  // namespace rootfit_siblings_detail

}  // namespace manager

// Exact port of pendulum (RETAIL MANAGER 0x4026A4C8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40264DD8 -- rewritten: edge-wall planes, layout-resource params, a
// static swing-offset vector, the 0x78-byte 4DCB record with the judge's flag pair, a kept-collision mid pass
// UPGRADED: hang_sway -- the per-pass damping, pushes and blends run as the pass's share of the PS2's 30 a second
// UPGRADED: mods -- pendulum is hookable
extern "C" inline void pendulum(std::int32_t obj, std::int32_t rootOffset, std::int32_t rootDynMove,
                                std::int32_t useCollFinder, std::int32_t windFlag, std::int32_t withMotion,
                                float interpRatio, float deltaTime, float invDeltaTime, float motionUnused70) {
    AOM_MOD_HOOK(pendulum, obj, rootOffset, rootDynMove, useCollFinder, windFlag, withMotion, interpRatio, deltaTime,
                 invDeltaTime, motionUnused70);
    using namespace vu0;
    using namespace manager;
    using ::kernel::ps2mem::ps2ptr;

    // PS2-addressable frame: the judge's userData is the address of sp+352.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x340, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    std::memset(sp, 0, 0x340);
    std::uint8_t* const collDBData = sp + 0x10;
    std::uint8_t* const edgePlane = sp + 0x20;
    std::uint8_t* const sumPlane = sp + 0x30;
    std::uint8_t* const parentPlane = sp + 0x40;
    std::uint8_t* const parentPos = sp + 0x50;
    std::uint8_t* const otherSideDBData = sp + 0x60;
    std::uint8_t* const segQuat = sp + 0x60;
    std::uint8_t* const waterPos = sp + 0x60;
    std::uint8_t* const edgeVertices = sp + 0x70;
    std::uint8_t* const rotatedSeg = sp + 0x70;
    std::uint8_t* const edgeNormalSum = sp + 0x80;
    std::uint8_t* const windStep = sp + 0x80;
    std::uint8_t* const edgeDir = sp + 0x90;
    std::uint8_t* const segDir = sp + 0x90;
    std::uint8_t* const landingSurface = sp + 0x90;
    std::uint8_t* const sidePlane = sp + 0xa0;
    std::uint8_t* const midVelScaled = sp + 0xa0;
    std::uint8_t* const triVertices = sp + 0xb0;
    std::uint8_t* const tipCorrection = sp + 0xb0;
    std::uint8_t* const triEdge = sp + 0xc0;
    std::uint8_t* const tipStep = sp + 0xc0;
    std::uint8_t* const toPos = sp + 0xd0;
    std::uint8_t* const velStep = sp + 0xd0;
    std::uint8_t* const edgeCross = sp + 0xe0;
    std::uint8_t* const tipWaterPos = sp + 0xe0;
    std::uint8_t* const otherSideGP = sp + 0xf0;
    std::uint8_t* const gpWorldPos = sp + 0xf0;
    std::uint8_t* const surfaceOffset = sp + 0xf0;
    std::uint8_t* const toGpPos = sp + 0x100;
    std::uint8_t* const clipStart = sp + 0x100;
    std::uint8_t* const probeOffset = sp + 0x110;
    std::uint8_t* const toTip = sp + 0x110;
    std::uint8_t* const clipEnd = sp + 0x120;
    std::uint8_t* const tipDir = sp + 0x120;
    std::uint8_t* const gpRotation = sp + 0x130;
    std::uint8_t* const hitTarget = sp + 0x130;
    std::uint8_t* const slideEnd = sp + 0x130;
    std::uint8_t* const gpTranslation = sp + 0x140;
    std::uint8_t* const slideStart = sp + 0x140;
    std::uint8_t* const intoPlane = sp + 0x150;
    std::uint8_t* const tipSwing = sp + 0x150;
    std::uint8_t* const clipHit = sp + 0x160;
    std::uint8_t* const judgeArgBuf = sp + 0x160;
    std::uint8_t* const midStep = sp + 0x160;
    std::uint8_t* const prevMid = sp + 0x170;
    std::uint8_t* const midWaterPos = sp + 0x180;
    std::uint8_t* const slideResult = sp + 0x1b0;
    const ::manager::SlideCollisionResult* const slideRes =
        reinterpret_cast<const ::manager::SlideCollisionResult*>(slideResult);
    std::uint8_t* const probeVec = sp + 0x230;
    std::uint8_t* const midDir = sp + 0x230;
    std::uint8_t* const probeEnd = sp + 0x240;
    std::uint8_t* const bendOfs = sp + 0x240;
    std::uint8_t* const tipToMid = sp + 0x240;
    std::uint8_t* const rootNext = sp + 0x240;
    std::uint8_t* const rootQuat = sp + 0x240;
    std::uint8_t* const hitRecord = sp + 0x250;
    std::uint8_t* const rootStep = sp + 0x250;
    std::uint8_t* const surfacePlane = sp + 0x250;
    std::uint8_t* const prevRoot = sp + 0x260;
    std::uint8_t* const negTipDir = sp + 0x260;
    std::uint8_t* const prevRootVel = sp + 0x270;
    std::uint8_t* const rootSwing = sp + 0x270;
    std::uint8_t* const rootWaterPos = sp + 0x280;
    std::uint8_t* const parentInv = sp + 0x280;
    std::uint8_t* const gpQuat = sp + 0x2a0;
    std::uint8_t* const gpTrans = sp + 0x2b0;
    std::uint8_t* const gpRows = sp + 0x2c0;
    std::uint8_t* const gpInv = sp + 0x300;

    // MANAGER sect 6 + 0x6DF0: a file-static vector (no symbol).
    std::uint8_t* const swing = reinterpret_cast<std::uint8_t*>(pendulumSwing());

    const auto f32 = [](const std::uint8_t* p) { return *reinterpret_cast<const float*>(p); };
    const auto i32 = [](const std::uint8_t* p) { return *reinterpret_cast<const std::int32_t*>(p); };
    const auto pptr = [](std::uint32_t a) { return ps2ptr<std::uint8_t>(a); };
    const auto normalize3 = [](std::uint8_t* out, const std::uint8_t* in) {
        const vec4f v = load(in);
        store(out, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
    };
    const auto sub3 = [](std::uint8_t* out, const std::uint8_t* a, const std::uint8_t* b) {
        const vec4f va = load(a), vb = load(b);
        store(out, vec4f{va.x - vb.x, va.y - vb.y, va.z - vb.z, va.w});
    };
    const auto sub4 = [](std::uint8_t* out, const std::uint8_t* a, const std::uint8_t* b) {
        const vec4f va = load(a), vb = load(b);
        store(out, vec4f{va.x - vb.x, va.y - vb.y, va.z - vb.z, va.w - vb.w});
    };
    const auto add3 = [](std::uint8_t* out, const std::uint8_t* a, const std::uint8_t* b) {
        store(out, vadd_xyz(load(a), load(b)));
    };
    const auto scale3 = [](std::uint8_t* out, const std::uint8_t* a, float k) {
        store(out, vmulbc_xyz_x(load(a), qmtc2(k)));
    };
    const auto blend3 = [](std::uint8_t* out, const std::uint8_t* a, const std::uint8_t* b, float k) {
        const vec4f va = load(a), vb = load(b);
        store(out,
              vec4f{va.x * k + vb.x * (1.0f - k), va.y * k + vb.y * (1.0f - k), va.z * k + vb.z * (1.0f - k), va.w});
    };
    const auto cross0 = [](std::uint8_t* out, const std::uint8_t* a, const std::uint8_t* b) {
        const vec4f vf5 = load(a), vf6 = load(b);
        vec4f vf7 = vopmsub(vopmula(vf5, vf6), vf6, vf5);
        vf7.w = 0.0f;
        store(out, vf7);
    };
    const auto rotate = [](std::uint8_t* out, const std::uint8_t* q, const std::uint8_t* v) {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(q), r0, r1, r2);
        store(out, mat4_mul_vec4(r0, r1, r2, VF00, load(v)));
    };
    const auto rigidInverse = [](std::uint8_t* rows, std::uint8_t* inv, const std::uint8_t* q,
                                 const std::uint8_t* trans) {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(q), r0, r1, r2);
        vec4f tr = load(trans);
        tr.w = 1.0f;
        store(rows, r0);
        store(rows + 16, r1);
        store(rows + 32, r2);
        store(rows + 48, tr);
        vec4f vf28 = vmulbc_xyz_x(tr, vsubbc_w(VF00, VF00));
        vf28.w = vsub(vf28, vf28).w;
        const vec4f c0 = {r0.x, r1.x, r2.x, VF00.x};
        const vec4f c1 = {r0.y, r1.y, r2.y, VF00.y};
        const vec4f c2 = {r0.z, r1.z, r2.z, VF00.z};
        vec4f it = mat4_mul_vec4(c0, c1, c2, VF00, vf28);
        it.w = vsub(it, it).w;
        it.w = vadd(it, VF00).w;
        store(inv, c0);
        store(inv + 16, c1);
        store(inv + 32, c2);
        store(inv + 48, it);
    };
    const auto mulInv = [](std::uint8_t* out, const std::uint8_t* inv, const std::uint8_t* v) {
        store(out, mat4_mul_vec4(load(inv), load(inv + 16), load(inv + 32), load(inv + 48), load(v)));
    };

    std::uint8_t* const seg = pptr(static_cast<std::uint32_t>(rootOffset));
    const float f27 = interpRatio;
    const float f21 = deltaTime;
    const float f23 = invDeltaTime;
    const ::manager::hang_sway::Pass hang = ::manager::hang_sway::pass();
    const float kDamp = __builtin_bit_cast(float, 0x3f733333u);

    ::manager::CharacterClass* const ccObj = GetCharacterClass(pptr(static_cast<std::uint32_t>(obj)));
    std::uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    ::manager::CharacterClass* const ccClass = reinterpret_cast<::manager::CharacterClass*>(cc);
    const std::uint32_t layout = static_cast<std::uint32_t>(i32(ccObj->animationClass));
    ::manager::GeometryPointer* const parentGp =
        reinterpret_cast<::manager::GeometryPointer*>(&ccObj->layout.geometryPointer);
    std::uint8_t* const tip = reinterpret_cast<std::uint8_t*>(&ccObj->pendulumWork.tip[0]);
    std::uint8_t* const tipVel = reinterpret_cast<std::uint8_t*>(&ccObj->pendulumWork.tipVelocity[0]);
    std::uint8_t* const pos =
        pptr(static_cast<std::uint32_t>(i32(reinterpret_cast<std::uint8_t*>(&ccObj->layout.posPtr))));
    std::uint8_t* const quat =
        pptr(static_cast<std::uint32_t>(i32(reinterpret_cast<std::uint8_t*>(&ccObj->layout.quatPtr))));
    std::uint8_t* const prev =
        pptr(static_cast<std::uint32_t>(i32(reinterpret_cast<std::uint8_t*>(&ccObj->layout.prevPosPtr))));
    std::uint8_t* const finder = ccObj->collisionFinder;
    std::uint8_t* const mid = reinterpret_cast<std::uint8_t*>(&ccObj->pendulumWork.mid[0]);
    std::uint8_t* const midVel = reinterpret_cast<std::uint8_t*>(&ccObj->pendulumWork.midVelocity[0]);
    std::uint8_t* const base = reinterpret_cast<std::uint8_t*>(&ccObj->pendulumWork.base[0]);
    std::uint8_t* const gpPos = reinterpret_cast<std::uint8_t*>(&ccObj->pendulumWork.tipLocalPos[0]);
    ::manager::GeometryPointer* const gp = &ccObj->pendulumWork.tipGeometryPointer;
    const float collRadius = f32(reinterpret_cast<std::uint8_t*>(&ccObj->collisionRadius));
    const auto tblEntry = [&] {
        return i32(reinterpret_cast<std::uint8_t*>(&ccObj->characterTypeGroups)) +
               (static_cast<std::int32_t>(ccObj->characterType) << 2);
    };
    const auto underWater = [&](std::uint8_t* out, std::uint8_t* at) {
        return ::charrootdyn_checkUnderWater(out, at, tblEntry(),
                                             static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(finder)),
                                             f32(reinterpret_cast<std::uint8_t*>(&ccObj->collisionSphereRadius)));
    };

    std::uint32_t paramAddr = 0;
    {
        const std::uint32_t tagCell = layout + 12u;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(tagCell);
        const std::uint32_t res = tag.back() != 0 ? *ps2ptr<std::uint32_t>(tagCell - tag.back()) : 0u;
        if (res != 0 && res != static_cast<std::uint32_t>(DldSysUndefSymbol)) {
            const std::uint32_t desc = ps2ptr<::kernel::SheetHeader>(res)->type.addr;
            paramAddr = tag.index() * ps2ptr<::kernel::SheetType>(desc)->recordSize +
                        ps2ptr<::kernel::SheetHeader>(res)->dataAdrs;
        }
        if (paramAddr == 0)
            paramAddr =
                static_cast<std::uint32_t>(i32(reinterpret_cast<std::uint8_t*>(&ccObj->defaultParentFitParams)));
    }
    std::uint8_t* const param = pptr(paramAddr);

    float restLength = f32(seg + 4);
    if (!(f32(param + 8) < restLength))
        restLength = f32(param + 8);
    const float segLength = length3(load(seg));

    ccObj->pendulumEdgeNoOtherSide = 0;
    ccObj->pendulumInFrontOfEdge = 0;
    ccObj->pendulumStepDone = 0;
    std::memcpy(base, tip, 16);
    ccObj->pendulumPastEdge = 0;

    if (i32(reinterpret_cast<std::uint8_t*>(&ccObj->layout.hasGeometryPointer)) == 0) {
        ccObj->lostParent = 1;
    } else {
        *reinterpret_cast<float*>(swing) = f32(reinterpret_cast<std::uint8_t*>(&ccObj->motionInterpRootOfs[0]));
        GetGeometryPointerPosition(reinterpret_cast<float*>(parentPos), parentGp);
        bool hasWallPlane = false;
        if (charrootdyn_isParentToEdge(ccObj)) {
            std::uint8_t* const plane = GetCollisionDBPlane(reinterpret_cast<uint8_t*>(parentGp));
            const bool noOther = !GetCollisionEdgePointerOtherSideDBData(
                reinterpret_cast<std::int32_t*>(otherSideDBData), reinterpret_cast<const std::int32_t*>(parentGp));
            if (noOther)
                std::memcpy(edgeNormalSum, plane, 16);
            else
                add3(edgeNormalSum, plane, GetCollisionDBPlane(otherSideDBData));
            GetCollisionEdgePointerVertexPoint(reinterpret_cast<std::int32_t*>(edgeVertices),
                                               reinterpret_cast<const std::int32_t*>(parentGp));
            const auto vertex = [&](const std::uint8_t* slot) { return pptr(static_cast<std::uint32_t>(i32(slot))); };
            sub3(edgeDir, vertex(edgeVertices + 0x4), vertex(edgeVertices));
            cross0(edgePlane, edgeDir, edgeNormalSum);
            normalize3(edgePlane, edgePlane);
            CompletePlaneD(reinterpret_cast<float*>(edgePlane), reinterpret_cast<const float*>(vertex(edgeVertices)));
            if (!noOther && charrootdyn_checkHangableEdgeWall(otherSideDBData) == 0) {
                hasWallPlane = true;
                std::memcpy(parentPlane, plane, 16);
                normalize3(sumPlane, edgeNormalSum);
                CompletePlaneD(reinterpret_cast<float*>(sumPlane),
                               reinterpret_cast<const float*>(vertex(edgeVertices)));
            }
            bool front = false;
            if (!hasWallPlane && 0.0f < GetPointDistanceFromPlane(reinterpret_cast<const float*>(edgePlane),
                                                                  reinterpret_cast<const float*>(pos)))
                front = true;
            ccObj->pendulumInFrontOfEdge = static_cast<std::int8_t>(front);
            if (!front) {
                std::memcpy(collDBData, parentGp, 8);
            } else if (noOther) {
                std::memcpy(collDBData, parentGp, 8);
                ccObj->pendulumEdgeNoOtherSide = 1;
            } else {
                std::memcpy(collDBData, otherSideDBData, 8);
            }
            if (!front) {
                GetCollisionEdgePointerVertexPoint3(reinterpret_cast<std::uint32_t*>(triVertices),
                                                    reinterpret_cast<std::uint32_t*>(parentGp));
            } else {
                ExchangeGeometryPointerCollisionEdgeOtherSideInfo(
                    reinterpret_cast<::manager::GeometryPointer*>(otherSideGP), parentGp);
                GetCollisionEdgePointerVertexPoint3(reinterpret_cast<std::uint32_t*>(triVertices),
                                                    reinterpret_cast<std::uint32_t*>(otherSideGP));
            }
            sub3(triEdge, vertex(triVertices), vertex(triVertices + 0x4));
            sub3(toPos, pos, parentPos);
            cross0(edgeCross, triEdge, toPos);
            cross0(sidePlane, edgeCross, triEdge);
            CompletePlaneD(reinterpret_cast<float*>(sidePlane), reinterpret_cast<const float*>(parentPos));
            const float side = GetPointDistanceFromPlane(reinterpret_cast<const float*>(sidePlane),
                                                         reinterpret_cast<const float*>(vertex(triVertices + 0x8)));
            ccObj->pendulumPastEdge = (side < 0.0f) ? 1 : 0;
        } else if (CheckLegalCollisionGP(parentGp)) {
            std::memcpy(collDBData,
                        ps2ptr<std::uint8_t>(reinterpret_cast<std::uintptr_t>(GetGeometryPointerCollisionDB(parentGp))),
                        8);
        }

        scale3(windStep, reinterpret_cast<std::uint8_t*>(ccObj->layout.geoDynamics->wind), f32(param + 0x14) * f21);
        std::memcpy(segDir, seg, 16);
        *reinterpret_cast<std::int32_t*>(segDir) = 0;
        normalize3(segDir, segDir);
        ::kernel::GetDifferencialQuaternionWithNoRegularize(reinterpret_cast<float*>(segQuat), ::ZUnitVectorInv,
                                                            reinterpret_cast<const float*>(segDir), ::YUnitVector);
        rotate(rotatedSeg, segQuat, seg);
        *reinterpret_cast<float*>(rotatedSeg + 0xc) = 1.0f;
        std::memset(tipCorrection, 0, 16);

        scale3(velStep, tipVel, f21);
        *reinterpret_cast<float*>(velStep + 0x4) +=
            (f21 * __builtin_bit_cast(float, 0xc16b3332u)) * f21 * hang.fallBefore(kDamp);
        scale3(velStep, velStep, hang.damp(kDamp));
        {
            alignas(16) std::uint8_t tipWind[16];
            scale3(tipWind, windStep, hang.pushAfter(kDamp));
            add3(velStep, velStep, tipWind);
        }
        if (underWater(tipWaterPos, tip) != 0) {
            scale3(tipStep, velStep, hang.damp(f32(param + 0x18)));
        } else if (!(0.0f < f32(reinterpret_cast<std::uint8_t*>(&ccObj->pendulumWork.gpFollowRatio)))) {
            std::memcpy(tipStep, velStep, 16);
        } else {
            GetGeometryPointerQuatPos(reinterpret_cast<float*>(gpRotation), gp);
            {
                vec4f vf18 = load(gpTranslation);
                vf18.w = 1.0f;
                vec4f r0, r1, r2;
                quat_matrix_rows(load(gpRotation), r0, r1, r2);
                store(gpWorldPos, mat4_mul_vec4(r0, r1, r2, vf18, load(gpPos)));
            }
            const float* const gpPlane = GetGeometryPointerSurfacePlane(gp);
            const float into = dot3(load(velStep), load(gpPlane));
            if (0.0f < into) {
                store(intoPlane, vmulbc_xyz_x(load(gpPlane), qmtc2(into)));
                add3(gpWorldPos, gpWorldPos, intoPlane);
            }
            sub3(toGpPos, gpWorldPos, base);
            blend3(tipStep, toGpPos, velStep,
                   hang.blend(f32(reinterpret_cast<std::uint8_t*>(&ccObj->pendulumWork.gpFollowRatio))));
        }
        *reinterpret_cast<std::int32_t*>(tipStep + 0xc) = 0;
        add3(tip, base, tipStep);
        charrootdyn_getRegularColFinderPosition(&ccObj->collisionFinderPos[0], cc, reinterpret_cast<const float*>(quat),
                                                reinterpret_cast<const float*>(tip));
        charrootdyn_getCollisionDB(reinterpret_cast<std::uint32_t*>(finder), tblEntry(), obj,
                                   &ccObj->collisionFinderPos[0], &ccObj->prevCollisionFinderPos[0],
                                   layout != 0 ? ps2ptr<const std::uint8_t>(layout) : nullptr, collRadius);
        const float k001 = __builtin_bit_cast(float, 0x3c23d70au);
        scale3(surfaceOffset, reinterpret_cast<const std::uint8_t*>(GetGeometryPointerSurfacePlane(parentGp)), k001);
        add3(clipStart, parentPos, surfaceOffset);
        if (ClipCollisionFinder(clipHit, clipStart, tip, reinterpret_cast<std::int32_t*>(finder)) != nullptr) {
            sub3(probeOffset, tip, clipStart);
            const float reach = length3(load(probeOffset));
            scale3(probeOffset, probeOffset, ::vu0::ps2_div(__builtin_bit_cast(float, 0x3e999999u), reach));
            add3(clipEnd, parentPos, probeOffset);
            const float* const hitPlane =
                GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(clipHit));
            GetPlaneFittingPoint(reinterpret_cast<vec4f*>(clipStart), *reinterpret_cast<const vec4f*>(hitPlane),
                                 *reinterpret_cast<const vec4f*>(clipEnd));
            scale3(surfaceOffset, reinterpret_cast<const std::uint8_t*>(hitPlane), k001);
            add3(clipStart, clipStart, surfaceOffset);
            if (ClipCollisionFinder(clipHit, clipStart, clipEnd, reinterpret_cast<std::int32_t*>(finder)) != nullptr) {
                sub3(probeOffset, clipHit + 0x40, parentPos);
                normalize3(probeOffset, probeOffset);
                scale3(probeOffset, probeOffset, reach);
                add3(hitTarget, parentPos, probeOffset);
                sub3(tipCorrection, hitTarget, tip);
                scale3(tipCorrection, tipCorrection, hang.blend(0.5f));
                add3(tip, tip, tipCorrection);
            }
        }
        {
            float clampLength = segLength;
            const float invSegLength = ::vu0::ps2_div(1.0f, segLength);
            float f2 = f32(param + 4);
            std::int32_t clamp = -1;
            sub4(toTip, tip, parentPos);
            const vec4f d = load(toTip);
            const float invDist = vrsqrt(VF00.w, d.x * d.x + d.y * d.y + d.z * d.z);
            if (invDist < invSegLength) {
                clamp = 1;
            } else {
                f2 = segLength * f2;
                if (::vu0::ps2_div(1.0f, f2) < invDist) {
                    clampLength = f2;
                    clamp = 1;
                }
            }
            if (clamp > 0)
                store(tip, vadd_xyz(load(parentPos), vmulbc_xyz_x(d, qmtc2(clampLength * invDist))));
        }

        float slideDepth = 0.0f;
        const float settle = f32(reinterpret_cast<std::uint8_t*>(&ccObj->pendulumSuspension));
        ccObj->pendulumWork.gpFollowRatio = slideDepth;
        float f20 = f32(swing);
        if (f20 < 0.0f)
            f20 = -f20;
        if (f20 <= settle)
            f20 = settle;

        rotate(tipSwing, quat, swing);
        add3(slideStart, base, tipSwing);
        add3(slideEnd, tip, tipSwing);
        bool keepFlag = false;
        if (((i32(pptr(static_cast<std::uint32_t>(i32(reinterpret_cast<std::uint8_t*>(&ccObj->classDef)))) + 0x9c) >>
              1) &
             1) != 0)
            keepFlag = ((i32(pptr(layout) + 0x68) >> 11) & 1) != 0;
        void* const judgeArg =
            charrootdyn_getSlideCollisionJudgeCBArg(judgeArgBuf, static_cast<std::int32_t>(layout), keepFlag);
        void* const judge = ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::charrootdyn_slideExceptionJudgeCB));
        // The 4DCB record is sp+432..sp+551: +0x10 the hit plane, +0x74 the max layout order.
        if (SlideCollisionFinder4DCB(slideResult, reinterpret_cast<const float*>(slideStart),
                                     reinterpret_cast<const float*>(slideEnd), finder, nullptr, judge,
                                     static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(judgeArg)), f20,
                                     k001) != 0) {
            sub3(slideResult, slideResult, tipSwing);
            if (!CheckLegalCollisionGP(parentGp)) {
                ccObj->lostParent = 1;
            } else {
                std::uint8_t* const db =
                    ps2ptr<std::uint8_t>(reinterpret_cast<std::uintptr_t>(GetGeometryPointerCollisionDB(parentGp)));
                ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(pptr(static_cast<std::uint32_t>(i32(db))));
                if (ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->collisionDepth <
                    slideRes->maxCollisionDepth)
                    ccObj->lostParent = 1;
            }
            const float planeDepth = -GetPointDistanceFromPlane(slideRes->plane, reinterpret_cast<const float*>(tip));
            const float probe = -(f32(reinterpret_cast<std::uint8_t*>(&ccObj->pendulumSuspension)) +
                                  __builtin_bit_cast(float, 0x3dccccccu));
            f20 = (planeDepth * f23) * f23;
            scale3(probeVec, reinterpret_cast<const std::uint8_t*>(slideRes->plane), probe);
            add3(probeEnd, tip, probeVec);
            bool landed = false;
            if (ClipCollisionFinder(hitRecord, tip, probeEnd, reinterpret_cast<std::int32_t*>(finder)) != nullptr) {
                CopyGeometryPointer(gp, reinterpret_cast<::manager::GeometryPointer*>(hitRecord));
                GetGeometryPointerQuatPos(reinterpret_cast<float*>(gpQuat), gp);
                rigidInverse(gpRows, gpInv, gpQuat, gpTrans);
                mulInv(gpPos, gpInv, tip);
                landed = true;
            }
            if (landed) {
                const float k147 = __builtin_bit_cast(float, 0x416b3332u);
                const float depthMax = f32(param + 0x24) * k147;
                const float depthMin = f32(param + 0x1c) * k147;
                const float ratioAtMax = f32(param + 0x28);
                const float ratioAtMin = f32(param + 0x20);
                float* const slope = &ccObj->pendulumWork.gpFollowRatio;
                if (depthMax <= f20)
                    *slope = ratioAtMax;
                else if (f20 <= depthMin)
                    *slope = ratioAtMin;
                else
                    *slope =
                        ::vu0::ps2_div((ratioAtMax - ratioAtMin) * (f20 - depthMin), depthMax - depthMin) + ratioAtMin;
            }
            std::memcpy(tip, slideResult, 16);
            if (ccObj->pendulumSlideHit == 0)
                slideDepth = planeDepth;
            ccObj->pendulumSlideHit = 1;
        } else {
            const float probe = -(f32(reinterpret_cast<std::uint8_t*>(&ccObj->pendulumSuspension)) +
                                  __builtin_bit_cast(float, 0x3dccccccu));
            scale3(probeVec, reinterpret_cast<const std::uint8_t*>(GetGeometryPointerSurfacePlane(parentGp)), probe);
            add3(probeEnd, tip, probeVec);
            bool landed = false;
            if (ClipCollisionFinder(hitRecord, tip, probeEnd, reinterpret_cast<std::int32_t*>(finder)) != nullptr) {
                CopyGeometryPointer(gp, reinterpret_cast<::manager::GeometryPointer*>(hitRecord));
                GetGeometryPointerQuatPos(reinterpret_cast<float*>(gpQuat), gp);
                rigidInverse(gpRows, gpInv, gpQuat, gpTrans);
                mulInv(gpPos, gpInv, tip);
                landed = true;
            }
            if (landed)
                ccObj->pendulumWork.gpFollowRatio = f32(param + 0xc);
            ccObj->pendulumSlideHit = 0;
        }

        if (hasWallPlane && 0.0f < GetPointDistanceFromPlane(reinterpret_cast<const float*>(edgePlane),
                                                             reinterpret_cast<const float*>(tip)))
            GetPlaneFittingPoint(reinterpret_cast<vec4f*>(tip), *reinterpret_cast<const vec4f*>(edgePlane),
                                 *reinterpret_cast<const vec4f*>(tip));
        sub4(tipDir, tip, parentPos);
        normalize3(tipDir, tipDir);

        std::memcpy(prevMid, mid, 16);
        scale3(midStep, midVel, f21);
        *reinterpret_cast<float*>(midStep + 0x4) +=
            (f21 * __builtin_bit_cast(float, 0xc16b3332u)) * f21 * hang.fallBefore(kDamp);
        if (underWater(midWaterPos, mid) != 0)
            scale3(midStep, midStep, hang.damp(f32(param + 0x18)));
        {
            alignas(16) std::uint8_t midWind[16];
            scale3(midWind, windStep, hang.pushBefore(kDamp));
            add3(midStep, midStep, midWind);
        }
        add3(mid, mid, midStep);
        sub3(midDir, mid, tip);
        normalize3(midDir, midDir);
        {
            const float bend = ((-(dot3(load(tipDir), load(midDir)) - 1.0f)) * 0.5f) * segLength * f32(param + 0x10);
            scale3(bendOfs, tipDir, bend);
            add3(mid, mid, bendOfs);
            sub4(tipToMid, mid, tip);
            const vec4f d = load(tipToMid);
            const float len = segLength * vrsqrt(VF00.w, d.x * d.x + d.y * d.y + d.z * d.z);
            store(mid, vadd_xyz(load(tip), vmulbc_xyz_x(d, qmtc2(len))));
        }
        f20 = hang.damp(kDamp);
        if (ClipCollisionFinderWithKeep(hitRecord, reinterpret_cast<const float*>(prevMid), mid,
                                        reinterpret_cast<const std::int32_t*>(finder),
                                        f32(reinterpret_cast<std::uint8_t*>(&ccObj->pendulumSuspension))) != 0) {
            f20 = hang.damp(__builtin_bit_cast(float, 0x3f666666u));
            GetPlaneFittingPoint(reinterpret_cast<vec4f*>(mid),
                                 *reinterpret_cast<const vec4f*>(
                                     reinterpret_cast<const ::manager::CollisionFinderHit*>(hitRecord)->plane),
                                 *reinterpret_cast<const vec4f*>(mid));
        }
        sub3(midVel, mid, prevMid);
        scale3(midVel, midVel, f20 * f23);
        scale3(midVelScaled, midVel, __builtin_bit_cast(float, 0x3cf5c28fu) * hang.pushAfter(kDamp));

        {
            const float margin = __builtin_bit_cast(float, 0x3dccccccu);
            const float springDamp = __builtin_bit_cast(float, 0x3f4ccccc);
            const float springGain = hang.pushBefore(springDamp);
            f20 = 0.0f;
            ccObj->pendulumSuspension = rootfit_siblings_detail::GetCharSuspension1D(
                restLength - slideDepth, f32(reinterpret_cast<std::uint8_t*>(&ccObj->pendulumSuspension)), restLength,
                restLength - margin, f20, 1.0f * springGain, margin * springGain, hang.damp(springDamp),
                &ccObj->pendulumSuspensionVelocity, f21, f23);
        }
        sub3(tipVel, tip, base);
        sub3(tipVel, tipVel, tipCorrection);
        scale3(tipVel, tipVel, f23);
        add3(tipVel, tipVel, midVelScaled);

        std::uint8_t* const root = mid + 16;
        std::uint8_t* const rootVel = midVel + 16;
        std::memcpy(prevRoot, root, 16);
        blend3(root, tip, parentPos, 0.5f);
        std::memcpy(prevRootVel, rootVel, 16);
        sub3(rootVel, root, prevRoot);
        scale3(rootVel, rootVel, f23);
        scale3(rootStep, prevRootVel, f21);
        if (underWater(rootWaterPos, root) != 0)
            scale3(rootStep, rootStep, f32(param + 0x18));
        add3(rootNext, root, rootStep);
        const std::uint32_t vplane = GetGeometryPointerVirtualSurfacePlane(surfacePlane, parentGp);
        scale3(negTipDir, tipDir, -1.0f);
        if (vplane != 0) {
            std::memcpy(surfacePlane, GetCollisionDBPlane(collDBData), 16);
            if (!(f20 <= f32(surfacePlane + 0x4)))
                ::kernel::iosGetStabXZVector(reinterpret_cast<float*>(surfacePlane),
                                             reinterpret_cast<const float*>(surfacePlane));
            charrootdyn_getGPPlaneInfoByCollisionDBData(ccObj, collDBData);
        } else {
            charrootdyn_getGPPlaneInfo(ccObj, parentGp);
            ccObj->pendulumPastEdge = 1;
        }
        std::uint8_t* const up = reinterpret_cast<std::uint8_t*>(&ccObj->pendulumWork.up[0]);
        blend3(up, surfacePlane, up, hang.blend(__builtin_bit_cast(float, 0x3e4ccccc)));
        normalize3(up, up);
        ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(rootQuat),
                                           reinterpret_cast<const float*>(negTipDir),
                                           reinterpret_cast<const float*>(up));
        std::memcpy(pos, tip, 16);
        store(rootQuat, quat_mul(load(segQuat), load(rootQuat)));
        rotate(rootSwing, rootQuat, swing);
        add3(pos, pos, rootSwing);
        SetLayoutClassRootQuaternion(cc, reinterpret_cast<const float*>(rootQuat));
        charrootdyn_getInterpVector(f27, reinterpret_cast<vec4f*>(&ccObj->motionInterpRootOfs[0]),
                                    *reinterpret_cast<const vec4f*>(rotatedSeg),
                                    *reinterpret_cast<const vec4f*>(&ccClass->motionInterpRootOfs));
        charrootdyn_getInterpVector(f27, reinterpret_cast<vec4f*>(&ccObj->rootGlobalXZOffset[0]),
                                    *reinterpret_cast<const vec4f*>(::ZeroVector),
                                    *reinterpret_cast<const vec4f*>(&ccClass->rootGlobalXZOffset));
        rigidInverse(parentInv, parentInv, quat, parentPos);
        mulInv(reinterpret_cast<std::uint8_t*>(&ccObj->parentLocalOffset[0]), parentInv, pos);
        charrootdyn_getParentedEdgeInfo(ccObj, nullptr);
        if (ccObj->lostParent != 0)
            ForceUnparentLayoutObj(obj);
    }

    if (charrootdyn_getLandingSurface(landingSurface, reinterpret_cast<std::int32_t*>(finder),
                                      reinterpret_cast<const float*>(prev), reinterpret_cast<const float*>(pos),
                                      -f32(reinterpret_cast<std::uint8_t*>(&ccObj->scaledRootOffset[1]))) != 0) {
        charrootdyn_setHColFindStatus(ccObj, reinterpret_cast<::manager::GeometryPointer*>(landingSurface), 0.0f);
        charrootdyn_getNipPlaneStatus(reinterpret_cast<float*>(&ccObj->nipPlaneFindFlag), ccObj,
                                      reinterpret_cast<::manager::GeometryPointer*>(landingSurface));
    }
    charrootdyn_getWaterStatus(ccObj, reinterpret_cast<float*>(waterPos),
                               -f32(reinterpret_cast<std::uint8_t*>(&ccObj->rootHeight)), tblEntry(),
                               reinterpret_cast<std::int32_t*>(finder), reinterpret_cast<const float*>(pos));
    charrootdyn_getvelocity(&ccObj->layout.velocity[0], reinterpret_cast<const float*>(pos),
                            reinterpret_cast<const float*>(prev), f23);
    ccObj->pendulumStepDone = 1;
}
