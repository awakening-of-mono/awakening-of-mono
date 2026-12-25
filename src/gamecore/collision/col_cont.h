#pragma once

#include "../ios/isys_accessors.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../stage/stage_layout_struct.h"

namespace manager {
int GetCharacterClassInitParamNbOptionNodes(int objPtr);
}
namespace manager {
extern std::int64_t ClipCollisionDirectCallBackOneObj(unsigned char* outResult, float const* dirVec, float* rayStruct,
                                                      unsigned long long layoutHandle, int cb1, int cb2, int cb3,
                                                      int cbParam);
}

namespace manager {
inline void* texSearchMopByName(const char* name);
}  // 0x4022CD88

namespace gamecore {

// Collision attribute constants (from decompilation)
namespace CollisionAttr {
constexpr float ARMOR_THRESHOLD = 0x1.9999980000000p-2;  // 0x3ecccccc from IsBossDeathNextAttack
// Parent collision: bit 0 = boss (GAMEUTIL_is_parent_collision_attribute_boss)
}

// CharaAIWork offsets for collision/movement data
namespace CollisionOffsets {
constexpr int PLAYER_COLCONT = 0x0d40;   // from getPlayerColCont
constexpr int PLAYER_COLCONT2 = 0x0d50;  // from getPlayerColCont2
constexpr int PLAYER_MVHIST = 0x0d70;    // from getPlayerMVHIST
}

// --- Collision Contact Helper Functions ---

// Forward declaration

// UNRECOVERABLE: the SIGNEDNESS of the third parameter. The binary only ever equality-
// compares a2 as a 64-bit register -- there is no signed/unsigned relational operator on
// it anywhere in the function -- so `int64_t expected == -1` and `uint64_t expected ==
// 0xFFFFFFFFFFFFFFFF` are byte-identical on PS2. CHOICE: uint64_t, tie-broken by the call
// sites, which pass unsigned bit patterns (0x003f800000000000ULL etc.).
//
// Exact port of ColCont2_IsColStatus (RETAIL GAMECORE 0x4015EBF0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40158120 -- mask and expected both -1 is true without a read
// UPGRADED: mods -- ColCont2_IsColStatus is hookable
// a0 is the 32-bit PS2 object address `getPlayerColCont2` returns (0x40170FFC
// `addiu v0,v0,3408`), and v0 comes back 0 or 1 -- an integer, not a bool.
inline std::int32_t ColCont2_IsColStatus(int32_t colCont2Ptr, uint64_t mask, uint64_t expected) {
    AOM_MOD_HOOK(ColCont2_IsColStatus, colCont2Ptr, mask, expected);
    if (expected == 0xFFFFFFFFFFFFFFFFull) {  // 4015ebf4 bnel
        if (mask == expected)                 // 4015ebfc
            return 1;
        const uint64_t status =
            ::kernel::ps2mem::ps2ptr<::gamecore::ColCont2>(static_cast<uint32_t>(colCont2Ptr))->colStatus;
        return (status & mask) != 0 ? 1 : 0;  // 4015ec28
    }
    const uint64_t status =
        ::kernel::ps2mem::ps2ptr<::gamecore::ColCont2>(static_cast<uint32_t>(colCont2Ptr))->colStatus;
    return (status & mask) == expected ? 1 : 0;  // 4015ec10
}

// Exact port of ColCont2_EventAttrReset (RETAIL GAMECORE 0x4015EBE8)
// UPGRADED: mods -- ColCont2_EventAttrReset is hookable
inline void ColCont2_EventAttrReset(int32_t colCont2Ptr) {
    AOM_MOD_HOOK(ColCont2_EventAttrReset, colCont2Ptr);
    ::kernel::ps2mem::ps2ptr<::gamecore::ColCont2>(static_cast<uint32_t>(colCont2Ptr))->eventAttr = 0;  // sd zero,8(a0)
}

// Exact port of ColCont2_IsEventColStatus (RETAIL GAMECORE 0x4015EC40)
// UPGRADED: mods -- ColCont2_IsEventColStatus is hookable
inline std::int32_t ColCont2_IsEventColStatus(int32_t colCont2Ptr, uint64_t mask, uint64_t expected) {
    AOM_MOD_HOOK(ColCont2_IsEventColStatus, colCont2Ptr, mask, expected);
    const uint64_t attr =
        ::kernel::ps2mem::ps2ptr<::gamecore::ColCont2>(static_cast<uint32_t>(colCont2Ptr))->eventAttr;  // ld 8(a0)
    if (expected != 0xFFFFFFFFFFFFFFFFull)                                                              // 4015ec44 bnel
        return (attr & mask) == expected ? 1 : 0;                                                       // 4015ec60/64
    if (mask == expected)               // 4015ec4c bnel a1,a2
        return 1;                       // 4015ec54
    return (attr & mask) != 0 ? 1 : 0;  // 4015ec78/7c
}

// --- NICO Script Character Object Utilities ---

// --- NICO Hit Detection Functions ---

extern "C" std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj);

