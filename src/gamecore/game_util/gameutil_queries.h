#pragma once

#include "../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include "game_util_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/platform/coop_context_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

namespace gamecore {

// --- Simple conversion utilities ---

// Exact port of convert_from_button_value_to_bool (PREVIEW GAMECORE 0x40108288).
// UPGRADED: mods -- convert_from_button_value_to_bool is hookable
inline bool convert_from_button_value_to_bool(int32_t value) {
    AOM_MOD_HOOK(convert_from_button_value_to_bool, value);
    return value != 0;
}

// Exact port of GAMEUTIL_get_boss_obj (PREVIEW GAMECORE 0x40109118)
// UPGRADED: mods -- GAMEUTIL_get_boss_obj is hookable
inline int32_t GAMEUTIL_get_boss_obj() {
    AOM_MOD_HOOK(GAMEUTIL_get_boss_obj);
    int32_t objPtr = ::kernel::isysGroupForFirst(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));  // gcGlobalVar+0x2B8 (boss group)
    if (objPtr != 0) {                                               // lw s0,0(v0) folded into the host return
        ::kernel::isysGroupForExit(objPtr);
    }
    return objPtr;
}

// --- Global object accessors ---

// Exact port of GAMEUTIL_get_player_obj (PREVIEW GAMECORE 0x40108BD0)
// UPGRADED: coop -- in player 2's context it answers player 2's object
// UPGRADED: mods -- GAMEUTIL_get_player_obj is hookable
inline int32_t GAMEUTIL_get_player_obj() {
    AOM_MOD_HOOK(GAMEUTIL_get_player_obj);
    if (const std::uint32_t coopObj = ::kernel::platform::coop::groupFirstOverride(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))))
        return static_cast<int32_t>(coopObj);
    int32_t objPtr = ::kernel::isysGroupForFirst(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // gcGlobalVar+0x2B0 (player group)
    if (objPtr != 0) {                                                 // lw s0,0(v0) folded into the host return
        ::kernel::isysGroupForExit(objPtr);
    }
    return objPtr;
}

// Exact port of GAMEUTIL_get_horse_obj (PREVIEW GAMECORE 0x40108EA8)
// UPGRADED: coop -- in player 2's context it answers player 2's horse, when one is registered
// UPGRADED: mods -- GAMEUTIL_get_horse_obj is hookable
//   Same pattern as get_player_obj, different group pointer.
//   RE-POINTED TO PREVIEW (was the retail 0x4023c7a4) -- mapping table on get_player_obj above.
inline int32_t GAMEUTIL_get_horse_obj() {
    AOM_MOD_HOOK(GAMEUTIL_get_horse_obj);
    if (const std::uint32_t coopObj = ::kernel::platform::coop::groupFirstOverride(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))))
        return static_cast<int32_t>(coopObj);
    int32_t objPtr = ::kernel::isysGroupForFirst(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));  // gcGlobalVar+0x2B4 (horse group)
    if (objPtr != 0) {                                                // lw s0,0(v0) folded into the host return
        ::kernel::isysGroupForExit(objPtr);
    }
    return objPtr;
}

// NOTE: GAMEUTIL_get_boss_obj's implementation is above, next to get_player_obj and
// get_horse_obj. (The previous "line 151" pointer here was stale after the TU reorg -- line 151
// is now the tail of an unrelated collision-attribute function.)

// Exact port of GAMEUTIL_get_character_type (RETAIL GAMECORE 0x401092A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401089A8 -- character class offsets; the object is null-tested before GetCharacterClass
// UPGRADED: mods -- GAMEUTIL_get_character_type is hookable
inline int32_t GAMEUTIL_get_character_type(std::int32_t charaObj) {
    AOM_MOD_HOOK(GAMEUTIL_get_character_type, charaObj);
    if (charaObj == 0)
        return -1000000;
    ::manager::CharacterClass* const resolved =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)));
    if (resolved == 0)
        return -1000000;
    return static_cast<int32_t>(resolved->characterType);
}

// Exact port of GAMEUTIL_is_boss_obj (RETAIL GAMECORE 0x40109B48)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40109170 -- character class offsets; the object is null-tested before GetCharacterClass
// UPGRADED: mods -- GAMEUTIL_is_boss_obj is hookable
inline bool GAMEUTIL_is_boss_obj(std::int32_t charaObj, std::int32_t followParents) {
    AOM_MOD_HOOK(GAMEUTIL_is_boss_obj, charaObj, followParents);
    if (followParents == 0) {
        std::int32_t type = -1000000;
        if (charaObj != 0) {
            ::manager::CharacterClass* resolved =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)));
            if (resolved != 0)
                type = static_cast<std::int32_t>(resolved->characterType);
        }
        return type == 4;
    }
    while (charaObj != 0) {
        ::manager::CharacterClass* resolved =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)));
        std::int32_t type = -1000000;
        if (resolved != 0) {
            type = static_cast<std::int32_t>(resolved->characterType);
        }
        if (type == 4)
            return true;
        charaObj = ::manager::GAMEUTIL_get_parent_object(static_cast<int32_t>(charaObj));
    }
    return false;
}

