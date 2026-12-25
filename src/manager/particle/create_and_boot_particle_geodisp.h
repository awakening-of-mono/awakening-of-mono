#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../geometry/layout_class_struct.h"
#include "particle_effect_struct.h"
#include "../collision/collision_db_header_struct.h"
#include "../collision/collision_point_struct.h"

// ---------------------------------------------------------------------------
// In-TU callee decls — copied VERBATIM from the cited canonical sites.
// ---------------------------------------------------------------------------
namespace manager {
void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);
struct ObjectAnimationFrame;
struct AnimObjResource;
uint64_t GetObjectAnimationFloatFrame(float curFrame, float prevFrame, ::manager::ObjectAnimationFrame* frame,
                                      const ::manager::AnimObjResource* res, int nodeIdx);
void ExecChildGroupManagerObj(int32_t obj, void (*callback)(int32_t));
GeoDispClass* GetGeoDispClass(int objPtr);
void* CreateGeoDispObj(void* partition, int32_t extraDataSize, uint32_t* dispDef);
// CompletePlaneD (0x402AE130) — link/bridges/tail_closures.h decl (in TU).
void CompletePlaneD(float* plane, const float* point);
int rayPolygonIntersect(uint8_t* outHit, const float* point0, const float* point1, int objId);
void GetMotionMatrix(std::int32_t qdata, std::int32_t pdata, std::int32_t motion, std::int32_t param, std::uint8_t* pos,
                     std::uint8_t* rot);
int32_t GetOptionNodePhysicalNodeId(int32_t skelPtr, int32_t motionResPtr, int32_t nodeParam);
// GetMotionOptionNodeFloatFrame (0x402377A0)
void GetMotionOptionNodeFloatFrame(void* posOut, void* quatOut, void* parentOut, std::int32_t chain, std::int32_t pid,
                                   float frame);
// AddCharacterClassOptionNodeSubGeometry / ...SubGeometries (wired link_bridges.h).
void AddCharacterClassOptionNodeSubGeometry(void* outQuat, void* outDelta, ::manager::CharacterClass* cc, int a3,
                                            int t0);  // 0x40244318
void AddCharacterClassOptionNodeSubGeometries(void* outQuat, void* outDelta, std::uint8_t* cc,
                                              int nodeIdx);  // 0x40247428
void GetCharacterClassOptionNodeGeo(float* outQuat, float* outPos, float* outOptional, std::uint8_t* cc,
                                    std::int32_t nodeIdx, std::int32_t flag);
void regularizeMatAry(float* vecArray, std::int32_t count);
// GetMotionOptionNodeParentId (0x40237510)
std::uint32_t GetMotionOptionNodeParentId(std::int32_t motData, std::int32_t idx);
inline int32_t get_fast_get_malloc_partition();
inline void CopyCollisionFinder(uint8_t* dst, const uint8_t* src);
}  // namespace manager

namespace kernel {
int32_t isysGroupForFirst(int32_t groupId);
int32_t isysGroupForNext(int32_t prevObjPtr);
void isysGroupForExit(int32_t objPtr);
void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);
void* iosMallocAlign(std::int32_t partition, std::size_t size, std::size_t alignment);
inline void* iosMallocAlignNoCheck(std::int32_t partition, std::size_t size, std::size_t alignment);
}  // namespace kernel

namespace manager {
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);                // 0x402abc88
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);  // 0x402ac6b8
}

// ---------------------------------------------------------------------------
// File-local helpers (anonymous namespace; f10_ prefix unique to this lane).
// ---------------------------------------------------------------------------
namespace {

inline std::int32_t malloc_from_src_partition(std::int32_t part, std::int32_t size, std::uint32_t unusedTag,
                                              std::int32_t flag) {
    void* v = nullptr;
    if (part != 0) {
        v = ::kernel::iosMallocAlignNoCheck(part, static_cast<std::size_t>(static_cast<std::uint32_t>(size)), 16);
    }
    if (v == nullptr && flag == 1) {
        v = ::kernel::iosMallocAlign(::kernel::rootPtn,  // a0 = &rootPtn (0x40032D38)
                                     static_cast<std::size_t>(static_cast<std::uint32_t>(size)), 16);
    }
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(v)));
}

}  // anonymous namespace — CLOSED HERE ON PURPOSE (2026-08-28)

