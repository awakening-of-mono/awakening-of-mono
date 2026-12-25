#pragma once
#include "game_util_decls.h"
#include "../../manager/input/pad_manager_data.h"
#include "dynamics_collision_info_struct.h"

namespace gamecore {

inline std::int64_t GAMEUTIL_get_horse_move_status(std::uint8_t* outStruct, std::uint32_t horse);  // 0x40109020

// The five predicates below all call ::manager::GetCollisionDBAttributeAdr (MANAGER
// 0x402A0860), each forwarding its own incoming a0 -- the jal's delay slot is a literal nop.

// Exact port of isCollisionTypeNotSpecific (PREVIEW GAMECORE 0x401e8db0), unnamed FUN_401e8db0
// Name invented: not in the binary
// UPGRADED: mods -- isCollisionTypeNotSpecific is hookable
// A ClipCollisionDirectCallBack record callback: a0 = the record, a1 (user param) unread.
// The record reaches GetCollisionDBAttributeAdr as a 32-bit word, so it must be low-4GB storage.
inline int32_t isCollisionTypeNotSpecific(void* rec, void* userArg) {
    AOM_MOD_HOOK(isCollisionTypeNotSpecific, rec, userArg);
    uint64_t flags = *::kernel::ps2mem::ps2ptr<const uint64_t>(
        static_cast<uint32_t>(::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(rec))));
    return (flags & ::manager::kCollisionAttrActionMask) != ::manager::kCollisionActJumpWall;
}

// Exact port of isCollisionValidBasic (RETAIL GAMECORE 0x4015A900), unnamed FUN_4015a900
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40153888 -- rejects attribute 0x24000000 instead of 0x380000000
// UPGRADED: mods -- isCollisionValidBasic is hookable
inline int32_t isCollisionValidBasic(int32_t collResult) {
    AOM_MOD_HOOK(isCollisionValidBasic, collResult);
    uint64_t flags =
        *::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<std::uint32_t>(::manager::GetCollisionDBAttributeAdr(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)))));
    uint64_t field1 = flags & ::manager::kCollisionAttrEtcMask;
    uint64_t field2 = flags & ::manager::kCollisionAttrActionMask;
    uint64_t field3 = flags & ::manager::kCollisionAttrCamOptMask;

    if (field1 == ::manager::kCollisionEtcCameraOnlyStop)
        return 0;
    if (field2 == ::manager::kCollisionActFallWall)
        return 0;
    if (field2 == ::manager::kCollisionActFlyWall)
        return 0;
    if (field2 == ::manager::kCollisionActBirdWall)
        return 0;
    if (field2 == ::manager::kCollisionActThruByRolling)
        return 0;
    if (field3 == ::manager::kCollisionCamOptLeave)
        return 0;
    return 1;
}

inline bool isCollisionValidForPlayerTraverse(const uint64_t* collisionResult) {
    uint64_t flags = *collisionResult;
    uint64_t field1 = flags & ::manager::kCollisionAttrEtcMask;
    uint64_t field2 = flags & ::manager::kCollisionAttrActionMask;
    uint64_t field3 = flags & ::manager::kCollisionAttrCamOptMask;

    if (field1 == ::manager::kCollisionEtcCameraOnlyStop)
        return false;
    if (field2 == ::manager::kCollisionActFallWall)
        return false;
    if (field2 == ::manager::kCollisionActFlyWall)
        return false;
    if (field2 == ::manager::kCollisionActBirdWall)
        return false;
    if (field1 == ::manager::kCollisionEtcArrowThrough)
        return false;
    if (field3 == ::manager::kCollisionCamOptLeave)
        return false;
    return true;
}

inline bool isCollisionValidForPlayerTraverseExtended(const uint64_t* collisionResult) {
    uint64_t flags = *collisionResult;
    uint64_t field1 = flags & ::manager::kCollisionAttrEtcMask;
    uint64_t field2 = flags & ::manager::kCollisionAttrActionMask;
    uint64_t field3 = flags & ::manager::kCollisionAttrCamOptMask;

    if (field1 == ::manager::kCollisionEtcCameraOnlyStop)
        return false;
    if (field2 == ::manager::kCollisionActFallWall)
        return false;
    if (field2 == ::manager::kCollisionActFlyWall)
        return false;
    if (field2 == ::manager::kCollisionActBirdWall)
        return false;
    if (field1 == ::manager::kCollisionEtcArrowThrough)
        return false;
    if (field3 == ::manager::kCollisionCamOptLeave)
        return false;
    if (field2 == ::manager::kCollisionActJumpWall)
        return false;
    if (field2 == ::manager::kCollisionActHorseJump)
        return false;
    return true;
}

