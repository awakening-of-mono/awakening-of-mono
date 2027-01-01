#pragma once

#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/platform/coop_whistle_backend.h"  // horseCallBegin (UPGRADED)
#include "../ios/isys_accessors.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "character_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../stage/stage_layout_struct.h"
#include "sscript_work_struct.h"

namespace manager {
void* initScriptCharObj(uint32_t, uint32_t*, uint32_t*, int, void*, uint32_t, uint32_t, uint32_t);
inline void ResetCharacterObj4DDynamicsInfo(void* obj);
inline void DeleteAllActiveScriptAnimationObj();
unsigned int rand();  // character/character_class_node_quaternion_pos.h
}

inline void allArrowRelease();  // demo/arrow_manager.h

namespace gamecore {

// Forward declarations needed by this file (inside namespace, matching usage context)
extern void _gameFlagCls(uint32_t flagId);  // clear game flag by ID
inline int getSScriptWork();                // defined later in this file

extern void scrRunM(int count);
extern int32_t MotSpdCtrl_SetSpeed(float speed, char* motWork, char* objData);

// Exact port of SCRDeleteAllActiveScriptAnimationObj (RETAIL GAMECORE 0x40142FA8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013D670 -- releases every arrow first
// UPGRADED: mods -- SCRDeleteAllActiveScriptAnimationObj is hookable
inline int SCRDeleteAllActiveScriptAnimationObj() {
    AOM_MOD_HOOK(SCRDeleteAllActiveScriptAnimationObj);
    ::allArrowRelease();
    ::manager::DeleteAllActiveScriptAnimationObj();
    return 0;
}

// Exact port of initSScriptSystem (PREVIEW GAMECORE 0x40208D18):
// UPGRADED: mods -- initSScriptSystem is hookable
inline void initSScriptSystem() {
    AOM_MOD_HOOK(initSScriptSystem);
    scrRunM(1);
}

// Exact port of SCRSetCharaMotionPlaySpeedRatio (PREVIEW GAMECORE 0x40138CD8).
// UPGRADED: mods -- SCRSetCharaMotionPlaySpeedRatio is hookable
inline int32_t SCRSetCharaMotionPlaySpeedRatio(float speedRatio, char* objData) {
    AOM_MOD_HOOK(SCRSetCharaMotionPlaySpeedRatio, speedRatio, objData);
    return ::gamecore::MotSpdCtrl_SetSpeed(
        speedRatio, ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(cell::gamecore::bossMotSpdCtrl)),  // a0
        objData);                                                                                                // a1
}

// Exact port of SCRCharaTurnDirectInput (RETAIL GAMECORE 0x40142450)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013C7F0 -- character class offsets
// UPGRADED: mods -- SCRCharaTurnDirectInput is hookable
// UNRECOVERABLE: the ORDER of `obj` (GPR a0) and `value` (FP $f12) -- the PS2 EABI draws GPR
//   and FP argument registers from INDEPENDENT pools, so both orders compile to byte-identical
//   PS2 code, and the tree's declarations of this symbol split 5-5 on it.  CHOICE: object
//   first.  TIE-BREAKER (call sites, not declarations): four of the five call sites put the
//   object first; only
//   one does not.  That is also the shape the two declarations
//   nearest those call sites use --
//   character/character_aimain_loop.h:14, both `(uint8_t*, float)`.
inline void SCRCharaTurnDirectInput(uint8_t* obj, float value) {
    AOM_MOD_HOOK(SCRCharaTurnDirectInput, obj, value);
    ::manager::CharacterClass* charaClass = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));
    charaClass->controlDef.stickX = value;
}

// Exact port of SCRCharaDead (RETAIL GAMECORE 0x401424B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013C8E0 -- character class offsets
// UPGRADED: mods -- SCRCharaDead is hookable
inline void SCRCharaDead(char* obj) {
    AOM_MOD_HOOK(SCRCharaDead, obj);
    ::manager::CharacterClass* const cls = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));
    cls->controlDef.buttonFlags |= ::manager::kCharaButtonDead;
}