namespace manager {

inline int testTriangleCollisionWithCallback(float* outPoint, const float* p0, const float* p1,
                                             std::uintptr_t collisionObj, std::int32_t mode,
                                             std::uint32_t triCallbackWord, std::uint32_t hitCallbackWord,
                                             std::uintptr_t callbackArg);

// Exact port of GetWaterSurfacePositionYExtend (RETAIL MANAGER 0x402AE828) -- retail-only
// GetWaterSurfacePositionY with the triangle test's mode (a3) and, when it is 1, a minimum depth (f14).
inline std::int32_t GetWaterSurfacePositionYExtend(float* out, const std::uint8_t* posQuad, std::int32_t groupId,
                                                   std::int32_t mode, float rayStartY, float rayEndY, float minDepth) {
    // sp+0xC0, the hit callback's argument; `sw zero` when the mode is not 1.
    float depthArgCell = (mode == 1) ? minDepth : 0.0f;
    float* const depthArg = &depthArgCell;
    const std::uint32_t hitCallback = static_cast<std::uint32_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::isTriangleHitDeepEnough));
    std::int32_t curObj = 0;    // current object
    std::int32_t foundObj = 0;  // found object
    alignas(16)::manager::CollisionPoint sp0;
    float p1[4], p2[4];                                            // sp+0x50 / sp+0x60
    std::memcpy(p1, posQuad, 16);
    std::memcpy(p2, posQuad, 16);
    p2[1] = rayEndY;
    p1[1] = rayStartY;
    std::uint8_t hit[16];                                          // sp+0x70
    float localHit[4];                                             // sp+0x10 (record)
    float invM[16];                                                // sp+0x80
    std::int32_t groupObj = ::kernel::isysGroupForFirst(groupId);  // jal 0x19690
    while (groupObj != 0) {
        curObj = groupObj;  // lw s1,0(s0) — host identity
        ::manager::LayoutClass* lc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(curObj)))));  // jal 0x26f1a0
        bool triHit = false;
        // lb v1,440(v0): water-object flag byte.
        if (lc->collisionEnable != 0) {
            lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(curObj)))));  // second jal (faithful)
            ::manager::CollisionDbHeader* const tbl =
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.addr));
            // slti v0,*(tbl+0),2; bnel -> v1=0 (LIKELY)
            if (!(tbl->version < 2)) {
                if (tbl->polygonCount != 0) {
                    if (testTriangleCollisionWithCallback(
                            reinterpret_cast<float*>(hit), p1, p2,
                            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(curObj)), mode, 0, hitCallback,
                            reinterpret_cast<std::uintptr_t>(depthArg)) != 0) {
                        triHit = true;
                    }
                }
            }
        }
        if (triHit) {
            // HIT — record into the sp block (s4 = sp; the `beq s4,zero`
            // guard is statically dead: s4 = sp).  lq v0,112(sp) [delay].
            std::memcpy(sp0.hitPoint, hit, 16);  // sq v0,64(s4)
            lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(curObj)))));  // jal (3rd, faithful)
            std::memcpy(&sp0.geometryPointer00.object, &curObj, 4);                       // sw s1,0(s4)
            // *(lc+0x158) = object matrix; build the rigid inverse
            // (MMI-transpose idiom: rows' = R^T, row3' = -t*R^T, w=1).
            const float* m = reinterpret_cast<const float*>(
                ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(lc->nodeMatrices2.addr)));
            const float tx = m[12], ty = m[13], tz = m[14];
            invM[0] = m[0];
            invM[1] = m[4];
            invM[2] = m[8];
            invM[3] = 0.0f;
            invM[4] = m[1];
            invM[5] = m[5];
            invM[6] = m[9];
            invM[7] = 0.0f;
            invM[8] = m[2];
            invM[9] = m[6];
            invM[10] = m[10];
            invM[11] = 0.0f;
            invM[12] = invM[0] * -tx + invM[4] * -ty + invM[8] * -tz;
            invM[13] = invM[1] * -tx + invM[5] * -ty + invM[9] * -tz;
            invM[14] = invM[2] * -tx + invM[6] * -ty + invM[10] * -tz;
            invM[15] = 1.0f;
            // localHit = hit * invM (all four lanes) -> sp+0x10.
            const float* h = reinterpret_cast<const float*>(hit);
            localHit[0] = invM[0] * h[0] + invM[4] * h[1] + invM[8] * h[2] + invM[12] * h[3];
            localHit[1] = invM[1] * h[0] + invM[5] * h[1] + invM[9] * h[2] + invM[13] * h[3];
            localHit[2] = invM[2] * h[0] + invM[6] * h[1] + invM[10] * h[2] + invM[14] * h[3];
            localHit[3] = invM[3] * h[0] + invM[7] * h[1] + invM[11] * h[2] + invM[15] * h[3];
            std::memcpy(sp0.geometryPointer00.position, localHit, 16);  // sqc2 vf10,0(s5)
            const std::int32_t ten = 10;                                // s8
            std::memcpy(&sp0.geometryPointer00.state, &ten, 4);         // sw s8,48(s4)
            foundObj = curObj;                                          // delay: found = obj
            break;                                                      // b 0x400f2210
        }
        groupObj = ::kernel::isysGroupForNext(groupObj);  // jal 0x19c50
    }
    if (curObj != 0) {
        ::kernel::isysGroupForExit(curObj);  // jal 0x19d38 (a1=0)
    }
    if (foundObj == 0)
        return 0;
    // lwc1 f0,68(sp) = world-hit y (sp+0x40 quad, +4); swc1 f0,0(s7).
    float y;
    std::memcpy(&y, &sp0.hitPoint[1], 4);
    *out = y;
    return 1;
}

