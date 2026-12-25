#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>  // std::memcpy -- GAMEUTIL_get_boss_interest_position's lq/sq quad copies
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/kernel.h"
#include "../ios/isys_accessors.h"
#include "../../link/canonical_decls.h"
#include "boss_chara_work_struct.h"

namespace manager {
int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);
}

namespace manager {
void* get_interest_type_camera_lws_animation();  // 0x402DAE78
int32_t get_interest_type_camera_lws_animation_data(int32_t* out, int32_t* animSlot,
                                                    int32_t rotIdx);  // 0x402DAB28
int32_t GAMEUTIL_get_node_quaternion_posi_by_id(float* outQuat, float* outPos, int32_t obj,
                                                int64_t nodeId);  // 0x40204428
// Exact port of GetOffsetPositionQuaternion (PREVIEW MANAGER 0x402AFBB0).  RELOCATED here 2026-09-01
// UPGRADED: mods -- GetOffsetPositionQuaternion is hookable
inline void GetOffsetPositionQuaternion(float* out, const float* pos, const float* offset, const float* quat) {
    AOM_MOD_HOOK(GetOffsetPositionQuaternion, out, pos, offset, quat);
    const float x = quat[0], y = quat[1], z = quat[2], w = quat[3];
    const float r0[3] = {1.0f + ((0.0f - y * y) - z * z) * 2.0f, (y * x - w * z) * 2.0f, (z * x + y * w) * 2.0f};
    const float r1[3] = {(y * x + w * z) * 2.0f, 1.0f + ((0.0f - x * x) - z * z) * 2.0f, (z * y - x * w) * 2.0f};
    const float r2[3] = {(z * x - w * y) * 2.0f, (z * y + x * w) * 2.0f, 1.0f + ((0.0f - x * x) - y * y) * 2.0f};
    float o[4] = {pos[0], pos[1], pos[2], pos[3]};
    for (int k = 0; k < 3; ++k)
        o[k] = o[k] + r0[k] * offset[0];  // 0x402AFC90..0x402AFCA4
    for (int k = 0; k < 3; ++k)
        o[k] = o[k] + r1[k] * offset[1];
    for (int k = 0; k < 3; ++k)
        o[k] = o[k] + r2[k] * offset[2];
    out[0] = o[0];
    out[1] = o[1];
    out[2] = o[2];
    out[3] = o[3];
}
// SCRExecBossPreProcess (0x40138098) callees, same rule: sect=0 runtime imports, so the
// R_MIPS_26 NAME decides and the decoded 0x400xxxxx is the bare-module-base reading.
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);  // 0x402ABC88
void texScaleClutAlpha(uint8_t* texObj, float scale);                          // 0x4022CE48
int32_t seDelayPlay3DTest();                                                   // 0x402D2058
}  // namespace manager

inline void end_check_and_boot_boss_subjective_camera_lws_animation();
inline void begin_check_and_boot_boss_subjective_camera_lws_animation();  // 0x401CDEB0, same file

namespace manager {
extern void CharaCtrlResetCtrlStatus(void* scriptContext);  // MANAGER 0x4024CBB8
uint32_t ClipCollisionDBDoubleSide(void* result, const void* rayStart, const void* rayEnd, void* collDB);
}

