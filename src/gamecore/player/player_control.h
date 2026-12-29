#pragma once

#include "../ios/isys_accessors.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32 / importedRecordField

#include <cstdint>
#include "../../manager/collision/collision_point_struct.h"
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/memory/ps2_memory.h"     // ps2mem::createPartition (reloc-trap const block backing)
#include "../../kernel/math/ios_math_constants.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../ai/small_manager_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../script/character_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {
struct ExpressionWork;
}

void set_node_data_expression(float heading, float pitch, float bank, ::gamecore::ExpressionWork* base, int nodeID,
                              int convMode);

namespace manager {
int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                     int32_t* collDB, void* filterCB, int32_t filterParam);
}
namespace manager {
inline float GAMEUTIL_get_dist_ratio(float val, float near_, float far_);
}
namespace kernel {
inline float powf(float x, float y);
}
namespace manager {
inline float GAMEUTIL_get_interp_value(float a, float b, float t);
}  // game_util/pitch.h:231
namespace manager {
void SetCharacterClassRootQuaternion(uint8_t* charClass, const float* quat);  // 0x40243638
}
namespace kernel {
// 0x4000F9D8.  (q, angle, axis): a1/a2 are both GPRs there, so the order is recoverable
// and is not the EABI cross-pool ambiguity.
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle, const float* axis);
}
extern "C" std::int64_t character_ikcolattrfilter(std::int32_t* entry, std::int32_t param);

namespace gamecore {

extern "C" std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj);
inline void nico_IK_getAddSubPosition(uint8_t* out, uint8_t* ikParam, uint8_t* matrix);
extern void begin_nico_sight_on(float range, uint32_t sightWork, uint32_t target, uint32_t buttonCtx);
extern "C" std::int64_t is_doing_nico_sight_on(std::uint32_t sightPtr);
extern void end_nico_sight_on(int target);
extern void nico_setHorseRidingStatusForHorse(float p1, uint64_t horse, uint64_t bridle, uint32_t p4, uint32_t p5);

extern std::int32_t bossStatBootChk();  // GAMECORE 0x4010FBA8 -- 0 args, int32_t (registry)
extern "C" std::int32_t updatePowerWork(float heapupRate, float heapup2Rate, float jumpupRate, std::uint32_t obj);
extern std::uintptr_t GetPlayerControlButtonContext();
extern std::int32_t nico_GetPlayerCharacterRidingHorseObject(uint64_t obj);

inline uint32_t getWeaponAimTargetPos(std::uintptr_t outPos, int param2, uint64_t param3);

// Exact port of nico_playerIK_attention_head (RETAIL GAMECORE 0x4017B0F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171F50 -- character work offsets
// UPGRADED: mods -- nico_playerIK_attention_head is hookable
inline void nico_playerIK_attention_head(uint64_t nicoObj) {
    AOM_MOD_HOOK(nico_playerIK_attention_head, nicoObj);
    uint32_t playerObj = *reinterpret_cast<uint32_t*>(nicoObj);

    const int64_t objType3 = static_cast<int64_t>(getObjectType3Flags(static_cast<int32_t>(playerObj)));
    uint64_t aiWork = static_cast<uint64_t>(
        reinterpret_cast<std::uintptr_t>(::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(playerObj))));
    int ikInterest = static_cast<int>(aiWork) + static_cast<int>(offsetof(::gamecore::PlayerWork, attentionHead));

    uint32_t aimTargetPos[4] = {0, 0, 0, 0};

    if (objType3 == 1) {
        const int64_t aimFound =
            static_cast<int64_t>(getWeaponAimTargetPos(reinterpret_cast<std::uintptr_t>(aimTargetPos),
                                                       static_cast<int>(aiWork), static_cast<uint64_t>(playerObj)));
        if (aimFound == 1) {
            ::manager::begin_motion_ik_interest(
                reinterpret_cast<::manager::MotionIkInterest*>(static_cast<std::uintptr_t>(ikInterest)));
        } else {
            ::manager::request_end_motion_ik_interest(ikInterest);
            const uint32_t* zeroPoint = reinterpret_cast<const uint32_t*>(::ZeroPoint);
            aimTargetPos[0] = zeroPoint[0];
            aimTargetPos[1] = zeroPoint[1];
            aimTargetPos[2] = zeroPoint[2];
            aimTargetPos[3] = zeroPoint[3];
        }
    } else {
        ::manager::request_end_motion_ik_interest(ikInterest);
        const uint32_t* zeroPoint = reinterpret_cast<const uint32_t*>(::ZeroPoint);
        aimTargetPos[0] = zeroPoint[0];
        aimTargetPos[1] = zeroPoint[1];
        aimTargetPos[2] = zeroPoint[2];
        aimTargetPos[3] = zeroPoint[3];
    }

    // 40171fe0 `lwc1 f12,-28288(v0)` -> gcGlobalVar+0x180 = 0x40209180.
    // UNRECOVERABLE: the float's POSITION in the parameter list.  a0=ikInterest (40171fdc),
    // a1=nicoObj (40171fe4) and a2=sp (40171fec) are recovered, but PS2 EABI draws GPR and
    // FP argument registers from independent pools, so no disassembly can place f12 among
    // them.  CHOICE: float LAST.  Tie-breaker: it is the order of the definition
    // (manager/motion/motion_matrix_of_childs.h) and of the callee's only other call site
    // (player/nico_player.h).
    ::manager::doit_motion_ik_interest(
        reinterpret_cast<::manager::MotionIkInterest*>(static_cast<std::uintptr_t>(ikInterest)),
        reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(nicoObj)), reinterpret_cast<uint8_t*>(&aimTargetPos[0]),
        gcGlobal()->gameDelta);
}