// Exact port of GetWaterSurfacePositionY (RETAIL MANAGER 0x402AE808)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A2050 -- a tail call to GetWaterSurfacePositionYExtend, mode 0
// UPGRADED: mods -- GetWaterSurfacePositionY is hookable
inline std::int32_t GetWaterSurfacePositionY(float* out, const std::uint8_t* posQuad, std::int32_t groupId,
                                             float rayStartY, float rayEndY) {
    AOM_MOD_HOOK(GetWaterSurfacePositionY, out, posQuad, groupId, rayStartY, rayEndY);
    return GetWaterSurfacePositionYExtend(out, posQuad, groupId, 0, rayStartY, rayEndY, 0.0f);
}

inline std::int32_t emitterQuatToAxis(std::int32_t emitter, std::int32_t lodTable, std::int32_t p2);

}  // namespace manager

namespace {  // resume the file-local (f10_) helper lane

// Name invented: not in the binary
inline std::int32_t probeEmitterWaterSurfaceY(float* out, std::uint32_t recBodyRaw, std::uint32_t peerRaw,
                                              std::uint32_t separRaw) {
    ::manager::ParticleEmitter* const recBody = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(recBodyRaw);
    ::manager::ParticleEffectLod* const separ = ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(separRaw);
    ::manager::ParticleEffect* const peer = ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(peerRaw);
    bool timerArm = false;
    if (peer->ceilingMode == ::manager::kParticleYBoundWaterRelative)
        timerArm = true;  // beq *(a2+0x15c),3
    else if (peer->floorMode == ::manager::kParticleYBoundWaterRelative)
        timerArm = true;  // beq *(a2+0x160),3
    else if (separ->heightSnapMode == ::manager::kParticleHeightSnapWater)
        timerArm = true;  // bnel *(a3+0xc8),1
    if (timerArm) {
        // jal 0x2a2050 GetWaterSurfacePositionY(a0=out, a1=recBody+0x10,
        //   a2=*(0x40310B50) water group, f12=100.0 (0x42c80000),
        //   f13=-500.0 (0xc3fa0000)).
        const std::int32_t r = ::manager::GetWaterSurfacePositionY(
            out, reinterpret_cast<std::uint8_t*>(&recBody->position[0]), particleWaterGroup(), 100.0f, -500.0f);
        if (r == 1)
            return r;  // beql v0,1 -> return
    }
    *out = recBody->position[1];  // lwc1/swc1 fallback
    return 0;
}

// Exact port of setEmitterYRangeBounds (PREVIEW MANAGER 0x402BA8D8), unnamed FUN_402ba8d8: range-window writer.
// Name invented: not in the binary
inline std::int32_t setEmitterYRangeBounds(std::uint32_t rec, std::uint32_t blkRaw) {
    ::manager::ParticleEmitter* const recObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(rec);
    ::manager::ParticleEffect* const blk = ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(blkRaw);
    ::manager::ParticleEmitter* r =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(rec));
    float boundY;
    const std::int32_t m1 = blk->ceilingMode;
    if (m1 == ::manager::kParticleYBoundAbsolute) {
        boundY = blk->ceilingHeight;
    } else if (m1 == ::manager::kParticleYBoundNone) {
        const std::uint32_t kPos = 0x4b189680u;  // 10000000.0f
        std::memcpy(&boundY, &kPos, 4);
    } else if (m1 == ::manager::kParticleYBoundEmitterRelative) {
        boundY = blk->ceilingHeight + recObj->position[1];
    } else {
        boundY = blk->ceilingHeight + recObj->waterSurfaceY;
    }
    std::memcpy(&r->ceilingY, &boundY, 4);  // swc1 f0,336(a0)
    const std::int32_t m2 = blk->floorMode;
    if (m2 == ::manager::kParticleYBoundAbsolute) {
        boundY = blk->floorHeight;
    } else if (m2 == ::manager::kParticleYBoundNone) {
        const std::uint32_t kNeg = 0xcb189680u;  // -10000000.0f
        std::memcpy(&boundY, &kNeg, 4);
    } else if (m2 == ::manager::kParticleYBoundEmitterRelative) {
        boundY = blk->floorHeight + recObj->position[1];
    } else {
        boundY = blk->floorHeight + recObj->waterSurfaceY;
    }
    std::memcpy(&r->floorY, &boundY, 4);  // swc1 f0,340(a0)
    return 1;
}

