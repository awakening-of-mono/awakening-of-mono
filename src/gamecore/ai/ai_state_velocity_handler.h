#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"

namespace manager {
std::int64_t ClipCollisionDirectCallBack(std::int32_t* out, float* pos, float* ray, std::int32_t params,
                                         std::int32_t (*filterCb)(void*, void*),
                                         std::int32_t (*preCb)(void*, void*, void*, void*, float),
                                         std::int32_t (*sweepCb)(void*, void*, void*),
                                         std::int32_t (*recCb)(void*, void*), void* userArg);
}  // namespace manager

namespace gamecore {

// Exact port of aiStateVelocityHandler (RETAIL GAMECORE 0x401A1C90)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401927F0 -- kite work offsets; 21 requests (20 = the old 19), no collision-proc requests 17/18
// UPGRADED: mods -- aiStateVelocityHandler is hookable
// Jump table 0x40232210, indexed by the request.
inline void aiStateVelocityHandler(std::uint8_t* work) {
    AOM_MOD_HOOK(aiStateVelocityHandler, work);
    using namespace ::vu0;

    std::uint8_t* const kiteBytes = work;
    ::gamecore::KiteWork* const kite = reinterpret_cast<::gamecore::KiteWork*>(kiteBytes);
    ::kernel::isysGetThisSubThread();

    const std::uint32_t committed = static_cast<std::uint32_t>(kite->moveState);
    const std::uint32_t requested = static_cast<std::uint32_t>(kite->moveRequest);
    if (committed == requested)
        return;

    reinterpret_cast<std::uint32_t&>(kite->moveStateTime) = 0;
    reinterpret_cast<std::uint32_t&>(kite->rerollPeriods[2]) = 0;
    reinterpret_cast<std::uint32_t&>(kite->rerollTimers[2]) = 0;
    kite->unused_320 = 0;
    reinterpret_cast<std::uint32_t&>(kite->velocity[0]) = 0;
    reinterpret_cast<std::uint32_t&>(kite->targetPitch) = 0;
    if (requested >= 21u)
        return;

    switch (requested) {
    case kKiteMoveStand:
        kite->leanSpeedRatio = 1.0f;
        std::memcpy(kite->velocity, ::ZeroVector, 16);
        kite->moveStateDuration = 10.0f;
        reinterpret_cast<std::uint32_t&>(kite->pitch) = 0;
        kite->motionSpeedRatio = 1.0f;
        reinterpret_cast<std::uint32_t&>(kite->paceSpeedRatio) = 0;
        reinterpret_cast<std::uint32_t&>(kite->smoothedPitch) = 0;
        reinterpret_cast<std::uint32_t&>(kite->pitchVelocity) = 0;
        reinterpret_cast<std::uint32_t&>(kite->turnRate) = 0;
        break;

    case kKiteMoveTakeoff: {
        // pitch = asin(dir.y / |dir.xyz|) of the record's vector at +0xC0, then that quad becomes +0x2E0.
        const ::gamecore::KiteEditWorkInitData* const obj = kite->editWorkInitData.get();
        kite->leanSpeedRatio = 1.0f;
        kite->motionSpeedRatio = 1.0f;
        kite->useRandomGoalPos = 0;
        reinterpret_cast<std::uint32_t&>(kite->paceSpeedRatio) = 0;
        reinterpret_cast<std::uint32_t&>(kite->smoothedPitch) = 0;
        const vec4f dir = load(obj->takeoffVel0);
        const float len = vsqrt(dot3(dir, dir));
        const float pitch = ::kernel::iosGetASinfExact(::vu0::ps2_div(obj->takeoffVel0[1], len));
        const ::gamecore::KiteEditWorkInitData* const obj2 = kite->editWorkInitData.get();
        kite->pitch = pitch;
        std::memcpy(kite->velocity, obj2->takeoffVel0, 16);
        break;
    }

    case kKiteMoveFly: {
        const std::int32_t mode = kite->animal.type;
        kite->ownPath = 1;
        reinterpret_cast<std::uint32_t&>(kite->moveStateDuration) = 0;
        reinterpret_cast<std::uint32_t&>(kite->targetPitch) = 0;
        if (mode == ::gamecore::kAnimalKiteSpecial)
            break;
        ::gamecore::KitePathWork* const kiteWork = &kite->kitePathWork;
        for (std::uint32_t i = 0; i < 2u; ++i)
            ::gamecore::Kite_SetEventIDList(kiteWork, 1, i);
        break;
    }

    case kKiteMoveSurf:
    case kKiteMoveDive:
    case kKiteMoveFlyToPoint:
        kite->moveStateDuration = 5.0f;
        break;

    case kKiteMoveLandApproach: {
        const std::int32_t sub = kite->mode;
        if (sub == ::gamecore::kKiteModeLand4 || sub == ::gamecore::kKiteModeLand6 ||
            sub == ::gamecore::kKiteModeRest) {
            // Probe a vertical ray around a random XZ offset of the base point.
            float* const base = &kite->goalPos[0];
            float* const attain = &kite->randomGoalPos[0];
            const float radius = kite->editWorkInitData.get()->pathCheckRadius * 0.9f;  // 0x3F666666

            alignas(16) float rnd[4];    // sp+128
            alignas(16) float upper[4];  // sp+112
            alignas(16) float lower[4];  // sp+96
            // sp+16 .. sp+95, in the low-4GB arena: GetGeometryPointerCollisionDB takes it as a word.
            static thread_local const std::uintptr_t s_collOut = ::kernel::ps2mem::createPartition(80, 0x10);
            std::uint8_t* const collOut = reinterpret_cast<std::uint8_t*>(s_collOut);
            alignas(16) float hitQuad[4];  // sp+80, inside collOut

            ::gamecore::AI_GetRandomCircleOfsXZ(radius * 0.2f, radius, rnd);  // 0x3E4CCCCC

            upper[0] = base[0] + rnd[0];
            upper[1] = base[1] + rnd[1];
            upper[2] = base[2] + rnd[2];
            upper[3] = base[3];
            std::memcpy(lower, upper, 16);
            upper[1] += 2.0f;
            lower[1] -= 2.0f;

            const std::int64_t hit = ::manager::ClipCollisionDirectCallBack(
                reinterpret_cast<std::int32_t*>(collOut), reinterpret_cast<float*>(upper),
                reinterpret_cast<float*>(lower),
                static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
                reinterpret_cast<std::int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeNotCharaObjFunc), nullptr,
                nullptr, reinterpret_cast<std::int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeColAttrFunc), nullptr);

            if (hit == 0) {
                // `beql`: its delay slot `lwc1 f0,4(s1)` runs only on this arm, so Y is the base's.
                kite->randomGoalOnFloor = 0;
                upper[1] = base[1];
                std::memcpy(attain, upper, 16);
            } else {
                const float* const plane = reinterpret_cast<const float*>(
                    ::manager::GetCollisionDBPlane(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                        reinterpret_cast<std::uintptr_t>(::manager::GetGeometryPointerCollisionDB(
                            reinterpret_cast<::manager::GeometryPointer*>(collOut))))));
                std::memcpy(hitQuad, collOut + 64, 16);
                if (0.78539813f < plane[1]) {  // 0x3F490FDA
                    kite->randomGoalOnFloor = 1;
                    std::memcpy(attain, hitQuad, 16);
                } else {
                    kite->randomGoalOnFloor = 0;
                    std::memcpy(attain, base, 16);
                }
            }
            kite->useRandomGoalPos = 1;
        } else if (sub == ::gamecore::kKiteModeSpline5) {
            float* const base = &kite->goalPos[0];
            float* const attain = &kite->randomGoalPos[0];
            alignas(16) float rnd[4];  // sp+16
            ::gamecore::AI_GetRandomCircleOfsXZ(1.0f, kite->editWorkInitData.get()->pathCheckRadius * 0.9f, rnd);
            attain[0] = base[0] + rnd[0];
            attain[1] = base[1] + rnd[1];
            attain[2] = base[2] + rnd[2];
            attain[3] = base[3];
            kite->useRandomGoalPos = 1;
        } else {
            kite->useRandomGoalPos = 0;
        }
        break;
    }

    case kKiteMoveLand: {
        std::uint8_t* const sub = reinterpret_cast<std::uint8_t*>(&kite->splineAccelA[0]);
        ::computeIKPositioningWithQuaternion(kite, reinterpret_cast<std::uint8_t*>(&kite->aiParamB0), sub);
        ::gamecore::updateAccelerationVectors(reinterpret_cast<std::uintptr_t>(kiteBytes),
                                              reinterpret_cast<std::uintptr_t>(sub));
        kite->moveStateDuration = kite->splineDuration;
        break;
    }

    case kKiteMovePerch: {
        std::uint8_t* const sub = reinterpret_cast<std::uint8_t*>(&kite->splineAccelA[0]);
        ::transformQuatForCollisionFit(kite, reinterpret_cast<std::uint32_t*>(&kite->aiParamB0), sub);
        ::gamecore::updateAccelerationVectors(reinterpret_cast<std::uintptr_t>(kiteBytes),
                                              reinterpret_cast<std::uintptr_t>(sub));
        break;
    }

    case kKiteMoveLeave: {
        // Rotate the source quad at +0x730 by the quaternion at +0x250, clear X, then rescale to the
        // source's original length (all four lanes).
        const vec4f vf8 = load(kite->splineVel);
        const float srcLen = vsqrt(dot3(vf8, vf8));
        kite->useRandomGoalPos = 0;
        float* const out = &kite->velocity[0];
        store(out, quat_matrix_mul(load(kite->invQuat), vf8));
        reinterpret_cast<std::uint32_t&>(kite->velocity[0]) = 0;
        vec4f v = load(out);
        v = vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v))));
        store(out, vmulbc_x(v, qmtc2(srcLen)));
        reinterpret_cast<std::uint32_t&>(kite->turnRate) = 0;
        reinterpret_cast<std::uint32_t&>(kite->pitchVelocity) = 0;
        break;
    }

    case kKiteMoveHold:
        kite->moveStateDuration = 10.0f;
        break;

    default:
        break;
    }
}