// Exact port of player_resetSlipEffect (PREVIEW GAMECORE 0x40185C58):
// UPGRADED: mods -- player_resetSlipEffect is hookable
inline void player_resetSlipEffect(uint64_t unusedPlayerObj, int* slipEffectObj) {
    AOM_MOD_HOOK(player_resetSlipEffect, unusedPlayerObj, slipEffectObj);
    if (*slipEffectObj != 0) {
        ::kernel::isysRequestDeleteObj(*slipEffectObj);
        *slipEffectObj = 0;
    }
}

// Exact port of nico_player_colfit_GetLower (RETAIL GAMECORE 0x40191838)
// UPGRADED: mods -- nico_player_colfit_GetLower is hookable
// BUILD: RETAIL. `nico_player_colfit_GetLower
inline void nico_player_colfit_GetLower(void* ikParam) {
    AOM_MOD_HOOK(nico_player_colfit_GetLower, ikParam);
    // GAMECORE anonymous .bss (sym_idx=4, sect=11); host storage src/link/link_globals.cpp.
    // The array BASE is .bss+0x7C90, so a PS2 addend maps in as (addend - 0x7C90).
    extern uint32_t gPlayerColfitBlock[];
    uint8_t* const bss = reinterpret_cast<uint8_t*>(gPlayerColfitBlock);
    constexpr int kBlockBase = 0x7C90;

    uint8_t* const scratch = bss + (0x7CB0 - kBlockBase);
    uint8_t* const result = bss + (0x7CC0 - kBlockBase);

    // 4019183C / 40191850 / 40191858: a0 = a2 = .bss+0x7CB0, a1 = the incoming IK-param pointer.
    nico_IK_getAddSubPosition(scratch, reinterpret_cast<uint8_t*>(ikParam), scratch);

    // 40191860 `lq v1,0(s0)` / 40191870 `sq v1,0(v0)` -- one 16-byte quadword copy.
    uint64_t* src = reinterpret_cast<uint64_t*>(scratch);
    uint64_t* dst = reinterpret_cast<uint64_t*>(result);
    dst[0] = src[0];
    dst[1] = src[1];
}

// Exact port of nico_player_colfit_GetUpper (RETAIL GAMECORE 0x40191880)
// UPGRADED: mods -- nico_player_colfit_GetUpper is hookable
inline void nico_player_colfit_GetUpper(void* ikParam) {
    AOM_MOD_HOOK(nico_player_colfit_GetUpper, ikParam);
    // Same anonymous .bss block as nico_player_colfit_GetLower above.
    extern uint32_t gPlayerColfitBlock[];
    uint8_t* const bss = reinterpret_cast<uint8_t*>(gPlayerColfitBlock);
    constexpr int kBlockBase = 0x7C90;

    uint8_t* const output = bss + (0x7CD0 - kBlockBase);

    // a2 is read-only in the callee (`vec4f vf8 = load(matrix)`), so the const_cast onto its
    // non-const uint8_t* parameter never writes through the KERNEL constant.
    nico_IK_getAddSubPosition(output, reinterpret_cast<uint8_t*>(ikParam),
                              reinterpret_cast<uint8_t*>(const_cast<float*>(::ZeroPoint)));
}

