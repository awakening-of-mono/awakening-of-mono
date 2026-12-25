#pragma once
#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZUnitVector
#include "../../kernel/isys/xff_import_backend.h"  // the ControlMode_KITE_* DATA imports
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {}
inline void computeEntityApproachState(std::uint8_t* entity,
                                       std::uint8_t* work);  // 0x40190B68 ai/approach_state_machine.h
inline std::int32_t computeBeamProjection(float* out, float* outFrom, const std::uint8_t* from,
                                          const std::uint8_t* center,
                                          const std::uint8_t* toward);  // math/beam_projection.h

inline std::int32_t
validateHangPointGeometry(::gamecore::KiteWork* kite);  // ai/edge_hang_point_validate.h, global scope
inline void Kite_UpdateNearPlayerState(::gamecore::KiteWork* work,
                                       float* rec);  // ai/edge_hang_point_validate.h, global scope
inline void AI_GetSmallAnimalAIParam(::gamecore::SmallAnimalAIParam* out, const float* sourcePos,
                                     const float* targetPos, const float* quat, const float* refVec1,
                                     const float* refVec2);  // ai/ai_util/small_animal_ai_param.h, global scope

namespace gamecore {
inline std::int32_t Kite_JudgeLeavePathPoint(std::uintptr_t work);  // ai/entity_judge_state_exit.h
inline std::int32_t AI_CheckPathPoint(std::int32_t objHandle, const std::uint8_t* point, float radius,
                                      float height);               // path/ai_path_work_update.h
inline void Kite_StartEventCheck(int32_t* work, int32_t eventId);  // ai/kite_ai.h
inline void Kite_EndEventCheck(KiteEventCheck* kiteWork);          // ai/kite_ai.h
inline int32_t Kite_CmpPathPoint(const int32_t* a, const int32_t* b);

inline std::int32_t Kite_JudgeParentedGround(::gamecore::KiteWork* work);   // ai/ai_state_velocity_handler.h
inline std::int32_t Kite_JudgeParentedSurf(::gamecore::KiteWork* work);     // ai/ai_state_velocity_handler.h
inline std::int32_t Kite_JudgeEnterNearPlayer(::gamecore::KiteWork* work);  // ai/ik_positioning_with_quaternion.h

// Exact port of Kite_JudgeModeEnter (RETAIL GAMECORE 0x401A44A8)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_JudgeModeEnter is hookable
inline void Kite_JudgeModeEnter(::gamecore::KiteWork* work) {
    AOM_MOD_HOOK(Kite_JudgeModeEnter, work);
    using namespace vu0;
    auto init = [work]() -> const ::gamecore::KiteEditWorkInitData* { return work->editWorkInitData.get(); };
    auto posOf = [](std::int32_t obj) {
        return reinterpret_cast<const float*>(static_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))
                ->posPtr.addr));
    };
    auto distSq = [](const vec4f& a, const vec4f& b) {
        const vec4f d = vsub(a, b);
        const vec4f sq = vmul(d, d);
        vec4f acc = sq;
        acc.x = vaddbc_y(sq, sq).x;
        acc.x = vaddbc_z(acc, sq).x;
        return acc.x;
    };
    std::int32_t* const eventCheck = &work->eventCheck.eventId;
    auto enter = [&](std::int32_t mode) {
        work->mode = mode;
        Kite_StartEventCheck(eventCheck, work->curPathPoint.pointIdx);
    };
    auto mayEnter = [&](std::int32_t next) {
        if (work->controlMode == kKiteCtrlDefault || work->wasPlayerParented != 0)
            return false;
        const float lean = work->curPointAIParam.dist;
        if (work->hasPathPoint != 0) {
            if (static_cast<std::uint32_t>(next - 2) >= 2 && next != ::gamecore::kKiteModeSpline5 &&
                next != ::gamecore::kKiteModeLand4 && next != ::gamecore::kKiteModeLand6)
                return false;
            if (work->isLeader != 0 && work->curPathPoint.pointIdx == work->landPointIdx)
                return false;
        } else if (lean < 0.0f ? -2.0f < lean : lean < 2.0f) {
            return false;
        }
        return !(init()->landArea < lean);
    };

    const std::int32_t self = ::kernel::isysGetThisSubThread();
    if (Kite_JudgeParentedGround(work) != 0) {
        work->mode = ::gamecore::kKiteModeParentedGround;
        Kite_StartEventCheck(eventCheck, 12);
    } else if (Kite_JudgeParentedSurf(work) != 0) {
        work->mode = ::gamecore::kKiteModeParentedSurf;
        Kite_StartEventCheck(eventCheck, 12);
    } else {
        bool tilt = false;
        if (static_cast<std::uint32_t>(work->mode - ::gamecore::kKiteModeParentedGround) < 2 &&
            work->playerParented == 0) {
            ::AI_GetSmallAnimalAIParam(&work->curPointAIParam, &work->curPathPoint.pos[0],
                                       posOf(::kernel::isysGetThisSubThread()), &work->invQuat[0],
                                       &work->forwardAxis[0], &work->forwardFlat[0]);
            const float y = work->curPointAIParam.dY;
            const float len = work->curPointAIParam.dist;
            if (y < 0.0f) {
                if (0.70710665f < ps2_div(-y, len))  // 0x3F3504F1
                    tilt = true;
            } else if (0.70710665f < ps2_div(y, len)) {
                tilt = true;
            }
            if (work->curPointAIParam.dirDot < 0.0f)
                tilt = true;
        }
        if (tilt) {
            work->mode = ::gamecore::kKiteModeTurn;
            Kite_StartEventCheck(eventCheck, 14);
        }
    }

    if (work->mode != ::gamecore::kKiteModeSelectNext || work->playerParented != 0 ||
        work->flockState == kKiteFlockOnPlayer)
        return;

    const std::int32_t next = work->curPathPoint.action;
    switch (next) {
    case ::gamecore::kKiteModePass: {
        const float reach = init()->passArea;
        const vec4f h = load(work->curPathPoint.pos);
        const vec4f goal = vmove_xyz(h, vadd(h, load(work->pathOfs)));
        if (distSq(load(posOf(self)), goal) < reach * reach)
            enter(work->curPathPoint.action);
        break;
    }
    case ::gamecore::kKiteModeCircle: {
        bool go;
        if (work->isLeader != 0)
            go = Kite_CmpPathPoint(reinterpret_cast<const int32_t*>(&work->curPathPoint),
                                   reinterpret_cast<const int32_t*>(&work->pendingPathPoint)) == 0;
        else
            go = work->kitePathWork.pointArrived != 0;
        if (go)
            enter(work->curPathPoint.action);
        break;
    }
    case ::gamecore::kKiteModeLand6:
        if (length3(vsub(load(work->curPathPoint.pos), load(work->playerAIParam.pos))) < init()->playerSlowDist) {
            work->mode = ::gamecore::kKiteModePassSlow;
            work->curPathPoint.pos[1] = posOf(self)[1];
            Kite_StartEventCheck(eventCheck, work->curPathPoint.pointIdx);
        } else if (mayEnter(next)) {
            enter(next);
        }
        break;
    case ::gamecore::kKiteModeLand2:
    case ::gamecore::kKiteModeSpline3:
    case ::gamecore::kKiteModeLand4:
    case ::gamecore::kKiteModeSpline5:
        if (mayEnter(next))
            enter(next);
        break;
    case ::gamecore::kKiteModeNearPlayer:
        if (Kite_JudgeEnterNearPlayer(work) != 0)
            enter(work->curPathPoint.action);
        break;
    case ::gamecore::kKiteModeSelectNext:
        work->mode = work->pendingPathPoint.action;
        break;
    default:
        break;
    }

    if (work->mode != ::gamecore::kKiteModeSelectNext)
        return;
    const float reach = init()->passArea + 10.0f;
    const float* const pos = posOf(::kernel::isysGetThisSubThread());
    if (work->animal.type == ::gamecore::kAnimalKiteAdvertise &&
        reach * reach < distSq(load(pos), load(work->curPathPoint.pos)))
        enter(11);
}

