#pragma once
#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/animation/skel_focus_def_struct.h"

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector
#include "../../link/canonical_decls.h"
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../ai/mode_based_vector_update.h"
#include "../ai/kite_path_work.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../ai/ai_util/animal_work_struct.h"
#include "movement_direction_ranges_struct.h"

namespace gamecore {
// Forward declarations for functions in ai_judge_not_chara_obj_func
void updateAreaExistFlag();
void applyCameraScaling();
void checkCameraRelation();
void forwardGlobalParams();
// 0x40186d38 execCharaGeometryGate (skipped — stack-switching trampoline for NICO script VM)
void execCharaGeometryGate();
void Kite_GetPassageWork(int32_t param, uint8_t* ptr1, ::gamecore::KitePathWork* ptr2, ::gamecore::KitePathWork* ptr3,
                         bool flag);
void dispatchActionByState(::gamecore::BatWork* obj);
void updateKiteEventGateState(uint8_t* obj);
void SCRSetupMissile1(uint64_t obj, float* pos, float* dir, int32_t type);
void SCRGetCharNodePos(void* out, uint64_t obj, void* nodeStructPtr);
}
// dispatchModeBasedVectorUpdate (0x4018dd50) -- global scope, same reason as above.
void dispatchModeBasedVectorUpdate(::gamecore::BatWork* obj);

// Forward declarations for functions used in evaluatePlayerAIState
namespace gamecore {
inline int32_t AI_CheckDamage_Impact(int32_t, void*);  // GAMECORE 0x4018c3f0
}
namespace manager {
uint8_t* GetCollisionDBPlane(uint8_t*);  // MANAGER import 0x400a04d0 (runtime-linked)
}
namespace kernel {
float iosGetASinfExact(float);  // KERNEL 0x40011408 (typo was func_40111408)
}

inline void setAttainmentPosAndDirAndLock(intptr_t pathInfo, const void* pos, const void* dir);

namespace gamecore {
inline std::int32_t checkLinkRecordMotionKind();  // ai/kite_path_state_gate.h
inline float adjustAnglePI(float angle);          // math/move_angle_quaternion.h
inline void setAttainmentPosAndDirAndLock(intptr_t pathInfo, const void* pos,
                                          const void* dir);  // path/path_work_accessors.h
}

// Exact port of evaluatePlayerAIState (RETAIL GAMECORE 0x4019ADD8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018CE40 -- damage check moved to mapActionToStateField; state 5 waits on checkLinkRecordMotionKind; slope angle in degrees by one multiply
// UPGRADED: mods -- evaluatePlayerAIState is hookable
inline void evaluatePlayerAIState(::gamecore::BatWork* entity) {
    AOM_MOD_HOOK(evaluatePlayerAIState, entity);
    ::gamecore::BatWork* const s0 = entity;
    ::kernel::isysGetThisSubThread();

    switch (static_cast<uint32_t>(s0->prevState)) {
    case ::gamecore::kBatStateRest: {
        const int32_t mode = s0->mode;
        bool cond = true;
        if (static_cast<uint32_t>(mode - ::gamecore::kBatModeRest) < 3u || mode == ::gamecore::kBatModeWaitDefault)
            cond = s0->playerNearPoint != 0;
        if (cond)
            s0->request = ::gamecore::kBatStateDrop;
        return;
    }
    case ::gamecore::kBatStateDrop:
        if (s0->stateDuration < s0->stateTime)
            s0->request = ::gamecore::kBatStateTurnUp;
        return;
    case ::gamecore::kBatStateTurnUp:
        if (s0->stateDuration < s0->stateTime)
            s0->request = ::gamecore::kBatStateFly;
        return;
    case ::gamecore::kBatStateFly: {
        const int32_t mode = s0->mode;
        if (!(static_cast<uint32_t>(mode - ::gamecore::kBatModeRest) < 3u || mode == ::gamecore::kBatModeWaitDefault))
            return;
        if (s0->playerNearPoint != 0)
            return;
        const float* const init =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(s0->editWorkInitData.addr));
        if (init[0x34 / 4] < s0->aiParamA0.dist)
            return;
        ::manager::CharacterClass* const playerObj = ::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
        ::manager::CharacterClass* const player = playerObj;
        const uint32_t ground = static_cast<const uint32_t>(playerObj->keepColHit);
        if (ground == 0)
            return;
        const uint8_t* const plane =
            ::manager::GetCollisionDBPlane(reinterpret_cast<uint8_t*>(&player->keepColHitObject));
        std::memcpy(s0->playerGroundPlane, plane, 16);
        const float slope =
            -(::kernel::iosGetASinfExact(s0->playerGroundPlane[1]) * 57.2957802f - 90.0f);  // 0x42652EE0
        const float* const init2 =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(s0->editWorkInitData.addr));
        if (init2[0x40 / 4] <= slope && slope <= init2[0x44 / 4])
            s0->request = ::gamecore::kBatStateLand;
        return;
    }
    case ::gamecore::kBatStateLand:
        if (s0->stateDuration <= s0->stateTime)
            s0->request = ::gamecore::kBatStateRest;
        return;
    case ::gamecore::kBatStateDamage:
        if (::gamecore::checkLinkRecordMotionKind() != 0)
            s0->request = ::gamecore::kBatStateDead;
        return;
    default:
        return;
    }
}