// --- Button input ---

// Exact port of GAMEUTIL_is_push_or_down_1p_button (PREVIEW GAMECORE 0x40108740)
inline bool isPushOrDown1pButton(uint32_t padState, int mode, uint32_t buttonBit) {
    uint32_t mask = 1u << (buttonBit & 0x1f);
    return (padState & mask) != 0;
}

// --- Analog input ---

// --- Object scale ---

// Exact port of GAMEUTIL_get_object_scale (PREVIEW GAMECORE 0x401086E8)
// UPGRADED: mods -- GAMEUTIL_get_object_scale is hookable

extern "C" inline void GAMEUTIL_get_object_scale(float* out, std::uintptr_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_get_object_scale, out, obj);
    if (obj == 0) {  // beq a1,zero
        out[0] = ::All1Vector[0];
        out[1] = ::All1Vector[1];
        out[2] = ::All1Vector[2];
        out[3] = ::All1Vector[3];  // sq v1,0(s0)
        return;
    }

    ::manager::LayoutClass* const layoutClass =  // jal GetLayoutClass
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (layoutClass == 0) {  // beql v0,zero
        out[0] = ::All1Vector[0];
        out[1] = ::All1Vector[1];
        out[2] = ::All1Vector[2];
        out[3] = ::All1Vector[3];  // sq v1,0(s0)
        return;
    }

    const float* scale = layoutClass->scale;  // lq v0,144(v0)
    out[0] = scale[0];
    out[1] = scale[1];
    out[2] = scale[2];
    out[3] = scale[3];  // sq v0,0(s0)
}

// --- Camera target position ---

// --- Character type ---

// GAMEUTIL_get_character_type(obj):
#ifndef GAMECORE_ISYS_OFFSETS_DEFINED
#define GAMECORE_ISYS_OFFSETS_DEFINED
constexpr int OBJ_TYPE_OFFSET = 0x360;

// --- Horse riding check ---

constexpr int RIDING_PARENT_OFFSET = 0x940;
#endif

// --- Boss booting check ---

extern std::int32_t bossStatBootChk();  // GAMECORE 0x4010FBA8 -- 0 args, int32_t (canonical)

// Exact port of GAMEUTIL_is_boss_booting (PREVIEW GAMECORE 0x40109250)
// UPGRADED: mods -- GAMEUTIL_is_boss_booting is hookable

inline int32_t GAMEUTIL_is_boss_booting() {
    AOM_MOD_HOOK(GAMEUTIL_is_boss_booting);
    return (bossStatBootChk() > 0) ? 1 : 0;  // slt v0,zero,v0 (signed)
}

// --- Sign change utility ---

// Exact port of GAMEUTIL_is_sign_change (PREVIEW GAMECORE 0x40108B48).
// UPGRADED: mods -- GAMEUTIL_is_sign_change is hookable
inline bool GAMEUTIL_is_sign_change(float a, float b) {
    AOM_MOD_HOOK(GAMEUTIL_is_sign_change, a, b);
    if (a == b)
        return false;
    if (a * b > 0.0f)
        return false;
    return true;
}

// --- Collision surface checking ---

// --- Demo script checks ---

}  // namespace gamecore

namespace manager {
int GAMEUTIL_get_motion_kind(int objHandle);
int32_t GAMEUTIL_get_node_quaternion_posi_by_id(float* outQuat, float* outPos, int32_t obj, int64_t nodeId);
}  // namespace manager