// Exact port of nico_player_avoid_ControlRootY (RETAIL GAMECORE 0x40191F48)
// UPGRADED: mods -- nico_player_avoid_ControlRootY is hookable
inline void nico_player_avoid_ControlRootY(uint8_t* work) {
    AOM_MOD_HOOK(nico_player_avoid_ControlRootY, work);
    // Every work field is FOUR bytes: 0x40191F60 `lw a0,0(s0)` (the jal delay slot),
    // 0x40191F64 `lw v1,20(s0)`, 0x40191F6C `lw v0,8(s0)`.
    const ::manager::MotIkCtrlWork* const ik = reinterpret_cast<const ::manager::MotIkCtrlWork*>(work);
    const int32_t objId = static_cast<int32_t>(ik->characterObj);
    ::manager::CharacterClass* const charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
    const int32_t nodeIdx = ik->nodeIndex;
    uint8_t* const nodeTable = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ik->matrices));
    uint8_t* const node = nodeTable + (static_cast<uint32_t>(nodeIdx) << 6);

    // The frame lives in the low-4GB arena: ClipCollisionFinderCallBack takes rayCtx and
    // rayStart as 4-byte words.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x70, 0x10);
    float* const rayStart = reinterpret_cast<float*>(s_frame);       // sp+0x00
    float* const rayEnd = reinterpret_cast<float*>(s_frame + 0x10);  // sp+0x10
    // sp+0x20 .. sp+0x6F: the callee's rayCtx, 80 bytes up to the s0 save at sp+0x70.  Left
    // uninitialised exactly as the binary leaves it -- the +0x44 read below is reached only when
    // the finder returned a hit, which is the same path that filled rayCtx+0x40.
    int32_t* const rayCtx = reinterpret_cast<int32_t*>(s_frame + 0x20);

    std::memcpy(rayStart, node + 0x30, 16);
    std::memcpy(rayEnd, node + 0x30, 16);
    rayStart[1] = charClass->layout.rootPos[1];
    rayEnd[1] = *reinterpret_cast<float*>(node + 0x34) + 0x1.333332p-3f;

    int32_t* const hit = ::manager::ClipCollisionFinderCallBack(
        reinterpret_cast<uint8_t*>(rayCtx), rayStart, reinterpret_cast<const int32_t*>(rayEnd),
        &charClass->collisionFinderCount, reinterpret_cast<void*>(&character_ikcolattrfilter), 0);

    // 0x40191FC8 `lwc1 f0,20(sp)` is the delay slot of the 0x40191FC4 branch: the re-read of the
    // end .y happens on both paths, and it is the OFFSET value, not the node's own Y.
    const float endY = rayEnd[1];
    if (hit != nullptr) {
        const float hitY = reinterpret_cast<const ::manager::CollisionPoint*>(rayCtx)->hitPoint[1];
        charClass->layout.rootPos[1] = charClass->layout.rootPos[1] - (endY - hitY);
    }
}

// Exact port of nico_player_pendulum_Leg (RETAIL GAMECORE 0x40191D78)
// UPGRADED: mods -- nico_player_pendulum_Leg is hookable
inline void nico_player_pendulum_Leg(void* ikParam) {
    AOM_MOD_HOOK(nico_player_pendulum_Leg, ikParam);
    // ::manager::GetCharacterClass and
    // ::manager::ClipCollisionFinderCallBack are forward-declared at file scope above
    // (namespace-opening and extern "C" are both illegal at block scope, C2598).
    // GAMECORE anonymous .bss (sym_idx=4, sect=11); host storage src/link/link_globals.cpp.
    // The array BASE is .bss+0x7C90, so a PS2 addend maps in as (addend - 0x7C90).
    extern uint32_t gPlayerColfitBlock[];
    uint8_t* const bss = reinterpret_cast<uint8_t*>(gPlayerColfitBlock);
    constexpr int kBlockBase = 0x7C90;

    // The frame lives in the low-4GB arena: ClipCollisionFinderCallBack takes stackBuf and
    // tempVec1 as 4-byte words.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x60, 0x10);
    float* const tempVec1 = reinterpret_cast<float*>(s_frame + 0x50);  // sp+0x50
    float* const tempVec2 = reinterpret_cast<float*>(s_frame + 0x40);  // sp+0x40
    float* const stackBuf = reinterpret_cast<float*>(s_frame);         // sp+0x00

    // Get object from ID at ikParam+0
    int obj_id = *reinterpret_cast<int*>(ikParam);
    ::manager::CharacterClass* objData =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj_id)));

    // 40191D80/40191D90: s0 = .bss+0x7C90.
    uint8_t* const baseVec = bss + (0x7C90 - kBlockBase);
    void* offsetVec = reinterpret_cast<void*>(reinterpret_cast<intptr_t>(ikParam) + 0x20);

    float* base = reinterpret_cast<float*>(baseVec);
    float* offset = reinterpret_cast<float*>(offsetVec);
    tempVec1[0] = base[0] + offset[0];
    tempVec1[1] = base[1] + offset[1];
    tempVec1[2] = base[2] + offset[2];
    tempVec1[3] = base[3];

    void* bonePtr = reinterpret_cast<void*>(&objData->collisionFinderCount);
    int32_t* hit = ::manager::ClipCollisionFinderCallBack(
        reinterpret_cast<uint8_t*>(stackBuf), tempVec1, reinterpret_cast<const int32_t*>(baseVec),
        reinterpret_cast<int32_t*>(bonePtr), reinterpret_cast<void*>(&character_ikcolattrfilter), 0);

    *reinterpret_cast<uint32_t*>(bss + (0x7CE4 - kBlockBase)) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(hit));

    if (hit != nullptr) {
        // 40191DDC/E0/E4/E8/EC/F0: a0 = s1, a1 = sp+0x40, a2 = s0, a3 = .bss+0x7CD0,
        // t0 = .bss+0x7CC0, t1 = 1.
        float resultFloat = ::gamecore::solveTwoBoneIK(ikParam, tempVec2, baseVec, bss + (0x7CD0 - kBlockBase),
                                                       bss + (0x7CC0 - kBlockBase), 1);
        // 40191E04/40191E08 `swc1 f0,0x7CE0(.bss)`.
        *reinterpret_cast<float*>(bss + (0x7CE0 - kBlockBase)) = resultFloat;
    }
}

