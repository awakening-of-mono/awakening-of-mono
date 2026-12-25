#pragma once

#include <cstdint>
#include "canonical_decls.h"

extern "C" {

void applySortedGlobalLights(uint8_t* a0, int32_t, uint8_t* refPos);
void checkpointSaveWithSeamlessArea(void);
void transmitAllDisplayLayers(void);
void* getMotionRootDirInfoFloatFrame(void* s1, void* vfptr, float);
// leg-13: g2 keyframe decoders use the out-first register ABI (a0=out,
// a1=descriptor, a2=count, f12=curTime[, f13=prevTime]) — anim_quat_decoders.h
// is the authoritative (buildClean) definition.  These were MIPS-order guesses.
void decodeAnimPosQuatEvent(float*, void*, int, float, float);
int32_t wire_evalCharaCtrlConditionRow(int32_t, int32_t, int32_t, uint32_t childData);
void collisionSubtaskDispatch(int32_t, uint8_t*, int32_t, void* data, uint8_t);
void updateCharacterPhysics(int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, float, float, float, float);
void layoutObjModelDrawType36(int64_t, int64_t, int64_t);
void layoutObjModelDrawType10(int64_t, int64_t, int64_t);
void dispSkinReflection(int64_t, int64_t, int64_t);
void initGlobalLightConsistencyWork(int32_t);
void InitScriptAnimationObjAccessSwitchAllChild(int64_t, int);
void InitScriptAnimationObjChildren(uint64_t, int64_t, uint64_t);
void retailSpriteMenuInit(void* param1, uint32_t);
void debugDispCollisionRecord(float, float, float, float, float, float, float, void* collisionData, uint32_t, int);
int32_t collectWindZones(int32_t);
int32_t charaGeometryStepBridge(int64_t, int32_t);  // PORTED manager/animation/anime_table_walker.h --
                                                    // returns v0 (0x40131758 zeroes it, 0x4013175c forwards
                                                    // the arm callee's); the old `void` would C2371.
int acceptEdgeCollisionCandidate(uint8_t* a0, float, float, uint8_t* a1, uint8_t* a2, uint8_t* a3, uint8_t* t0,
                                 uint8_t* t1, uint8_t* t2, uint8_t* t3, uint8_t* t4);
uintptr_t SpriteMenuGetLayerNoByHash(uintptr_t, uintptr_t);
void gStatCheckPointSaveCore(void* context, int32_t);
int32_t decodeAnimKeyframeQuat(float* out, int32_t, void* param3, int32_t);
int npeGenericLoader(void* handler, uint32_t, uint32_t, uint32_t, uint32_t);
void setupViewScreenMatrix(uint8_t* ctx);

}  // extern "C"

// Real definition of decodeAnimKeyframeQuat, declared above. Included after the
// extern "C" block so its own standard-library includes are not nested in it.
#include "../manager/animation/anim_keyframe_decode.h"
