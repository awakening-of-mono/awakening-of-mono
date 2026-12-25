#pragma once

#include <cstdint>
#include "../collision/collision_finder_hit_struct.h"
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ZeroPoint / ZeroVector, the two reloc-named imports
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"
#include "coll_db_filter_rec_struct.h"

extern "C" std::int64_t charrootdyn_slideExceptionJudgeCB(std::int32_t* entry, std::int32_t param);
extern "C" std::int64_t CheckUnderVariableXZSurface(std::uint8_t*, const std::uint8_t*, const std::uint8_t*,
                                                    const std::uint8_t*);  // 0x402A1E58

namespace manager {
void ForceUnparentLayoutObj(std::int32_t obj);
inline int32_t UnlinkSecureParentInfo(int32_t info);  // collision/secure_parent_info_link.h
inline int32_t LinkSecureParentInfoByGP(int32_t info,
                                        ::manager::GeometryPointer* gp);  // collision/secure_parent_info_link.h
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);  // 0x402AC6B8
std::int32_t* ClipCollisionFinderCallBack(std::uint8_t* rayCtx, const float* rayParams, const std::int32_t* raySegment,
                                          std::int32_t* collDB, void* filterCB,
                                          std::int32_t filterParam);  // 0x402A09F0
inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius);
inline std::int32_t charrootdyn_HslidecollisionCB(std::uint8_t* outResult, std::uint8_t* rayStart, std::uint8_t* rayEnd,
                                                  std::uint8_t* offset, float slopeLimit, float moveScale,
                                                  std::uint8_t* finder, std::uint8_t* t1_cbMode, std::uint8_t* t2_cb1,
                                                  std::uint8_t* t3_cb2,
                                                  std::uint32_t sp0_secondHitJudge);  // 0x4025B770
inline std::int32_t charrootdyn_slidecollisionCB(std::uint8_t* outBuf, const std::uint8_t* startPos,
                                                 const std::uint8_t* endPos, const float* offset,
                                                 std::uint8_t* collParams, std::uint8_t* collFinder, void* callback,
                                                 std::int32_t callbackParam, float radius,
                                                 float slideThreshold);  // 0x40256F00
inline std::int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass* charClass,
                                                                   const float* posOffset,
                                                                   const float* localOffset);  // 0x4025EF98
void charrootdyn_getRegularColFinderPosition(float* output, std::uint8_t* obj, const float* quat,
                                             const float* pos);  // 0x4025DF08
inline void GetCollisionDBCallBack(std::uint32_t* counterPtr, std::uint32_t listHandle, const float* inputAddr1,
                                   const float* inputAddr2, float floatParam, std::uint32_t callbackFilter,
                                   std::uint32_t callback0, std::uint32_t callback1, std::uint32_t callback2,
                                   void* userData);                     // 0x4029F9D8
inline std::int32_t GetCharaVCollisionStatus(std::uint8_t* charClass);  // 0x402560D0
inline void charrootdyn_setkeepcolhitstatus(uint8_t* charClass, const int32_t* parentObjPtr, const float* basePos,
                                            const float* hitVec, const uint8_t* keepRec, float scale);
}  // 0x4026F6D0
namespace manager {
namespace collision_handlers {

extern "C" {}  // extern "C"

}
}  // namespace manager::collision_handlers

namespace manager {
// Exact port of charnodeparent_collDBFilterSelf (PREVIEW MANAGER 0x4025FFE0), unnamed FUN_4025ffe0
// Name invented: not in the binary
// UPGRADED: mods -- charnodeparent_collDBFilterSelf is hookable
inline std::int32_t charnodeparent_collDBFilterSelf(std::int32_t obj, const std::uint8_t* userData) {
    AOM_MOD_HOOK(charnodeparent_collDBFilterSelf, obj, userData);
    const ::manager::CollDbFilterUserData* const rec =
        reinterpret_cast<const ::manager::CollDbFilterUserData*>(userData);
    return (obj != rec->selfObj && obj != rec->parentGeometryObj) ? 1 : 0;
}
}  // namespace manager

