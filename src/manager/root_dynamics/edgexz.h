#pragma once

#include <cstdint>
#include "../collision/collision_finder_hit_struct.h"
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"

namespace manager {

// ---- forward-declare EVERY callee by its EXACT in-TU signature ----
// (real bodies live elsewhere; do NOT #include the toxic collision/root_dynamics
//  headers.  Each decl matches the shape the edgexz body type-checks against.)

// External character/layout accessors — reconciled to the canonical in-TU C++
// (manager::) signatures (NOT extern "C"; the real ports are C++).
// GetCharacterClass takes a handle arg.
void ForceUnparentLayoutObj(int32_t obj);
uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);  // 0x402acbd0

void charrootdyn_getInterpVector(float t, vu0::vec4f* out, const vu0::vec4f& a, const vu0::vec4f& b);
int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass* charClass, const float* posOffset,
                                                       const float* localOffset);
void charrootdyn_getRegularColFinderPosition(float* output, uint8_t* obj, const float* quat, const float* pos);
inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius);
int32_t charrootdyn_slidecollision(uint8_t* outBuf, const uint8_t* startPos, const uint8_t* endPos, const float* offset,
                                   uint8_t* collParams, uint8_t* collFinder, int32_t callback, int32_t callbackParam,
                                   float radius, float slideThreshold);
inline void charrootdyn_setkeepcolhitstatus(uint8_t* charClass, const int32_t* parentObjPtr, const float* basePos,
                                            const float* hitVec, const uint8_t* keepRec, float scale);
inline void charrootdyn_getLocalOffsetFromParentGP(float* outputVec, const float* quatPtr, const float* inputVec,
                                                   const float* helperParam);
// 0x4025d078 — the first "setHColFindStatus" call site (0x400b3bd8) was a
// MISLABEL: the jal target is checkIYplane4D (wired adapter,
// charrootdyn_check_iy_plane_4d.h; site regs a0=s4, a1=s1, f12=f13=0.0f).
int32_t charrootdyn_checkIYplane4D(uint8_t* outHit, ::manager::CharacterClass* charClass, float offsetZ, float offsetX);
void charrootdyn_setHColFindStatus(::manager::CharacterClass* charClass, ::manager::GeometryPointer* sp0, float zero);
int32_t charrootdyn_getWaterStatus(::manager::CharacterClass* charClass, float* outPos, float hOff, int32_t waterEntry,
                                   int32_t* collDB, const float* pos);
void charrootdyn_getvelocity(float* out, const float* cur, const float* prev, float scale);

inline int32_t edgexz_inner_handler(int32_t obj, const uint8_t* localOffset);