inline float adjustAnglePI(float angle);
// Exact port of computePlayerMovementDirection (RETAIL GAMECORE 0x40192AD8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40186350 -- user path work offsets; degrees become
// radians by one multiply by the pi/180 word (preview multiplied by pi then divided by 180)
// a0 is the script object (forwarded to getSCRDataCtrlWork); a1 is a MovementDirectionRanges entry.  The facing from the goal point toward the attain position snaps to the
// nearer end of the first range containing it; the attain position is set one GP-calc distance along
// that facing, looking back at the goal point.
// UPGRADED: mods -- computePlayerMovementDirection is hookable
inline void computePlayerMovementDirection(void* obj, const std::uint8_t* ranges) {
    AOM_MOD_HOOK(computePlayerMovementDirection, obj, ranges);
    using namespace vu0;

    std::uint8_t* const work = reinterpret_cast<std::uint8_t*>(::gamecore::getSCRDataCtrlWork(obj));  // s2
    ::gamecore::UserPathWorkEx* const workPathEx = reinterpret_cast<::gamecore::UserPathWorkEx*>(work);
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    const std::uint8_t* const goal =
        static_cast<const std::uint8_t*>(getGoalPointDataByAreaIdx(work, static_cast<std::uint32_t>(workPathEx->gpIdx),
                                                                   workPathEx->gpAreaType));  // s3

    vec4f toAttain = vsub(load(workObj->goalPos), load(goal));
    toAttain.y = 0.0f;
    toAttain = normalize3(toAttain);
    float facing = ::kernel::iosGetATan2fExact(toAttain.x, toAttain.z);  // f21

    std::uint32_t radBits = 0x3c8efa35u;  // pi / 180
    float degToRad;
    std::memcpy(&degToRad, &radBits, 4);
    // .rodata 0x40231DF4 holds 0xFFFFFFFF: finite on the R5900, NaN on the host, so compared on the bits.
    const std::uint32_t unusedBits = reinterpret_cast<const std::uint32_t&>(playerMoveDirSentinel());

    for (int i = 0; i < 3; ++i) {
        const float loDeg = reinterpret_cast<const ::gamecore::MovementDirectionRanges*>(ranges)->degRanges[i][0];
        std::uint32_t loBits;
        std::memcpy(&loBits, &loDeg, 4);
        if (loBits == unusedBits) {
            continue;
        }
        const float lo = loDeg * degToRad;
        const float hi =
            reinterpret_cast<const ::gamecore::MovementDirectionRanges*>(ranges)->degRanges[i][1] * degToRad;
        bool found = false;
        if (lo <= hi) {
            const float mid = lo + (hi - lo) * 0.5f;
            if (lo <= facing && facing <= mid) {
                facing = lo;
                found = true;
            } else if (mid <= facing && facing <= hi) {
                facing = hi;
                found = true;
            }
        } else {
            const float mid = ::gamecore::adjustAnglePI(lo + (0x1.921fb4p+2f - (lo - hi)) * 0.5f);  // 0x40C90FDA
            if (0.0f <= mid) {
                if (lo <= facing) {
                    facing = (facing <= mid) ? lo : hi;
                    found = true;
                } else if (facing <= hi) {
                    facing = hi;
                    found = true;
                }
            } else if (lo <= facing) {
                facing = lo;
                found = true;
            } else if (facing <= hi) {
                facing = (facing <= mid) ? lo : hi;
                found = true;
            }
        }
        if (found) {
            break;
        }
    }

    alignas(16) float rot[16];  // sp+16
    ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rot), facing);
    const vec4f z = load(::ZDirVector);
    vec4f acc = vmulabc_x(load(&rot[0]), z);
    acc = vmaddabc_y(acc, load(&rot[4]), z);
    acc = vmaddabc_z(acc, load(&rot[8]), z);
    vec4f dir = vmaddbc_w(acc, load(&rot[12]), z);  // sp+0

    const float dist = workPathEx->gpCalcDist;
    vec4f pos = dir;
    pos.x *= dist;
    pos.y *= dist;
    pos.z *= dist;
    pos = vadd(pos, load(goal));
    alignas(16) std::uint8_t posBuf[16];  // sp+80
    store(posBuf, pos);
    dir.x *= -1.0f;
    dir.y *= -1.0f;
    dir.z *= -1.0f;
    alignas(16) std::uint8_t dirBuf[16];
    store(dirBuf, dir);
    ::gamecore::setAttainmentPosAndDirAndLock(reinterpret_cast<intptr_t>(work), posBuf, dirBuf);
}