namespace manager {
namespace collision_handlers {

// Exact port of charnodeparent (RETAIL MANAGER 0x4025EB40)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40259518 -- 9-word filter record, judge flag pair as userData, 0x88-byte slide record handed to setkeepcolhitstatus
inline void charnodeparent(std::int32_t obj, std::int32_t rootOffset, std::int32_t /*a2*/, std::int32_t useCollFinder,
                           std::int32_t /*t0*/, std::int32_t /*t1*/, float interpRatio, float /*f13*/,
                           float invDeltaTime) {
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    // sp+0x70 is the judge's flag pair and must be PS2-addressable; the slide record spans [0xB0,0x138).
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x150, 0x10);
    std::uint8_t* const fr = reinterpret_cast<std::uint8_t*>(s_frame);
    std::uint8_t* const filterRecord = fr + 0x10;
    std::uint8_t* const filterTemplate = fr + 0x60;
    std::uint8_t* const rootOfsGoal = fr + 0x60;
    std::uint8_t* const judgeFlags = fr + 0x70;
    std::uint8_t* const posDelta = fr + 0x70;
    std::int32_t& selfObj = *reinterpret_cast<std::int32_t*>(fr + 0xa0);
    std::int32_t& parentObj = *reinterpret_cast<std::int32_t*>(fr + 0xa4);
    std::uint8_t* const slideRecord = fr + 0xb0;
    const ::manager::HslideCollisionResult* const slideRecordRes =
        reinterpret_cast<const ::manager::HslideCollisionResult*>(slideRecord);
    std::int32_t* const sp140 = reinterpret_cast<std::int32_t*>(fr + 0x140);

    const float f20 = interpRatio;
    const float f22 = invDeltaTime;
    const std::int32_t localOfsAddr = rootOffset;
    sp140[0] = useCollFinder;