// Exact port of SCREventConditionOverDistanceToPlayerWorldXZ (PREVIEW GAMECORE 0x40208B38):
// UPGRADED: mods -- SCREventConditionOverDistanceToPlayerWorldXZ is hookable
inline bool SCREventConditionOverDistanceToPlayerWorldXZ(float threshold, uint8_t* param) {
    AOM_MOD_HOOK(SCREventConditionOverDistanceToPlayerWorldXZ, threshold, param);
    using namespace vu0;

    // Get script work pointer
    uint32_t* scriptWork = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(getSScriptWork()));

    // Extract object reference from parameter (offset masking pattern)
    uint32_t paramVal = *reinterpret_cast<uint32_t*>(param);
    uint32_t mask = ::kernel::ps2mem::kBackRefOffsetMask;
    uint32_t offset = paramVal & mask;
    uint8_t* objPtr = nullptr;
    if (offset != 0) {
        objPtr = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(*reinterpret_cast<const uint32_t*>(param - offset)));  // 40208b78 lw
    }

    // Get player object reference
    uint8_t* playerObj = nullptr;
    if (objPtr != nullptr) {
        // DldSysUndefSymbol at 0x40032F94 (bare LO16 0x00032f94 wearing a name resolved)
        extern std::int32_t DldSysUndefSymbol;
        if (objPtr != reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(DldSysUndefSymbol))) {
            // 40208b9c `lw v1,16(t3)` -- 4-byte field; was an 8-byte host read (uint8_t**).
            playerObj = reinterpret_cast<uint8_t*>(
                static_cast<uintptr_t>(reinterpret_cast<::kernel::SheetHeader*>(objPtr)->dataAdrs));
        }
    }

    // Check if script work has data
    if (scriptWork[0] == 0) {
        return false;
    }

    if (playerObj == nullptr) {
        return false;
    }

    // Get geometry for player object
    uint32_t playerGeomId = reinterpret_cast<GameObject*>(playerObj)->loadedObj;
    ::manager::LayoutClass* geom1 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerGeomId)));

    // Get script work field_4 (player reference)
    uint8_t* scriptPlayer = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<SScriptWork*>(scriptWork)->playerLayout));

    const uint8_t* pos1 = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(geom1->posPtr.addr));
    const uint8_t* pos2 = ::kernel::ps2mem::ps2ptr<const uint8_t>(
        reinterpret_cast<const ::manager::LayoutClass*>(scriptPlayer)->posPtr.addr);

    // VU0: compute XZ-plane distance
    vec4f vf5 = load(pos1);
    vec4f vf6 = load(pos2);
    vec4f vf7 = vsub(vf5, vf6);     // vf7 = pos1 - pos2
    vf7 = vmul(vf7, vf7);           // vf7 = vf7 * vf7 (square components)
    vf7 = vaddbc_z(vf7, vf7);       // vf7 = vf7 + vf7.z (broadcast z)
    float distance = vsqrt(vf7.x);  // vsqrt Q,vf7x

    // Compare: threshold <= distance
    return threshold <= distance;
}