inline float AI_UpdateVelocity2(float current, float target, float deltaTime,
                                float maxAccelTime);  // ai/ai_util/velocity2_and_animal_layout.h
inline float AI_GetInterRatio(float value, float rangeMin, float rangeMax, float outMin, float outMax);
inline float AI_GetInterRatioOutCut(float value, float rangeMin, float rangeMax, float outMin, float outMax);
inline void AI_GetYRotQuaternion(float* outQuat, const float* dir);  // ai/ai_util/y_rot_quaternion.h
inline std::int32_t AI_UpdateVelocity(float target, float rate, float* current);

// Exact port of Kite_UpdateSwayOffset (RETAIL GAMECORE 0x401A4D48)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_UpdateSwayOffset is hookable
inline void Kite_UpdateSwayOffset(::gamecore::KiteWork* work) {
    AOM_MOD_HOOK(Kite_UpdateSwayOffset, work);
    using namespace vu0;
    auto absf = [](float v) { return v < 0.0f ? -v : v; };
    const float* const delta = &gcGlobal()->animeDelta;
    const ::gamecore::KiteEditWorkInitData* const init =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::KiteEditWorkInitData>(
            static_cast<std::uint32_t>(work->editWorkInitData.addr));
    // Re-roll a target: +-(2..3) with a random sign, or 0 on every other roll.
    auto reroll = [](std::int32_t on) {
        if (on == 0)
            return 0.0f;
        const float mag = ::kernel::iosGetRandom() + 2.0f;
        return ::kernel::iosGetRandom() - 0.5f < 0.0f ? -mag : mag;
    };

    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    float* const offset = &work->swayOffset[0];

    if (work->mode == ::gamecore::kKiteModeSway) {
        if (work->velXRerollPeriod < work->velXRerollTimer) {
            work->swayTargetVelX = reroll(work->velXRerollSign);
            reinterpret_cast<std::int32_t&>(work->velXRerollTimer) = 0;
            const float r = ::kernel::iosGetRandom();
            work->velXRerollSign = work->velXRerollSign == 0 ? 1 : 0;
            work->velXRerollPeriod = r * 0.5f + 1.0f;
        }

        alignas(16) float base[4];  // sp+32
        const vec4f pos = load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layout->posPtr.addr)));
        store(base, vadd_xyz(pos, load(offset)));
        alignas(16) float from[4];  // sp+48
        alignas(16) float to[4];    // sp+64
        std::memcpy(from, base, 16);
        std::memcpy(to, base, 16);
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
        alignas(16) float floor[4];  // sp+16
        if (hit != 0) {
            const float* const plane =
                reinterpret_cast<const float*>(::manager::GetCollisionDBPlane(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                    reinterpret_cast<std::uintptr_t>(::manager::GetGeometryPointerCollisionDB(
                        reinterpret_cast<::manager::GeometryPointer*>(collOut))))));
            if (0.70710665f < plane[1]) {  // 0x3F3504F1
                std::memcpy(floor, collOut + 64, 16);
                floorHit = true;
            }
        }
        if (floorHit && base[1] - floor[1] < init->pParentPathHeight) {
            work->swayTargetVelY = 2.0f;
        } else if (work->velYRerollPeriod < work->velYRerollTimer) {
            work->swayTargetVelY = reroll(work->velYRerollSign);
            reinterpret_cast<std::int32_t&>(work->velYRerollTimer) = 0;
            const float r = ::kernel::iosGetRandom();
            work->velYRerollSign = work->velYRerollSign == 0 ? 1 : 0;
            work->velYRerollPeriod = r * 1.5f;
        }
    }

    AI_UpdateVelocity(work->swayTargetVelX, 3.0f, &work->swayVelX);
    AI_UpdateVelocity(work->swayTargetVelY, 3.0f, &work->swayVelY);
    const float rateX = AI_GetInterRatioOutCut(absf(work->swayOffsetX), 0.0f, 3.0f, 3.0f, 1.0f);
    const float rateY = AI_GetInterRatioOutCut(absf(work->swayOffsetY), 0.0f, 3.0f, 3.0f, 1.0f);

    work->swayDriftX = work->swayDriftX + work->swayVelX * *delta;
    const float goalX = work->swayDriftX + work->swayCorrectionX;
    work->swayDriftY = work->swayDriftY + work->swayVelY * *delta;
    const float goalY = work->swayDriftY + work->swayCorrectionY;
    const float oldX = work->swayCorrectionX;
    const float oldY = work->swayCorrectionY;
    work->swayCorrectionX = AI_UpdateVelocity2(goalX, 0.0f, -work->swayOffsetX, rateX) - work->swayDriftX;
    work->swayCorrectionY = AI_UpdateVelocity2(goalY, 0.0f, -work->swayOffsetY, rateY) - work->swayDriftY;
    const float velX = ps2_div(work->swayCorrectionX - oldX, *delta);
    work->swayCorrectionVelX = velX;
    const float velY = ps2_div(work->swayCorrectionY - oldY, *delta);
    work->swayCorrectionVelY = velY;
    work->swayOffsetX = work->swayOffsetX + (work->swayCorrectionX + work->swayDriftX) * *delta;
    work->swayOffsetY = work->swayOffsetY + (work->swayCorrectionY + work->swayDriftY) * *delta;

    const float sumX = work->swayVelX + velX;
    const float sumY = work->swayVelY + velY;
    float tiltX = AI_GetInterRatio(absf(sumX), 0.0f, 2.0f, 0.0f, 0.785398126f);  // 0x3F490FDA
    if (sumX < 0.0f)
        tiltX = -tiltX;
    float tiltY = AI_GetInterRatio(absf(sumY), 0.0f, 2.0f, 0.0f, 0.785398126f);
    if (sumY < 0.0f)
        tiltY = -tiltY;
    const float damp =
        (1.0f - ps2_div(absf(tiltY), 0.785398126f)) * 0.200000048f + 0.799999952f;  // 0x3E4CCCD0, 0x3F4CCCCC
    const float bank = tiltX * damp;
    const float diff = bank - work->swayBank;
    AI_UpdateVelocity(bank, absf(diff) * 10.0f, &work->swayBank);

    alignas(16) float local8A0[4] = {0.0f, 0.0f, 0.0f, 1.0f};  // sp+48, vf0
    local8A0[0] = work->swayOffsetX;
    alignas(16) float q[4];  // sp+64
    AI_GetYRotQuaternion(q, ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layout->quatPtr.addr)));
    store(offset, quat_matrix_mul(load(q), load(local8A0)));
    work->swayOffset[1] = work->swayOffsetY;
}