// Exact port of initParticleEmitterRecordBody (RETAIL MANAGER 0x402C7E90), unnamed FUN_402ba5e0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402BA5E0 -- passes the LOD table to emitterQuatToAxis; emitter offsets moved
inline void initParticleEmitterRecordBody(std::uint32_t body, ::manager::GeometryPointer* geoPtr,
                                          std::int32_t deleteFunc, std::int32_t subLink, std::int32_t axisMode,
                                          std::uint32_t node48) {
    ::manager::ParticleEffectLod* const node48Obj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(node48);
    ::manager::ParticleEmitter* b =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(body));
    const std::uint32_t effectBlk = node48Obj->effects.addr;  // lw s0,212(s2)
    std::memcpy(&b->axisMode, &axisMode, 4);                  // sw t0,192(s1)
    const std::int32_t one = 1;                               // s5
    std::memcpy(&b->geometryPointerReference, &one, 4);       // sw s5,196(s1)
    ::manager::CopyGeometryPointer(&b->geometryPointer,
                                   geoPtr);      // jal 0x2ac6b8
    std::memcpy(b->velocity, ::ZeroVector, 16);  // ZeroVector [delay]
    ::manager::emitterQuatToAxis(static_cast<std::int32_t>(body), static_cast<std::int32_t>(node48), 1);
    const std::int32_t zero = 0;
    std::memcpy(&b->dispPosDone, &zero, 4);        // sw zero,272(s1)
    std::memcpy(b->color, ::All1Vector, 16);       // All1Vector
    std::memcpy(b->dispPos, ::All1Vector, 16);     // All1Vector
    std::memcpy(b->facingDir, ::ZUnitVector, 16);  // ZUnitVector
    std::memcpy(&b->spawnFinished, &zero, 4);
    std::memcpy(&b->effectIndex, &zero, 4);
    std::memcpy(&b->spawnCarry, &zero, 4);
    std::memcpy(&b->spawnedCount, &zero, 4);
    std::memcpy(&b->particles.tail, &zero, 4);   // sw zero,8(t1)
    std::memcpy(&b->particles.count, &zero, 4);  // sw zero,0(t1)
    std::memcpy(&b->particles.head, &zero, 4);   // sw zero,4(t1)
    const float fOne = 1.0f;
    std::memcpy(&b->sizeScale, &fOne, 4);  // swc1 f0,324(s1)
    std::memcpy(&b->cameraDistance, &zero, 4);
    std::memcpy(&b->cameraDepth, &zero, 4);
    std::memcpy(&b->alphaBase, &fOne, 4);
    std::memcpy(&b->distanceFade, &fOne, 4);
    std::memcpy(&b->alphaScale, &fOne, 4);  // [jal delay]
    // jal 0x2ba850 (a0=body+0x14c, a1=body, a2=s0, a3=node48)
    const std::int32_t probe = probeEmitterWaterSurfaceY(&b->waterSurfaceY, body, effectBlk, node48);
    std::memcpy(&b->waterSurfaceFound, &probe, 4);  // sw v0,328(s1)
    std::int32_t spawnFlag;
    if (node48Obj->yBoundsOn != 0) {  // bne *(s2+0xcc)
        spawnFlag = 1;                // 0x4010a6f0
    } else {
        const std::int32_t r = setEmitterYRangeBounds(body, effectBlk);  // jal 0x2ba8d8
        spawnFlag = 1;                                                   // delay: s0 = 1
        if (r == 0) {
            // statically dead (the callee returns 1 unconditionally) — kept
            // under its real gate per Rule 1.
            std::memcpy(&b->spawnFinished, &one, 4);              // sw s5,276(s1)
            std::memcpy(&b->geometryPointerReference, &zero, 4);  // sw zero,196(s1)
        }
    }
    std::memcpy(&b->deleteFunc, &deleteFunc, 4);
    std::memcpy(&b->subLink, &subLink, 4);
    std::memcpy(&b->deleteFuncEnable, &spawnFlag, 4);
    std::memcpy(&b->generateFlag, &spawnFlag, 4);
    std::memcpy(&b->needDisp, &zero, 4);
    std::memcpy(&b->npeBlendRatio, &zero, 4);
    ::manager::CopyCollisionFinder(
        b->collisionFinder,
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::manager::InitialCollisionFinder)));
    std::memcpy(&b->surfaceRayTimer, &zero, 4);
    std::memcpy(&b->surfaceHit, &zero, 4);
    const std::uint32_t hitEffectSheet = node48Obj->sheet.addr;  // lw v0,216(s2)
    std::memcpy(&b->forceSpawn, &spawnFlag, 4);
    std::memcpy(&b->hitEffect, &hitEffectSheet, 4);
    std::memcpy(&b->dispEnabled, &zero, 4);
    std::memcpy(&b->cameraAngle, &zero, 4);
}