inline void computeNormalizedDirectionQuat(uint8_t* param1, const uint8_t* pos2, void* focusDef);

// Exact port of computeRotatedPlayerOffset (RETAIL GAMECORE 0x401923D8), unnamed FUN_401923d8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40186928 -- aims at 0.1 toward the boss from the target, plus a random 0.03 offset
// UPGRADED: mods -- computeRotatedPlayerOffset is hookable
inline void computeRotatedPlayerOffset(uint8_t* param) {
    AOM_MOD_HOOK(computeRotatedPlayerOffset, param);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    uint8_t* const aiWork = static_cast<uint8_t*>(GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(param)));  // s1

    alignas(16) float aim[4] = {0.0f, 0.0f, 0.0f, 1.0f};  // sp+0: memset 16, then +12 = 1.0
    alignas(16) float nodePos[4];                         // sp+32
    alignas(16) float nodeQuat[4];                        // sp+112
    const uint32_t focusDef =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_BOSS_OPT_ATTACK"));
    ::manager::GetMotionNodeQuaternionPos(nodeQuat, nodePos, param,
                                          ps2ptr<::manager::SkelFocusDef>(focusDef)->focusNode, 1);  // 40192434

    // 4019243c..4c0: the unit XZ direction from the target to this object, 0.1 long, at the target.
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(param);
    ::manager::LayoutClass* const target =
        reinterpret_cast<const ::gamecore::ScrCharaCtrlWork*>(aiWork)->scrDataCtrlWork10.playerLayout.get();
    const vec4f targetPos = load(ps2ptr<uint8_t>(target->posPtr.addr));
    vec4f base = vsub(load(ps2ptr<uint8_t>(layout->posPtr.addr)), targetPos);
    base.y = 0.0f;  // 40192464 sw zero,20(sp)
    base = vmove_xyz(base, vmulq(base, vrsqrt(VF00.w, dot3(base, base))));
    base = vmulbc_x(base, qmtc2(0x1.999998p-4f));  // 0x3DCCCCCC, xyzw
    base = vadd_xyz(base, targetPos);

    aim[2] = ps2_fmul(::kernel::iosGetRandom(), 0x1.eb851ep-6f);  // 0x3CF5C28F
    const float r = ps2_fmul(::kernel::iosGetRandom(), 0x1.921fb4p+1f);
    alignas(16) float rot[16];
    ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rot), ps2_fadd(r, r));  // 401924fc
    vec4f a = mat4_mul_vec4(load(rot + 0), load(rot + 4), load(rot + 8), load(rot + 12), load(aim));
    a = vadd_xyz(a, base);
    store(aim, a);
    computeNormalizedDirectionQuat(param, reinterpret_cast<const uint8_t*>(aim),
                                   ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(focusDef)));  // 40192544
}

namespace kernel {
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, int16_t angle, const float* axis);
}  // namespace kernel

namespace gamecore {
int32_t AI_UpdateVelocity(float target, float rate, float* current);
int AI_GetSideSignalFromDirLev(const float* dir, const float* level);
}
extern "C" float AI_GetRotVelocity(float f12, float f13, float f14, float f15);