extern "C" std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj);  // C linkage
inline uint64_t getPlayerLastAttrStatus();
// Exact port of NICO_is_hit_except_underwater_or_boss (RETAIL GAMECORE 0x401441B8)
// UPGRADED: mods -- NICO_is_hit_except_underwater_or_boss is hookable
inline uint32_t NICO_is_hit_except_underwater_or_boss(void* charaObj) {
    AOM_MOD_HOOK(NICO_is_hit_except_underwater_or_boss, charaObj);
    bool hit = true;
    if (GAMEUTIL_is_player_obj(static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(charaObj))) == 1) {
        void* obj = ::kernel::ps2mem::ps2ptr<void>(
            reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj))));
        int32_t state_0x750 = static_cast<int32_t>(static_cast<::manager::CharacterClass*>(obj)->controlMode);
        if (state_0x750 ==
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_PLAYER_SWIM_DASH"))) {
            hit = false;
        }
    }
    uint32_t flag = static_cast<uint32_t>(getPlayerLastAttrStatus()) & 1;
    return (hit && !flag) ? 1 : 0;
}

// --- Character Attack System ---

// Forward declarations for dependencies
extern std::int32_t getCurWeapon(void* playerObj);
extern int getSelectWeapon();
extern float GetCurrentGameAnimeTimeScaleRatio();                      // Get current time scale ratio
extern float gcAnimeTimeScaleRate;                                     // Global time slow speed
extern float GetGameAnimeTimeScaleRatio();                             // Get target time scale ratio
extern void ChangeGameAnimeTimeScaleRatio(float target, float speed);  // Change time scale
extern void fruitsFlagSet(uint32_t treeId, uint32_t fruitId);          // Set fruit collected flag

// Exact port of nico_CheckThroughObject (RETAIL GAMECORE 0x4017A0F0)
// UPGRADED: mods -- nico_CheckThroughObject is hookable
inline int nico_CheckThroughObject(void* obj, void* thing) {
    AOM_MOD_HOOK(nico_CheckThroughObject, obj, thing);
    if (thing == nullptr)
        return 0;
    // 4017a098 `lw s0,8(s0)` -- 4-byte field; test the raw word (retail: `beql s0,zero`)
    // before widening to a host pointer.
    std::uint32_t innerWord = *reinterpret_cast<std::uint32_t*>((uint8_t*)thing + 8);
    if (innerWord == 0)
        return 0;
    void* inner = reinterpret_cast<void*>(static_cast<uintptr_t>(innerWord));

    ::manager::LayoutClass* layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    void* field138 = reinterpret_cast<void*>(static_cast<uintptr_t>(layout->prevPosPtr.addr));
    void* field134 = reinterpret_cast<void*>(static_cast<uintptr_t>(layout->posPtr.addr));

    alignas(16) uint8_t stackBuf[0x50];
    return ::manager::ClipCollisionDirectCallBackOneObj(
               reinterpret_cast<unsigned char*>(stackBuf), reinterpret_cast<float const*>(field138),
               reinterpret_cast<float*>(field134), reinterpret_cast<unsigned long long>(inner), 0, 0, 0, 0) != 0;
}