// Exact port of isCollisionValidMovement (RETAIL GAMECORE 0x4015A988), unnamed FUN_4015a988
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401539B8 -- rejects attribute 0x24000000 instead of 0x380000000
// UPGRADED: mods -- isCollisionValidMovement is hookable
inline int32_t isCollisionValidMovement(int32_t collResult) {
    AOM_MOD_HOOK(isCollisionValidMovement, collResult);
    uint64_t flags =
        *::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<std::uint32_t>(::manager::GetCollisionDBAttributeAdr(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)))));
    uint64_t field1 = flags & ::manager::kCollisionAttrEtcMask;
    uint64_t field2 = flags & ::manager::kCollisionAttrActionMask;
    uint64_t field3 = flags & ::manager::kCollisionAttrCamOptMask;

    if (field1 == ::manager::kCollisionEtcCameraOnlyStop)
        return 0;
    if (field2 == ::manager::kCollisionActFallWall)
        return 0;
    if (field2 == ::manager::kCollisionActFlyWall)
        return 0;
    if (field2 == ::manager::kCollisionActBirdWall)
        return 0;
    if (field2 == ::manager::kCollisionActThruByRolling)
        return 0;
    if (field3 == ::manager::kCollisionCamOptLeave)
        return 0;
    if (field1 == ::manager::kCollisionEtcHorseAt)
        return 0;
    if (field1 == ::manager::kCollisionEtcHorseAt2)
        return 0;
    return 1;
}

inline bool isCollisionValidVariantA(const uint64_t* collisionResult) {
    uint64_t flags = *collisionResult;
    uint64_t field1 = flags & ::manager::kCollisionAttrEtcMask;
    uint64_t field2 = flags & ::manager::kCollisionAttrActionMask;
    uint64_t field3 = flags & ::manager::kCollisionAttrCamOptMask;

    if (field1 == ::manager::kCollisionEtcCameraOnlyStop)
        return false;
    if (field2 == ::manager::kCollisionActFallWall)
        return false;
    if (field2 == ::manager::kCollisionActFlyWall)
        return false;
    if (field2 == ::manager::kCollisionActBirdWall)
        return false;
    if (field1 == ::manager::kCollisionEtcArrowThrough)
        return false;
    if (field3 == ::manager::kCollisionCamOptLeave)
        return false;
    if (field1 == ::manager::kCollisionEtcHorseAt)
        return false;
    if (field1 == ::manager::kCollisionEtcHorseAt2)
        return false;
    return true;
}

inline bool isCollisionValidVariantB(const uint64_t* collisionResult) {
    uint64_t flags = *collisionResult;
    uint64_t field1 = flags & ::manager::kCollisionAttrEtcMask;
    uint64_t field2 = flags & ::manager::kCollisionAttrActionMask;
    uint64_t field3 = flags & ::manager::kCollisionAttrCamOptMask;

    if (field1 == ::manager::kCollisionEtcCameraOnlyStop)
        return false;
    if (field2 == ::manager::kCollisionActFallWall)
        return false;
    if (field2 == ::manager::kCollisionActFlyWall)
        return false;
    if (field2 == ::manager::kCollisionActBirdWall)
        return false;
    if (field1 == ::manager::kCollisionEtcArrowThrough)
        return false;
    if (field3 == ::manager::kCollisionCamOptLeave)
        return false;
    if (field2 == ::manager::kCollisionActJumpWall)
        return false;
    if (field2 == ::manager::kCollisionActHorseJump)
        return false;
    if (field1 == ::manager::kCollisionEtcHorseAt)
        return false;
    if (field1 == ::manager::kCollisionEtcHorseAt2)
        return false;
    return true;
}

// Exact port of GAMEUTIL_get_1p_right_analog_input (PREVIEW GAMECORE 0x40108858)
// UPGRADED: mods -- GAMEUTIL_get_1p_right_analog_input is hookable
inline void GAMEUTIL_get_1p_right_analog_input(float* outX, float* outY) {
    AOM_MOD_HOOK(GAMEUTIL_get_1p_right_analog_input, outX, outY);
    float padVec[4];
    ::kernel::iosPadGetXZInputR(padVec, &::manager::padManagerData()->state);
    *outX = padVec[0];
    *outY = padVec[2];
}