// Exact port of test (PREVIEW GAMECORE 0x4017FFD8):
// UPGRADED: mods -- test is hookable
inline float test(float pitchPosNear, float pitchPosFar, float pitchNegNear, float pitchNegFar, float yawPos,
                  float yawNeg, float pitch, float yaw) {
    AOM_MOD_HOOK(test, pitchPosNear, pitchPosFar, pitchNegNear, pitchNegFar, yawPos, yawNeg, pitch, yaw);
    float bias;
    if (0.0f <= yaw) {        // 4017ffe8 c.ole.s f0,f19 / 4018001c bc1f
        bias = yaw * yawPos;  // 40180028 mul.s f12,f19,f16
    } else {
        bias = -(yaw * yawNeg);  // 40180030 mul.s / 40180034 neg.s
    }
    const double base = static_cast<double>(bias);  // 40180038 fptodp -> s3

    double acc;
    if (0.0f <= pitch) {                              // 40180048 c.ole.s f0,f20 / 4018004c bc1f
        const double t = static_cast<double>(pitch);  // 4018005c fptodp -> s1
        const float m = pitch * pitchPosNear;         // 4018007c mul.s f12,f20,f22 (bltz delay slot)
        if (t < 0.5) {                                // 40180070 dpcmp / 40180078 bltz
            acc = static_cast<double>(m + m);         // 40180138 add.s / 40180134 fptodp
        } else {
            const double w = static_cast<double>(m + m);           // 40180084 add.s / 40180080 fptodp -> s0
            const double d = t - 0.5;                              // 40180094 dpsub
            const double u = d + d;                                // 401800a4 dpadd -> s1
            acc = w * (1.0 - u)                                    // 401800bc dpsub / 401800cc dpmul -> s0
                  + u * static_cast<double>(pitch * pitchPosFar);  // 401800d8 fptodp / 401800e8 dpmul
        }  // 401800f8 dpadd
    } else {
        const double t = static_cast<double>(pitch);      // 40180108 fptodp -> s1
        const float m = pitch * -pitchNegNear;            // 4018012c neg.s (blez delay slot) / 40180130,40180158 mul.s
        if (t <= -0.5) {                                  // 40180120 dpcmp / 40180128 blez
            const double w = static_cast<double>(m + m);  // 40180160 add.s / 4018015c fptodp -> s0
            const double s = t + 0.5;                     // 40180174 dpadd
            const double q = s + s;                       // 40180184 dpadd -> s1
            acc = w * (q + 1.0)                           // 4018019c dpadd / 401801ac dpmul -> s0
                  - q * static_cast<double>(pitch * -pitchNegFar);  // 401801bc fptodp / 401801cc dpmul
        } else {                                                    // 401801dc dpsub
            acc = static_cast<double>(m + m);                       // 40180138 add.s / 40180134 fptodp
        }
    }
    return static_cast<float>(acc + base);  // 40180144 / 401801ec dpadd, 401801f8 dptofp
}