// Exact port of nico_CheckPlayerThroughObject (RETAIL GAMECORE 0x4017A068)
// UPGRADED: mods -- nico_CheckPlayerThroughObject is hookable
// playerObj is a GameObject record (st_gameflow passes BossStatus +0xD0); the player is the first of the
// player group, tested against the record's loaded object.
inline int nico_CheckPlayerThroughObject(void* playerObj) {
    AOM_MOD_HOOK(nico_CheckPlayerThroughObject, playerObj);
    void* player = reinterpret_cast<void*>(static_cast<std::uintptr_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));
    if (player == nullptr)
        return 0;
    if (playerObj == nullptr)
        return 0;

    // 4017a098 `lw s0,8(s0)` -- 4-byte field; test the raw word before widening.
    std::uint32_t innerWord = static_cast<::gamecore::GameObject*>(playerObj)->loadedObj;
    if (innerWord == 0)
        return 0;
    void* inner = reinterpret_cast<void*>(static_cast<uintptr_t>(innerWord));

    ::manager::LayoutClass* layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(player));
    void* field138 = reinterpret_cast<void*>(static_cast<uintptr_t>(layout->prevPosPtr.addr));
    void* field134 = reinterpret_cast<void*>(static_cast<uintptr_t>(layout->posPtr.addr));

    alignas(16) uint8_t stackBuf[0x50];
    return ::manager::ClipCollisionDirectCallBackOneObj(
               reinterpret_cast<unsigned char*>(stackBuf), reinterpret_cast<float const*>(field138),
               reinterpret_cast<float*>(field134), reinterpret_cast<unsigned long long>(inner), 0, 0, 0, 0) != 0;
}

// --- IK (Inverse Kinematics) Functions ---

extern void ReflectIK_initWormDynamics(float value, float* work, const float* srcA, const float* srcB,
                                       const float* srcC);

// Exact port of getPinAttackIKWorkSize (RETAIL GAMECORE 0x4013B5E8)
// UPGRADED: mods -- getPinAttackIKWorkSize is hookable
inline int getPinAttackIKWorkSize(int objPtr) {
    AOM_MOD_HOOK(getPinAttackIKWorkSize, objPtr);
    int optionNodes = ::manager::GetCharacterClassInitParamNbOptionNodes(objPtr);
    return optionNodes << 6;
}

int32_t get_cur_camera_target(const char* cameraman);
int32_t get_player_collision_group_cameraman(const char* cameraman);

// Forward declarations for multi-probe collision

