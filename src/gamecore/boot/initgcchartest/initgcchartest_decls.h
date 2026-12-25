#pragma once

#include <cstdint>
#include <cstdlib>                                // std::getenv (AOM_SCRIPT_VM gate)
#include <cstdio>                                 // std::fprintf (script-VM bail map)
#include <cstring>                                // std::memcpy (deform diag float bit-cast)
#include <SDL.h>                                  // SDL_Log (AOM_FRONTEND leg-2 fiber-spawn probes)
#include "../../../kernel/kernel.h"               // isysGroupForFirst/Next/Exit (script-task group iteration)
#include "../../../kernel/memory/ps2_memory.h"    // ps2mem::readRegion32 (deform posMtx diag)
#include "../../../kernel/math/vu0_intrinsics.h"  // AOM_OP1_HEADSYNC quat->matrix (ExecMotionSyncAnimation block)

namespace manager {
extern std::int32_t objectManagerResourceInfo;    // disp/layout group base (link_globals.cpp)
void ExecCharaGeometryPostprocess(std::int64_t);  // (type-9 STEP tail)
void ExecScriptLayoutObj(
    std::int32_t layoutObj);  // canonical: geometry/script_layout.h:386 (0x4028A4F8) — type-11 per-frame exec
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags);
void UpdateLayoutClassPastSimpleGeometry(::manager::LayoutClass* layoutClass);  // 0x4026FBE8 (TRUE 1-arg)
void UpdateLayoutClassSimpleGeometry(uint8_t* lc, float timeScale);             // 0x4026CC98
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel,
                                         int flags);  // 0x40237548
// [op1 cut-placement] type-0x16 arm leaves (canonical inline defs later in this TU):
float ViewIntervalClip(uint32_t charObj, int32_t targetObj, float v);  // 0x4028FF60
void FlushRequestViewIntervalClip(int32_t obj);                        // 0x40290220 takes the OBJECT and
                                                                       // resolves the class itself
                                                                       // (flush_request_view_interval_clip.h:17)
int64_t ExecScriptLwsOrientClass(float frame, int32_t lwsObj, int32_t cameraObj, float invFrame,
                                 const float* orientVec);  // 0x402797B0
}

namespace gamecore {

extern std::int32_t& gScriptDispObjGroupHead;  // GAMECORE .bss[0] script-dispatch group head (link_globals.cpp)
extern void scrRun();                          // canonical: src/gamecore/script/scr_condition.h (fiber yield)
void nico_weaponUpdateGeometry(intptr_t objData);
std::int32_t _omakeSelectFlagChk(int id);
inline void gameLoopCameraAndFade();  // canonical: src/gamecore/boot/gamecore_boot.h
void SCRSimpleExecCharaGeometry(std::uint64_t charaObj);
}  // namespace gamecore