// Exact port of GAMEUTIL_set_data_by_dynamics_collision_info (PREVIEW GAMECORE 0x401099A8)
// UPGRADED: mods -- GAMEUTIL_set_data_by_dynamics_collision_info is hookable
// UNRECOVERABLE: GAMEUTIL_is_nearly_equal_zero3D's argument ORDER.  40109a1c `mtc1 at,f12`
//   passes 0.001f in the FP pool and 40109a00 `addiu a0,s1,80` the vector in the GPR pool;
//   the R5900 pools are independent, so (float, ptr) and (ptr, float) are byte-identical here.
//   CHOICE: (float, ptr) -- tie-broken by the existing definition manager/game_util/pitch.h:22.
inline void GAMEUTIL_set_data_by_dynamics_collision_info(int32_t* collisionInfo, const uint8_t* dynamicsResult,
                                                         int32_t mode) {
    AOM_MOD_HOOK(GAMEUTIL_set_data_by_dynamics_collision_info, collisionInfo, dynamicsResult, mode);
    ::gamecore::DynamicsCollisionInfo* const info = reinterpret_cast<::gamecore::DynamicsCollisionInfo*>(collisionInfo);

    if (mode == 1) {
        ::manager::FilterCopyCollisionDynamics(reinterpret_cast<uint8_t*>(&info->dynamics), dynamicsResult);
    } else {
        ::manager::CopyCollisionDynamics(reinterpret_cast<int32_t*>(&info->dynamics),
                                         reinterpret_cast<const int64_t*>(dynamicsResult));
    }

    ::manager::GetCollisionDBCurrentPointOnLastPlane(info->pointOnLastPlane, info->dynamics.collResult,
                                                     info->dynamics.hitPos);

    const float* s0Vec = info->dynamics.hitPos;
    const float* s2Vec = info->pointOnLastPlane;
    float* diff = info->offsetFromPlane;
    diff[0] = s0Vec[0] - s2Vec[0];
    diff[1] = s0Vec[1] - s2Vec[1];
    diff[2] = s0Vec[2] - s2Vec[2];
    diff[3] = s0Vec[3];  // W lane is vf5's, unmodified by the .xyz mask

    info->state = (::manager::GAMEUTIL_is_nearly_equal_zero3D(0x1.0624dcp-10f, diff) == 1)
                      ? ::gamecore::kDynCollisionInfoOnPlane
                      : ::gamecore::kDynCollisionInfoOffPlane;
}

// Exact port of GAMEUTIL_get_object_move_noise (PREVIEW GAMECORE 0x401089D8)
// UPGRADED: mods -- GAMEUTIL_get_object_move_noise is hookable
inline float GAMEUTIL_get_object_move_noise(const void* obj) {
    AOM_MOD_HOOK(GAMEUTIL_get_object_move_noise, obj);
    int32_t horse = 0;
    const int32_t onHorse =
        GAMEUTIL_is_horse_obj_contact_ground(&horse, static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)));
    float noise = 0.5f;
    if (onHorse == 1) {
        noise = 0x1.333332p-2f;  // 0x3E999999 (0.3f minus 1 ULP)
        if (GAMEUTIL_get_horse_move_status(nullptr, static_cast<uint32_t>(horse)) != 1) {
            noise = 1.0f;
        }
    }
    return noise;
}

inline int32_t GAMEUTIL_is_horse_obj_contact_ground(int32_t* outParam, int32_t contextId);

// Exact port of GAMEUTIL_get_object_move_noise_square (RETAIL GAMECORE 0x40109358)
// UPGRADED: mods -- GAMEUTIL_get_object_move_noise_square is hookable
inline float GAMEUTIL_get_object_move_noise_square(uint32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_get_object_move_noise_square, obj);
    int32_t stackBuf[1] = {0};
    int32_t result = GAMEUTIL_is_horse_obj_contact_ground(stackBuf, static_cast<int32_t>(obj));

    float factor = 0.5f;

    if (result == 1) {
        factor = 0x1.333332p-2f;  // 0x3E999999 (0.3f minus 1 ULP — bit-exact)
        int32_t secondCheck = GAMEUTIL_get_horse_move_status(nullptr, stackBuf[0]);
        if (secondCheck != 1) {
            factor = 1.0f;
        }
    }

    return factor * factor;
}

// Exact port of GAMEUTIL_set_data_by_point_collision_info (PREVIEW GAMECORE 0x40109970)
// UPGRADED: mods -- GAMEUTIL_set_data_by_point_collision_info is hookable
inline void GAMEUTIL_set_data_by_point_collision_info(int32_t* collisionInfo, const void* collisionPoint) {
    AOM_MOD_HOOK(GAMEUTIL_set_data_by_point_collision_info, collisionInfo, collisionPoint);
    uint8_t buffer[48];
    ::manager::ConvertFromCollisionPointToDynamics(buffer, collisionPoint);
    GAMEUTIL_set_data_by_dynamics_collision_info(collisionInfo, buffer, 0);
}
}  // namespace gamecore