// Record alloc+init
// from an explicit partition.  ABI: a0=partition, a1=node, a2, a3, t0, t1.
// Name invented: not in the binary
inline std::int32_t allocParticleEmitterRecord(std::int32_t partition, std::uint32_t node, std::int32_t geoPtr,
                                               std::int32_t deleteFunc, std::int32_t t0v, std::int32_t t1v) {
    const std::int32_t rec = malloc_from_src_partition(partition, 448, cell::manager::tagParticleEmitterList, 1);
    if (rec == 0)
        return 0;  // beq s4,zero
    ::manager::ParticleEmitterList* r = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(
        static_cast<std::uint32_t>(static_cast<std::uint32_t>(rec)));
    std::memcpy(&r->effectSheet, &node, 4);  // sw s5,0(s4)
    // jal 0x2ba5e0 (a0=rec+0x10, a1=s3, a2=s2, a3=s0, t0=s1, t1=*(node+0x48))
    initParticleEmitterRecordBody(static_cast<std::uint32_t>(rec) + 0x10u,
                                  ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                      static_cast<std::uint32_t>(static_cast<std::uint32_t>(geoPtr))),
                                  deleteFunc, t0v, t1v,
                                  ::kernel::ps2mem::ps2ptr<::manager::SParticleSheetData>(node)->mainLod.addr);
    std::memset(&r->next, 0, 4);  // sw zero,432(s4)
    return rec;                   // v0 = s4
}

