#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"  // ps2lowp — sub-64KB low-RAM shadow
#include "../gamestat/game_flags.h"
#include "../ios/isys_accessors.h"  // getIsysObjData, getCurrentEntityData
#include "../../link/canonical_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

// ---------------------------------------------------------------------------
// Forward declarations for all identifiers used in this TU.
// ---------------------------------------------------------------------------

// MANAGER canonical bodies nico_weaponUpdateGeometry (0x4013E0C0) jal/j-targets bind to.
// Plain declarations compatible with the later inline definitions and the link_globals.cpp hosted All1Vector quad.
namespace manager {
struct CameraContext;                                                           // camera/camera_context.h:36
CameraContext* iosgluGetCameraContext();                                        // 0x40213570
void UpdateLayoutClassPastSimpleGeometry(::manager::LayoutClass* layoutClass);  // 0x4026FBE8
int32_t UpdateLayoutClassParentGeometry(::manager::LayoutClass* lc, const float* posOffset,
                                        const float* localOffset);                         // 0x4026F9C8
void GetGeometryPointerScale(float* outScale, const ::manager::GeometryPointer* geomPtr);  // 0x402AC818
void UpdateLayoutClassSimpleGeometry(uint8_t* lc, float timeScale);                        // 0x4026CC98

int32_t SetLayoutObjAccessSwitch(int32_t obj, int32_t flag);

void ConstructorCollisionObjectJudgeCallbackData(std::uint32_t* data);

void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel, int flags);

void GetMotionNodePos(float* outPos, int32_t nameOrId, int32_t nodeIdx, int32_t flags);

float GetPointDistanceFromPlane(const float* plane, const float* point);

int32_t charrootdyn_getCyclicCollisionDetectZYOneWayCB(float radius, uint8_t* rayCtx, const uint8_t* posData,
                                                       const uint8_t* quatData, int32_t count, int32_t reverse,
                                                       int32_t* collDB, void* filterCB, int32_t filterParam);
}

namespace kernel {
void iosFTOI0Vector(std::int32_t* out, const float* in);
}

namespace gamecore {

extern "C" std::uint32_t SH_WeaponListDEFAULT[8];

extern int32_t DldSysUndefSymbol;

// --- globals ---
extern std::uint32_t& playerCtrlButton1;  // GAMECORE 0x40209314 (0x40166808 lw a1,788(s0))
extern std::uint32_t& playerCtrlButton0;  // GAMECORE 0x40209310 (0x40166800 lw a1,784(s0))
extern uint8_t g_weaponMarkerData[32];
extern uint32_t g_weaponSelectionActive;
extern uint32_t g_weaponSpriteParam;

extern void* GetSCRCharaAIWorkPtr(void* obj);  // GAMECORE 0x401872F0

// --- collision / geometry ---

// --- damage ---

// --- free functions (C++ linkage) ---
extern void _gameFlagSet(int bit_index);
extern std::int32_t _gameFlagChk(uint32_t flagId);
extern void* GetSpriteClass(void* ctx);
extern int32_t nico_returnPlayerRidingFlag(void* scriptObj);
extern void player_SetGripDamage(float damage, uint32_t param);
extern void setgrip(float ratio);
extern void initWeaponSpriteStatus();
extern "C" void CancelSwordEffect();  // 0x401AD8B0, C linkage
extern "C" void setWeaponSpriteStatus(std::int32_t newWeapon, std::int32_t oldWeapon);
extern int getSelectWeapon();
extern std::int32_t setIsWeapon(std::int32_t weaponId, int enable);
extern std::int32_t _omakeSelectFlagChk(int flagId);
extern "C" std::int64_t GAMEUTIL_is_swimming_now(std::uint64_t obj);
extern "C" std::int64_t character_ikcolattrfilter(std::int32_t* entry,
                                                  std::int32_t param);  // 0x40135e78 — host fn-ptr callback
extern void* nico_playerGetExpression(void* obj);
extern void* nico_playerGetExpressionChange(void* obj);
extern void add_node_expression(void* expr, uint32_t param);
void constructor_expression_change(uint32_t* p);  // 0x4014C7D8
extern void player_setDangerEdgePoint(std::int32_t playerObj, int workPtr);
}  // namespace gamecore
// The only definitions of these two are at GLOBAL effective scope (resolve_effective_scope.py),
// in camera/cameraman_manager.h and camera/cameraman.h.
extern int32_t get_cur_camera_target(const char* cameraman);
extern int32_t get_player_collision_group_cameraman(const char* cameraman);
// Defined at GLOBAL scope in animation/expression_work.h.
namespace gamecore {
struct ExpressionWork;
}
inline void init_expression(::gamecore::ExpressionWork* expression, uint32_t objRef);
namespace gamecore {
extern float getPlayerMaxGripRatio();

using namespace vu0;

// Exact port of GAMEUTIL_get_weapon_release_position_of_player_obj (RETAIL GAMECORE 0x401096B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40108D18 -- character class offsets; the object is null-tested before GetCharacterClass
// UPGRADED: mods -- GAMEUTIL_get_weapon_release_position_of_player_obj is hookable
inline bool GAMEUTIL_get_weapon_release_position_of_player_obj(void* outPos, std::int32_t playerObj) {
    AOM_MOD_HOOK(GAMEUTIL_get_weapon_release_position_of_player_obj, outPos, playerObj);
    std::int32_t objType = -1000000;
    if (playerObj != 0) {
        ::manager::CharacterClass* objData =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
        if (objData != 0)
            objType = static_cast<std::int32_t>(objData->characterType);
    }
    if (objType != 2) {
        ::manager::LayoutClass* idx =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
        // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
        // would carry the neighbouring field in its upper word.
        uint64_t* posPtr = reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(idx->posPtr.addr));
        uint64_t xy = *posPtr;
        uint32_t z = reinterpret_cast<const uint32_t*>(posPtr)[2];
        uint32_t w = reinterpret_cast<const uint32_t*>(posPtr)[3];
        uint64_t* out = static_cast<uint64_t*>(outPos);
        out[0] = xy;
        reinterpret_cast<uint32_t*>(out)[2] = z;
        reinterpret_cast<uint32_t*>(out)[3] = w;
    } else {
        // a2 = 0x10000 is `lui a2,0x0001` with NO `ori` and no relocation in
        // the function -- a plain immediate, not a dropped section base.
        ::manager::GetMotionNodePos(static_cast<float*>(outPos), static_cast<int32_t>(playerObj), 0x10000, 0);
    }
    return objType == 2;
}

// ---------------------------------------------------------------------------
// Grip free functions
// ---------------------------------------------------------------------------

extern float player_initstate_grip_cur;  // GAMECORE .bss + 0x49F8 (currentGrip)
float _gameFWorkChk(int32_t index);
}  // namespace gamecore