inline float AI_GetRandomRange(float minVal, float maxVal);                   // ai/ai_util/velocity.h
inline int AI_GetSideSignalFromDirLev(const float* dir, const float* level);  // ai/ai_util/ai_geometry_queries.h

// Exact port of Kite_StartMode (RETAIL GAMECORE 0x401A5360)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_StartMode is hookable
inline void Kite_StartMode(::gamecore::KiteWork* work) {
    AOM_MOD_HOOK(Kite_StartMode, work);
    using namespace vu0;
    auto init = [work]() -> const ::gamecore::KiteEditWorkInitData* { return work->editWorkInitData.get(); };
    auto selfPos = []() {
        return reinterpret_cast<float*>(static_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())))
                ->posPtr.addr));
    };

    if (work->prevMode == work->mode)
        return;
    reinterpret_cast<std::int32_t&>(work->modeTimer) = 0;
    work->hasPathPoint = 1;
    store(work->rerollPeriods, VF00);
    store(work->rerollTimers, VF00);

    switch (static_cast<std::uint32_t>(work->mode)) {
    case ::gamecore::kKiteModePass:
    case ::gamecore::kKiteModePassSlow: {
        const float* const pos = selfPos();
        work->modeStartGoalDist = work->goalAIParam.dist;
        std::memcpy(work->modeStartPos, pos, 16);
        reinterpret_cast<std::int32_t&>(work->modeDuration) = 0;
        alignas(16) float a[4];  // sp+0
        alignas(16) float b[4];  // sp+16
        store(a, vsub(load(work->goalFromPos), load(work->goalPos)));
        store(b, vsub(load(work->goalNextPos), load(work->goalPos)));
        a[1] = 0.0f;
        b[1] = 0.0f;
        store(a, normalize3(load(a)));
        store(b, normalize3(load(b)));
        const float cosTurn = dot3(load(a), load(b));
        alignas(16) float q[4];  // sp+32
        ::kernel::GetDifferencialQuaternionWithNoRegularize(q, ::ZUnitVector, a, ::YUnitVector);
        store(b, quat_matrix_mul(load(q), load(b)));
        float turn = 3.14159250f - ::kernel::iosGetACosfExact(cosTurn);  // 0x40490FDA
        if (b[0] < 0.0f)
            turn = -turn;
        work->goalCornerAngle = turn;
        return;
    }
    case ::gamecore::kKiteModeCircle: {
        const ::gamecore::KiteEditWorkInitData* const in = init();
        const float hi = in->circleRadius + in->circleRRange;
        const float lo = in->circleRadius - in->circleRRange;
        const float r = ::kernel::iosGetRandom();
        const ::gamecore::KiteEditWorkInitData* const in2 = init();
        work->modeDuration = in2->circleTimeBase + in2->circleTimeRand * r;
        std::memcpy(work->pathOfs, ::ZeroVector, 16);
        if (work->isLeader != 0) {
            work->randomVel[0] = in2->circleRadius;
            return;
        }
        work->randomVel[0] = AI_GetRandomRange(lo, hi);
        const float spread = init()->flyHeightRange;
        work->pathOfs[1] = AI_GetRandomRange(-spread, spread);
        return;
    }
    case ::gamecore::kKiteModeLand2:
    case ::gamecore::kKiteModeLand4:
    case ::gamecore::kKiteModeLand6:
        work->modeDuration = 10.0f;
        std::memcpy(work->pathOfs, ::ZeroVector, 16);
        return;
    case ::gamecore::kKiteModeSpline3:
    case ::gamecore::kKiteModeSpline5:
        work->modeDuration = 3.0f;
        std::memcpy(work->pathOfs, ::ZeroVector, 16);
        return;
    case ::gamecore::kKiteModeNearPlayer: {
        alignas(16) float dir[4];  // sp+0
        dir[0] = ::kernel::iosGetRandom() * 2.0f - 1.0f;
        dir[1] = 0.0f;
        dir[2] = ::kernel::iosGetRandom() * 2.0f - 1.0f;
        dir[3] = 0.0f;
        store(work->randomDir, normalize3(load(dir)));
        const float range = work->playerSpeed;
        std::memcpy(work->modeGoalFromPos, work->prevPathPoint.pos, 16);
        work->subState = ::gamecore::kKiteNearCircle;
        work->smoothedPlayerSpeed = range;
        std::memcpy(work->modeGoalPos, work->curPathPoint.pos, 16);
        std::memcpy(work->modeGoalNextPos, work->playerAIParam.pos, 16);
        work->prevSubState = 0;
        work->approachDone = 0;
        reinterpret_cast<std::int32_t&>(work->approachTime) = 0;
        reinterpret_cast<std::int32_t&>(work->circleTime) = 0;
        work->randomVel[0] = init()->circleRadius;
        return;
    }
    case ::gamecore::kKiteModeRest: {
        const float r = ::kernel::iosGetRandom();
        work->modeDuration = init()->restTimeBase + init()->restTimeRand * r;
        work->rerollPeriods[3] = ::kernel::iosGetRandom();
        return;
    }
    case ::gamecore::kKiteModeSelectNext:
        reinterpret_cast<std::int32_t&>(work->modeDuration) = 0;
        std::memcpy(work->goalPos, selfPos(), 16);
        return;
    case ::gamecore::kKiteModeSway:
        reinterpret_cast<std::int32_t&>(work->swayTargetVelY) = 0;
        reinterpret_cast<std::int32_t&>(work->swayTargetVelX) = 0;
        reinterpret_cast<std::int32_t&>(work->velYRerollTimer) = 0;
        reinterpret_cast<std::int32_t&>(work->velXRerollTimer) = 0;
        reinterpret_cast<std::int32_t&>(work->velYRerollPeriod) = 0;
        reinterpret_cast<std::int32_t&>(work->velXRerollPeriod) = 0;
        work->velYRerollSign = 1;
        work->velXRerollSign = 1;
        return;
    case ::gamecore::kKiteModeParentedGround:
        reinterpret_cast<std::int32_t&>(work->modeDuration) = 0;
        return;
    case ::gamecore::kKiteModeParentedSurf: {
        const float* const pos = selfPos();
        reinterpret_cast<std::int32_t&>(work->goalRiseVelocity) = 0;
        reinterpret_cast<std::int32_t&>(work->goalRise) = 0;
        work->goalLowY = pos[1];
        return;
    }
    case ::gamecore::kKiteModeTurn: {
        const float* const pos = selfPos();
        const float drop = (work->curPathPoint.pos[1] - pos[1]) * 0.5f;
        float climb = drop < 0.0f ? -20.0f : 20.0f;
        float reach = work->curPointAIParam.distXZ;
        if (40.0f < reach)
            reach = 40.0f;
        float turn = ::kernel::iosGetACosfExact(ps2_div(reach * reach, reach * 40.0f));
        const float facing = work->curPointAIParam.dirXZDot;
        if (facing < 0.0f ? -0.98999995f < facing : facing < 0.98999995f)  // 0xBF7D70A3, 0x3F7D70A3
            turn = turn * static_cast<float>(
                              AI_GetSideSignalFromDirLev(&work->forwardFlat[0], &work->curPointAIParam.dirXZ[0]));
        const float absClimb = climb < 0.0f ? -climb : climb;
        if (drop < 0.0f ? -drop < absClimb : drop < absClimb) {
            const float absDrop = drop < 0.0f ? -drop : drop;
            climb = climb < 0.0f ? -absDrop : absDrop;
        }
        alignas(16) float off[4];  // sp+16
        store(off, vmulbc_x(load(work->forwardFlat), qmtc2(20.0f)));
        off[1] = off[1] + climb;
        ::kernel::Mat4 rot;
        ::kernel::iosRotMatrixY(rot, turn);
        const vec4f o = mat4_mul_vec4(load(rot.m[0]), load(rot.m[1]), load(rot.m[2]), load(rot.m[3]), load(off));
        store(work->goalPos, vadd_xyz(load(pos), o));
        std::memcpy(work->goalFromPos, pos, 16);
        return;
    }
    default:
        reinterpret_cast<std::int32_t&>(work->modeDuration) = 0;
        return;
    }
}