// Exact port of updatePlayerRotationWithQuaternion (PREVIEW GAMECORE 0x4018D8C0)
// Name invented: not in the binary
// UPGRADED: mods -- updatePlayerRotationWithQuaternion is hookable
inline void updatePlayerRotationWithQuaternion(::gamecore::BatWork* playerState,
                                               const ::gamecore::SmallAnimalAIParam* rotationParams) {
    AOM_MOD_HOOK(updatePlayerRotationWithQuaternion, playerState, rotationParams);
    using namespace vu0;

    // s0 = playerState (a0), s1 = rotationParams (a1); f22 = 90.0, f21 = 180.0.

    // Advance rotation-rate X: target *(ps+0x210), rate *(refObj+0x10)   [0x4018d8d8..d904]
    {
        // 4018d8f0 `lw v0,32(s0)` -- 4-byte field; was an 8-byte host read (uint8_t**).
        ::gamecore::BatEditWorkInitData* refObject = playerState->editWorkInitData.get();
        ::gamecore::AI_UpdateVelocity(playerState->targetVelocity[0], refObject->flyAccel, &playerState->velocity[0]);
    }
    // Advance rotation-rate Y: target *(ps+0x214)                        [0x4018d908..d918]
    {
        // 4018d908 `lw v1,32(s0)` -- 4-byte field; was an 8-byte host read (uint8_t**).
        ::gamecore::BatEditWorkInitData* refObject = playerState->editWorkInitData.get();
        ::gamecore::AI_UpdateVelocity(playerState->targetVelocity[1], refObject->flyAccel, &playerState->velocity[1]);
    }
    // Advance rotation-rate Z: target *(ps+0x218)                        [0x4018d91c..d92c]
    {
        // 4018d91c `lw v1,32(s0)` -- 4-byte field; was an 8-byte host read (uint8_t**).
        ::gamecore::BatEditWorkInitData* refObject = playerState->editWorkInitData.get();
        ::gamecore::AI_UpdateVelocity(playerState->targetVelocity[2], refObject->flyAccel, &playerState->velocity[2]);
    }

    // f20 = ::kernel::iosGetACosfExact(*(rp+0x50))                                 [0x4018d930..d944]
    float acosVal = ::kernel::iosGetACosfExact(rotationParams->dirXZDot);

    // v0 = AI_GetSideSignalFromDirLev(ps+0x180, rp+0x30)                 [0x4018d938..d944]
    int32_t sideSignal =
        ::gamecore::AI_GetSideSignalFromDirLev(&playerState->forwardFlat[0], &rotationParams->dirXZ[0]);

    // angleParam = *(ps+0x234) * 90.0 * PI / 180.0                       [0x4018d948..d984]
    float angleParam = playerState->turnRate;
    angleParam = angleParam * 90.0f;               // f22
    angleParam = angleParam * 3.141592502593994f;  // 0x40490fda (PI)
    angleParam = angleParam / 180.0f;              // f21
    // f13 = f20 * (float)v0                                             [0x4018d98c]
    float scaledSin = acosVal * static_cast<float>(sideSignal);
    // f0 = AI_GetRotVelocity(angleParam, scaledSin, 3.0, 0.1)           [0x4018d988]
    float interp = AI_GetRotVelocity(angleParam, scaledSin,
                                     3.0f,                   // 0x40400000
                                     0.09999999403953552f);  // 0x3dcccccc (0.1)

    // f20 = interp * 180.0 / (90*PI); store to *(ps+0x234)              [0x4018d99c..d9ac]
    float rotationValue = interp * 180.0f;               // f21
    rotationValue = rotationValue / 282.7433166503906f;  // 0x438d5f25 (= 90*PI)
    playerState->turnRate = rotationValue;
    // f20 *= 90.0                                                        [0x4018d9b4]
    rotationValue = rotationValue * 90.0f;  // f22

    // s0 <- GetLayoutClass(isysGetThisSubThread())                       [0x4018d9b0..d9c4]
    ::manager::LayoutClass* layoutObj = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));

    // f20 *= *(0x40209190)  (gcGlobalVar+0x190, per-frame time delta)   [0x4018d9c8..d9d8]
    rotationValue = rotationValue * gcGlobal()->animeDelta;

    // Clamp f20 to [-170.0, 170.0]  (0xc32a0000 / 0x432a0000)           [0x4018d9dc..da38]
    if (rotationValue < 0.0f) {
        if (rotationValue < -170.0f) {
            rotationValue = -170.0f;
        }
    } else {
        if (170.0f < rotationValue) {
            rotationValue = 170.0f;
        }
    }

    // angle = (int16)(int32)(f20 * 32768.0 / 180.0)                      [0x4018da38..da60]
    float scaledForInt = rotationValue * 32768.0f;  // 0x47000000
    scaledForInt = scaledForInt / 180.0f;
    int16_t angle = static_cast<int16_t>(static_cast<int32_t>(scaledForInt));

    // Build the +Z rotation quaternion into a stack slot (a0 = sp)      [0x4018da64]
    vec4f genQuat;
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(&genQuat), angle, ::YUnitVector);

    // targetQuatPtr = *(layoutObj + 0x13c)                              [0x4018da6c]
    uint8_t* targetQuatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(layoutObj->quatPtr.addr));

    // 0x4018da70..daa0: vf12 = *targetQuatPtr, vf11 = sp
    store(targetQuatPtr, quat_mul(load(targetQuatPtr), genQuat));
}