// Exact port of GAMEUTIL_get_player_look_around_direction (RETAIL GAMECORE 0x40109750)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40108DA8 -- character class offsets; the object is null-tested before GetCharacterClass
// UPGRADED: mods -- GAMEUTIL_get_player_look_around_direction is hookable
extern "C" std::int32_t GAMEUTIL_get_player_look_around_direction(void* out, std::uint64_t cam) {
    AOM_MOD_HOOK(GAMEUTIL_get_player_look_around_direction, out, cam);
    std::uint8_t* const outPtr = static_cast<std::uint8_t*>(out);
    const std::uint32_t camObj = static_cast<std::uint32_t>(cam);

    // --- gate 1: character state must be 2 ---
    std::int32_t state = static_cast<std::int32_t>(0xfff0bdc0u);
    if (camObj != 0) {
        ::manager::CharacterClass* const charClass =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camObj)));
        if (charClass != 0)
            state = charClass->characterType;
    }
    const std::int32_t xorState = state ^ 2;
    const std::int32_t isCharaType2 = (static_cast<std::uint32_t>(xorState) < 1u) ? 1 : 0;
    if (xorState != 0) {
        ::manager::GAMEUTIL_get_local_directionZ(reinterpret_cast<float*>(outPtr), static_cast<int32_t>(camObj));
        return 0;
    }

    // --- gate 2: motion-kind lookup must succeed ---
    const std::uint32_t motRes =
        static_cast<std::uint32_t>(::manager::GAMEUTIL_get_motion_kind(static_cast<int>(camObj)));
    if (motRes == 0) {
        ::manager::GAMEUTIL_get_local_directionZ(reinterpret_cast<float*>(outPtr), static_cast<int32_t>(camObj));
        return 0;
    }

    // --- gate 3: bit 28 of *(motRes+104) must match isCharaType2 (always 1 here) ---
    const std::uint32_t field = static_cast<std::uint32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(motRes))->motionFlags);
    const std::int32_t motionBit28 = static_cast<std::int32_t>((field >> 28) & 1u);  // 0x401097B8 srl 28
    if (motionBit28 != isCharaType2) {
        ::manager::GAMEUTIL_get_local_directionZ(reinterpret_cast<float*>(outPtr), static_cast<int32_t>(camObj));
        return 0;
    }

    // --- gate 4: node-quaternion lookup must succeed ---
    alignas(16) float quatBuf[4];
    alignas(16) float posBuf[4];
    const std::int32_t nodeId = static_cast<std::int32_t>(::kernel::xff_import::importedRecordField(
        "SkelFocusDef_PLAYER_HEAD", offsetof(::manager::SkelFocusDef, focusNode)));  // 40108e1c / lw +8
    const std::int32_t got = ::manager::GAMEUTIL_get_node_quaternion_posi_by_id(
        quatBuf, posBuf, static_cast<std::int32_t>(camObj), static_cast<std::int64_t>(nodeId));
    if (got != motionBit28) {
        ::manager::GAMEUTIL_get_local_directionZ(reinterpret_cast<float*>(outPtr), static_cast<int32_t>(camObj));
        return 0;
    }

    // --- success: quaternion -> local-Y direction vector ---
    const float qx = quatBuf[0], qy = quatBuf[1], qz = quatBuf[2], qw = quatBuf[3];
    float* const outVec = reinterpret_cast<float*>(outPtr);
    outVec[0] = 2.0f * (qx * qy + qz * qw);
    outVec[1] = 1.0f - 2.0f * (qx * qx + qz * qz);
    outVec[2] = 2.0f * (qy * qz - qw * qx);
    outVec[3] = 0.0f;

    return got;  // v0 left as the callee's return (== 1) through the epilogue
}

// Exact port of DebugFindPlayer (PREVIEW GAMECORE 0x40106F68):
// UPGRADED: mods -- DebugFindPlayer is hookable
inline int32_t DebugFindPlayer(int32_t groupId) {
    AOM_MOD_HOOK(DebugFindPlayer, groupId);
    int32_t cursor = ::kernel::isysGroupForFirst(groupId);  // 0x40106F8C jal 0x40019690
    int32_t obj = 0;                                        // s1 init (40106F78 daddu s1,zero,zero)
    int32_t result = 0;                                     // s3 init (40106F90 delay slot)
    const int32_t one = 1;                                  // s2 = 1 (40106F80 addiu s2,zero,1)

    // Entered at the test (40106F94 beq zero,zero,0x40106FAC); the advance is 0x40106FA0 jal 0x40019C50.
    for (; cursor != 0; cursor = ::kernel::isysGroupForNext(cursor)) {
        // On host: cursor IS the object (settled fact from memory notes).
        // PS2 binary: `lw s1,0(s0)` at 0x40106FB4, but host API returns object directly.
        obj = cursor;

        // GAMEUTIL_is_player_obj is extern "C" in global namespace (NOT ::gamecore::).
        // Call it unqualified; the `extern "C"` wrapper forwards to the namespaced impl.
        if (GAMEUTIL_is_player_obj(static_cast<uint32_t>(obj)) == one) {  // 0x40106FC4 bne v0,s2,0x40106FA0
            result = obj;                                                 // 0x40106FCC daddu s3,s1,zero
            break;
        }
    }
    if (obj != 0) {                       // 0x40106FD0 beq s1,zero,0x40106FE0
        ::kernel::isysGroupForExit(obj);  // 0x40106FD8 jal 0x40019D38
    }

    return result;  // 0x40106FE0 daddu v0,s3,zero
}
