#pragma once

#include "../motion/motion_transition.h"

// 0x40237ce0 = GetMotionFrame
int GetMotionFrame(float speed, float deltaTime, float* curFrame, float* totalFrame, int totalFrames);
extern "C" int subAnimDispatchCount;  // global flag at 0x403105b0
// motionExecCallback / motionExecCallbackArg declared earlier (before startMotionTransition)

// CreateScriptAnimationObj (MANAGER 0x40283E20); the body is manager/animation/create_script_animation_obj.h.
int64_t CreateScriptAnimationObj(uint64_t partition, int extraDataSize, uint64_t createParam);

// --- Demo helpers ---
extern uint8_t* GetDemoOrientNext(uint8_t* iter);

// --- Character animation helpers (canonical home: character/character_obj.h) ---
extern void ReleaseCharacterClassMotSyncAnim(char* characterClass);

// --- Motion accept helpers ---
extern int32_t ForceAcceptMotion(float dt, uint8_t* cc, int32_t res);