// Exact port of Kite_JudgeModeEnd (RETAIL GAMECORE 0x401A4B58)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_JudgeModeEnd is hookable
inline void Kite_JudgeModeEnd(std::uint8_t* work) {
    AOM_MOD_HOOK(Kite_JudgeModeEnd, work);
    ::gamecore::KiteWork* const workObj = reinterpret_cast<::gamecore::KiteWork*>(work);
    using namespace vu0;
    std::int32_t* const mode = &workObj->mode;
    const std::int32_t cur = workObj->prevMode;
    if (cur != *mode)
        return;
    bool done = false;
    switch (cur) {
    case ::gamecore::kKiteModePass:
    case ::gamecore::kKiteModePassSlow:
        done = Kite_CmpPathPoint(reinterpret_cast<const int32_t*>(&workObj->curPathPoint),
                                 reinterpret_cast<const int32_t*>(&workObj->pendingPathPoint)) == 0;
        break;
    case ::gamecore::kKiteModeCircle:
        done = ::validateHangPointGeometry(workObj) != 0;
        break;
    case ::gamecore::kKiteModeLand2:
    case ::gamecore::kKiteModeLand4:
    case ::gamecore::kKiteModeLand6:
        if (workObj->controlMode != kKiteCtrlDefault)
            return;
        *mode = ::gamecore::kKiteModeRest;
        Kite_StartEventCheck(&workObj->eventCheck.eventId, workObj->curPathPoint.pointIdx);
        return;
    case ::gamecore::kKiteModeSpline3:
    case ::gamecore::kKiteModeSpline5:
        done = workObj->splineDuration <= workObj->moveStateTime && workObj->moveRequest == kKiteMovePerch;
        break;
    case ::gamecore::kKiteModeNearPlayer:
        done = workObj->approachDone != 0;
        break;
    case ::gamecore::kKiteModeRest:
        done = Kite_JudgeLeavePathPoint(reinterpret_cast<std::uintptr_t>(work)) != 0;
        break;
    case ::gamecore::kKiteModeSway: {
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
        const ::gamecore::KiteEditWorkInitData* const init =
            ::kernel::ps2mem::ps2ptr<const ::gamecore::KiteEditWorkInitData>(
                static_cast<std::uint32_t>(workObj->editWorkInitData.addr));
        const float reach = init->passArea + 10.0f;
        vec4f d = vsub(load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layout->posPtr.addr))),
                       load(workObj->curPathPoint.pos));
        const vec4f sq = vmul(d, d);
        vec4f acc = sq;
        acc.x = vaddbc_y(sq, sq).x;
        acc.x = vaddbc_z(acc, sq).x;
        done = acc.x < reach * reach;
        break;
    }
    case ::gamecore::kKiteModeParentedGround:
    case ::gamecore::kKiteModeParentedSurf:
        done = workObj->playerParented == 0;
        break;
    case ::gamecore::kKiteModeTurn: {
        const ::gamecore::KiteEditWorkInitData* const init =
            ::kernel::ps2mem::ps2ptr<const ::gamecore::KiteEditWorkInitData>(
                static_cast<std::uint32_t>(workObj->editWorkInitData.addr));
        done =
            AI_CheckPathPoint(::kernel::isysGetThisSubThread(), reinterpret_cast<std::uint8_t*>(&workObj->goalPos[0]),
                              init->pathCheckRadius, init->pathCheckHeight) != 0;
        break;
    }
    default:
        return;
    }
    if (!done)
        return;
    *mode = ::gamecore::kKiteModeSelectNext;
    Kite_EndEventCheck(&workObj->eventCheck);
}
inline void AI_GetRandomVelocity(float minVel, float maxVel, float scale, float duration, float* outVel, float* timer,
                                 float* elapsed);  // ai/ai_util/velocity.h
inline void Kite_SetPathOfs(::gamecore::KitePathWork* kiteWork,
                            const float* pathOfs);  // wildlife/small_kite_special_path.h
inline void Kite_SetSpecialPathLayout(float radius, float halfHeight, ::gamecore::KitePathWork* kitePathWork,
                                      const float* pos);
inline void Kite_GetPassageWork(int32_t obj, uint8_t* pathWork, ::gamecore::KitePathWork* kiteWork,
                                ::gamecore::KitePathWork* dest,
                                bool flag);  // ai/kite_path_work.h

