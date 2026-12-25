#pragma once

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector
#include "character_work_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

extern "C" inline void _SCRStartLWS(std::uint64_t handle, std::int32_t frame, std::int32_t mode,
                                    std::int32_t flags);  // 0x4013CD98
extern "C" std::int64_t _SCRSetupLWSWithTargetNodeParent(std::uint32_t animDef, std::uint64_t ctx,
                                                         std::uint32_t skelFocus);  // 0x4013CC60
namespace kernel {
inline void isysRequestDeleteObj(int32_t objPtr);    // 0x40019AC8
inline void StabilizeToYRotQuaternion(float* quat);  // 0x40010168
}
namespace manager {
void scriptIntrSignal(std::uint32_t signalRec);        // 0x400D03D0
void ForceUnparentLayoutObj(std::int32_t obj);         // 0x4026F6D0
inline void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId,
                                       int32_t flags);  // 0x40237578
}

namespace gamecore {

void* GetSCRCharaAIWorkPtr(void* obj);                // 0x401872F0
inline intptr_t SCRGetBossWork(const char* obj);      // 0x40139070
inline uint64_t SCRGetFirstObj(uint32_t listAddr);    // 0x4013C3A0
inline uint64_t chkGameFlagForGameObj(uint64_t obj);  // 0x4013DF48
inline uint32_t setGameFlagForGameObj(uint64_t obj);  // 0x4013DE30
inline uint32_t SCRSetLWSGeometryWithZY(uint64_t obj, std::int32_t parentObj, uint64_t* localPos, uint64_t zDir,
                                        uint64_t yDir);          // 0x4013CF50
void _gameFlagSet(int bit_index);                                // 0x40112EE0
inline void updateOmakeDisplayVisibility(uintptr_t playerWork);  // 0x4016CF70

// Exact port of clearObjectWorkAndCleanup (RETAIL GAMECORE 0x40136800)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401316D0 -- the dead-motion flag is boss work +0xEC
// UPGRADED: mods -- clearObjectWorkAndCleanup is hookable
inline void clearObjectWorkAndCleanup(std::uint32_t obj) {
    AOM_MOD_HOOK(clearObjectWorkAndCleanup, obj);
    const char* const o = reinterpret_cast<const char*>(static_cast<std::uintptr_t>(obj));
    ::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<std::uint32_t>(SCRGetBossWork(o)))->life = 0.0f;
    ::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<std::uint32_t>(SCRGetBossWork(o)))->deadMotionFlag = 1;
    ::manager::scriptIntrSignal(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_DEAD_BOSS")));
}

// Exact port of startLwsMode3 (RETAIL GAMECORE 0x40136840): reads no argument register.
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40131710 -- the LWS mode is 6 (preview 3)
// UPGRADED: mods -- startLwsMode3 is hookable
inline void startLwsMode3() {
    AOM_MOD_HOOK(startLwsMode3);
    ::_SCRStartLWS(
        ::kernel::xff_import::importedRecordField("GameObject_PROTO_WALL", offsetof(::gamecore::GameObject, loadedObj)),
        -1, 6, 0);
}

// Exact port of decrementKirinRockCount (RETAIL GAMECORE 0x40160FF8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A3E0 -- character work offsets
// UPGRADED: mods -- decrementKirinRockCount is hookable
// Reads no argument register.
inline void decrementKirinRockCount() {
    AOM_MOD_HOOK(decrementKirinRockCount);
    const std::uint64_t boss = SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));  // 40161004
    if (boss == 0)
        return;
    ::gamecore::KirinWork* const ai = static_cast<::gamecore::KirinWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(boss))));
    auto* counter = &ai->rockCount;
    if (*counter > 0)
        *counter = *counter - 1;
}