// Exact port of updatePlayerTargetAndDirection (RETAIL GAMECORE 0x4019BEB0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018DF10 -- 0x5A0 bat work; the user path work is the +0x278 pointer
// UPGRADED: mods -- updatePlayerTargetAndDirection is hookable
inline void updatePlayerTargetAndDirection(uint8_t* playerState) {
    AOM_MOD_HOOK(updatePlayerTargetAndDirection, playerState);
    ::gamecore::BatWork* const playerStateObj = reinterpret_cast<::gamecore::BatWork*>(playerState);
    using namespace vu0;

    const int32_t self = ::kernel::isysGetThisSubThread();
    store(playerStateObj->kitePathWork.childOfs, load(playerStateObj->wanderOffset));

    if (playerStateObj->isLeader != 0 || playerStateObj->flockRole == 2) {
        ::gamecore::Kite_GetPassageWork(
            self, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(playerStateObj->userPathWork.addr)),
            &playerStateObj->kitePathWork, &playerStateObj->kitePathWork, true);
    } else {
        ::gamecore::BatWork* const leader =
            ::kernel::ps2mem::ps2ptr<::gamecore::BatWork>(playerStateObj->leaderWork.addr);
        const bool own = playerStateObj->leftFlock == 0;  // this work's flag, not the leader's
        std::memcpy(&playerStateObj->kitePathWork.childPoints[4], &leader->curPathPoint, 32);
        std::memcpy(&playerStateObj->kitePathWork.childPoints[5], &leader->nextPathPoint, 32);
        ::gamecore::Kite_GetPassageWork(self,
                                        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(leader->userPathWork.addr)),
                                        &leader->kitePathWork, &playerStateObj->kitePathWork, own);
    }

    if (playerStateObj->kitePathWork.childPoints[1].pointIdx != -1) {
        std::memcpy(&playerStateObj->pendingNextPathPoint, &playerStateObj->kitePathWork.childPoints[1], 32);
    }
    if (playerStateObj->kitePathWork.childPoints[0].pointIdx == -1) {
        playerStateObj->curPathPoint.action = 0;
        playerStateObj->hasPathPoint = 0;
        return;
    }
    playerStateObj->hasPathPoint = 1;
    std::memcpy(&playerStateObj->pendingPathPoint, &playerStateObj->kitePathWork.childPoints[0], 32);
    ::gamecore::dispatchActionByState(playerStateObj);  // 0x4018DAC8
    ::gamecore::updateKiteEventGateState(playerState);  // 0x4018DBD0
    ::dispatchModeBasedVectorUpdate(playerStateObj);    // 0x4018DD50

    // Jump table 0x40232040: +0x1AC = 4, 5 and 6 re-roll the wander offset at +0x4D0.
    const int32_t mode = playerStateObj->mode;
    if ((mode == ::gamecore::kBatModeFlyEvent || mode == ::gamecore::kBatModeFlyAmbush ||
         mode == ::gamecore::kBatModeAttack) &&
        playerStateObj->wanderRerollPeriod <= playerStateObj->wanderRerollTimer) {
        uint8_t* const offset = reinterpret_cast<uint8_t*>(&playerStateObj->wanderOffset[0]);
        const ::gamecore::BatEditWorkInitData* param = playerStateObj->editWorkInitData.get();
        playerStateObj->wanderRerollPeriod = param->flyEventPointTimeRand * ::kernel::iosGetRandom();
        const float reach = param->flyEventSphereRadius;
        for (uint32_t i = 0; i < 4; ++i) {
            *reinterpret_cast<float*>(offset + 4 * i) = ::kernel::iosGetRandom();
        }
        store(offset, vmulbc_x(load(offset), vec4f{2.0f, 0.0f, 0.0f, 0.0f}));
        const vec4f one = load(::All1Vector);
        vec4f v = load(offset);
        v = {detail_vu0::vuSub(v.x, one.x), detail_vu0::vuSub(v.y, one.y), detail_vu0::vuSub(v.z, one.z), v.w};
        const float len2 = detail_vu0::vuMadd(
            detail_vu0::vuMadd(detail_vu0::vuMul(1.0f, detail_vu0::vuMul(v.x, v.x)), 1.0f, detail_vu0::vuMul(v.y, v.y)),
            1.0f, detail_vu0::vuMul(v.z, v.z));
        const float q = vrsqrt(VF00.w, len2);
        v = {detail_vu0::vuMul(v.x, q), detail_vu0::vuMul(v.y, q), detail_vu0::vuMul(v.z, q), v.w};
        store(offset, vmulbc_x(v, vec4f{reach, 0.0f, 0.0f, 0.0f}));
        reinterpret_cast<int32_t&>(playerStateObj->wanderRerollTimer) = 0;
    }

    const int32_t leaderId = playerStateObj->pendingPathPoint.pointIdx;  // read before the case-8 copies
    if (playerStateObj->mode == ::gamecore::kBatModeSelectNext) {
        if (playerStateObj->curPathPoint.pointIdx != leaderId) {
            std::memcpy(&playerStateObj->prevPathPoint, &playerStateObj->curPathPoint, 32);
        }
        std::memcpy(&playerStateObj->curPathPoint, &playerStateObj->pendingPathPoint, 32);
        std::memcpy(&playerStateObj->nextPathPoint, &playerStateObj->pendingNextPathPoint, 32);
    }
    if (playerStateObj->curPathPoint.pointIdx == leaderId &&
        playerStateObj->nextPathPoint.pointIdx != playerStateObj->pendingNextPathPoint.pointIdx) {
        std::memcpy(&playerStateObj->nextPathPoint, &playerStateObj->pendingNextPathPoint, 32);
    }
}