namespace gamecore {
using namespace kernel;  // brings iosMallocAlign, iosCreatePartition, isysGetThisSubThread, etc.
// Explicitly pull in kernel math/memory helpers to prevent C3861/C2065 in
// bodies that call them unqualified (in case the using-namespace import is
// shadowed by an ambient declaration in the including TU).
using kernel::iosGetCosf;
using kernel::iosGetMallocRootPtnRemainSize;

// === Game mode ===
extern std::int32_t getGameHardMode();

// === Script yield ===
extern void scrRunM(int count);

extern void bossStatGetBossCloudPos(uint8_t* out, int32_t bossStatus);
extern std::int64_t nico_playerIsActingSightOn(std::uint32_t obj);
extern void bossStatStartDemo();
extern void GAMEUTIL_set_auto_get_flag_boss_interest_position(int32_t flag);

// === Object / layout access ===
extern std::intptr_t CheckSCRCharaAIWorkPtr(void* obj);

// Exact port of GetBossPartsDamagePerParts (RETAIL GAMECORE 0x4013ECF0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40139550 -- weak-point records are 0x58 bytes (life +0x1C); the save area is at +0xE8
// UPGRADED: mods -- GetBossPartsDamagePerParts is hookable
inline float GetBossPartsDamagePerParts(void* work, intptr_t idx) {
    AOM_MOD_HOOK(GetBossPartsDamagePerParts, work, idx);
    const ::gamecore::BossWork* const aiWork = static_cast<const ::gamecore::BossWork*>(work);
    float accumulated = ::kernel::ps2mem::ps2ptr<const ::gamecore::BossSaveArea>(aiWork->saveArea)->parts[idx].damage;
    float maxHP = ::kernel::ps2mem::ps2ptr<const ::gamecore::BossPartsDamage>(aiWork->partDefs.addr)[idx].maxLife;
    return ::vu0::ps2_div((maxHP - accumulated), maxHP);
}
extern int getEffectBloodWorkSize(int particleCount);

extern void SCRGetRoot(void* out, void* obj);
extern void MotSpdCtrl_SetParam(char* motWork, int32_t param);
extern void MotSpdCtrl_Update(char* motWork, char* objData, float gameTimeScale);
// Returns int32_t, not void: GAMECORE 0x401581F0 tail-jumps into MotSpdCtrl_StartExt
// (0x40158210) at 0x40158204, so its v0 is the callee's -- 1 on the activate path, 0 otherwise.
extern int32_t MotSpdCtrl_Start(char* motWork, char* objData);
extern void effect_blood_frame(uint8_t* particles, int textureBase);
extern void effectSetDamageWork(void* obj, float damage);
extern void effect_blood_set(int32_t obj, uint8_t* outBuf, float speedMul);
extern float getWeakPointEffectIntensity(int32_t index);
extern float getTriggerPointEffectIntensity(int weakPointIndex);
extern float updateAttackPowerDecay(uint64_t damageObj, int bossWorkAddr, uint64_t partAddr, float* savedDamage);
extern void SCRCharaDead(char* objData);
extern void checkDeadMotionLoadByScriptDataSystem(std::uint32_t obj);
extern void SCRExecBossPreProcess(uint32_t bossId);
extern void SCRExecBossPostProcess(uint32_t bossId);
extern void updateScriptDataSystem(uintptr_t work);
extern void updateAimIKWork(void* work, const float* aimPos);
extern uint64_t chkBossTrigTurnOff(std::int32_t param);
extern uint64_t nico_GetCharacterAttackedGPAttr(void* obj, uint64_t mask);
extern uint32_t _SCRPlayLWSWithTargetAttackedPoint(uint32_t animObjDef, void* targetObj);
extern bool GAMEUTIL_is_boss_obj(std::int32_t charaObj, std::int32_t followParents);
extern void GAMEUTIL_doit_col_plane_info_filter(
    float p1, uintptr_t p2,
    uintptr_t
        p3);  // VERIFIED CORRECT 2026-09-05, unlike its neighbour above: this is an identical redeclaration of `gamecore::GAMEUTIL_doit_col_plane_info_filter(float deltaTime, uintptr_t filterWork, uintptr_t planeInfo)` -- same namespace (that file opens `namespace gamecore` at :5), same three parameter types. GAMECORE 0x401080B0. It resolves the moment that file joins a TU; it is in none today (its only includer is gamecore/game_util.h, which nothing reaches), so the symbol is an UNDEF for the same reason as the line above -- but for a bookkeeping reason, not a spelling one. No change.
extern int32_t GAMEUTIL_get_boss_interest_position(uint8_t* outPos, int32_t which);
inline void GAMEUTIL_set_custom_boss_interest_position(const float* position);

// === Character control (used by per-boss sub-headers included at EOF) ===
extern void* _SCRMallocAlign(void* context, int size, int align);
extern void SetScriptCharacterObjReleaseCallBackFunc(void* ctx, void* data, void* work);
extern void initScriptDataSystem(void* ctx, uint32_t dataPtr);

extern void scrInit(void* obj);
extern std::int32_t execCondition(uint64_t obj, uint64_t conditionList);
extern std::int64_t createScriptObj(uint32_t base, uint32_t p1, uint32_t type, uint32_t flags, int priority, int p5,
                                    std::uint64_t parent, int p7);

extern uint32_t bgmAutoStart(uint32_t p1, uint32_t p2, uint64_t p3, uint32_t p4);

// === Animation / motion ===
inline void MotSpdCtrl_Init(char* motWork, int32_t configPtr);  // 0x401581B8
extern float AI_GetInterRatio(float value, float rangeMin, float rangeMax, float outMin, float outMax);
bool backStageGobjCheckEntry(int32_t objPtr, int32_t checkBoss);

extern void effect_blood_free(void* pool);
extern void end_weakpoint_effect();
extern void init_weakpoint_effect();
struct FadeParam;
inline void initFadeParam(FadeParam& fp, float initialValue);  // 0x40112038
inline void effectClearDamageWork();                           // 0x40148010
// REAL ABI (retail 0x4014D538): (partition, count, f12..f17). See
// effects/blood_effect.h for the canonical inline body.
extern int effect_blood_init(int partition, int particleCount, float f12, float f13, float f14, float f15, float f16,
                             float f17);

// === Camera ===
extern void CAM_init_camera_warp_cntrl(int32_t* work, int32_t p1, int32_t p2, int32_t p3);

// === Boss lifebar ===
// Forward declaration — first use at line ~696 is before the inline definition at line ~1775.
extern void bosslifebar_resethp(float maxHp, float currentHp);

// === Boot / game control ===
void ReleaseGame(int bits);  // 0x4010B598, boot/game_pause.h
extern void adpcmGamePause(int param);
extern void sndSepPauseAll(int param);
extern std::int32_t _omakeSelectFlagChk(int32_t flagId);
extern void bosslifebar_sethp(float hp);  // f12, not a0 -- preview 0x401AAA08 `c.eq.s f12,f0`

// === Script/camera mode globals ===
extern void* g_ptr_camera_mode;

// === Boss lifebar globals (declared in boss.h — available in all contexts) ===
extern uint32_t gcGameDelta;  // same address as fRam40100390, uint32_t alias

// === Raw PS2 memory address globals ===
extern int32_t DldSysUndefSymbol;

// === BGM global state ===
struct BgmBossAutoState {
    uint32_t enabled;
    uint32_t result;
};
extern BgmBossAutoState g_bgmBossAutoState;
}  // namespace gamecore