// Exact port of Kite_JudgeParentedGround (RETAIL GAMECORE 0x4019EB98)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_JudgeParentedGround is hookable
inline std::int32_t Kite_JudgeParentedGround(::gamecore::KiteWork* work) {
    AOM_MOD_HOOK(Kite_JudgeParentedGround, work);
    const std::int32_t mode = work->mode;
    if (mode == ::gamecore::kKiteModeParentedSurf || mode == ::gamecore::kKiteModeParentedGround)
        return 0;
    if (work->playerParented == 0)
        return 0;

    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    if (work->groundYValid == 0) {
        ::manager::LayoutClass* const probe = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
        alignas(16) float floorPos[4];  // sp+64
        std::memset(floorPos, 0, sizeof floorPos);
        floorPos[1] = work->groundY;
        alignas(16) float result[4];  // sp+48
        std::memcpy(result, floorPos, sizeof result);

        ::gamecore::KiteEditWorkInitData* init = work->editWorkInitData.get();
        alignas(16) float from[4];  // sp+16
        alignas(16) float to[4];    // sp+32
        std::memcpy(from, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(probe->posPtr.addr)), 16);
        std::memcpy(to, from, 16);
        to[1] = to[1] - init->pParentColCheckLength;

        // sp+80 .. sp+159, in the low-4GB arena: GetGeometryPointerCollisionDB takes it as a word.
        static thread_local const std::uintptr_t s_collOut = ::kernel::ps2mem::createPartition(80, 0x10);
        std::uint8_t* const collOut = reinterpret_cast<std::uint8_t*>(s_collOut);
        const std::int64_t hit = ::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<std::int32_t*>(collOut), from, to,
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
            reinterpret_cast<std::int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeNotCharaObjFunc), nullptr, nullptr,
            reinterpret_cast<std::int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeColAttrFunc), nullptr);
        bool floorHit = false;
        if (hit != 0) {
            const float* const plane =
                reinterpret_cast<const float*>(::manager::GetCollisionDBPlane(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                    reinterpret_cast<std::uintptr_t>(::manager::GetGeometryPointerCollisionDB(
                        reinterpret_cast<::manager::GeometryPointer*>(collOut))))));
            if (0.70710665f < plane[1]) {  // 0x3F3504F1
                std::memcpy(result, collOut + 64, 16);
                floorHit = true;
            }
        }
        if (floorHit)
            work->groundY = result[1];
        work->groundYValid = 1;
    }

    ::gamecore::KiteEditWorkInitData* init = work->editWorkInitData.get();
    const float height = layout->posPtr.get()[1] - work->groundY;
    if (init->pParentPathHeight < height && init->pParentSurfEnable != 0)
        return 0;
    return 1;
}

