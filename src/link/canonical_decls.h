#pragma once
#include "../manager/character/character_class_struct.h"

#include <cstddef>
#include <cstdint>

// --- global scope ---
// @symbol AI_SetAnimalWorkParam   GAMECORE 0x4018abe0
void AI_SetAnimalWorkParam(std::uintptr_t work, std::uintptr_t gexCommonWork);
// @symbol CheckCamFinalizerReady   GAMECORE 0x40110030
int32_t CheckCamFinalizerReady();
// @symbol _SCRStartLWS   0x4013CD98
extern "C" void _SCRStartLWS(uint64_t handle, int32_t frame, int32_t mode, int32_t flags);
// @symbol get_attr_camera_target_lost_angle   0x401BD558
int32_t get_attr_camera_target_lost_angle(const int32_t* lostAngle);
namespace gamecore {
struct CameraDefaultAngle;
}
// @symbol get_cur_attr_camera_default_angle   0x401B99F0
int32_t get_cur_attr_camera_default_angle(::gamecore::CameraDefaultAngle* defaultAngle);
// @symbol get_view_angle_camera_view_angle_cntrl   0x401C4EE8
float get_view_angle_camera_view_angle_cntrl(const char* viewAngleCntrl);

namespace gamecore {
// @symbol AI_GetInterRatioOutCut   0x4018BB70
float AI_GetInterRatioOutCut(float value, float rangeMin, float rangeMax, float outMin, float outMax);
// @symbol AI_GetMotionBasicVelocity   GAMECORE 0x4018b0e8
void AI_GetMotionBasicVelocity(float* out, const float* velocity, float inputParam);
// @symbol AI_GetRandomCylinderOfs   GAMECORE 0x4018c260
void AI_GetRandomCylinderOfs(float minR, float maxR, float minH, float maxH, float* out);
// @symbol AI_GetRandomVelocity   GAMECORE 0x4018b008
void AI_GetRandomVelocity(float minVel, float maxVel, float scale, float duration, float* outVel, float* timer,
                          float* elapsed);
int32_t AI_UpdateVelocity(float target, float rate, float* current);
// @symbol CAM_init_aim_angle_rot   GAMECORE 0x401C2308
void CAM_init_aim_angle_rot(int32_t* work, int32_t modeParam);
// @symbol CancelCaptionSubThreadAll   0x401113A0
void CancelCaptionSubThreadAll();
int32_t GAMEUTIL_get_boss_obj();
// @symbol GAMEUTIL_get_horse_obj   0x40108EA8
int32_t GAMEUTIL_get_horse_obj();
// @symbol GAMEUTIL_get_player_obj   0x40108BD0
int32_t GAMEUTIL_get_player_obj();
// @symbol GetSCRCharaAIWorkPtr   0x401872F0
void* GetSCRCharaAIWorkPtr(void* obj);
// @symbol GetStageCenter   0x40128AB8
void GetStageCenter(uint32_t* out, uint32_t pos);
// @symbol MotSpdCtrl_SetSpeed   0x401582D8
int32_t MotSpdCtrl_SetSpeed(float speed, char* motWork, char* objData);
// @symbol SCRGetFirstObj   0x4013C3A0
inline uint64_t SCRGetFirstObj(uint32_t listAddr);
// @symbol _gameFWorkSet   0x40112FF0
void _gameFWorkSet(int32_t index, float value);
// @symbol bossStatBootChk   0x4010FBA8
std::int32_t bossStatBootChk();
// @symbol bossStatGetActiveBoss   0x4010FC18
std::int32_t bossStatGetActiveBoss();
// @symbol fadeIn   0x40112160
void fadeIn(float speed, int wait, int releaseGame);
// @symbol gStatGetHorseDemoISYSObj   0x40116FB0
void* gStatGetHorseDemoISYSObj();
// @symbol getPlayerWeaponHitAttr   RETAIL GAMECORE 0x40179DE0
std::uint64_t getPlayerWeaponHitAttr(std::uint32_t obj);
// @symbol getSCRDataCtrlWork   0x401FAD70
struct SCRDataCtrlWork;
SCRDataCtrlWork* getSCRDataCtrlWork(void* scriptObj);
// @symbol get_main_cameraman_camera_obj   0x401C58B8
void* get_main_cameraman_camera_obj();
// @symbol scrRun   0x40187200
void scrRun();
// @symbol setAttainSpeedWormCtrlWork   0x401F3010
// UNRECOVERABLE: 0x401F3010 takes the work pointer in a0 and the speed in f12 -- the two
//   PS2 argument pools are independent, so (float,int) and (int,float) compile to the same
//   bytes and the ORDER is undecidable from this function. CHOICE: speed first, tie-broken
//   by the tree's only body (boss/worm/worm_ctrl_work_update.h) and
//   6 of its 7 call sites. activation_signature_registry.json chose work-first from the
//   integer-only sibling setLimitTurnWormCtrlWork 0x401F3060; nothing defines that spelling.
std::uint32_t setAttainSpeedWormCtrlWork(float speed, std::intptr_t work);
}  // namespace gamecore

