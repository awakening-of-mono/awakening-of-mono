#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"

void CheckLetter(void* obj, void (*cb)(void*, void*));  // 0x402DF430

// skel helper forward declarations — avoid including the full headers to prevent
// cascading pre-existing errors in those files from blocking this TU's compile.
// skelAnimTransformBlend (0x40244ee8)
namespace manager {
inline void skelAnimTransformBlend(std::uint32_t srcPos1, float rootMotionScale, float blendWeight,
                                   float crossfadeRatio, std::uint32_t srcPos2, std::uint32_t outQuatArr,
                                   std::uint32_t motRes, std::uint32_t boneData, std::uint32_t scaleVec,
                                   std::uint32_t quatP10, std::uint32_t skel2, std::uint32_t skel1,
                                   std::uint32_t outPosDelta, std::uint32_t outPos, std::uint32_t refQuatArr,
                                   std::int32_t modeFlag);
// skelBoneHierarchyTransform (0x40245bb8)
void skelBoneHierarchyTransform(float f12, float f13, float f14, uint8_t* a0, uint8_t* a1, uint8_t* a2, uint8_t* a3,
                                uint8_t* unusedT0, uint8_t* t1, uint8_t** t2, uint8_t* t3, uint8_t* unusedSp736,
                                uint8_t* sp744, int32_t sp752);
}  // namespace manager

namespace manager {

// PS2 global sentinel for resource system (0x40032f94)
extern int32_t DldSysUndefSymbol;

// Callees of GetCharacterClassOptionNodeBasePos, spelled as their bodies are.
std::uint32_t GetMotionOptionNodeParentId(std::int32_t motData,
                                          std::int32_t idx);  // GetMotionOptionNodeParentId 0x40237510
void GetCharacterClassOptionNodeLocalQuaternionPos(
    void* quatOut, void* posOut, ::manager::CharacterClass* cc, std::int32_t idx,
    std::int32_t flag);  // GetCharacterClassOptionNodeLocalQuaternionPos 0x40242050
inline void GetMotionNodeBaseQuaternion(float* outQuat, const uint8_t* skelData, const float* quatArray,
                                        int32_t nodeIdx);  // 0x402382C0
inline void GetMotionNodeBasePos(float* outPos, const uint8_t* skelData, const float* quatArray,
                                 int32_t nodeIdx);  // 0x402381E0

void ResetAnimeFrameTableInfo(int32_t* slot, int32_t resA, int32_t resB);

void GetMotionOptionNodeBooleanInfoFloatFrame(void* out3, int32_t chain, int32_t pid, float frameStart, float frameEnd);

inline void optionNodeParentChainAccum(::manager::CharacterClass* cc);

void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);

void UpdateLayoutClassPastGeometry(::manager::LayoutClass* layoutClass);
inline void UpdateLayoutClassGeometry(::manager::LayoutClass* lc);

// More callback helpers
extern "C" void RecvCharacterObjMail(int32_t obj);
void computeSecureParentLinkInfo(uint8_t* output, uint8_t* charClass, const float* param3);
int GetMainAnimation(int32_t charId, float dt);
void ccp_requestChildConditionAdditionMotions(int32_t p1, uint8_t* cc, int32_t p3, void* data,
                                              uint8_t flag);  // 0x4024a730
// collisionSubtaskDispatch forward decl matching collision_subtask.h
void collisionSubtaskDispatch(int32_t obj, uint8_t* charClass, int32_t collData, void* data, uint8_t flag);
// ResetCharacterClassCtrlRelationInfos
void ResetCharacterClassCtrlRelationInfos(uint8_t* cc);

// computeCharacterTransformQuat / updateCharacterQuaternionState deps
// (defined in game_util.h / root_dynamics_motion.h — avoid cycle here)
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);
int32_t charrootdyn_getNipPlaneStatus(float* out, ::manager::CharacterClass* charClass,
                                      ::manager::GeometryPointer* geoPtr);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
inline int32_t GetCollisionDBCurrentPointOnLastPlane(float* outPoint, const int32_t* collisionDB,
                                                     const float* currentPoint);
int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);
void GetGeometryPointerSurfaceAttribute(uint64_t* out, const ::manager::GeometryPointer* geo);
float GetGeometryPointerSurfaceSlopeDegree(::manager::GeometryPointer* geo);
// SetLayoutClassRootQuaternion — correctly declared at line 73 above
void charrootdyn_getLocalOffsetFromParentGPwithGPCoordinate(uint8_t* out, ::manager::GeometryPointer* geo,
                                                            uint8_t* param2);
inline void charrootdyn_getForceLimitMode(uint8_t* out, ::manager::CharacterClass* charClass);
// 0x4025d490 — Returns int32_t (v0 =
// getAverageNormal's result at 400ad5f4); MSVC mangles the return type, so `void` would
// not bind.  Slots: a0 out quat, a1 geometry ptr, f12/f13, a2, a3 source quat, t0.
int32_t charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit(uint8_t* p1, ::manager::GeometryPointer* p2, float p3,
                                                                 float p4, uint8_t* p5, uint8_t* p6, uint8_t* p7);
void charrootdyn_getLocalYGlobalXZOffsetFromParentGP(uint8_t* out, uint8_t* p2, uint8_t* p3, uint8_t* p4,
                                                     ::manager::GeometryPointer* p5);
// DecreaseDamageLockTime (canonical 2-arg version)
// Forward-declared here to avoid an include cycle
void DecreaseDamageLockTime(float dt, int32_t* damageWork);

// AddCharacterClassOptionNodeSubGeometry (0x40244318).
void AddCharacterClassOptionNodeSubGeometry(void* outQuat, void* outDelta, ::manager::CharacterClass* cc,
                                            int nodeRefPtr, int idx);

// TU restructure: bodies split into 2 files (included in original order).
#include "character_class_core.h"
#include "character_class_root_quaternion.h"
