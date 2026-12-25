#pragma once
#include "../collision/collision_finder_hit_struct.h"
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools, so the
//   int/float interleaving of (a0, a1, f12, f13, f14) is a CHOICE, not a derived fact.  Chosen
//   register order (a0, a1, f12, f13, f14) to match the sibling type-9 handlers edgepoint /
//   swim / xz; GetCharaRootDynamics is the only caller.
//
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"

namespace manager {

// -----------------------------------------------------------------------------
// Forward declarations — all ported bodies exist in other headers.
// -----------------------------------------------------------------------------
std::int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass* charClass,
                                                            const float* posOffset, const float* localOffset);
void charrootdyn_getRegularColFinderPosition(float* output, std::uint8_t* obj, const float* quat, const float* pos);
inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius);
void charrootdyn_getInterpVector(float t, vu0::vec4f* out, const vu0::vec4f& a, const vu0::vec4f& b);
void charrootdyn_getInterpPoint(float* output, const float* a, const float* b, float t);
void charrootdyn_restoreposition(std::uint8_t* out, std::uint8_t* obj, std::uint8_t* quat, std::uint8_t* pos,
                                 std::uint8_t* vec, int flag);  // 0x4025DD08
// charrootdyn_parentpointxzfitstab — disasm-true 3-arg ABI (a0=charClass,
//   a1=*(s1+0x1c0) geomPtrSrc, a2=a pointer quad-loaded at 400b3efc); body in
//   charrootdyn_parentpointxzfitstab.h, whose `inline` this must match.
inline void charrootdyn_parentpointxzfitstab(std::uint8_t* charClass, std::uint8_t* geomPtrSrc, std::uint8_t* a2Ptr);
inline void charrootdyn_setkeepcolhitstatus(uint8_t* charClass, const int32_t* parentObjPtr, const float* basePos,
                                            const float* hitVec, const uint8_t* keepRec, float scale);
inline void charrootdyn_updateParentPointGPInfo(::manager::CharacterClass* charClass);
std::uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);
void ForceUnparentLayoutObj(std::int32_t obj);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
void charrootdyn_setHColFindStatus(::manager::CharacterClass* a0_charClass, ::manager::GeometryPointer* a1_sp96,
                                   float f12_zero);
std::int32_t* charrootdyn_checkZplane(std::uint8_t* arg0, ::manager::CharacterClass* charClass, float liftHeight);
int charrootdyn_getLandingSurface(std::uint8_t* result, std::int32_t* collDB, const float* rayStart, const float* pos,
                                  float negInput);
std::int32_t charrootdyn_getWaterStatus(::manager::CharacterClass* a0_charClass, float* a1_outPos, float f12_negValue,
                                        std::int32_t a2_waterEntry, std::int32_t* a3_collDB, const float* t0_pos);
void charrootdyn_getvelocity(float* out, const float* cur, const float* prev, float scale);