inline void (*f10ReparentChildObjectsConst())(std::int32_t) {
    return reinterpret_cast<void (*)(std::int32_t)>(static_cast<std::uintptr_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::ReparentChildObjects)));
}

}  // anonymous namespace

namespace manager {
inline void ExecObjectAnimationApplyEntry(void* workPtr, int32_t activeEntry, void* obj_a2, void* obj_a3,
                                          int32_t nodeSel, void* keyframeBuf, int32_t param2, void* entryPtr,
                                          float arg_f12, float arg_f13, int32_t envelope);
}  // namespace manager
// Name invented: not in the binary
extern "C" void finalDyncloseHandler(std::int32_t lwsObj, std::int32_t target, std::int32_t nodeSlot, float f12,
                                     float f13) {
    const std::uint32_t blk = static_cast<std::uint32_t>(nodeSlot);  // s4
    const ::manager::ScriptAnimationClass* const sac = ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationClass>(blk);
    const std::uint32_t tbl = static_cast<std::uint32_t>(sac->animDefClass);  // lw v0,808(s4)
    const float pastFrame = sac->animation2E0.pastAnimationFrame;             // lwc1 f21,12(v1)
    const ::manager::AnimationDefClass* const defCls = ::kernel::ps2mem::ps2ptr<::manager::AnimationDefClass>(tbl);
    const std::int32_t entryCount = static_cast<std::int32_t>(defCls->elementCount);
    std::uint32_t elementRow = defCls->elements;
    const float curFrame = sac->animation2E0.animationFrame;
    const std::uint32_t animRes = static_cast<std::uint32_t>(sac->resource);
    std::uint32_t entrySlot = static_cast<std::uint32_t>(sac->entryObjs);
    for (std::int32_t entryIdx = 0; entryIdx < entryCount; ++entryIdx, entrySlot += 8u, elementRow += 12u) {
        const std::int32_t slotObj =
            ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationChildEntry>(entrySlot)->childObj;  // lw s2,0(s0)
        bool callArm = (slotObj != 0);                                                            // bne s2,zero
        if (!callArm) {
            const std::int32_t kind =
                ::kernel::ps2mem::ps2ptr<::manager::AnimationDefElement>(elementRow)->trackType;  // lw v1,0(s1)
            // slti ladder 0x400d9740..0x400d9778:
            callArm = (kind >= 15 && kind < 29) || (kind >= 32 && kind < 36);
        }
        if (!callArm)
            continue;  // beq v0,zero
        // sp+16 scratch, 0x4C written. PS2-addressable: the apply entry hands frameOut+0x10 to
        // updateParticleGeo as a 4-byte word (same as ExecObjectAnimation's buffer).
        static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(96, 0x10);
        std::uint32_t* const frameOut = reinterpret_cast<std::uint32_t*>(s_frame);
        std::memset(frameOut, 0, 80);
        (void)::manager::GetObjectAnimationFloatFrame(
            curFrame, pastFrame, reinterpret_cast<::manager::ObjectAnimationFrame*>(frameOut),
            reinterpret_cast<const ::manager::AnimObjResource*>(
                ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(animRes))),
            entryIdx);

        ::manager::ExecObjectAnimationApplyEntry(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(blk)),  // a0 = s4 work block
            slotObj,                                                                  // a1 = slot obj
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(
                static_cast<std::uint32_t>(static_cast<std::uint32_t>(lwsObj))),  // a2 = s5
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(
                static_cast<std::uint32_t>(static_cast<std::uint32_t>(lwsObj))),             // a3 = s5
            0,                                                                               // t0 = 0
            frameOut,                                                                        // t1 = sp+16
            target,                                                                          // t2 = s8
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(elementRow)),  // t3 = kind row
            f12, f13,                                                                        // f23 / f22
            static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationChildEntry>(entrySlot)
                                          ->partObj));  // sp[0] = *(slot+4)
    }
    ::manager::ExecChildGroupManagerObj(lwsObj, f10ReparentChildObjectsConst());
}

