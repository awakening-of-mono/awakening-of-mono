#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"  // also __m128, _mm_store_ps (SSE, or sse2neon on arm64)
#include "../ios/isys_accessors.h"             // getCurrentEntityData, getIsysObjData

// Character class accessors from MANAGER
namespace manager {
void GetCharacterClassOptionNodeLocalQuaternionPos(void* quatOut, void* posOut, ::manager::CharacterClass* cc,
                                                   std::int32_t idx, std::int32_t flag);
inline void SetClothAccessSwitch_SystemSetting(uint32_t workPtr, char flag);

int32_t GetDamagerClassDamageSheetType(uint8_t* damagerClass);                 // retail 0x402EDEB8 (preview 0x402DF728)
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);  // retail 0x402B8F28 (preview 0x402ABC88)

extern void CharaCtrlResetCtrlStatus(void* ctx);                                    // 0x4024CBB8
int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params);  // 0x402A9270

inline void ExchangeLWQuaternion(uint8_t* output, const uint8_t* quatInput);  // 0x402AF6D0
inline void ConvertGeometryPointerZNormalMode(::manager::GeometryPointer* dest,
                                              const ::manager::GeometryPointer* source);
}

namespace kernel {
inline void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);  // 0x4000DC80
inline void DivQuaternion(float* out, const float* a, const float* b);                 // 0x4000FA40
inline void GetStabYRotQuaternion(float* out, const float* q);                         // 0x4000E200
inline void StabilizeToYRotQuaternion(float* quat);                                    // 0x40010168
inline void RotQuaternionZExact(float* out, const float* q, float rad);
inline float iosGetATan2fExact(float y, float x);
inline float iosGetCosf(float rad);
}

// getPathInfo (GAMECORE 0x401DA258) -- GLOBAL scope, the only scope that has a body.
extern intptr_t getPathInfo(void* work);

inline void SetObjectGeo(uint64_t obj, uint64_t rootQuat, uint8_t* geoSource);

namespace gamecore {

// --- Forward declarations for identifiers used across the nico script functions ---
// (All extern, no extern "C" — these are C++ namespace functions)

// Canonical: src/gamecore/nico/yaw_pitch_cntrl_decls.h

// Canonical: src/gamecore/nico/yaw_pitch_cntrl.h
extern float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);

// Canonical: src/gamecore/collision/col_cont.h
extern std::int32_t getCurWeapon(void* playerObj);
extern int getSelectWeapon();
extern void fruitsFlagSet(uint32_t treeId, uint32_t fruitId);
extern int fruitsFlagChk(int treeId, int fruitId);

// GetScrLwsOriClass: there is no gamecore entity. MANAGER 0x4028AC68 reads a0 on its first
// instruction (`daddu v0,a0,zero`), so it takes the object; qualify ::manager:: at the call site.

// ---- Pass-2 forward declarations (lines 117-1641) ----

using ::kernel::iosGetATan2fExact;  // KERNEL only; gamecore has no body
using ::kernel::iosGetCosf;

// UNRECOVERABLE: 2 GPR + 2 FP arguments come from independent EABI pools, so the textual
// interleaving is not decidable.  CHOICE: pointers first, which is what this file's one call
// site already spells and what the sibling adjustQuaternionYXZForLimit2 (0x401EE458,
// gamecore/math/move_angle_quaternion.h:609) spells for the identical shape.  The order
// WITHIN the GPR pool is not a choice: 0x401EE198 `daddu s1,a0,zero` then 0x401EE1B8
// `lqc2 vf4,0(a1)` make a0 the output and a1 the input.
// Body: gamecore/math/move_angle_quaternion.h.
inline void adjustQuaternionYXZForLimit(float* out, const float* in, float limitY, float limitX);

// Canonical: src/gamecore/collision/refine_ray_collision.h — GetCharacterClass
// Returns character work pointer given an object handle.

// Canonical: src/gamecore/math/value_interp.h

// Canonical: src/gamecore/boss/boss.h / src/gamecore/boss/snake.h
extern void scrRunM(int count);
extern void* iosCreatePartition(int high, int low);
extern void* _SCRMallocAlign(void* context, int size, int align);
extern void setupPathControlWork(uintptr_t guardWorkAddr);

extern void SetScriptLayoutObjLetterProcMode(uint64_t obj, int mode);  // gamecore_forwarders.h:80
extern uintptr_t getEditWorkInitData(uint32_t obj);

// Canonical: src/gamecore/boot/gamecore_boot.h

// Canonical: src/gamecore/player/player_motion_shift_words.h
extern SCRDataCtrlWork* getSCRDataCtrlWork(void* work);

extern void setAttainmentPos(intptr_t pathInfo, const void* pos);
extern void setAttainmentPosAndDir(intptr_t pathInfo, const void* pos, const void* dir);
extern void setAttainmentPosAndDirPos(intptr_t pathInfo, const void* pos, const void* dirPos);
extern void setCreateTempAttain(intptr_t pathInfo, uint32_t attain);

// Canonical: src/gamecore/path/point_data_by_area_idx.h
extern void* getPointDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);

struct PassageWork;
inline ::gamecore::PassageWork* getPassageWork(void* pathWorkBytes, uint32_t passageIndex);
extern std::int32_t equipmentInvisibilityCloak();

// Canonical: src/gamecore/ai/attain_pos_range.h

extern void AI_InitAnimalWork(uintptr_t work, uint32_t animalType);

extern void Kite_InitKitePathWork(float radius, float height, int32_t* work, int32_t objHandle);
extern void Kite_SetAnimalID_KitePathWork(int32_t* work, int32_t id);
extern void createUserPathWork(float p1, float p2, std::uintptr_t obj, std::uintptr_t pathWork, std::int32_t index);
extern void setStabilizeYPathWork(int pathWork, int stabilize);
extern void setUserPathMode(int userPathWork, uint32_t mode);

inline float getBossWeakLifeRatio(int32_t bossObj, uint64_t weakObjId);
inline float getBossWeakCurDamage(int32_t bossObj, uint64_t weakObjId);

// Global: iRam sentinel values
extern int32_t DldSysUndefSymbol;

// ---- End pass-2 forward declarations ----

}  // namespace gamecore