// Exact port of edgexz (RETAIL MANAGER 0x40269008)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40263880 -- the wall pass runs before the 0x88-byte slide record;
// the interpolated offset goes to a frame vector the wall pass copies to +0x6D0, and a non-unparenting frame
// recomputes the local offset
// UPGRADED: mods -- edgexz is hookable
inline void edgexz(uint8_t* obj,         // a0: the object
                   uint8_t* rootOffset,  // a1: 16-byte vector
                   float interpRatio, float deltaTime, float invDeltaTime,
                   float* rootDynMove)  // a2: the X offset
{
    AOM_MOD_HOOK(edgexz, obj, rootOffset, interpRatio, deltaTime, invDeltaTime, rootDynMove);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    // One frame: the 0x88-byte slide record at sp+0x40 ends below the offset at sp+0xD0.
    alignas(16) float localOffset[4] = {};
    alignas(16) float offsetGoal[4] = {};
    alignas(16) float moveStep[4] = {};
    alignas(16) float slideStart[4] = {};
    alignas(16) float localMove[4] = {};
    alignas(16) float slideEnd[4] = {};
    alignas(16) std::uint8_t sp40[0x88] = {};
    alignas(16) float sphereOfs[4] = {};

    const std::int32_t objAddr =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj)));
    const float f20 = deltaTime;

    ::manager::CharacterClass* const ccObj =
        ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(objAddr)));
    std::uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    ::manager::CharacterClass* const ccClass = reinterpret_cast<::manager::CharacterClass*>(cc);
    const std::uint32_t layout = ccObj->animation.curAnimation.addr;
    std::uint8_t* const rootOfs = reinterpret_cast<std::uint8_t*>(&ccObj->motionInterpRootOfs[0]);
    std::uint8_t* const collFinder = ccObj->collisionFinder;
    std::uint8_t* const pos = ps2ptr<std::uint8_t>(ccObj->layout.posPtr.addr);
    std::uint8_t* const finderPos = reinterpret_cast<std::uint8_t*>(&ccObj->collisionFinderPos[0]);
    std::uint8_t* const quat = ps2ptr<std::uint8_t>(ccObj->layout.quatPtr.addr);
    const float collRadius = ccObj->collisionRadius;
    std::uint8_t* const prev = ps2ptr<std::uint8_t>(ccObj->layout.prevPosPtr.addr);
    std::uint8_t* const rec = sp40;
    const ::manager::HslideCollisionResult* const recRes =
        reinterpret_cast<const ::manager::HslideCollisionResult*>(rec);

    bool unparented = true;
    if (ccObj->layout.hasGeometryPointer != 0) {
        (void)charrootdyn_updateCharacterClassParentGeometry(ccObj, ::ZeroPoint,
                                                             reinterpret_cast<const float*>(rootOfs));
        std::memcpy(offsetGoal, rootOffset, 16);
        *reinterpret_cast<std::int32_t*>(&offsetGoal[0]) = 0;
        charrootdyn_getInterpVector(interpRatio, reinterpret_cast<vec4f*>(localOffset),
                                    *reinterpret_cast<const vec4f*>(offsetGoal),
                                    *reinterpret_cast<const vec4f*>(rootOfs));
        charrootdyn_getRegularColFinderPosition(reinterpret_cast<float*>(finderPos), cc,
                                                reinterpret_cast<const float*>(quat),
                                                reinterpret_cast<const float*>(pos));
        const std::uint32_t entry = static_cast<const std::uint32_t>(ccObj->characterTypeGroups) +
                                    static_cast<std::uint32_t>(static_cast<std::int32_t>(ccObj->characterType) * 4);
        charrootdyn_getCollisionDB(reinterpret_cast<std::uint32_t*>(collFinder), static_cast<int32_t>(entry), objAddr,
                                   reinterpret_cast<const float*>(finderPos), &ccObj->prevCollisionFinderPos[0],
                                   layout != 0 ? ps2ptr<const std::uint8_t>(layout) : nullptr, collRadius);

        std::memcpy(localMove, ::ZeroVector, 16);
        std::memcpy(localMove, rootDynMove, 4);
        std::memcpy(ccObj->rootDynLocalMove, localMove, 16);
        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quat), r0, r1, r2);
            store(moveStep, mat4_mul_vec4(r0, r1, r2, VF00, load(ccObj->rootDynLocalMove)));
        }
        store(moveStep, vmulbc_x(load(moveStep), qmtc2(f20)));
        store(pos, vadd_xyz(load(pos), load(moveStep)));

        if (edgexz_inner_handler(objAddr, reinterpret_cast<const uint8_t*>(localOffset)) == 0)
            ccClass->edgeLost = 1;

        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quat), r0, r1, r2);
            store(sphereOfs, mat4_mul_vec4(r0, r1, r2, VF00, load(ccObj->collisionSphere)));
        }
        store(slideStart, vadd_xyz(load(prev), load(sphereOfs)));
        store(slideEnd, vadd_xyz(load(pos), load(sphereOfs)));

        const std::int32_t hit = charrootdyn_slidecollision(
            rec, reinterpret_cast<const std::uint8_t*>(slideStart), reinterpret_cast<const std::uint8_t*>(slideEnd),
            ::ZeroVector, collFinder, nullptr, static_cast<int32_t>(layout), 0, ccObj->collisionSphere[3],
            0.00999999977648258209228515625f);
        unparented = false;
        if (hit != 0) {
            charrootdyn_setkeepcolhitstatus(cc, recRes->collResult, reinterpret_cast<const float*>(rec), recRes->plane,
                                            reinterpret_cast<const std::uint8_t*>(&recRes->bossInfo),
                                            ccObj->collisionSphereRadius);
            store(prev, vmove_xyz(load(recRes->prevPos), vsub(load(recRes->prevPos), load(sphereOfs))));
            store(pos, vmove_xyz(load(rec), vsub(load(rec), load(sphereOfs))));
            const std::uint8_t* const db = GetGeometryPointerCollisionDB(&ccObj->layout.geometryPointer);
            ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(
                ps2ptr<uint8_t>(static_cast<uint32_t>(*reinterpret_cast<const std::int32_t*>(db))));
            const std::int32_t limit = static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->collisionDepth);
            if (limit < recRes->maxCollisionDepth) {
                ForceUnparentLayoutObj(objAddr);
                unparented = true;
            }
        }
        if (!unparented)
            charrootdyn_getLocalOffsetFromParentGP(&ccObj->motionInterpRootOfs[0],
                                                   ps2ptr<const float>(ccObj->layout.quatPtr.addr),
                                                   ps2ptr<const float>(ccObj->layout.posPtr.addr),
                                                   reinterpret_cast<const float*>(&ccObj->layout.geometryPointer));
    }
    if (unparented) {
        ccClass->lostParent = 1;
        ccClass->edgeLost = 1;
    }

    if (charrootdyn_checkIYplane4D(rec, ccObj, 0.0f, 0.0f) != 0)
        charrootdyn_setHColFindStatus(ccObj, reinterpret_cast<::manager::GeometryPointer*>(rec), 0.0f);
    if (((ccObj->animation.curAnimation->motionFlags >> 24) & 1u) !=
        0) {  // 0x402693b0 lbu v0,107(v1): a narrowed bit test
        const std::uint32_t entry2 = static_cast<const std::uint32_t>(ccObj->characterTypeGroups) +
                                     static_cast<std::uint32_t>(static_cast<std::int32_t>(ccObj->characterType) * 4);
        charrootdyn_getWaterStatus(ccObj, reinterpret_cast<float*>(rec), -ccObj->rootHeight,
                                   static_cast<int32_t>(entry2), reinterpret_cast<std::int32_t*>(collFinder),
                                   reinterpret_cast<const float*>(pos));
    }
    charrootdyn_getvelocity(&ccObj->layout.velocity[0], reinterpret_cast<const float*>(pos),
                            reinterpret_cast<const float*>(prev), invDeltaTime);
}

}  // namespace manager