    const std::int32_t ccAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccAddr));
    sp140[1] = static_cast<std::int32_t>(cc->layout.quatPtr.addr);
    const std::int32_t posAddr = static_cast<std::int32_t>(cc->layout.posPtr.addr);
    sp140[2] = static_cast<std::int32_t>(cc->layout.prevPosPtr.addr);
    const std::int32_t interpRootOfsAddr = ccAddr + offsetof(::manager::CharacterClass, motionInterpRootOfs);
    const std::int32_t finderAddr = ccAddr + offsetof(::manager::CharacterClass, collisionFinder);
    const float collRadius = cc->collisionRadius;
    sp140[3] = ccAddr + offsetof(::manager::CharacterClass, collisionFinderPos);
    const std::int32_t curAnimAddr = static_cast<std::int32_t>(cc->animation.curAnimation.addr);
    const ::manager::MotionKind* const curAnim = cc->animation.curAnimation.get();

    std::memset(filterTemplate, 0, 0x40);
    selfObj = obj;
    parentObj = ::manager::GetGeometryPointerObject(&cc->layout.geometryPointer);
    std::uint8_t* const filterRec = filterRecord;
    std::memcpy(filterRec, filterTemplate, 0x50);

    store(rootOfsGoal, vadd_xyz(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(localOfsAddr))),
                                load(cc->layout.parentLocalPos)));

    if (1.0f <= f20) {
        std::memcpy(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(interpRootOfsAddr)), rootOfsGoal, 16);
    } else {
        const vec4f vf7 = qmtc2(f20);
        const vec4f vf8 = vsubbc_x(VF00, vf7);
        store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(interpRootOfsAddr)),
              vmaddbc_w(vmulabc_x(load(rootOfsGoal), vf7),
                        load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(interpRootOfsAddr))), vf8));
    }
    reinterpret_cast<std::int32_t&>(cc->motionInterpRootOfs[3]) = 0;

    (void)::manager::charrootdyn_updateCharacterClassParentGeometry(
        cc, ::ZeroPoint, ps2ptr<const float>(static_cast<std::uint32_t>(interpRootOfsAddr)));

    if (sp140[0] != 0) {
        ::manager::charrootdyn_getRegularColFinderPosition(ps2ptr<float>(static_cast<std::uint32_t>(sp140[3])),
                                                           ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(ccAddr)),
                                                           ps2ptr<const float>(static_cast<std::uint32_t>(sp140[1])),
                                                           ps2ptr<const float>(static_cast<std::uint32_t>(posAddr)));

        const std::int32_t a1cb = (static_cast<std::int32_t>(cc->characterType) << 2) + cc->characterTypeGroups;

        std::int32_t* const sl = reinterpret_cast<::manager::CollDbFilterUserData*>(filterRec)->motionFlagBits;
        if (curAnimAddr != 0) {
            const std::uint32_t bf = curAnim->motionFlags;
            sl[3] = (bf >> 10) & 1;
            sl[6] = (bf >> 12) & 1;
            sl[7] = (bf >> 14) & 1;
            sl[8] = (bf >> 16) & 1;  // lhu v0,106(s4)
            sl[0] = (bf >> 5) & 1;
            sl[1] = (bf >> 6) & 1;
            sl[2] = static_cast<std::int32_t>(static_cast<std::uint32_t>(static_cast<std::uint8_t>(bf)) >> 7);
            sl[4] = (bf >> 8) & 1;
            sl[5] = (bf >> 9) & 1;
        } else {
            sl[0] = sl[1] = sl[2] = sl[3] = sl[4] = sl[5] = sl[6] = sl[7] = 0;
            sl[8] = 1;
        }

        bool allFlagsSet = false;
        if (sl[0] && sl[1] && sl[2] && sl[3] && sl[4] && sl[5] && sl[6])
            allFlagsSet = sl[7] != 0;
        // 0x4025EDF4 is `bnel`: taken runs the delay slot t3=0; the fall-through installs the check.
        const std::int32_t filterCheckFn =
            allFlagsSet
                ? 0
                : ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::collisionSlideExceptionCheck);

        ::manager::GetCollisionDBCallBack(
            ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(finderAddr)), static_cast<std::uint32_t>(a1cb),
            ps2ptr<const float>(static_cast<std::uint32_t>(sp140[3])), &cc->prevCollisionFinderPos[0], collRadius,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::charnodeparent_collDBFilterSelf),
            0u, 0u, static_cast<std::uint32_t>(filterCheckFn), filterRec);

        if (cc->collisionFinderCount != 0) {
            const float f12cb = cc->collisionSphereRadius;
            const float f13cb = __builtin_bit_cast(float, 0x3C23D70Au);
            void* judge = nullptr;
            std::int32_t judgeArg = 0;
            if (curAnimAddr != 0) {
                std::int32_t* const pair = reinterpret_cast<std::int32_t*>(judgeFlags);
                pair[0] = static_cast<std::int32_t>((curAnim->motionFlags >> 11) & 1u);
                pair[1] = static_cast<std::int32_t>((curAnim->motionFlags >> 15) & 1u);
                judge = reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::name_registry::handleOf(
                    ::kernel::name_registry::fn::manager::charrootdyn_slideExceptionJudgeCB)));
                judgeArg = static_cast<std::int32_t>(static_cast<std::uint32_t>(s_frame + 0x70));
            }
            const std::int32_t v0slide = ::manager::charrootdyn_slidecollisionCB(
                slideRecord, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(sp140[2])),
                ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(posAddr)), ::ZeroVector,
                ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(finderAddr)), nullptr, judge, judgeArg, f12cb, f13cb);

            if (v0slide != 0) {
                std::memcpy(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(posAddr)), slideRecord, 16);
                std::memcpy(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(sp140[2])), slideRecordRes->prevPos, 16);
                ::manager::charrootdyn_setkeepcolhitstatus(
                    ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(ccAddr)), slideRecordRes->collResult,
                    ps2ptr<const float>(static_cast<std::uint32_t>(posAddr)), slideRecordRes->plane,
                    reinterpret_cast<const std::uint8_t*>(&slideRecordRes->bossInfo), cc->collisionSphereRadius);
            }
            (void)::manager::GetCharaVCollisionStatus(
                ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(ccAddr)));
        }
    }

    {
        store(posDelta, vsub(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(posAddr))),
                             load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(sp140[2])))));
        store(cc->layout.velocity, vmulbc_xyz_x(load(posDelta), qmtc2(f22)));
        reinterpret_cast<std::int32_t&>(cc->layout.velocity[3]) = 0;
    }
}