// ===========================================================================
// Exact port of create_and_boot_particle_geodisp (PREVIEW MANAGER 0x402B8CA8)
// ===========================================================================
// UPGRADED: mods -- create_and_boot_particle_geodisp is hookable
extern "C" std::int32_t create_and_boot_particle_geodisp(std::int32_t node, std::int32_t geoPtr,
                                                         std::int32_t deleteFunc, std::int32_t subLink,
                                                         std::int32_t axisMode) {
    AOM_MOD_HOOK(create_and_boot_particle_geodisp, node, geoPtr, deleteFunc, subLink, axisMode);
    // jal 0x207a48; jal 0x27ed70 initParticleObject(part, 499)
    const std::int32_t part = ::manager::get_fast_get_malloc_partition();
    const std::int32_t particleObj = ::manager::initParticleObject(part, 499);
    if (particleObj == 0)
        return particleObj;  // beq s1,zero
    // jal 0x26b780 GetGeoDispClass(s1) — captured in the 0x2ba470 jal's
    // delay slot (daddu s0,v0) BEFORE the call.
    ::manager::GeoDispClass* const gd = ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetGeoDispClass(particleObj))));
    // jal 0x2ba470 (a0=*(s1+0), a1=node, a2=a1in, a3=a2in, t0=a3in, t1=t0in)
    const std::int32_t r = allocParticleEmitterRecord(
        static_cast<std::int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(particleObj))->partition),
        static_cast<std::uint32_t>(node), geoPtr, deleteFunc, subLink, axisMode);
    gd->emitterList = r;  // sw v0,232(s0)
    return particleObj;   // v0 = s1
}