// Exact port of Kite_JudgeParentedSurf (RETAIL GAMECORE 0x4019ED30)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_JudgeParentedSurf is hookable
inline std::int32_t Kite_JudgeParentedSurf(::gamecore::KiteWork* work) {
    AOM_MOD_HOOK(Kite_JudgeParentedSurf, work);
    if (work->playerParented == 0)
        return 0;
    if (work->mode == ::gamecore::kKiteModeParentedSurf)
        return 0;
    if (work->editWorkInitData->pParentSurfEnable == 0)
        return 0;

    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    if (work->groundYValid == 0) {
        ::manager::LayoutClass* const probe = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
        alignas(16) float floorPos[4];  // sp+64
        std::memset(floorPos, 0, sizeof floorPos);
        floorPos[1] = work->groundY;
        alignas(16) float result[4];  // sp+48
        std::memcpy(result, floorPos, sizeof result);

        ::gamecore::KiteEditWorkInitData* init = work->editWorkInitData.get();
        alignas(16) float from[4];  // sp+16
        alignas(16) float to[4];    // sp+32
        std::memcpy(from, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(probe->posPtr.addr)), 16);
        std::memcpy(to, from, 16);
        to[1] = to[1] - init->pParentColCheckLength;

        // sp+80 .. sp+159, in the low-4GB arena: GetGeometryPointerCollisionDB takes it as a word.
        static thread_local const std::uintptr_t s_collOut = ::kernel::ps2mem::createPartition(80, 0x10);
        std::uint8_t* const collOut = reinterpret_cast<std::uint8_t*>(s_collOut);
        const std::int64_t hit = ::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<std::int32_t*>(collOut), from, to,
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
            reinterpret_cast<std::int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeNotCharaObjFunc), nullptr, nullptr,
            reinterpret_cast<std::int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeColAttrFunc), nullptr);
        bool floorHit = false;
        if (hit != 0) {
            const float* const plane =
                reinterpret_cast<const float*>(::manager::GetCollisionDBPlane(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                    reinterpret_cast<std::uintptr_t>(::manager::GetGeometryPointerCollisionDB(
                        reinterpret_cast<::manager::GeometryPointer*>(collOut))))));
            if (0.70710665f < plane[1]) {  // 0x3F3504F1
                std::memcpy(result, collOut + 64, 16);
                floorHit = true;
            }
        }
        if (floorHit)
            work->groundY = result[1];
        work->groundYValid = 1;
    }

    ::gamecore::KiteEditWorkInitData* init = work->editWorkInitData.get();
    const float height = layout->posPtr.get()[1] - work->groundY;
    if (init->pParentPathHeight < height)
        return 1;
    return work->goalLineAIParam.dY < 0.0f ? 0 : 1;
}

}  // namespace gamecore