// Exact port of Kite_UpdateMode (RETAIL GAMECORE 0x401A5998)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_UpdateMode is hookable
inline void Kite_UpdateMode(::gamecore::KiteWork* work) {
    AOM_MOD_HOOK(Kite_UpdateMode, work);
    using namespace vu0;
    auto self = []() { return ::kernel::isysGetThisSubThread(); };
    work->landPointIdx = -1;
    switch (static_cast<std::uint32_t>(work->mode)) {
    case ::gamecore::kKiteModeCircle:
        if (work->isLeader == 0) {
            const float spread = ::kernel::ps2mem::ps2ptr<const ::gamecore::KiteEditWorkInitData>(
                                     static_cast<std::uint32_t>(work->editWorkInitData.addr))
                                     ->groupArea;
            AI_GetRandomVelocity(-spread, spread, 1.0f, 5.0f, &work->pathOfs[1], &work->rerollPeriods[1],
                                 &work->rerollTimers[1]);
        }
        break;
    case ::gamecore::kKiteModeLand2:
    case ::gamecore::kKiteModeLand4:
    case ::gamecore::kKiteModeLand6:
        if (work->controlMode != kKiteCtrlDefault)
            reinterpret_cast<std::int32_t&>(work->modeTimer) = 0;
        break;
    case ::gamecore::kKiteModeParentedSurf: {
        ::manager::CharacterClass* const chara =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(self())));
        if (chara->keepColHit != 0)
            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                reinterpret_cast<std::uint8_t*>(
                    static_cast<std::uintptr_t>(static_cast<std::uint32_t>(work->playerObj))),
                static_cast<int>(::kernel::xff_import::importedRecordField(
                    "ScriptCtrlDef_SCRPlayerAnimalLandHit", offsetof(::gamecore::ScriptCtrlDef, statusBit))));
        reinterpret_cast<std::int32_t&>(work->landTime) = 0;
        work->landPointIdx = work->curPathPoint.pointIdx;
        break;
    }
    case ::gamecore::kKiteModeParentedGround:
        reinterpret_cast<std::int32_t&>(work->landTime) = 0;
        work->landPointIdx = work->curPathPoint.pointIdx;
        break;
    case ::gamecore::kKiteModeSelectNext:
        if (work->isLeader != 0) {
            alignas(16) float a[4];  // sp+0
            alignas(16) float b[4];  // sp+16
            store(a, vsub(load(work->goalPos), load(work->goalFromPos)));
            store(b, vsub(load(work->goalNextPos), load(work->goalPos)));
            a[1] = 0.0f;
            b[1] = 0.0f;
            store(a, normalize3(load(a)));
            store(b, normalize3(load(b)));
            alignas(16) float q[4];  // sp+32
            ::kernel::GetDifferencialQuaternionWithNoRegularize(q, ::ZUnitVector, a, ::YUnitVector);
            store(b, quat_matrix_mul(load(q), load(b)));
            work->circleSide = 0.0f < b[0] ? -1 : 1;
        } else {
            const std::uintptr_t leader = static_cast<std::uint32_t>(static_cast<std::int32_t>(work->leaderWork.addr));
            ::gamecore::KiteWork* const leaderObj = reinterpret_cast<::gamecore::KiteWork*>(leader);
            if (leader != 0)
                work->circleSide = leaderObj->circleSide;
        }
        break;
    default:
        break;
    }

    if (work->animal.type == ::gamecore::kAnimalKiteAdvertise)
        Kite_UpdateSwayOffset(work);
    ::manager::CharacterClass* const chara =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(self())));
    std::int8_t* const flag = &chara->clothUpdateDisable;
    if (static_cast<std::uint32_t>(work->mode - ::gamecore::kKiteModeParentedGround) >= 2 && work->landTime < 1.0f)
        *flag = 1;
    else
        *flag = work->moveRequest < kKiteMoveDeath ? 0 : 1;
}

// Exact port of Kite_UpdatePathAndMode (RETAIL GAMECORE 0x401A5C58)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_UpdatePathAndMode is hookable
inline void Kite_UpdatePathAndMode(std::uint8_t* work) {
    AOM_MOD_HOOK(Kite_UpdatePathAndMode, work);
    ::gamecore::KiteWork* const workObj = reinterpret_cast<::gamecore::KiteWork*>(work);
    auto cmp = [work](int a, int b) {
        return Kite_CmpPathPoint(reinterpret_cast<const int32_t*>(work + a),
                                 reinterpret_cast<const int32_t*>(work + b));
    };
    std::uint8_t* const kitePathWork = reinterpret_cast<std::uint8_t*>(&workObj->kitePathWork);
    ::gamecore::KitePathWork* const kitePathWorkObj = reinterpret_cast<::gamecore::KitePathWork*>(kitePathWork);
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    Kite_SetPathOfs(kitePathWorkObj, &workObj->pathOfs[0]);

    if (workObj->animal.type == ::gamecore::kAnimalKiteSpecial) {
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(workObj->playerObj)));
        alignas(16) float pos[4];  // sp+0
        std::memcpy(pos, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(layout->posPtr.addr)), 16);
        pos[1] = pos[1] + 20.0f;
        Kite_SetSpecialPathLayout(80.0f, 5.0f, kitePathWorkObj, pos);
        if (workObj->mode == ::gamecore::kKiteModeNearPlayer)
            workObj->kitePathWork.leaderArrived = 1;
    }

    if (workObj->isLeader != 0 || workObj->flockState == kKiteFlockOnPlayer) {
        Kite_GetPassageWork(self,
                            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(
                                static_cast<std::uint32_t>(static_cast<std::int32_t>(workObj->userPathWork.addr)))),
                            kitePathWorkObj, kitePathWorkObj, true);
    } else {
        ::gamecore::KiteWork* const leader =
            ::kernel::ps2mem::ps2ptr<::gamecore::KiteWork>(static_cast<std::uint32_t>(workObj->leaderWork.addr));
        std::memcpy(&workObj->kitePathWork.childPoints[4], &leader->curPathPoint, 0x20);
        std::memcpy(&workObj->kitePathWork.childPoints[5], &leader->nextPathPoint, 0x20);
        Kite_GetPassageWork(self,
                            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(leader->userPathWork.addr)),
                            &leader->kitePathWork, kitePathWorkObj, false);
    }

    if (workObj->kitePathWork.childPoints[1].pointIdx != -1)
        std::memcpy(&workObj->pendingNextPathPoint, &workObj->kitePathWork.childPoints[1], 0x20);
    if (workObj->kitePathWork.childPoints[0].pointIdx == -1) {
        workObj->curPathPoint.action = 0;
        workObj->hasPathPoint = 0;
        return;
    }
    workObj->hasPathPoint = 1;
    std::memcpy(&workObj->pendingPathPoint, &workObj->kitePathWork.childPoints[0], 0x20);
    Kite_JudgeModeEnter(workObj);
    Kite_JudgeModeEnd(work);
    Kite_StartMode(workObj);
    Kite_UpdateMode(workObj);

    const std::int32_t mode = workObj->mode;
    if (mode == ::gamecore::kKiteModeSelectNext || mode == ::gamecore::kKiteModeParentedGround ||
        mode == ::gamecore::kKiteModeParentedSurf || mode == ::gamecore::kKiteModeSway) {
        if (cmp(0x600, 0x620) == 0) {
            std::memcpy(&workObj->prevPathPoint, &workObj->curPathPoint, 0x20);
            workObj->useRandomGoalPos = 0;
        }
        std::memcpy(&workObj->curPathPoint, &workObj->pendingPathPoint, 0x20);
        std::memcpy(&workObj->nextPathPoint, &workObj->pendingNextPathPoint, 0x20);
    }
    if (cmp(0x600, 0x620) == 0)
        return;
    if (cmp(0x640, 0x660) != 0)
        return;
    std::memcpy(&workObj->nextPathPoint, &workObj->pendingNextPathPoint, 0x20);
}
}  // namespace gamecore

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}