// Exact port of playerSkelFocusClamp (PREVIEW GAMECORE 0x40180230)
// Name invented: not in the binary
// UPGRADED: mods -- playerSkelFocusClamp is hookable
inline void playerSkelFocusClamp(float yaw, float pitch, float yawScale, float pitchScale,
                                 ::gamecore::ExpressionWork* expression) {
    AOM_MOD_HOOK(playerSkelFocusClamp, yaw, pitch, yawScale, pitchScale, expression);
    yawScale = yawScale * 0.0f;
    float yawFrom = -yawScale;
    float yawHi = yaw;
    if (yaw <= 1.15f) {
        yawHi = 1.15f;
    }
    float yawLo = -1.15f;
    if (yaw < -1.15f) {
        yawLo = yaw;
    }
    float pitchHi = 0.9f;
    if (0.9f < pitch) {
        pitchHi = pitch;
    }
    float pitchLo = -0.9f;
    if (pitch < -0.9f) {
        pitchLo = pitch;
    }
    float pitchRatio;
    if (0.0f <= pitch) {
        pitchRatio = ::manager::GAMEUTIL_get_dist_ratio(pitch, pitchScale * 0.0f, pitchHi);
    } else {
        pitchRatio = ::manager::GAMEUTIL_get_dist_ratio(pitch, pitchLo, -(pitchScale * 0.0f));
        pitchRatio = 1.0f - pitchRatio;
    }
    pitchRatio = ::kernel::powf(pitchRatio, 1.0f);  // 4018032c jal
    float yawRatio;
    if (0.0f <= yaw) {
        yawRatio = ::manager::GAMEUTIL_get_dist_ratio(yaw, yawScale, yawHi);
        yawRatio = 1.0f - yawRatio;
    } else {
        yawRatio = ::manager::GAMEUTIL_get_dist_ratio(yaw, yawLo, yawFrom);
    }
    float blendedYaw = yaw;
    if (yawRatio < pitchRatio) {
        if (0.0f <= yaw) {
            yawFrom = yawScale;
        }
        blendedYaw = ::manager::GAMEUTIL_get_interp_value(yawFrom, yaw, pitchRatio - yawRatio);  // 401803a4 jal
    }

    float heading, pitchAngle, bank;

    heading = test(0x1.48p+4f, 0x1.0b70a2p+5f, 0x1.2147aep+0f, 0x1.3ae146p+0f, 0x1.2147aep+0f, 0x1.2147aep+0f, pitch,
                   blendedYaw);
    pitchAngle = test(-0x1.1p+3f, -0x1.b6b850p+3f, -0x1.39eb84p+3f, -0x1.59c28ep+4f, -0x1.09eb84p+3f, -0x1.b051eap+3f,
                      pitch, blendedYaw);
    bank = test(-0x1.97ae14p+4f, -0x1.5f5c28p+4f, 0x1.af5c28p+2f, -0x1.e147aep+1f, -0x1.9d70a2p+2f, 0x1.bdc28ep+3f,
                pitch, blendedYaw);
    set_node_data_expression(
        heading, pitchAngle, -bank, expression,
        static_cast<int>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HARA"))),
        0);

    heading = test(-0x1.1bae14p+4f, -0x1.02b850p+4f, -0x1.f8a3d6p+3f, -0x1.22f5c2p+5f, -0x1.5f0a3cp+3f, -0x1.2451eap+4f,
                   pitch, blendedYaw);
    pitchAngle = test(0x1.0a3d70p+1f, 0x1.aa3d70p+2f, 0x1.21eb84p+3f, 0x1.1eb850p+3f, 0x1.b70a3cp+2f, 0x1.b0a3d6p+2f,
                      pitch, blendedYaw);
    bank = test(-0x1.5d70a2p+4f, -0x1.8ca3d6p+4f, -0x1.728f5cp+2f, 0x1.051eb8p-1f, -0x1.0b0a3cp+4f, 0x1.4f5c28p+0f,
                pitch, blendedYaw);
    set_node_data_expression(
        heading, pitchAngle, -bank, expression,
        static_cast<int>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_MUNE"))),
        0);

    heading = test(0x1.2b3332p+3f, 0x1.44ccccp+4f, 0x1.999998p+3f, 0x1.5b3332p+4f, 0x1.8cccccp+2f, 0x1.333332p+3f,
                   pitch, blendedYaw);
    pitchAngle = test(-0x1.b66666p+2f, 0x1.8b3332p+3f, -0x1.a99998p+2f, -0x1.719998p+3f, 0x1.5b3332p+3f,
                      -0x1.f66666p+2f, pitch, blendedYaw);
    bank = test(0x1.2170a2p+5f, 0x1.ac7ae0p+4f, 0x1.58f5c2p+3f, 0x1.e51eb8p+2f, 0x1.3eb850p+2f, -0x1.7a3d70p+3f, pitch,
                blendedYaw);
    set_node_data_expression(
        heading, pitchAngle, -bank, expression,
        static_cast<int>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_KUBI"))),
        0);

    heading = test(-0x1.93d70ap+3f, -0x1.8d70a2p+3f, -0x1.01eb84p+4f, -0x1.851eb8p+4f, -0x1.ca3d70p+3f, 0x1.170a3cp+1f,
                   pitch, blendedYaw);
    pitchAngle = test(0x1.c570a2p+4f, 0x1.b7d70ap+4f, -0x1.c28f5cp-4f, -0x1.16b850p+3f, -0x1.0d1eb8p+3f,
                      -0x1.67ae14p+1f, pitch, blendedYaw);
    bank = test(-0x1.a0f5c2p+3f, -0x1.687ae0p+4f, -0x1.bdc28ep+3f, -0x1.ea8f5cp+3f, -0x1.943d70p+5f, 0x1.1deb84p+4f,
                pitch, blendedYaw);
    set_node_data_expression(
        heading, pitchAngle, -bank, expression,
        static_cast<int>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HEAD"))),
        0);

    heading = test(0x1.2170a2p+4f, 0x1.27851ep+5f, -0x1.570a3cp+3f, -0x1.228f5cp+4f, 0x1.451eb8p+1f, 0x1.451eb8p+1f,
                   pitch, blendedYaw);
    pitchAngle = test(0x1.a8f5c2p+3f, 0x1.0428f4p+3f, 0x1.9cccccp+2f, -0x1.f0a3d6p-1f, 0x1.c2147ap+4f, 0x1.a428f4p+3f,
                      pitch, blendedYaw);
    bank = test(0x1.851eb8p-2f, 0x1.8f5c28p-2f, 0x1.8f5c28p-2f, 0x1.5c28f4p-1f, 0x1.8f5c28p-2f, 0x1.8f5c28p-2f, pitch,
                blendedYaw);
    set_node_data_expression(heading, pitchAngle, -bank, expression,
                             static_cast<int>(::kernel::xff_import::rd32(
                                 ::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_RIGHT_SHOULDER"))),
                             0);

    heading = test(-0x1.147aep+0f, -0x1.deb850p+2f, 0x1.21eb84p+4f, -0x1.5c28f4p+3f, 0x1.0b851ep+4f, 0x1.3a3d70p+3f,
                   pitch, blendedYaw);
    pitchAngle = test(0x1.1e147ap+2f, 0x1.07ae14p+2f, -0x1.c28f5cp-1f, -0x1.a3d70ap+5f, 0x1.6e147ap+2f, 0x1.5a3d70p+3f,
                      pitch, blendedYaw);
    bank = test(-0x1.3fd70ap+4f, -0x1.f4ccccp+4f, 0x1.1a3d70p+2f, 0x1.7b47aep+5f, -0x1.1b0a3cp+4f, -0x1.3b1eb8p+5f,
                pitch, blendedYaw);
    set_node_data_expression(
        heading, pitchAngle, -bank, expression,
        static_cast<int>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_R"))),
        0);

    heading = test(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    pitchAngle = test(-0x1.40a3d6p+4f, -0x1.40a3d6p+4f, -0x1.6e147ap+3f, -0x1.ef5c28p+2f, 0x1.228f5cp+2f,
                      0x1.951eb8p+3f, pitch, blendedYaw);
    bank = test(0x1.6c7ae0p+5f, 0x1.933332p+3f, 0x1.133332p+3f, 0.0f, 0x1.d4ccccp+4f, 0.0f, pitch, blendedYaw);
    set_node_data_expression(
        heading, pitchAngle, -bank, expression,
        static_cast<int>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_UDE_R"))),
        1);

    heading = test(-0x1.179998p+5f, 0x1.500a3cp+6f, 0x1.380a3cp+6f, 0x1.9eb850p-1f, 0x1.29ae14p+5f, -0x1.0c28f4p+2f,
                   pitch, blendedYaw);
    pitchAngle = test(-0x1.34p+4f, -0x1.70e146p+5f, -0x1.a9c28ep+4f, 0x1.df5c28p+2f, -0x1.7828f4p+4f, -0x1.a3d70ap-2f,
                      pitch, blendedYaw);
    bank = test(0x1.84ccccp+3f, -0x1.4f0a3cp+5f, -0x1.6bd70ap+5f, 0x1.d4f5c2p+4f, -0x1.1cc28ep+6f, 0x1.851eb8p+4f,
                pitch, blendedYaw);
    set_node_data_expression(heading, pitchAngle, -bank, expression,
                             static_cast<int>(::kernel::xff_import::rd32(
                                 ::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_R"))),
                             0);

    heading = test(0x1.87ae14p+1f, 0x1.87ae14p+1f, 0x1.d47ae0p+1f, 0x1.87ae14p+1f, 0x1.970a3cp+2f, 0x1.87ae14p+1f,
                   pitch, blendedYaw);
    pitchAngle = test(0x1.77ae14p+2f, 0x1.c51eb8p+0f, 0x1.7c28f4p+1f, 0x1.3f0a3cp+3f, 0x1.1eb850p-4f, 0x1.3f0a3cp+3f,
                      pitch, blendedYaw);
    bank = test(0x1.266666p+0f, 0x1.266666p+0f, 0x1.266666p+0f, 0x1.266666p+0f, 0x1.266666p+0f, 0x1.266666p+0f, pitch,
                blendedYaw);
    set_node_data_expression(heading, pitchAngle, -bank, expression,
                             static_cast<int>(::kernel::xff_import::rd32(
                                 ::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_LEFT_SHOULDER"))),
                             0);

    heading =
        test(-0x1.6cccccp+3f, -0x1.b66666p+2f, -0x1.566666p+2f, -0x1.68p+3f, -0x1.38p+3f, 0x1.6p+1f, pitch, blendedYaw);
    pitchAngle = test(0x1.fd70a2p+1f, 0x1.31eb84p+2f, 0x1.1c28f4p+3f, -0x1.dae146p+2f, 0x1.328f5cp+3f, 0x1.51eb84p+2f,
                      pitch, blendedYaw);
    bank = test(-0x1.747ae0p+3f, -0x1.17eb84p+5f, -0x1.68b850p+5f, -0x1.84a3d6p+4f, -0x1.4e3d70p+4f, -0x1.c6147ap+3f,
                pitch, blendedYaw);
    set_node_data_expression(
        heading, pitchAngle, -bank, expression,
        static_cast<int>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_JOWA_L"))),
        0);

    heading = test(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    pitchAngle = test(0x1.47ae14p+0f, -0x1.0e147ap+2f, -0x1.0a3d70p+3f, -0x1.8e147ap+2f, 0x1.3851eap+2f, 0x1.c5c28ep+3f,
                      pitch, blendedYaw);
    bank = test(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pitch, blendedYaw);
    set_node_data_expression(
        heading, pitchAngle, -bank, expression,
        static_cast<int>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_UDE_L"))),
        1);
}

}  // namespace gamecore
namespace manager {
inline void CharaCtrlSetOutsideScriptCtrlStatus(uint8_t* obj, int bitIndex);
inline int32_t sePlaySystemSound(int32_t seId);
inline int32_t SetLayoutObjAccessSwitch(int32_t obj, int32_t flag);  // MANAGER 0x4026EE30
}  // namespace manager
namespace kernel {
inline void isysRequestDeleteObj(int32_t objPtr);
}  // KERNEL 0x40019AC8
namespace gamecore {
extern "C" inline int32_t* getSObjNode(int32_t obj);
inline void nico_setFruitsFlag(uint32_t objId);
inline void tailsFlagSet(uint32_t areaId, uint32_t tailId);
inline void setTailCutTime();
inline void addPlayerMaxHp(float delta);     // player/attack_power_decay.h
inline void addPlayerMaxGrip(float amount);  // player/grip.h
inline void addPlayerHp(float delta);        // player/player_vitals.h
inline void addPlayerGrip(float amount);     // player/player_vitals.h
inline float getPlayerMaxHp();
inline void aom_netPickupGain(float maxHp, float maxGrip);      // link/bridges/net_pickups.h
extern int DldSysUndefSymbol;                                   // link/link_globals.cpp
extern "C" inline int32_t getSObjNodeBySubObj(int32_t subObj);  // ai/small_manager.h

// Exact port of handleFruitTailReward (RETAIL GAMECORE 0x40177358), unnamed FUN_40177358
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016F070 -- the fruit raises max HP/grip and refills HP/grip (max HP topped to 100), a cut tail ends its script; stage-object node and character work offsets (SCRFoodTakeEnd forms the retail address)
// UPGRADED: online -- the max HP and grip of what this machine's player eats go to every other player too
// UPGRADED: mods -- handleFruitTailReward is hookable
inline void handleFruitTailReward(void* ctx) {
    AOM_MOD_HOOK(handleFruitTailReward, ctx);
    namespace xi = ::kernel::xff_import;
    ::gamecore::PlayerWork* const work = reinterpret_cast<::gamecore::PlayerWork*>(
        reinterpret_cast<std::uintptr_t>(::gamecore::GetSCRCharaAIWorkPtr(ctx)));
    auto item = [work]() -> uint32_t { return static_cast<uint32_t>(work->itemPrevious); };

    const std::uintptr_t sc = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(item()))));
    const uint32_t refAddr = reinterpret_cast<const ::manager::ScriptClassHeader*>(sc)->scriptDataRef;
    const uint32_t back = xi::rd32(refAddr) & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t def = back ? xi::rd32(refAddr - back) : 0;
    const uint32_t rec = (def != 0 && def != static_cast<uint32_t>(DldSysUndefSymbol))
                             ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(def)->dataAdrs
                             : 0;

    if (rec != 0) {
        const float* fp = ::kernel::ps2mem::ps2ptr<const float>(rec);
        if (fp[0] != 0.0f)
            ::manager::sePlaySystemSound(static_cast<int32_t>(xi::rd32(xi::resolveImport("SeList_hp_max"))));
        if (fp[1] != 0.0f)
            ::manager::sePlaySystemSound(static_cast<int32_t>(xi::rd32(xi::resolveImport("SeList_grip_max"))));
        aom_netPickupGain(fp[0], fp[1]);
        addPlayerMaxHp(fp[0]);
        const float shortOf100 = 100.0f - getPlayerMaxHp();
        if (0.0f < shortOf100)
            addPlayerMaxHp(shortOf100);
        addPlayerMaxGrip(fp[1]);
        addPlayerHp(fp[2]);
        addPlayerGrip(fp[3]);
    }

    const uint32_t tailDeath = xi::resolveImport("ControlMode_GEX_TAIL_DEATH");
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(item()));
    if ((tailDeath ? xi::rd32(tailDeath) : 0) == cc->controlMode) {
        const std::uintptr_t node =
            static_cast<std::uint32_t>(::gamecore::getSObjNodeBySubObj(static_cast<int32_t>(item())));
        ::manager::SetLayoutObjAccessSwitch(static_cast<int>(item()), static_cast<char>(0));
        ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<uint8_t>(item()),
            static_cast<int>(::kernel::xff_import::importedRecordField(
                "ScriptCtrlDef_SCREnd", offsetof(::gamecore::ScriptCtrlDef, statusBit))));
        if (node != 0) {
            const SmallManagerNode* const sn = reinterpret_cast<const SmallManagerNode*>(node);
            tailsFlagSet(sn->area, static_cast<uint32_t>(sn->flagId));
            setTailCutTime();
        }
    } else {
        nico_setFruitsFlag(item());
        ::kernel::isysRequestDeleteObj(static_cast<int32_t>(item()));
    }
    work->itemPrevious = 0;
    work->itemCurrent = 0;
}

// Exact port of nico_playerRootReverseByZRot (RETAIL GAMECORE 0x4017BA80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172908 -- character class offsets
// UPGRADED: mods -- nico_playerRootReverseByZRot is hookable
inline void nico_playerRootReverseByZRot(int32_t obj) {
    AOM_MOD_HOOK(nico_playerRootReverseByZRot, obj);
    using namespace vu0;

    // `addiu sp,sp,-96` with the callee saves at sp+0x30..0x57: sp+0x00/0x10/0x20 are the
    // whole local frame.
    alignas(16) float turnQuat[4];
    alignas(16) float axisRotQuat[4];
    alignas(16) float conjQuat[4];

    ::manager::CharacterClass* const charClassObj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40172928
    uint8_t* const charClass = reinterpret_cast<uint8_t*>(charClassObj);
    // 4017293c `addiu a1,zero,-32768` -- a half turn in the 16-bit angle space.
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(axisRotQuat, static_cast<std::int16_t>(-32768),
                                                         ::ZUnitVector);  // 40172944

    // 40172950..40172980  q1 = IdentityQuaternion (first lqc2), q2 = sp+0x10 (second).
    store(turnQuat, quat_mul(load(axisRotQuat), load(::IdentityQuaternion)));

    // 40172988..40172994  conjugate into sp+0x20.
    {
        const vec4f vf11 = load(turnQuat);
        const float negOne = VF00.x - VF00.w;                                               // 4017298c vsubbc.x.w
        store(conjQuat, vec4f{vf11.x * negOne, vf11.y * negOne, vf11.z * negOne, vf11.w});  // 40172990 vmulbc.xyz.x
    }

    float* const pos = &charClassObj->motionInterpRootOfs[0];  // 40172998

    // ---- 4017299c..40172a10: conjugate -> rotation matrix, applied to *(charClass+0x6C0) ----
    const vec4f vf8 = load(pos);  // 4017299c
    vec4f r0, r1, r2;
    quat_matrix_rows(load(conjQuat), r0, r1, r2);      // 401729a0..401729fc
    store(pos, mat4_mul_vec4(r0, r1, r2, VF00, vf8));  // 40172a00..a10

    // 40172a14  a0 = s3, the incoming object saved across both calls.
    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    // 40172a1c `lw v1,316(v0)` is a 4-byte load: read the PS2 pointer field as int32_t and
    // widen through the 1:1 memory model, not as a host-width pointer.
    const float* const baseQuat = ::kernel::ps2mem::ps2ptr<const float>(
        static_cast<std::uint32_t>(static_cast<const std::int32_t>(layoutClass->quatPtr.addr)));

    // 40172a20..40172a50  q1 = *(layoutClass+0x13C) (first lqc2), q2 = sp+0x00 (second).
    store(turnQuat, quat_mul(load(turnQuat), load(baseQuat)));

    ::manager::SetCharacterClassRootQuaternion(charClass, turnQuat);  // 40172a58
}

}  // namespace gamecore

#include "../nico/nico_common.h"

#include "../demo/demo_common.h"
#include "../horse/horse_common.h"
#include "player_common.h"

#include "../boss/evis.h"
// === end transitional wrapper ===