namespace kernel {
// @symbol iosCreatePartition   0x40003BF0
std::int32_t iosCreatePartition(std::int32_t parent, std::size_t size);
// @symbol iosDlPopLayer   0x400128D0
// Returns the popped stack word: 0x400129A8 `lw v0,0(v1)` five instructions before `jr ra`.
std::int32_t iosDlPopLayer();
// @symbol iosDlPushLayer   0x40013220
void iosDlPushLayer(int32_t layer);
// @symbol iosFree   KERNEL 0x40003B38
void iosFree(void* ptr);
// @symbol iosGetACosfExact   0x400113B0
float iosGetACosfExact(float val);
// @symbol iosGetASinfExact   0x40011408
float iosGetASinfExact(float val);
// @symbol iosGetATan2fExact   0x40011480
float iosGetATan2fExact(float y, float x);
// @symbol iosMallocAlign   KERNEL 0x40003848
void* iosMallocAlign(std::int32_t partition, std::size_t size, std::size_t alignment);
// @symbol isysGetThisSubThread   0x4001C5D8
std::int32_t isysGetThisSubThread();
// @symbol isysGroupForExit   0x40019D38
void isysGroupForExit(std::int32_t obj);
// @symbol isysGroupForFirst   0x40019690
std::int32_t isysGroupForFirst(std::int32_t group);
// @symbol isysGroupForNext   0x40019C50
std::int32_t isysGroupForNext(std::int32_t node);
// @symbol isysRequestDeleteObj   0x40019AC8
void isysRequestDeleteObj(std::int32_t obj);
// @symbol SetQuaternionByCosineAxisRotateVWithNoRegularize   0x40010050
//   a0 = out quat, a1 = axis, f12 = cosAngle.
void SetQuaternionByCosineAxisRotateVWithNoRegularize(float* q, const float* axis, float cosAngle);
// @symbol sqrtf   0x4002FE50
float sqrtf(float x);
}  // namespace kernel

namespace manager {
// @symbol AddTwoWayLinkNext   0x40111300
int32_t AddTwoWayLinkNext(int32_t headAddr, int32_t nodeAddr);
// @symbol CharaCtrlResetAllScriptCtrlStatus   MANAGER 0x4024CC88
inline void CharaCtrlResetAllScriptCtrlStatus(void* objOrLayoutPtr);
// @symbol CharaCtrlResetScriptCtrlStatus   MANAGER 0x4024CD98
inline void CharaCtrlResetScriptCtrlStatus(void* obj, std::uint32_t key);
// @symbol CharaCtrlSetScriptCtrlStatus   MANAGER 0x4024CD00
inline void CharaCtrlSetScriptCtrlStatus(void* obj, std::uint32_t key);
// @symbol FlushCollisionWork   0x4026F478 ghidra / 0x400BF478 relocated
std::int32_t FlushCollisionWork(std::int32_t obj);
// @symbol GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl   0x40208FA8
void GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl(int32_t* ctrl, int32_t flag);
// @symbol GetCharacterClass   0x402419E0
::manager::CharacterClass* GetCharacterClass(uint8_t* obj);
// @symbol GetCollisionDBAttributeAdr   MANAGER 0x402A0860
int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);
// @symbol GetGeometryPointerObject   0x402AC8C8
// @symbol GetLayoutClass   0x4026F1A0
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
// @symbol GetMotionResourceFrames   0x40237528
int32_t GetMotionResourceFrames(int32_t motionPtr);
// @symbol GetScriptCharacterClass   0x40289F28
ScriptCharacterClass* GetScriptCharacterClass(uint8_t* obj);
// @symbol GetScriptLayoutClass   0x4028A458
ScriptLayoutClass* GetScriptLayoutClass(uint8_t* obj);
// @symbol ResetCharacterClassCtrlRelationInfos   0x40242090 ghidra / 0x40092090 relocated
void ResetCharacterClassCtrlRelationInfos(std::uint8_t* cc);
// @symbol SetScriptAnimationObjAccessSwitch   0x40280A90
void SetScriptAnimationObjAccessSwitch(int32_t obj, int32_t flag);
// @symbol SetVSMatrix   0x402D9A78
void SetVSMatrix(uint8_t* ctx);
// @symbol getLineData   0x402E3D18
uint8_t* getLineData(uint8_t* array, int32_t index);
void iosInitKPrintfContext(float x, float y, float colorR, float colorG, float colorB, float colorA, void* ctx,
                           uint32_t alpha, uint32_t dynamics);
void kPrintf(std::int32_t x, std::int32_t y, const char* fmt, ...);
// @symbol ptclDisplayListGet   0x4021DB38
void* ptclDisplayListGet(int count);
// @symbol ptclDisplayListPut   0x4021DB00
void ptclDisplayListPut(int count);
// @symbol ptclmanBegin   0x4021DB88
void ptclmanBegin();
// @symbol ptclmanBuildEnvPacket   0x4021DC10
void ptclmanBuildEnvPacket(float fogScale, const void* colorQw, int texState, const void* matrix4x4,
                           const void* lightQw, const void* extraQw);
// @symbol ptclmanBuildMatPacket   0x4021D790
void ptclmanBuildMatPacket(float alpha1, float alpha2, int blendMode);
// @symbol ptclmanEnd   0x4021DBB8
void ptclmanEnd();
}  // namespace manager