// Exact port of SCRConditionAtkChackThreeRayParallel (RETAIL GAMECORE 0x40220FF0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FE698 -- character class offsets
// UPGRADED: mods -- SCRConditionAtkChackThreeRayParallel is hookable
inline std::int32_t SCRConditionAtkChackThreeRayParallel(void* obj, float distX, float distY, float threshold) {
    AOM_MOD_HOOK(SCRConditionAtkChackThreeRayParallel, obj, distX, distY, threshold);
    using namespace vu0;

    // Clamp threshold to minimum 0.1 if negative or zero (0x401fe6d8: lui 0x3dcc, ori 0xcccc = 0.1f)
    if (threshold <= 0.0f) {
        threshold = 0.1f;
    }

    // Scale distances by threshold
    float scaledX = distX * threshold;
    float scaledY = distY * threshold;

    ::manager::LayoutClass* objBase = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));

    // Load base position from objData+0x134 â†’ [0] (0x401fe6f4-0x401fe704)
    void* baseContainer = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(objBase->posPtr.addr));
    vec4f basePos = load(baseContainer);

    // 0x401fe700: the word is 0c010678 -- a `jal` whose R_MIPS_26 names 'GetCharacterClass',
    // a0 = s0 = obj.
    ::manager::CharacterClass* obj2Base = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));

    vec4f quat2_stored = load(obj2Base->rootQuaternion);

    // 0x401fe710: same word 0c010678, R_MIPS_26 'GetCharacterClass', a0 = s0 = obj.
    ::manager::CharacterClass* obj3Base = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));

    vec4f q1 = load(obj3Base->rootQuaternion);
    vec4f vf5 = vmul(q1, q1);
    vec4f vf6_temp = vmr32(q1);
    vec4f vf7 = vmul(vf6_temp, q1);
    vf6_temp = vmr32(vf6_temp);
    vec4f vf8 = vmul(vf6_temp, q1);

    // Build first basis vector by tracing exact instruction sequence
    vec4f vf6 = VF00;
    vf6.z = vf6.z - vf5.x;    // vsubbc.z.x vf6,vf0,vf5 (mask=z, bc=x)
    vf6.z = vf6.z - vf5.y;    // vsubbc.z.y vf6,vf6,vf5 (mask=z, bc=y)
    vf6.y = vf7.y + vf7.w;    // vaddbc.y.w vf6,vf7,vf7 (mask=y, bc=w)
    vf6.x = vf8.x - vf8.y;    // vsubbc.x.y vf6,vf8,vf8 (mask=x, bc=y)
    vf6.w = VF00.w - VF00.w;  // vsub.w vf6,vf0,vf0
    vec4f vf5_2 = VF00;
    vf5_2.w = VF00.w + VF00.w;  // vadd.w vf5,vf0,vf0 (result: w=2.0)
    vf6.x = vf6.x * vf5_2.w;    // vmulbc.xyz.w vf6,vf6,vf5
    vf6.y = vf6.y * vf5_2.w;
    vf6.z = vf6.z * vf5_2.w;
    vf6.z = vf6.z + VF00.w;  // vaddbc.z.w vf6,vf6,vf0 (add 1.0)

    // Load second quaternion from stored data (0x401fe75c-0x401fe764: sp+0x10)
    vec4f q2 = quat2_stored;
    vec4f vf5_b = vmul(q2, q2);
    vec4f vf6_b_temp = vmr32(q2);
    vec4f vf7_b = vmul(vf6_b_temp, q2);
    vf6_b_temp = vmr32(vf6_b_temp);
    vec4f vf8_b = vmul(vf6_b_temp, q2);

    // Build second basis vector by tracing exact instruction sequence
    vec4f vf6_b = VF00;
    vf6_b.x = vf7_b.x - vf7_b.z;  // vsubbc.x.z vf6,vf7,vf7 (mask=x, bc=z)
    vf6_b.y = VF00.y + vf6_b.x;   // vaddbc.y.x vf6,vf0,vf6 (mask=y, bc=x)
    vf6_b.x = VF00.x - vf5_b.y;   // vsubbc.x.y vf6,vf0,vf5 (mask=x, bc=y)
    vf6_b.x = vf6_b.x - vf5_b.z;  // vsubbc.x.z vf6,vf6,vf5 (mask=x, bc=z)
    vf6_b.z = vf8_b.z + vf8_b.w;  // vaddbc.z.w vf6,vf8,vf8 (mask=z, bc=w)
    vf6_b.w = vf6_b.w - vf6_b.w;  // vsub.w vf6,vf6,vf6
    vf6_b.w = VF00.w - VF00.w;    // vsub.w vf6,vf0,vf0
    vec4f vf5_b_2 = VF00;
    vf5_b_2.w = VF00.w + VF00.w;    // vadd.w vf5,vf0,vf0 (result: w=2.0)
    vf6_b.x = vf6_b.x * vf5_b_2.w;  // vmulbc.xyz.w vf6,vf6,vf5
    vf6_b.y = vf6_b.y * vf5_b_2.w;
    vf6_b.z = vf6_b.z * vf5_b_2.w;
    vf6_b.x = vf6_b.x + VF00.w;  // vaddbc.x.w vf6,vf6,vf0 (add 1.0)

    // Scale basis vectors by input distances (0x401fe7ac-0x401fe7bc)
    vec4f scaleVec1 = {scaledY, 0, 0, 0};
    vec4f scaledVec1 = vmulbc_x(vf6, scaleVec1);  // vmulbc.xyz.x vf5,vf5,vf6 (basis1 scaled by scaledY)

    // Initialize: load base position to working buffer at sp+0x90 (0x401fe7c4-0x401fe7dc)
    vec4f currentPos = basePos;

    // Loop counter s2 = 0 (0x401fe7c0)
    int rayPass = 0;

    // Scale second basis vector once (used in all iterations)
    vec4f scaleVec2 = {scaledX, 0, 0, 0};
    vec4f scaledVec2 = vmulbc_x(vf6_b, scaleVec2);  // vmulbc.xyz.x vf5,vf5,vf6 (basis2 scaled by scaledX)

    // Loop: test 3 positions (0x401fe7e0-0x401fe898)
    while (true) {
        // Branch logic at 0x401fe7e8/0x401fe80c
        if (rayPass == 1) {
            // Add scaled basis vector (0x401fe7f0-0x401fe804)
            currentPos.x = basePos.x + scaledVec1.x;
            currentPos.y = basePos.y + scaledVec1.y;
            currentPos.z = basePos.z + scaledVec1.z;
        } else if (rayPass == 2) {
            // Subtract scaled basis vector (0x401fe814-0x401fe828)
            currentPos.x = basePos.x - scaledVec1.x;
            currentPos.y = basePos.y - scaledVec1.y;
            currentPos.z = basePos.z - scaledVec1.z;
        }
        // else s2==0: use basePos as-is (already initialized above)

        // Compute end position: currentPos + scaledVec2 (0x401fe83c-0x401fe84c)
        vec4f endPos;
        endPos.w = currentPos.w;  // vadd.xyz vf5,vf5,vf6 keeps sp+0x90's w (401fe844)
        endPos.x = currentPos.x + scaledVec2.x;
        endPos.y = currentPos.y + scaledVec2.y;
        endPos.z = currentPos.z + scaledVec2.z;

        // Stack buffer for collision result (sp+0x20)
        uint8_t resultBuffer[0x50];

        void* globalTable = reinterpret_cast<void*>(&gcGlobal()->bossColiGroup);
        constexpr uintptr_t kMultiProbeJudgeFunc =
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::AtkThreeRayJudgeFuncCallBack);

        // Increment counter before call (0x401fe878)
        rayPass++;

        std::int32_t hit = static_cast<std::int32_t>(::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<std::int32_t*>(resultBuffer), reinterpret_cast<float*>(&currentPos),
            reinterpret_cast<float*>(&endPos),
            static_cast<std::int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(globalTable))),
            nullptr,                                                           // t0
            nullptr,                                                           // t1
            nullptr,                                                           // t2
            aomcc_clip_ccdRecFn(static_cast<uint32_t>(kMultiProbeJudgeFunc)),  // t3
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(0u)));                      // sp[0] = 0

        // Check result (0x401fe884-0x401fe898)
        if (hit != 0) {
            // Collision detected, early exit with 0 (0x401fe88c-0x401fe890)
            return 0;
        }

        // Continue if s2 < 3 (0x401fe898: slti v1,s2,3; bne v1,zero,0x401fe7e8)
        if (rayPass >= 3) {
            break;
        }
    }

    // All probes clear, return 1 (0x401fe89c)
    return 1;
}

// Exact port of getCollisionPosOffset (PREVIEW GAMECORE 0x401AF3C0).
// UPGRADED: mods -- getCollisionPosOffset is hookable
inline uintptr_t getCollisionPosOffset() {
    AOM_MOD_HOOK(getCollisionPosOffset);
    // sect5 (PROGBITS) base 0x40208DF0 + addend 0x17B0.
    return cell::gamecore::collisionPosOffset;
}

extern uint32_t (&gcGlobalVar_layerStrArray)[16];

}  // namespace gamecore

#include "../fade/fade.h"
#include "../nico/nico_common.h"
#include "../player/player.h"
#include "../ui/display_caption.h"
#include "../boss/death_tentacle_checks.h"
#include "../locomotion/slow_leg_ctrl_work_setters.h"

#include "../boss/boss_common.h"
#include "../nico/nico_script_funcs.h"
#include "../player/player_common.h"

#include "../boss/worm.h"
// === end transitional wrapper ===