// Exact port of norootdynamics (RETAIL MANAGER 0x4025EF80)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402599F8 -- three-way H/slide select on cc+0xA25, judge flag pair as userData, setkeepcolhitstatus and the secure-parent link replace the inlined blocks, under-surface probe on parent bit 24
// UPGRADED: mods -- norootdynamics is hookable
inline void norootdynamics(std::int32_t charObj, std::int32_t rootOffset, std::int32_t rootDynMove,
                           std::int32_t useCollFinder, std::int32_t windFlag, std::int32_t withMotion,
                           float interpRatio, float deltaTime, float invDeltaTime) {
    AOM_MOD_HOOK(norootdynamics, charObj, rootOffset, rootDynMove, useCollFinder, windFlag, withMotion, interpRatio,
                 deltaTime, invDeltaTime);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    // sp+0xD0 is the judge's flag pair and must be PS2-addressable; the slide record spans [0x10,0x98).
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x210, 0x10);
    std::uint8_t* const fr = reinterpret_cast<std::uint8_t*>(s_frame);
    std::uint8_t* const slideRecord = fr + 0x10;
    const ::manager::HslideCollisionResult* const slideRecordRes =
        reinterpret_cast<const ::manager::HslideCollisionResult*>(slideRecord);
    std::uint8_t* const clipRecord = fr + 0x10;
    std::uint8_t* const posDelta = fr + 0x10;
    std::uint8_t* const spA0 = fr + 0xa0;
    std::uint8_t* const startPos = fr + 0xb0;
    std::uint8_t* const spC0 = fr + 0xc0;
    std::uint8_t* const judgeFlags = fr + 0xd0;
    std::uint8_t* const groundProbeEnd = fr + 0xd0;
    std::uint8_t* const waterSurfacePos = fr + 0xd0;
    std::uint8_t* const surfProbeEnd = fr + 0xe0;
    std::uint8_t* const surfRecord = fr + 0xf0;
    std::uint8_t* const rayCtx140 = fr + 0x140;
    std::uint8_t* const clipEnd = fr + 0x190;
    std::uint8_t* const rayCtx1A0 = fr + 0x1a0;
    std::uint8_t* const depthProbeEnd = fr + 0x1f0;
    std::int32_t& rootOfsAddr = *reinterpret_cast<std::int32_t*>(fr + 0x200);

    void* const kSlideExceptionJudge = reinterpret_cast<void*>(&charrootdyn_slideExceptionJudgeCB);
    const float kSlideEps = __builtin_bit_cast(float, 0x3C23D70Au);

    const std::int32_t obj = charObj;
    const float f21 = invDeltaTime;

    const std::int32_t ccAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))));
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccAddr));
    std::uint8_t* const quat =
        ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(static_cast<std::int32_t>(cc->layout.quatPtr.addr)));
    const std::int32_t posAddr = static_cast<std::int32_t>(cc->layout.posPtr.addr);
    const std::int32_t prevPosAddr = static_cast<std::int32_t>(cc->layout.prevPosPtr.addr);

    {
        const vec4f vf14 = load(quat);
        const float dot = ((vf14.x * vf14.x + vf14.y * vf14.y) + vf14.z * vf14.z) + vf14.w * vf14.w;
        store(quat, vmulq(vf14, vrsqrt(1.0f, dot)));
    }

    ::manager::ForceUnparentLayoutObj(obj);

    if (useCollFinder != 0) {
        const std::int32_t finderPosAddr = ccAddr + offsetof(::manager::CharacterClass, collisionFinderPos);
        const std::int32_t curAnimAddr = static_cast<std::int32_t>(cc->animation.curAnimation.addr);
        const ::manager::MotionKind* const curAnim = cc->animation.curAnimation.get();
        ::manager::charrootdyn_getRegularColFinderPosition(ps2ptr<float>(static_cast<std::uint32_t>(finderPosAddr)),
                                                           ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(ccAddr)),
                                                           reinterpret_cast<const float*>(quat),
                                                           ps2ptr<const float>(static_cast<std::uint32_t>(posAddr)));
        float probeRadius = cc->collisionRadius;
        const std::int32_t finderAddr = ccAddr + offsetof(::manager::CharacterClass, collisionFinder);
        const std::int32_t a1db = cc->characterTypeGroups + (static_cast<std::int32_t>(cc->characterType) << 2);
        rootOfsAddr = ccAddr + offsetof(::manager::CharacterClass, motionInterpRootOfs);
        ::manager::charrootdyn_getCollisionDB(
            ::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(finderAddr)), a1db, obj,
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(finderPosAddr)),
            &cc->prevCollisionFinderPos[0],
            static_cast<std::uint32_t>(curAnimAddr) != 0
                ? ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(curAnimAddr))
                : nullptr,
            probeRadius);

        if (cc->collisionFinderCount != 0) {
            probeRadius = cc->collisionSphere[3];
            const vec4f vf8 = load(cc->collisionSphere);
            std::uint8_t* const off = spC0;
            store(off, quat_matrix_mul(load(quat), vf8));
            store(startPos, vadd_xyz(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(prevPosAddr))), load(off)));
            std::uint8_t* const endPos = spA0;
            store(endPos, vadd_xyz(load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(posAddr))), load(off)));

            const std::uint8_t mode = cc->hSlideMode;
            bool useH = (mode == 1);
            if (mode == 2)
                useH = *reinterpret_cast<float*>(startPos + 0x4) <= *reinterpret_cast<float*>(endPos + 0x4);

            std::int32_t v0slide;
            if (useH) {
                v0slide = ::manager::charrootdyn_HslidecollisionCB(
                    slideRecord, startPos, endPos,
                    const_cast<std::uint8_t*>(reinterpret_cast<const std::uint8_t*>(::ZeroVector)), probeRadius,
                    kSlideEps, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(finderAddr)), nullptr, nullptr, nullptr,
                    0u);
            } else {
                void* judge = nullptr;
                std::int32_t judgeArg = 0;
                if (curAnimAddr != 0) {
                    std::int32_t* const pair = reinterpret_cast<std::int32_t*>(judgeFlags);
                    pair[0] = static_cast<std::int32_t>((curAnim->motionFlags >> 11) & 1u);
                    pair[1] = static_cast<std::int32_t>((curAnim->motionFlags >> 15) & 1u);
                    judge = reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::name_registry::handleOf(
                        ::kernel::name_registry::fn::manager::charrootdyn_slideExceptionJudgeCB)));
                    judgeArg = static_cast<std::int32_t>(static_cast<std::uint32_t>(s_frame + 0xd0));
                }
                v0slide = ::manager::charrootdyn_slidecollisionCB(
                    slideRecord, startPos, endPos, ::ZeroVector,
                    ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(finderAddr)), nullptr, judge, judgeArg, probeRadius,
                    kSlideEps);
            }

            if (v0slide != 0) {
                ::manager::charrootdyn_setkeepcolhitstatus(
                    ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(ccAddr)), slideRecordRes->collResult,
                    reinterpret_cast<const float*>(endPos), slideRecordRes->plane,
                    reinterpret_cast<const std::uint8_t*>(&slideRecordRes->bossInfo), probeRadius);
                if (cc->keepPrevPosOnSlide == 0) {
                    const vec4f va = load(slideRecordRes->prevPos);
                    const vec4f vb = load(off);
                    store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(prevPosAddr)),
                          vec4f{va.x - vb.x, va.y - vb.y, va.z - vb.z, va.w});
                }
                const vec4f va = load(slideRecord);
                const vec4f vb = load(off);
                store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(posAddr)),
                      vec4f{va.x - vb.x, va.y - vb.y, va.z - vb.z, va.w});
            }

            std::memcpy(groundProbeEnd, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(posAddr)), 16);
            *reinterpret_cast<float*>(groundProbeEnd + 0x4) =
                *reinterpret_cast<float*>(groundProbeEnd + 0x4) + -cc->rootHeight;
            if (::manager::ClipCollisionFinderCallBack(
                    clipRecord, ps2ptr<const float>(static_cast<std::uint32_t>(prevPosAddr)),
                    reinterpret_cast<const std::int32_t*>(groundProbeEnd),
                    ps2ptr<std::int32_t>(static_cast<std::uint32_t>(finderAddr)), kSlideExceptionJudge, 0) != nullptr) {
                const std::int32_t info = ccAddr + offsetof(::manager::CharacterClass, hColFindInfo);
                std::memcpy(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(rootOfsAddr)), ::ZeroVector, 16);
                (void)::manager::UnlinkSecureParentInfo(info);
                (void)::manager::LinkSecureParentInfoByGP(info,
                                                          reinterpret_cast<::manager::GeometryPointer*>(clipRecord));
                cc->hColDistance = 0.0f;
                cc->hitGround = 1;
            }
            (void)::manager::GetCharaVCollisionStatus(
                ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(ccAddr)));
        }

        // 0x4025F2FC `lbu v0,107(s7)` has no null test on s7.
        if (((curAnim->motionFlags >> 24) & 1u) != 0) {
            const float negRootHeight = -cc->rootHeight;
            std::memcpy(surfProbeEnd, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(posAddr)), 16);
            const std::int32_t a3xz = (static_cast<std::int32_t>(cc->characterType) << 2) + cc->characterTypeGroups;
            *reinterpret_cast<float*>(surfProbeEnd + 0x4) =
                *reinterpret_cast<float*>(surfProbeEnd + 0x4) + negRootHeight;
            std::int32_t v1sel = 0;
            if (::CheckUnderVariableXZSurface(surfRecord, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(posAddr)),
                                              surfProbeEnd,
                                              ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(a3xz))) != 0) {
                std::memcpy(clipEnd, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(posAddr)), 16);
                *reinterpret_cast<float*>(clipEnd + 0x4) = *reinterpret_cast<float*>(clipEnd + 0x4) + negRootHeight;
                const std::int32_t* const hit = ::manager::ClipCollisionFinderCallBack(
                    rayCtx140, ps2ptr<const float>(static_cast<std::uint32_t>(posAddr)),
                    reinterpret_cast<const std::int32_t*>(clipEnd),
                    ps2ptr<std::int32_t>(static_cast<std::uint32_t>(finderAddr)), kSlideExceptionJudge, 0);
                if (hit == nullptr || !(reinterpret_cast<::manager::CollisionPoint*>(surfRecord)->hitPoint[1] <
                                        reinterpret_cast<::manager::CollisionPoint*>(rayCtx140)->hitPoint[1])) {
                    std::memcpy(waterSurfacePos, reinterpret_cast<::manager::CollisionPoint*>(surfRecord)->hitPoint,
                                16);
                    v1sel = 1;
                }
            }
            if (v1sel != 0) {
                std::memcpy(depthProbeEnd, waterSurfacePos, 16);
                *reinterpret_cast<float*>(depthProbeEnd + 0x4) =
                    *reinterpret_cast<float*>(depthProbeEnd + 0x4) + (negRootHeight + negRootHeight);
                float depth;
                if (::manager::ClipCollisionFinderCallBack(rayCtx1A0, reinterpret_cast<const float*>(waterSurfacePos),
                                                           reinterpret_cast<const std::int32_t*>(depthProbeEnd),
                                                           ps2ptr<std::int32_t>(static_cast<std::uint32_t>(finderAddr)),
                                                           kSlideExceptionJudge, 0) != nullptr) {
                    depth = *reinterpret_cast<float*>(waterSurfacePos + 0x4) -
                            reinterpret_cast<::manager::CollisionPoint*>(rayCtx1A0)->hitPoint[1];
                } else {
                    depth = -negRootHeight + -negRootHeight;
                }
                cc->waterDepth = depth;
                cc->waterIn = 1;
                cc->waterSurfaceY = *reinterpret_cast<float*>(waterSurfacePos + 0x4);
                cc->waterIntrusion = *reinterpret_cast<float*>(waterSurfacePos + 0x4) -
                                     (ps2ptr<float>(static_cast<std::uint32_t>(posAddr))[1] + negRootHeight);
            }
        }
    }

    const vec4f va = load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(posAddr)));
    const vec4f vb = load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(prevPosAddr)));
    store(posDelta, vsub(va, vb));
    const vec4f d = load(posDelta);
    store(cc->layout.velocity, vec4f{d.x * f21, d.y * f21, d.z * f21, d.w});
    reinterpret_cast<std::int32_t&>(cc->layout.velocity[3]) = 0;
}
}
}  // namespace manager::collision_handlers