// Exact port of computeQuatTangentForBlending (PREVIEW GAMECORE 0x4015A5A8)
// Name invented: not in the binary
// UPGRADED: mods -- computeQuatTangentForBlending is hookable
inline void computeQuatTangentForBlending(std::uint32_t obj) {
    AOM_MOD_HOOK(computeQuatTangentForBlending, obj);
    using ::kernel::xff_import::importedRecordField;
    if (chkGameFlagForGameObj(
            importedRecordField("GameObject_KNIGHT_ARM_BREAK", offsetof(::gamecore::GameObject, loadedObj))) != 0)
        return;
    ::_SCRStartLWS(importedRecordField("GameObject_KNIGHT_ARM_PARTS", offsetof(::gamecore::GameObject, loadedObj)), -1,
                   6, 0);
    ::_SCRStartLWS(importedRecordField("GameObject_KNIGHT_NECK_PARTS", offsetof(::gamecore::GameObject, loadedObj)), -1,
                   6, 0);

    alignas(16) float pos[4];
    alignas(16) float zDir[4];
    alignas(16) float quat[4];
    // 4015a648..4015a680: the quaternion's forward (Z) axis,
    // (2(zx - wy), 2(zy + xw), 1 - 2(x*x + y*y), 0).
    auto* const objPtr = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(obj));
    const std::uint64_t yUnit = reinterpret_cast<std::uintptr_t>(::YUnitVector);  // 4015a688/68c

    ::manager::GetMotionNodeQuaternionPos(
        quat, pos, objPtr,
        static_cast<std::int32_t>(
            importedRecordField("SkelFocusDef_KNIGHT_UDE_R", offsetof(::manager::SkelFocusDef, focusNode))),
        1);
    ::kernel::StabilizeToYRotQuaternion(quat);
    {
        const float x = quat[0], y = quat[1], z = quat[2], w = quat[3];
        zDir[0] = (z * x - w * y) * 2.0f;
        zDir[1] = (z * y + x * w) * 2.0f;
        zDir[2] = ((0.0f - x * x) - y * y) * 2.0f + 1.0f;
        zDir[3] = 0.0f;
    }
    SCRSetLWSGeometryWithZY(
        importedRecordField("GameObject_KNIGHT_ARM_BREAK", offsetof(::gamecore::GameObject, loadedObj)), 0,
        reinterpret_cast<std::uint64_t*>(pos), reinterpret_cast<std::uintptr_t>(zDir),
        yUnit);  // 4015a6a0

    ::manager::GetMotionNodeQuaternionPos(
        quat, pos, objPtr,
        static_cast<std::int32_t>(
            importedRecordField("SkelFocusDef_KNIGHT_NECK", offsetof(::manager::SkelFocusDef, focusNode))),
        0);
    ::kernel::StabilizeToYRotQuaternion(quat);
    {
        const float x = quat[0], y = quat[1], z = quat[2], w = quat[3];
        zDir[0] = (z * x - w * y) * 2.0f;
        zDir[1] = (z * y + x * w) * 2.0f;
        zDir[2] = ((0.0f - x * x) - y * y) * 2.0f + 1.0f;
        zDir[3] = 0.0f;
    }
    SCRSetLWSGeometryWithZY(
        importedRecordField("GameObject_KNIGHT_NECK_BREAK", offsetof(::gamecore::GameObject, loadedObj)), 0,
        reinterpret_cast<std::uint64_t*>(pos), reinterpret_cast<std::uintptr_t>(zDir),
        yUnit);  // 4015a728

    ::_SCRStartLWS(importedRecordField("GameObject_KNIGHT_ARM_BREAK", offsetof(::gamecore::GameObject, loadedObj)), -1,
                   6, 0);
    ::_SCRStartLWS(importedRecordField("GameObject_KNIGHT_NECK_BREAK", offsetof(::gamecore::GameObject, loadedObj)), -1,
                   6, 0);
    setGameFlagForGameObj(
        importedRecordField("GameObject_KNIGHT_ARM_BREAK", offsetof(::gamecore::GameObject, loadedObj)));
    setGameFlagForGameObj(
        importedRecordField("GameObject_KNIGHT_NECK_BREAK", offsetof(::gamecore::GameObject, loadedObj)));
}