// Exact port of computeNormalizedDirectionQuat (RETAIL GAMECORE 0x40192D78), unnamed FUN_40192d78
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40186A08 -- the same 41 instructions at the retail address
// UPGRADED: mods -- computeNormalizedDirectionQuat is hookable
inline void computeNormalizedDirectionQuat(uint8_t* param1, const uint8_t* pos2, void* focusDef) {
    AOM_MOD_HOOK(computeNormalizedDirectionQuat, param1, pos2, focusDef);
    using namespace vu0;

    // Stack allocation for temporary vectors (80 bytes total)
    // sp+16 = pos1 (16 bytes), sp+32 = normalized direction (16 bytes).  pos1 and the sp+0
    // quaternion live in the low-4GB arena: SCRSetupMissile1 packs both addresses as 4-byte words.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x20, 0x10);
    vec4f& stackBase = *reinterpret_cast<vec4f*>(s_frame);
    vec4f& pos1 = *reinterpret_cast<vec4f*>(s_frame + 0x10);
    vec4f normalizedDir;

    gamecore::SCRGetCharNodePos(&pos1, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(param1)), focusDef);

    // Load second position
    vec4f vf4 = load(pos2);

    // Load first position
    vec4f vf5 = pos1;

    // Compute direction vector: vf6 = vf4 - vf5
    vec4f vf6 = vsub(vf4, vf5);

    // vmul.xyz, vaddbc.x.y, vaddbc.x.z: (x + y) + z.
    const float length = vsqrt(dot3(vf6, vf6));    // 0x40186a50 vsqrt Q,vf5x
    const float invLength = vdiv(VF00.w, length);  // 0x40186a5c vdiv Q,vf0w,vf5x
    // vsub.xyzw vf7,vf0,vf0 then vmulq.xyz: w is 0, not vf6.w.
    normalizedDir = vmove_xyz(vsub(VF00, VF00), vmulq(vf6, invLength));

    stackBase = {0.0f, 0.0f, 0.0f, 0.0f};
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(&stackBase), reinterpret_cast<float*>(&normalizedDir),
                                       reinterpret_cast<float*>(&normalizedDir));

    // Call function 0x001629d0 with param1, pos1, stackBase, and flag=1
    ::gamecore::SCRSetupMissile1(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(param1)),
                                 reinterpret_cast<float*>(&pos1), reinterpret_cast<float*>(&stackBase), 1);
}

namespace manager {
void ExecScriptLayoutObj(int32_t layoutObj);
void FlushRequestViewIntervalClip(int32_t obj);
float ViewIntervalClip(uint32_t charObj, int32_t targetObj, float v);
void ExecCharaGeometryPostprocess(int64_t objHandle);
}

// Trace marks for this file: src/debug/trace_marks.h (via debug_hooks_backend.h).