namespace gamecore {
inline void Kite_UpdateNearPlayerGoal(std::uint8_t* work, std::uint8_t* rec);  // ai/edge_hang_geometry.h
inline void Kite_GetPathSegmentGoal(::gamecore::KiteWork* work, float* out, const float* target,
                                    float lift);  // ai/ik_positioning_with_quaternion.h
}  // namespace gamecore

// Exact port of updateEntityMovementCollision (RETAIL GAMECORE 0x401A6930)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40196A08 -- kite work offsets; retail mode arms (7, 9 wander, 12 ground, 13 surf), no collision-proc flag
// UPGRADED: mods -- updateEntityMovementCollision is hookable
inline void updateEntityMovementCollision(std::uintptr_t work) {
    AOM_MOD_HOOK(updateEntityMovementCollision, work);
    using namespace vu0;
    namespace xi = ::kernel::xff_import;
    std::uint8_t* const kiteBytes = reinterpret_cast<std::uint8_t*>(work);
    ::gamecore::KiteWork* const kite = reinterpret_cast<::gamecore::KiteWork*>(kiteBytes);
    auto init = [kite]() {
        return ::kernel::ps2mem::ps2ptr<const ::gamecore::KiteEditWorkInitData>(
            static_cast<std::uint32_t>(static_cast<std::int32_t>(kite->editWorkInitData.addr)));
    };
    auto posOf = [](std::uint8_t* lay) {
        return ::kernel::ps2mem::ps2ptr<std::uint8_t>(reinterpret_cast<::manager::LayoutClass*>(lay)->posPtr.addr);
    };
    auto addXyz = [kiteBytes](std::uint32_t dst, std::uint32_t a, std::uint32_t b) {
        store(kiteBytes + dst, vadd_xyz(load(kiteBytes + a), load(kiteBytes + b)));
    };
    // The sect-8 cell 0x4023235C holds 0x7F7FFFFF.
    const float kNoGroundY = 3.40282347e+38f;
    const float kSlopeCos = 0.70710665f;  // 0x3F3504F1
    const std::int32_t kJudgeParams =
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup));  // gcGlobalVar+0x230
    const float* const dtCell = &gcGlobal()->animeDelta;

    const std::int32_t self = ::kernel::isysGetThisSubThread();
    uint8_t* const other = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(kite->playerObj))));
    ::manager::LayoutClass* const selfLayoutObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
    uint8_t* const selfLayout = reinterpret_cast<uint8_t*>(selfLayoutObj);
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));

    // Six sect=0 DATA imports, each read once through the patched pair.
    const std::uint32_t mode = cc->controlMode;
    std::int32_t ctrl;
    if (mode == xi::rd32(xi::resolveImport("ControlMode_KITE_DEFAULT"))) {
        ctrl = ::gamecore::kKiteCtrlDefault;
    } else if (mode == xi::rd32(xi::resolveImport("ControlMode_KITE_TAKEOFF"))) {
        ctrl = ::gamecore::kKiteCtrlTakeoff;
    } else if (mode == xi::rd32(xi::resolveImport("ControlMode_KITE_FLY"))) {
        ctrl = ::gamecore::kKiteCtrlFly;
    } else if (mode == xi::rd32(xi::resolveImport("ControlMode_KITE_SURFING"))) {
        ctrl = ::gamecore::kKiteCtrlSurfing;
    } else if (mode == xi::rd32(xi::resolveImport("ControlMode_KITE_LANDING"))) {
        ctrl = ::gamecore::kKiteCtrlLanding;
    } else {
        ctrl = (mode ^ xi::rd32(xi::resolveImport("ControlMode_KITE_DEATH"))) != 0 ? ::gamecore::kKiteCtrlDefault
                                                                                   : ::gamecore::kKiteCtrlDeath;
    }
    kite->controlMode = ctrl;

    // +0x230 = the layout quaternion's matrix times ZUnitVector; +0x240 its flattened unit copy.
    std::uint8_t* const fwd = reinterpret_cast<std::uint8_t*>(&kite->forwardAxis[0]);
    const vec4f quatSelf = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(selfLayoutObj->quatPtr.addr));
    store(fwd, quat_matrix_mul(quatSelf, load(::ZUnitVector)));
    std::uint8_t* const fwdFlat = reinterpret_cast<std::uint8_t*>(&kite->forwardFlat[0]);
    std::memcpy(fwdFlat, fwd, 16);
    reinterpret_cast<std::int32_t&>(kite->forwardFlat[1]) = 0;
    store(fwdFlat, normalize3(load(fwdFlat)));

    // +0x250 = the conjugate of the layout quaternion (`vsubbc.x.w` makes x = 0 - 1, which scales xyz).
    std::uint8_t* const conj = reinterpret_cast<std::uint8_t*>(&kite->invQuat[0]);
    {
        const vec4f q = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(selfLayoutObj->quatPtr.addr));
        store(conj, vmulbc_xyz_x(q, vsubbc_w(VF00, VF00)));
    }

    // +0x340 = (target pos - +0x330) / dt (xyz from the difference, w from the target).
    std::uint8_t* const dir = reinterpret_cast<std::uint8_t*>(&kite->playerVelocity[0]);
    store(dir, vmove_xyz(load(posOf(other)), vsub(load(posOf(other)), load(kite->playerPrevPos))));
    const float dt = *dtCell;
    if (0.0f < dt) {
        store(dir, vmulbc_x(load(dir), qmtc2(::vu0::ps2_div(1.0f, dt))));
    } else {
        store(dir, VF00);
    }
    {
        const vec4f v = load(dir);
        const float len = vsqrt(dot3(v, v));
        kite->playerSpeed = len;
        if (50.0f < len) {
            store(dir, VF00);
            reinterpret_cast<std::int32_t&>(kite->playerSpeed) = 0;
        }
    }

    ::gamecore::Kite_UpdatePathAndMode(kiteBytes);

    alignas(16) float curPointPos[4];
    const std::int32_t mode2 = kite->mode;
    bool commonOffsets = false;
    if (mode2 == ::gamecore::kKiteModeNearPlayer) {
        std::uint8_t* const block7E0 = kite->bytes7E0;
        ::gamecore::AI_UpdateVelocity(kite->playerSpeed, 5.0f, &kite->smoothedPlayerSpeed);
        ::Kite_UpdateNearPlayerState(kite, reinterpret_cast<float*>(block7E0));
        ::computeEntityApproachState(kiteBytes, block7E0);
        ::gamecore::Kite_UpdateNearPlayerGoal(kiteBytes, block7E0);
        std::memcpy(kite->goalPos, kite->modeGoalPos, 16);
        std::memcpy(kite->goalFromPos, kite->modeGoalFromPos, 16);
        std::memcpy(kite->goalNextPos, kite->modeGoalNextPos, 16);
    } else if (mode2 == ::gamecore::kKiteModeSelectNext && kite->isLeader == 0 &&
               kite->flockState != ::gamecore::kKiteFlockOnPlayer) {
        const std::int32_t me = ::kernel::isysGetThisSubThread();
        if (::gamecore::AI_CheckPathPoint(me, reinterpret_cast<std::uint8_t*>(&kite->goalPos[0]), 5.0f, 100.0f) != 0) {
            // A new random wander offset +0x5D0 (the old one kept at +0x5E0) scaled by record +0x14.
            float lift = ::kernel::iosGetRandom() * 10.0f;
            std::memcpy(kite->prevPathOfs, kite->pathOfs, 16);
            lift = lift + 10.0f;
            kite->pathOfs[0] = ::kernel::iosGetRandom();
            kite->pathOfs[1] = ::kernel::iosGetRandom();
            kite->pathOfs[2] = ::kernel::iosGetRandom();
            store(kite->pathOfs, vmulbc_x(load(kite->pathOfs), qmtc2(2.0f)));
            store(kite->pathOfs, vmove_xyz(load(kite->pathOfs), vsub(load(kite->pathOfs), load(::All1Vector))));
            store(kite->pathOfs, normalize3(load(kite->pathOfs)));
            store(kite->pathOfs, vmulbc_x(load(kite->pathOfs), qmtc2(init()->groupArea)));
            const float r5 = ::kernel::iosGetRandom();
            uint8_t* const lay = reinterpret_cast<uint8_t*>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(me))));
            kite->pathOfs[3] = r5;
            std::memcpy(kite->goalFromPos, posOf(lay), 16);
            ::gamecore::Kite_GetPathSegmentGoal(kite, &kite->goalPos[0], &kite->pathOfs[0], lift);
            addXyz(0x5b0, 0x640, 0x5d0);
            reinterpret_cast<std::int32_t&>(kite->pathOfsTime) = 0;
            kite->unused_2A0 = 3.0f;
        }
    } else if (mode2 == ::gamecore::kKiteModePass || mode2 == ::gamecore::kKiteModePassSlow) {
        addXyz(0x590, 0x600, 0x5d0);
        addXyz(0x5a0, 0x680, 0x5e0);
        addXyz(0x5b0, 0x640, 0x5d0);
        const std::int32_t me = ::kernel::isysGetThisSubThread();
        float reach = kite->modeStartGoalDist * 0.5f;
        uint8_t* const lay = reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(me))));
        reach = reach * reach;
        const vec4f dd = vmul(vsub(load(kite->goalPos), load(posOf(lay))), vsub(load(kite->goalPos), load(posOf(lay))));
        const float distSq = vaddbc_z(vaddbc_y(dd, dd), dd).x;
        if (!(distSq <= reach))
            ::computeBeamProjection(&kite->goalPos[0], &kite->goalFromPos[0],
                                    reinterpret_cast<std::uint8_t*>(&kite->modeStartPos[0]),
                                    reinterpret_cast<std::uint8_t*>(&kite->goalPos[0]),
                                    reinterpret_cast<std::uint8_t*>(&kite->goalNextPos[0]));
    } else if (mode2 == ::gamecore::kKiteModeParentedGround) {
        addXyz(0x590, 0x600, 0x5d0);
        addXyz(0x5a0, 0x680, 0x5e0);
        addXyz(0x5b0, 0x640, 0x5d0);
        if (0.0f < init()->pParentPathHeight) {
            if (kite->groundYValid == 0) {
                // Drop a ray from the self position by record +0xF8 for the ground height +0x7A0.
                uint8_t* const lay = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread()))));
                alignas(16) float defaultHit[4];
                std::memset(defaultHit, 0, sizeof(defaultHit));
                defaultHit[1] = kite->groundY;
                alignas(16) float hitPos[4];
                std::memcpy(hitPos, defaultHit, 16);
                alignas(16) float rayFrom[4];
                alignas(16) float rayTo[4];
                std::memcpy(rayTo, posOf(lay), 16);
                std::memcpy(rayFrom, rayTo, 16);
                rayTo[1] = rayTo[1] - init()->pParentColCheckLength;
                // Low-4GB arena: GetGeometryPointerCollisionDB takes it as a word.
                static thread_local const std::uintptr_t s_sp144 = ::kernel::ps2mem::createPartition(0x50, 0x10);
                std::uint8_t* const clipRecord = reinterpret_cast<std::uint8_t*>(s_sp144);
                bool landed = false;
                if (::manager::ClipCollisionDirectCallBack(
                        reinterpret_cast<std::int32_t*>(clipRecord), rayFrom, rayTo, kJudgeParams,
                        reinterpret_cast<std::int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeNotCharaObjFunc), nullptr,
                        nullptr, reinterpret_cast<std::int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeColAttrFunc),
                        nullptr) != 0 &&
                    kSlopeCos < reinterpret_cast<const float*>(
                                    ::manager::GetCollisionDBPlane(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                        reinterpret_cast<std::uintptr_t>(::manager::GetGeometryPointerCollisionDB(
                                            reinterpret_cast<::manager::GeometryPointer*>(clipRecord))))))[1]) {
                    std::memcpy(hitPos, clipRecord + 0x40, 16);
                    landed = true;
                }
                if (landed)
                    kite->groundY = hitPos[1];
                kite->groundYValid = 1;
            }
            const float ground = kite->groundY;
            const std::int32_t me = ::kernel::isysGetThisSubThread();
            ::manager::CharacterClass* const cc2Obj =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(me)));
            ::manager::CharacterClass* const cc2 = cc2Obj;
            uint8_t* const lay2 = reinterpret_cast<uint8_t*>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(me))));
            if (cc2Obj->keepColHit != 0 &&
                reinterpret_cast<const float*>(::manager::GetCollisionDBPlane(
                    reinterpret_cast<std::uint8_t*>(&cc2->keepColHitObject)))[1] < kSlopeCos) {
                reinterpret_cast<std::int32_t&>(kite->velocity[1]) = 0;
                if (kite->heightCapLatched == 0)
                    kite->heightCap = *reinterpret_cast<const float*>(posOf(lay2) + 4);
                kite->heightCapLatched = 1;
            } else {
                kite->heightCapLatched = 0;
                kite->heightCap = kNoGroundY;
            }
            const float selfY = *reinterpret_cast<const float*>(posOf(selfLayout) + 4);
            float y = ground + init()->pParentPathHeight;
            const float maxDrop = init()->pParentLineAreaVer * 0.7f;  // 0x3F333333
            if (maxDrop < selfY - y)
                y = selfY - maxDrop;
            kite->goalNextPos[1] = y;
            kite->goalFromPos[1] = y;
            kite->goalPos[1] = y;
        }
    } else if (mode2 == ::gamecore::kKiteModeParentedSurf) {
        addXyz(0x590, 0x600, 0x5d0);
        addXyz(0x5a0, 0x680, 0x5e0);
        addXyz(0x5b0, 0x640, 0x5d0);
        // Project the self position onto the +0x600 -> +0x680 hop and take the path height there.
        alignas(16) float flatSelf[4], flatCur[4], flatPrev[4], perpHit[4];
        std::memcpy(flatSelf, posOf(selfLayout), 16);
        std::memcpy(flatPrev, kite->prevPathPoint.pos, 16);
        std::memcpy(flatCur, kite->curPathPoint.pos, 16);
        flatSelf[1] = 0.0f;
        flatCur[1] = 0.0f;
        flatPrev[1] = 0.0f;
        ::gamecore::AI_GetHitPosPerpendicular(perpHit, flatSelf, flatCur, flatPrev, 1);
        const vec4f dAB = vsub(load(flatCur), load(flatPrev));
        const float segLen = vsqrt(dot3(dAB, dAB));
        const vec4f dCB = vsub(load(perpHit), load(flatPrev));
        const float hitAlong = vsqrt(dot3(dCB, dCB));
        const float h =
            ::gamecore::AI_GetInterRatio(hitAlong, 0.0f, segLen, kite->prevPathPoint.pos[1], kite->curPathPoint.pos[1]);
        if (h < kite->goalLowY)
            kite->goalLowY = h;
        if (0.0f < init()->pParentPathHeight) {
            const float low = kite->goalLowY;
            kite->goalNextPos[1] = low;
            kite->goalFromPos[1] = low;
            kite->goalPos[1] = low;
        }
        float rate = init()->sinkAccel;
        const float target = -init()->sinkSpeed;
        if (rate < 0.0f)
            rate = -rate;
        ::gamecore::AI_UpdateVelocity(target, rate, &kite->goalRiseVelocity);
        const float rise = kite->goalRise + kite->goalRiseVelocity * *dtCell;
        kite->goalRise = rise;
        kite->goalNextPos[1] = kite->goalNextPos[1] + rise;
        kite->goalFromPos[1] = kite->goalFromPos[1] + rise;
        kite->goalPos[1] = kite->goalPos[1] + rise;
    } else if (mode2 == ::gamecore::kKiteModeTurn) {
    } else {
        commonOffsets = true;
    }
    if (commonOffsets) {
        addXyz(0x590, 0x600, 0x5d0);
        addXyz(0x5a0, 0x680, 0x5e0);
        addXyz(0x5b0, 0x640, 0x5d0);
    }

    store(curPointPos, vadd_xyz(load(kite->curPathPoint.pos), load(kite->pathOfs)));
    if (!(kite->playerParented != 0 && 0.0f < init()->pParentPathHeight)) {
        if (kite->animal.type != ::gamecore::kAnimalKiteAdvertise)
            kite->heightCapLatched = 0;
        kite->heightCap = kNoGroundY;
    }

    alignas(16) float goalTarget[4];
    std::memcpy(goalTarget, kite->goalPos, 16);
    // UNRECOVERABLE: when the branch below is skipped, sp+0x30 is never written in this frame,
    // so the second AI_GetSmallAnimalAIParam reads whatever an earlier call left on the stack.
    // CHOICE: a zero quad. Tie-breaker: it is the value a fresh frame would hold.
    alignas(16) float lineHitPos[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    if (kite->hasPathPoint != 0 && kite->curPathPoint.action >= 0) {
        alignas(16) float flatSelf[4], flatGoal[4], flatFrom[4], perpHit[4];
        std::memcpy(flatSelf, posOf(selfLayout), 16);
        std::memcpy(flatGoal, kite->goalPos, 16);
        std::memcpy(flatFrom, kite->goalFromPos, 16);
        flatSelf[1] = 0.0f;
        flatGoal[1] = 0.0f;
        flatFrom[1] = 0.0f;
        ::gamecore::AI_GetHitPosPerpendicular(perpHit, flatSelf, flatGoal, flatFrom, 1);
        const vec4f dAB = vsub(load(flatGoal), load(flatFrom));
        const float segLen = vsqrt(dot3(dAB, dAB));
        const vec4f dCB = vsub(load(perpHit), load(flatFrom));
        const float hitAlong = vsqrt(dot3(dCB, dCB));
        perpHit[1] = ::gamecore::AI_GetInterRatio(hitAlong, 0.0f, segLen, kite->goalFromPos[1], kite->goalPos[1]);
        std::memcpy(lineHitPos, perpHit, 16);
        std::memcpy(kite->goalLineHitPos, perpHit, 16);
    }
    alignas(16) float targetGoal[4];
    std::memcpy(targetGoal,
                kite->useRandomGoalPos != 0 ? reinterpret_cast<std::uint8_t*>(kite->randomGoalPos)
                                            : reinterpret_cast<std::uint8_t*>(kite->goalPos),
                16);

    const float* const selfPos = reinterpret_cast<const float*>(posOf(selfLayout));
    const float* const quat = reinterpret_cast<const float*>(conj);
    const float* const fwdF = reinterpret_cast<const float*>(fwd);
    const float* const fwdFlatF = reinterpret_cast<const float*>(fwdFlat);
    ::AI_GetSmallAnimalAIParam(&kite->playerAIParam, reinterpret_cast<const float*>(posOf(other)), selfPos, quat, fwdF,
                               fwdFlatF);
    ::AI_GetSmallAnimalAIParam(&kite->goalLineAIParam, lineHitPos, selfPos, quat, fwdF, fwdFlatF);
    ::AI_GetSmallAnimalAIParam(&kite->aiParamB0, targetGoal, selfPos, quat, fwdF, fwdFlatF);
    ::AI_GetSmallAnimalAIParam(&kite->goalAIParam, goalTarget, selfPos, quat, fwdF, fwdFlatF);
    ::AI_GetSmallAnimalAIParam(&kite->curPointAIParam, curPointPos, selfPos, quat, fwdF, fwdFlatF);

    // The hop's slope: +0x58C = sin, +0x588 = cos (`sqrt.s` takes the root of the magnitude).
    {
        const vec4f d = vsub(load(kite->goalPos), load(kite->goalFromPos));
        kite->goalSlopeSin = ::vu0::ps2_div(kite->goalPos[1] - kite->goalFromPos[1], vsqrt(dot3(d, d)));
    }
    {
        const vec4f d = vsub(load(kite->goalPos), load(kite->goalFromPos));
        const float s = ::vu0::ps2_div(kite->goalPos[1] - kite->goalFromPos[1], vsqrt(dot3(d, d)));
        kite->goalSlopeCos = ::vu0::ps2_sqrt(std::fabs(1.0f - s * s));
    }
}