// Exact port of breakKnightArmAndNeckParts (RETAIL GAMECORE 0x401619A0)
// Name invented: not in the binary
// UPGRADED: mods -- breakKnightArmAndNeckParts is hookable
inline void breakKnightArmAndNeckParts() {
    AOM_MOD_HOOK(breakKnightArmAndNeckParts);
    using ::kernel::xff_import::importedRecordField;
    if (chkGameFlagForGameObj(
            importedRecordField("GameObject_KNIGHT_ARM_BREAK", offsetof(::gamecore::GameObject, loadedObj))) != 0)
        return;
    ::_SCRStartLWS(importedRecordField("GameObject_KNIGHT_ARM_PARTS", offsetof(::gamecore::GameObject, loadedObj)), -1,
                   1, 0);
    ::_SCRStartLWS(importedRecordField("GameObject_KNIGHT_NECK_PARTS", offsetof(::gamecore::GameObject, loadedObj)), -1,
                   1, 0);
    setGameFlagForGameObj(
        importedRecordField("GameObject_KNIGHT_ARM_BREAK", offsetof(::gamecore::GameObject, loadedObj)));
    setGameFlagForGameObj(
        importedRecordField("GameObject_KNIGHT_NECK_BREAK", offsetof(::gamecore::GameObject, loadedObj)));
}

// Exact port of startPairedLWSResources (RETAIL GAMECORE 0x40162610), unnamed FUN_40162610
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B560 -- state at +0x41C0; deletes the four armor objects, no LWS restart or game flag
// UPGRADED: mods -- startPairedLWSResources is hookable
inline void startPairedLWSResources(std::uint32_t obj) {
    AOM_MOD_HOOK(startPairedLWSResources, obj);
    ::gamecore::LeoWork* const ai = static_cast<::gamecore::LeoWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj)));  // a0 forwarded
    std::int32_t* const state = &ai->armorBroken;
    if (*state == 0) {
        ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(ai->armerLws[2]));
        ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(ai->armerLws[3]));
        ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(ai->armerLws[0]));
        ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(ai->armerLws[1]));
        *state = *state + 1;  // 40162654 re-reads +0x41C0 after the calls
    } else if (*state == 1) {
        *state = 2;
    }
}

// Exact port of cleanupMotionIkWork (PREVIEW GAMECORE 0x4016FBC8)
// Name invented: not in the binary
// UPGRADED: mods -- cleanupMotionIkWork is hookable
inline void cleanupMotionIkWork(std::uint32_t obj) {
    AOM_MOD_HOOK(cleanupMotionIkWork, obj);
    auto* ai =
        static_cast<std::uint8_t*>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj)));  // a0 kept in s2
    ::gamecore::PlayerWork* const pw = reinterpret_cast<::gamecore::PlayerWork*>(ai);

    if (static_cast<std::int32_t>(pw->weaponObj.addr) != 0) {
        ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(pw->weaponObj.addr));
        pw->weaponObj.addr = 0;
    }
    if (static_cast<std::int32_t>(pw->lwsHandle2) != 0) {
        if (pw->lwsHold2 != 0 || static_cast<std::int32_t>(pw->lwsEnd2) == 0)
            ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(pw->lwsHandle2));
        pw->lwsHandle2 = 0;
        pw->lwsEnd2 = 1;
        pw->lwsHold2 = 0;
    }
    if (static_cast<std::int32_t>(pw->lwsHandle) != 0) {
        if (pw->lwsHold != 0 || static_cast<std::int32_t>(pw->lwsEnd) == 0)
            ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(pw->lwsHandle));
        pw->lwsHold = 0;
        pw->lwsEnd = 1;
        pw->lwsHandle = 0;
    }

    const std::int64_t lws = ::_SCRSetupLWSWithTargetNodeParent(  // 4016fcb0
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptAnimationObjDef_HARPOON_LOOP")), obj,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_A_R")));
    pw->lwsHandle = static_cast<std::uint32_t>(static_cast<std::int32_t>(lws));  // 4016fcbc sw
    ::_SCRStartLWS(static_cast<std::uint64_t>(lws), -1, 5,
                   static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&pw->lwsEnd)));
    pw->lwsHold = 1;
    updateOmakeDisplayVisibility(reinterpret_cast<std::uintptr_t>(ai));  // 4016fcec j
}

}  // namespace gamecore