// Exact port of scrRunExecYieldDispatcher (RETAIL GAMECORE 0x40193E58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40186AB0 -- character class offsets
// UPGRADED: mods -- scrRunExecYieldDispatcher is hookable
inline void scrRunExecYieldDispatcher(std::int32_t obj) {
    AOM_MOD_HOOK(scrRunExecYieldDispatcher, obj);
    aom_srdLogV(10, "40186ab0 dispatcher enter obj", static_cast<std::uint32_t>(static_cast<uint32_t>(obj)));
    uint8_t* objp = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj));
    aom_srdLogV(11, "40186ac4 objp (shadow-resolved)",
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(objp) & 0xFFFFFFFFul));
    uint8_t stateByte = reinterpret_cast<const ::kernel::IsysObj*>(objp)->type;
    uint32_t idx = stateByte - 6;
    aom_srdLogV(12, "40186ac4 class byte objp[8]", static_cast<std::uint32_t>(stateByte));
    switch (idx) {
    case ::kernel::kScriptObj - 6:  // 0x40186b60
        aom_srdLog(20, "40186b60 ARM st6 (class 6)");
        aom_srdLog(21, "40186b60 st6 -> isysLetterObjDiscardLetterAll");
        ::kernel::isysLetterObjDiscardLetterAll(obj);
        aom_srdLog(22, "40186b6c st6 -> isysSleepSubThread");
        ::kernel::isysSleepSubThread();
        aom_srdLog(23, "40186b78 st6 RETURN");
        return;
    case ::kernel::kScriptCharObj - 6:  // 0x40186c00
    {
        aom_srdLog(70, "40186c00 ARM st9 (class 9)");
        aom_srdLog(71, "40186c08 st9 -> GetCharacterClass");
        uint8_t* const charClass = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
        aom_srdLogV(72, "40186c18 st9 charClass (about to read the area-check byte)",
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(charClass)));
        if (static_cast<int8_t>(charClassObj->preprocessDone) != 0) {
            aom_srdLog(73, "40186c24 st9 -> updateAreaExistFlag");
            gamecore::updateAreaExistFlag();
        }
        aom_srdLog(74, "40186c30 st9 -> ExecCharaGeometryPostprocess");
        ::manager::ExecCharaGeometryPostprocess(
            static_cast<int64_t>(static_cast<std::uintptr_t>(static_cast<uint32_t>(obj))));
        aom_srdLog(75, "40186c38 st9 -> isysLetterObjDiscardLetterAll");
        ::kernel::isysLetterObjDiscardLetterAll(obj);
        aom_srdLog(76, "40186c40 st9 -> isysSleepSubThread");
        ::kernel::isysSleepSubThread();
        while (gcGlobal()->pauseGame != 0) {
            aom_srdLogV(77, "40186c44 st9 LOOP head 402091AC", static_cast<std::uint32_t>(gcGlobal()->pauseGame));
            aom_srdLog(78, "40186c48 st9 loop -> FlushRequestViewIntervalClip");
            ::manager::FlushRequestViewIntervalClip(obj);  // 0x40186c48, delay slot a0=s0=obj
            aom_srdLog(79, "40186c50 st9 loop -> get_main_cameraman_camera_obj");
            void* cameraObj = ::gamecore::get_main_cameraman_camera_obj();
            aom_srdLog(80, "40186c64 st9 loop -> ViewIntervalClip");
            ::manager::ViewIntervalClip(static_cast<uint32_t>(obj),
                                        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(cameraObj)),
                                        gcGlobal()->animeTime);
            aom_srdLog(81, "40186c6c st9 loop -> isysSleepSubThread");
            ::kernel::isysSleepSubThread();
        }
        aom_srdLog(82, "40186c84 st9 -> FUN_40186d38");
        gamecore::execCharaGeometryGate();
        aom_srdLog(83, "40186c8c st9 RETURN");
        return;
    }
    case ::kernel::kScriptLayoutObj - 6:  // 0x40186bd8
        aom_srdLog(30, "40186bd8 ARM st11 (class 11)");
        aom_srdLog(31, "40186bd8 st11 -> isysLetterObjDiscardLetterAll");
        ::kernel::isysLetterObjDiscardLetterAll(obj);
        aom_srdLog(32, "40186be4 st11 -> isysSleepSubThread");
        ::kernel::isysSleepSubThread();
        aom_srdLog(33, "40186bf0 st11 -> ExecScriptLayoutObj");
        ::manager::ExecScriptLayoutObj(obj);
        aom_srdLog(34, "40186bfc st11 RETURN");
        return;
    case ::kernel::kScriptAnimationObj - 6:  // 0x40186c90
        aom_srdLog(90, "40186c90 ARM st13 (class 13)");
        aom_srdLog(91, "40186c90 st13 -> checkCameraRelation");
        gamecore::checkCameraRelation();
        // 0x40186c98 HI16 / 0x40186c9c LO16 are sym_idx=4 sect=11 (NOBITS), addends
        // 0x00010000 / -0x5F60 = kGcBss 0x4020FA00 + 0xA0A0. NOT gcGlobalVar (sym#449, sect=5).
        // checkCameraRelation writes this same cell at 0x4018778C; `lw` makes it 32-bit.
        aom_srdLogV(92, "40186c9c st13 gate 40219AA0", static_cast<std::uint32_t>(cameraRelationResult()));
        if (cameraRelationResult() != 0) {
            // Unconditional infinite yield loop
            for (;;) {
                aom_srdLog(93, "40186cb0 st13 FAITHFUL for(;;) head -- this arm never returns");
                aom_srdLog(94, "40186cb0 st13 inf -> isysLetterObjDiscardLetterAll");
                ::kernel::isysLetterObjDiscardLetterAll(obj);
                aom_srdLog(95, "40186cb8 st13 inf -> isysSleepSubThread");
                ::kernel::isysSleepSubThread();
            }
        } else {
            aom_srdLog(96, "40186cd0 st13 else -> isysLetterObjDiscardLetterAll");
            ::kernel::isysLetterObjDiscardLetterAll(obj);
            aom_srdLog(97, "40186cd8 st13 else -> isysSleepSubThread");
            ::kernel::isysSleepSubThread();
            while (gcGlobal()->pauseGame != 0) {
                aom_srdLogV(98, "40186ce4 st13 LOOP head 402091AC", static_cast<std::uint32_t>(gcGlobal()->pauseGame));
                aom_srdLog(99, "40186cec st13 loop -> isysLetterObjDiscardLetterAll");
                ::kernel::isysLetterObjDiscardLetterAll(obj);
                aom_srdLog(100, "40186cf4 st13 loop -> isysSleepSubThread");
                ::kernel::isysSleepSubThread();
            }
        }
        aom_srdLog(101, "40186d08 st13 RETURN (else arm, loop flag cleared)");
        return;
    case ::kernel::kScriptLwsOrientObj - 6:  // 0x40186af0
        aom_srdLog(60, "40186af0 ARM st22 (class 22)");
        aom_srdLog(61, "40186af0 st22 -> applyCameraScaling");
        gamecore::applyCameraScaling();
        aom_srdLog(62, "40186b00 st22 -> isysLetterObjDiscardLetterAll");
        ::kernel::isysLetterObjDiscardLetterAll(obj);
        aom_srdLog(63, "40186b0c st22 -> isysSleepSubThread");
        ::kernel::isysSleepSubThread();
        while (gcGlobal()->pauseGame != 0) {
            aom_srdLogV(64, "40186b18 st22 LOOP head 402091AC", static_cast<std::uint32_t>(gcGlobal()->pauseGame));
            aom_srdLog(65, "40186b20 st22 loop -> FlushRequestViewIntervalClip");
            ::manager::FlushRequestViewIntervalClip(obj);  // 0x40186b20, delay slot a0=s0=obj
            aom_srdLog(66, "40186b28 st22 loop -> get_main_cameraman_camera_obj");
            void* cameraObj = ::gamecore::get_main_cameraman_camera_obj();
            aom_srdLog(67, "40186b3c st22 loop -> ViewIntervalClip");
            ::manager::ViewIntervalClip(static_cast<uint32_t>(obj),
                                        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(cameraObj)),
                                        gcGlobal()->animeTime);
            aom_srdLog(68, "40186b44 st22 loop -> isysSleepSubThread");
            ::kernel::isysSleepSubThread();
        }
        aom_srdLog(69, "40186b58 st22 RETURN (loop flag cleared)");
        return;
    case ::kernel::kLwsDemoOrientManagerObj - 6:  // 0x40186b80
        aom_srdLog(50, "40186b80 ARM st29 (class 29)");
        aom_srdLog(51, "40186b80 st29 -> isysLetterObjDiscardLetterAll");
        ::kernel::isysLetterObjDiscardLetterAll(obj);
        aom_srdLog(52, "40186b8c st29 -> isysSleepSubThread");
        ::kernel::isysSleepSubThread();
        aom_srdLog(53, "40186b98 st29 -> forwardGlobalParams");
        gamecore::forwardGlobalParams();
        while (gcGlobal()->pauseGame != 0) {
            aom_srdLogV(54, "40186ba8 st29 LOOP head 402091AC", static_cast<std::uint32_t>(gcGlobal()->pauseGame));
            aom_srdLog(55, "40186bb0 st29 loop -> isysLetterObjDiscardLetterAll");
            ::kernel::isysLetterObjDiscardLetterAll(obj);
            aom_srdLog(56, "40186bb8 st29 loop -> isysSleepSubThread");
            ::kernel::isysSleepSubThread();
        }
        aom_srdLog(57, "40186bd0 st29 RETURN (loop flag cleared)");
        return;
    // every other type, in 6..29 or out of range (idx >= 24), dispatches to 0x40186d10
    default:
        aom_srdLog(40, "40186d10 ARM default (class not in {6,9,11,13,22,29} or out of [6,29])");
        aom_srdLog(41, "40186d10 default -> isysLetterObjDiscardLetterAll");
        ::kernel::isysLetterObjDiscardLetterAll(obj);
        aom_srdLog(42, "40186d1c default -> isysSleepSubThread");
        ::kernel::isysSleepSubThread();
        aom_srdLog(43, "40186d28 default RETURN");
        return;
    }
}