// Exact port of SCREventConditionLessDistanceToPlayerWorldXZ (PREVIEW GAMECORE 0x40208C18):
// UPGRADED: mods -- SCREventConditionLessDistanceToPlayerWorldXZ is hookable
inline bool SCREventConditionLessDistanceToPlayerWorldXZ(float threshold, uint8_t* param) {
    AOM_MOD_HOOK(SCREventConditionLessDistanceToPlayerWorldXZ, threshold, param);
    using namespace vu0;

    // Get script work pointer
    uint32_t* scriptWork = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(getSScriptWork()));

    // Extract object reference from parameter (offset masking pattern)
    uint32_t paramVal = *reinterpret_cast<uint32_t*>(param);
    uint32_t mask = ::kernel::ps2mem::kBackRefOffsetMask;
    uint32_t offset = paramVal & mask;
    uint8_t* objPtr = nullptr;
    if (offset != 0) {
        objPtr = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(*reinterpret_cast<const uint32_t*>(param - offset)));  // 40208c58 lw
    }

    // Get player object reference
    uint8_t* playerObj = nullptr;
    if (objPtr != nullptr) {
        // DldSysUndefSymbol at 0x40032F94 (bare LO16 0x00032f94 wearing a name resolved)
        extern std::int32_t DldSysUndefSymbol;
        if (objPtr != reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(DldSysUndefSymbol))) {
            // 40208b9c `lw v1,16(t3)` -- 4-byte field; was an 8-byte host read (uint8_t**).
            playerObj = reinterpret_cast<uint8_t*>(
                static_cast<uintptr_t>(reinterpret_cast<::kernel::SheetHeader*>(objPtr)->dataAdrs));
        }
    }

    // Check if script work has data
    if (scriptWork[0] == 0) {
        return false;
    }

    if (playerObj == nullptr) {
        return false;
    }

    // Additional null check for object field (unique to this function)
    uint32_t playerGeomId = reinterpret_cast<GameObject*>(playerObj)->loadedObj;
    if (playerGeomId == 0) {
        return false;
    }

    // Get geometry for player object
    ::manager::LayoutClass* geom1 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerGeomId)));

    // Get script work field_4 (player reference)
    uint8_t* scriptPlayer = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<SScriptWork*>(scriptWork)->playerLayout));

    const uint8_t* pos1 = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(geom1->posPtr.addr));
    const uint8_t* pos2 = ::kernel::ps2mem::ps2ptr<const uint8_t>(
        reinterpret_cast<const ::manager::LayoutClass*>(scriptPlayer)->posPtr.addr);

    // VU0: compute XZ-plane distance
    vec4f vf5 = load(pos1);
    vec4f vf6 = load(pos2);
    vec4f vf7 = vsub(vf5, vf6);     // vf7 = pos1 - pos2
    vf7 = vmul(vf7, vf7);           // vf7 = vf7 * vf7 (square components)
    vf7 = vaddbc_z(vf7, vf7);       // vf7 = vf7 + vf7.z (broadcast z)
    float distance = vsqrt(vf7.x);  // vsqrt Q,vf7x

    // Compare: distance <= threshold
    return distance <= threshold;
}

// Exact port of SCRResetCharacterObj4DDynamicsInfo (RETAIL GAMECORE 0x40143E20)
// UPGRADED: mods -- SCRResetCharacterObj4DDynamicsInfo is hookable
inline void SCRResetCharacterObj4DDynamicsInfo(void* selfObj) {
    AOM_MOD_HOOK(SCRResetCharacterObj4DDynamicsInfo, selfObj);
    // The callback word is resetCharaObj4DDynamicsInfoThunk below -- kept as the raw PS2 address, see above.
    ::manager::RequestCharacterMotionShiftFunc(
        selfObj, ::kernel::name_registry::handleOf(
                     ::kernel::name_registry::fn::gamecore::resetCharaObj4DDynamicsInfoThunk));  // 0x40143e34 tail call
}

// Exact port of resetCharaObj4DDynamicsInfoThunk (RETAIL GAMECORE 0x40143EF8)
// Name invented: not in the binary
inline void resetCharaObj4DDynamicsInfoThunk(void* charaObj) {
    ::manager::ResetCharacterObj4DDynamicsInfo(charaObj);  // 0x40143f04 tail `j`
}

// Exact port of getSScriptWork (PREVIEW GAMECORE 0x40208D08):
// UPGRADED: mods -- getSScriptWork is hookable
inline int getSScriptWork() {
    AOM_MOD_HOOK(getSScriptWork);
    return static_cast<int>(cell::gamecore::sScriptWork);
}