// Exact port of parentpointxzfit (RETAIL MANAGER 0x40269D98)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402645A0 -- 0x88 slide record at sp+0 (its +0x80 order word is read);
// a kept parent runs charrootdyn_updateParentPointGPInfo instead of the inline plane/wall pass
// UPGRADED: mods -- parentpointxzfit is hookable
inline void parentpointxzfit(std::uint8_t* charObj, std::int32_t rootOffset, float interpRatio, float deltaTime,
                             float invDeltaTime) {
    AOM_MOD_HOOK(parentpointxzfit, charObj, rootOffset, interpRatio, deltaTime, invDeltaTime);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    // One frame: the slide record covers [sp, sp+0x88); start/end sit above it at sp+0x90/0xA0.
    alignas(16) std::uint8_t slideRecord[0x88] = {};
    const ::manager::HslideCollisionResult* const slideRecordRes =
        reinterpret_cast<const ::manager::HslideCollisionResult*>(slideRecord);
    alignas(16) std::uint8_t hcolRecord[0x50] = {};
    alignas(16) float outPos[4] = {};
    alignas(16) float slideStart[4] = {};
    alignas(16) float slideEnd[4] = {};
    alignas(16) float sphereOfs[4] = {};

    const std::int32_t obj =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(charObj)));
    const float f21 = interpRatio;
    const float f22 = invDeltaTime;
    const float* const inputVec = ps2ptr<const float>(static_cast<std::uint32_t>(rootOffset));

    ::manager::CharacterClass* const ccObj = ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    std::uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    ::manager::CharacterClass* const ccClass = reinterpret_cast<::manager::CharacterClass*>(cc);
    const std::uint32_t layout = ccObj->animation.curAnimation.addr;
    std::uint8_t* const pos = ps2ptr<std::uint8_t>(ccObj->layout.posPtr.addr);
    std::uint8_t* const rootOfs = reinterpret_cast<std::uint8_t*>(&ccObj->motionInterpRootOfs[0]);
    std::uint8_t* const quat = ps2ptr<std::uint8_t>(ccObj->layout.quatPtr.addr);
    std::uint8_t* const finderPos = reinterpret_cast<std::uint8_t*>(&ccObj->collisionFinderPos[0]);
    const float collRadius = ccObj->collisionRadius;
    std::uint8_t* const collFinder = ccObj->collisionFinder;
    std::uint8_t* const prev = ps2ptr<std::uint8_t>(ccObj->layout.prevPosPtr.addr);

    (void)charrootdyn_updateCharacterClassParentGeometry(ccObj, ::ZeroPoint, reinterpret_cast<const float*>(rootOfs));
    charrootdyn_getRegularColFinderPosition(reinterpret_cast<float*>(finderPos), cc,
                                            reinterpret_cast<const float*>(quat), reinterpret_cast<const float*>(pos));
    const std::uint32_t entry = static_cast<const std::uint32_t>(ccObj->characterTypeGroups) +
                                static_cast<std::uint32_t>(static_cast<std::int32_t>(ccObj->characterType) * 4);
    charrootdyn_getCollisionDB(reinterpret_cast<std::uint32_t*>(collFinder), static_cast<std::int32_t>(entry), obj,
                               reinterpret_cast<const float*>(finderPos), &ccObj->prevCollisionFinderPos[0],
                               layout != 0 ? ps2ptr<const std::uint8_t>(layout) : nullptr, collRadius);

    if (ccObj->layout.hasGeometryPointer != 0) {
        charrootdyn_getInterpVector(f21, reinterpret_cast<vec4f*>(rootOfs), *reinterpret_cast<const vec4f*>(inputVec),
                                    *reinterpret_cast<const vec4f*>(rootOfs));
        charrootdyn_getInterpPoint(&ccObj->parentPointXzFitWork.rootLocalPos[0], ::ZeroPoint,
                                   &ccObj->parentPointXzFitWork.rootLocalPos[0], f21);
        charrootdyn_restoreposition(pos, charObj, ps2ptr<std::uint8_t>(ccObj->layout.quatPtr.addr), pos,
                                    reinterpret_cast<std::uint8_t*>(&ccObj->memoryPosition[0]), 0);
        charrootdyn_parentpointxzfitstab(cc, ps2ptr<std::uint8_t>(ccObj->animation.curAnimation.addr), nullptr);

        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quat), r0, r1, r2);
            store(sphereOfs, mat4_mul_vec4(r0, r1, r2, VF00, load(ccObj->collisionSphere)));
        }
        store(slideStart, vadd_xyz(load(prev), load(sphereOfs)));
        store(slideEnd, vadd_xyz(load(pos), load(sphereOfs)));

        const std::int32_t hit = charrootdyn_slidecollision(
            slideRecord, reinterpret_cast<const std::uint8_t*>(slideStart),
            reinterpret_cast<const std::uint8_t*>(slideEnd), ::ZeroVector, collFinder, nullptr,
            static_cast<std::int32_t>(layout), 0, ccObj->collisionSphere[3], 0.00999999977648258209228515625f);
        bool unparented = false;
        if (hit != 0) {
            charrootdyn_setkeepcolhitstatus(
                cc, slideRecordRes->collResult, reinterpret_cast<const float*>(slideRecord), slideRecordRes->plane,
                reinterpret_cast<const std::uint8_t*>(&slideRecordRes->bossInfo), ccObj->collisionSphereRadius);
            store(prev, vmove_xyz(load(slideRecordRes->prevPos), vsub(load(slideRecordRes->prevPos), load(sphereOfs))));
            store(pos, vmove_xyz(load(slideRecord), vsub(load(slideRecord), load(sphereOfs))));
            const std::uint8_t* const db = GetGeometryPointerCollisionDB(&ccObj->layout.geometryPointer);
            ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(
                ps2ptr<uint8_t>(static_cast<uint32_t>(*reinterpret_cast<const std::int32_t*>(db))));
            const std::int32_t limit = static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->collisionDepth);
            if (limit < slideRecordRes->maxCollisionDepth) {
                ForceUnparentLayoutObj(obj);
                ccClass->lostParent = 1;
                unparented = true;
            }
        }
        if (!unparented)
            charrootdyn_updateParentPointGPInfo(ccObj);
    }

    if (charrootdyn_checkZplane(hcolRecord, ccObj, 0.0f) != nullptr)
        charrootdyn_setHColFindStatus(ccObj, reinterpret_cast<::manager::GeometryPointer*>(hcolRecord), 0.0f);
    const float fLand = ::vu0::ps2_fsub(-inputVec[2], ccObj->collisionSphereRadius);
    if (charrootdyn_getLandingSurface(hcolRecord, reinterpret_cast<std::int32_t*>(collFinder),
                                      reinterpret_cast<const float*>(prev), reinterpret_cast<const float*>(pos),
                                      fLand) != 0)
        charrootdyn_setHColFindStatus(ccObj, reinterpret_cast<::manager::GeometryPointer*>(hcolRecord), 0.0f);
    const std::uint32_t entry2 = static_cast<const std::uint32_t>(ccObj->characterTypeGroups) +
                                 static_cast<std::uint32_t>(static_cast<std::int32_t>(ccObj->characterType) * 4);
    charrootdyn_getWaterStatus(ccObj, outPos, -ccObj->rootHeight, static_cast<std::int32_t>(entry2),
                               reinterpret_cast<std::int32_t*>(collFinder), reinterpret_cast<const float*>(pos));
    charrootdyn_getvelocity(&ccObj->layout.velocity[0], reinterpret_cast<const float*>(pos),
                            reinterpret_cast<const float*>(prev), f22);
}

}  // namespace manager