// Name invented: not in the binary
extern "C" std::int32_t tryJoinNearbyParticleGeodisp(std::int32_t listSlot, std::uint8_t* pos, std::int32_t node,
                                                     std::int32_t geoPtr, std::int32_t delFn, std::int32_t subLink,
                                                     std::int32_t axisMode) {
    const std::uint32_t slot = static_cast<std::uint32_t>(listSlot);  // s7
    const std::uint32_t nodeU = static_cast<std::uint32_t>(node);     // s2
    const ::manager::SParticleSheetData* const nodeSheet =
        ::kernel::ps2mem::ps2ptr<const ::manager::SParticleSheetData>(nodeU);
    const std::uint32_t head =
        *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(slot));  // lw t3,0(s7)
    if (head == 0)
        return 0;                                      // beq t3,zero
    const std::uint32_t group = nodeSheet->joinGroup;  // lw v1,44(s2)
    if (group == 0)
        return 0;  // beq v1,zero
    if (group != ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(head)->effectSheet->joinGroup)
        return 0;  // bne v1,v0
    // distSq(pos, head+0x20) <= (*(f32)(node+0x30))^2  [vsub/vmul/vaddbc]
    const float* p = reinterpret_cast<const float*>(pos);  // lqc2 vf5,0(a1)
    const float* h = reinterpret_cast<const float*>(
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(head)->emitter.position);
    const float dx = p[0] - h[0], dy = p[1] - h[1], dz = p[2] - h[2];
    const float distSq = dx * dx + dy * dy + dz * dz;  // qmfc2 -> f1
    const float rad = nodeSheet->joinRadius;           // lwc1 f0,48(s2)
    if (!(distSq <= rad * rad))
        return 0;  // c.ole.s; bc1f
    // sorted walk: insert before the first record with *(rec->node+0x34) > key.
    std::uint32_t cur = head;  // daddu s0,t3
    std::uint32_t prev = 0;    // prev
    ::manager::ParticleEmitterList* prevRec = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(prev);
    const std::int32_t key = nodeSheet->sortKey;  // lw a0,52(s2) [delay]
    for (;;) {
        const std::int32_t rkey =
            ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(static_cast<std::uint32_t>(cur))
                ->effectSheet->sortKey;  // lw v0,52(v1)
        if (key < rkey) {
            // insertion point found (slt; beql not taken) — mid/head insert.
            const std::int32_t rec =
                malloc_from_src_partition(::manager::get_fast_get_malloc_partition(),      // jal 0x207a48
                                          448, cell::manager::tagParticleEmitterList, 1);  // jal 0x207a58
            // name: reloc @0x402BA3E4 = sect10 0x40314740 + 0x4E68 (NOT 0x403095A8)
            if (rec == 0)
                return 0;  // beq s1,zero -> 0
            ::manager::ParticleEmitterList* r = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(
                static_cast<std::uint32_t>(static_cast<std::uint32_t>(rec)));
            std::memcpy(&r->effectSheet, &nodeU, 4);  // sw s2,0(s1)
            initParticleEmitterRecordBody(static_cast<std::uint32_t>(rec) + 0x10u,
                                          ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                              static_cast<std::uint32_t>(static_cast<std::uint32_t>(geoPtr))),
                                          delFn, subLink, axisMode, nodeSheet->mainLod.addr);
            std::memset(&r->next, 0, 4);          // sw zero,432(s1)
            const std::int32_t newRecWord = rec;  // daddu a0,s1
            if (prev == 0) {
                std::memcpy(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(slot)), &newRecWord,
                            4);  // beql: *(s7) = new
            } else {
                std::memcpy(&prevRec->next, &newRecWord,
                            4);  // *(prev+0x1b0) = new
            }
            std::memcpy(&r->next, &cur, 4);  // *(new+0x1b0) = cur
            return newRecWord;
        }
        prev = cur;
        prevRec = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(prev);  // beql delay: prev = cur
        cur = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(static_cast<std::uint32_t>(cur))
                  ->next.addr;  // lw s0,432(s0)
        if (cur == 0) {
            // end of list — append at tail (0x4010a364..0x4010a3b8).
            // name: reloc @0x402BA374 = sect10 0x40314740 + 0x4E68 (NOT 0x403095A8)
            const std::int32_t rec = malloc_from_src_partition(::manager::get_fast_get_malloc_partition(), 448,
                                                               cell::manager::tagParticleEmitterList, 1);
            std::int32_t newRecWord = rec;  // daddu a0,s0
            if (rec != 0) {
                ::manager::ParticleEmitterList* r = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(
                    static_cast<std::uint32_t>(static_cast<std::uint32_t>(rec)));
                std::memcpy(&r->effectSheet, &nodeU, 4);  // sw s2,0(s0)
                initParticleEmitterRecordBody(static_cast<std::uint32_t>(rec) + 0x10u,
                                              ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                                  static_cast<std::uint32_t>(static_cast<std::uint32_t>(geoPtr))),
                                              delFn, subLink, axisMode, nodeSheet->mainLod.addr);
                std::memset(&r->next, 0, 4);  // sw zero,432(s0)
            }
            std::memcpy(&prevRec->next, &newRecWord,
                        4);     // *(prev+0x1b0) = new [delay]
            return newRecWord;  // (0 on alloc fail)
        }
    }
}

#include "../character/get_character_class_option_node_geo.h"
#include "../save/get_game_clear_cnt.h"
#include "../collision/get_collision_db_plane_alias.h"
#include "../geometry/geometry_pointer/get_geometry_pointer_virtual_surface_plane.h"
#include "../root_dynamics/calc_root_fitting.h"
#include "../collision/ray_polygon_intersect.h"