// Exact port of SCRPlayerLandingRotateBounding (RETAIL GAMECORE 0x40177048)
// UPGRADED: mods -- SCRPlayerLandingRotateBounding is hookable
inline void SCRPlayerLandingRotateBounding(uint32_t* scrWork) {
    AOM_MOD_HOOK(SCRPlayerLandingRotateBounding, scrWork);
    using namespace vu0;

    // Get player work pointer
    ::manager::LayoutClass* playerWork = ::manager::GetLayoutClass(reinterpret_cast<uint8_t*>(scrWork));
    ::manager::LayoutClass* player = playerWork;

    // 40177070..70d0: (rand & 0xffff) / 32767 - 1, times 8192, truncated and negated as an int.
    const float r = ::vu0::ps2_fsub(
        ::vu0::ps2_div(static_cast<float>(static_cast<int32_t>(::manager::rand() & 0xFFFF)), 0x1.fffcp+14f), 1.0f);
    const int16_t angleInt = static_cast<int16_t>(
        static_cast<int32_t>(0u - (static_cast<uint32_t>(::vu0::ps2_cvt_w_s(::vu0::ps2_fmul(r, 8192.0f))) << 16)) >>
        16);

    alignas(16) float rotQuat[4];
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rotQuat, angleInt, ::ZUnitVector);

    alignas(16) uint8_t tempQuat[16];                                      // sp
    store(tempQuat, quat_mul(load(rotQuat), load(::IdentityQuaternion)));  // 401770f8

    // 40177110/14: vf11 = sp (the first product), vf12 = the root quaternion.
    uint8_t* const rootQ = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(player->quatPtr.addr));
    store(rootQ, quat_mul(load(rootQ), load(tempQuat)));  // 40177130

    ::manager::GeoDynamics* boundWork = player->geoDynamics.get();
    // 0x40177148/4c: the relocation names YUnitVector (decoded 0x40035170, +0x30 stale).
    vec4f vf5 = load(player->velocity);
    vec4f vf6 = load(::YUnitVector);
    vec4f acc = vopmula(vf5, vf6);
    vec4f vf7 = vopmsub(acc, vf6, vf5);
    vf7.w = vsub(vf7, vf7).w;
    store(boundWork->groundRotAxis, vf7);

    vf5 = load(boundWork->groundRotAxis);
    vf7 = vmul(vf5, vf5);
    acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7 = vmaddbc_z(acc, VF00, vf7);
    vf5 = vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w)));
    store(boundWork->groundRotAxis, vf5);

    float* const dirX = &player->velocity[0];
    float* const dirY = &player->velocity[1];
    float* const dirZ = &player->velocity[2];
    boundWork->groundRotSpeed[0] =
        ::vu0::ps2_sqrtf(::vu0::ps2_fadd(::vu0::ps2_fmul(*dirX, *dirX), ::vu0::ps2_fmul(*dirZ, *dirZ)));  // 401771b0

    // 0xBE999999 and 0x3F4CCCCC: one ULP off -0.3f and 0.8f.
    *dirY = ::vu0::ps2_fmul(*dirY, -0x1.333332p-2f);
    *dirX = ::vu0::ps2_fmul(*dirX, 0x1.999998p-1f);
    *dirZ = ::vu0::ps2_fmul(*dirZ, 0x1.999998p-1f);
}

inline void begin_object_interest_game_camera(void* gameCamera);

// Exact port of SCRPlayerCallHorse (RETAIL GAMECORE 0x4017A8A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171888 -- character work offsets
// UPGRADED: coop -- with the caller's own horse taken by another player, the free horse answers
// UPGRADED: mods -- SCRPlayerCallHorse is hookable
inline void SCRPlayerCallHorse(void* obj) {
    AOM_MOD_HOOK(SCRPlayerCallHorse, obj);
    ::gamecore::PlayerWork* const aiWork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::GetSCRCharaAIWorkPtr(obj))));
    aiWork->callHorse = 1;
    ::kernel::platform::coop::horseCallBegin(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj)));
    void* gameCam = ::get_game_camera(::gamecore::get_main_cameraman());
    std::int64_t horse = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));
    if (horse != 0) {
        ::gamecore::begin_object_interest_game_camera(gameCam);
    }
}

}  // namespace gamecore

#include "../boss/boss_common.h"
#include "../horse/horse_common.h"
#include "../player/player_common.h"
// === end transitional wrapper ===
