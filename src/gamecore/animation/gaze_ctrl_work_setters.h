#pragma once

#include <cstdint>
#include "gaze_ctrl_work_struct.h"

namespace manager {
void InitTwoWayLink(std::uint8_t* link, std::uint8_t* owner);
}

namespace gamecore {

// Exact port of setPosGazeCtrlWork (PREVIEW GAMECORE 0x401E9350):
// UPGRADED: mods -- setPosGazeCtrlWork is hookable
inline void setPosGazeCtrlWork(GazeCtrlWork* work, const float* pos) {
    AOM_MOD_HOOK(setPosGazeCtrlWork, work, pos);
    // Clear object target
    work->obj = 0;
    // Copy position (vec4: 16 bytes)
    work->pos[0] = pos[0];
    work->pos[1] = pos[1];
    work->pos[2] = pos[2];
    work->pos[3] = pos[3];
}

// Exact port of initGazeCtrlWork (PREVIEW GAMECORE 0x401E9270):
// UPGRADED: mods -- initGazeCtrlWork is hookable
inline void initGazeCtrlWork(GazeCtrlWork* gazeCtrlWork) {
    AOM_MOD_HOOK(initGazeCtrlWork, gazeCtrlWork);
    ::manager::InitTwoWayLink(gazeCtrlWork->link34, reinterpret_cast<std::uint8_t*>(&gazeCtrlWork->linked));
    gazeCtrlWork->linked = 0;
    gazeCtrlWork->viewJudge = 1;
    gazeCtrlWork->exec = 0;
    gazeCtrlWork->nextDist = 0.0f;
    gazeCtrlWork->validPos = 0;
    gazeCtrlWork->obj = 0;
    gazeCtrlWork->birdMode = 0;
    gazeCtrlWork->gazeCoff = 1.0f;
}

// Exact port of setExecGazeCtrlWork (PREVIEW GAMECORE 0x401E9330):
// UPGRADED: mods -- setExecGazeCtrlWork is hookable
inline void setExecGazeCtrlWork(GazeCtrlWork* gazeCtrlWork, uint32_t exec) {
    AOM_MOD_HOOK(setExecGazeCtrlWork, gazeCtrlWork, exec);
    gazeCtrlWork->exec = exec;
}

// Exact port of setViewJudgeGazeCtrlWork (PREVIEW GAMECORE 0x401E9338):
// UPGRADED: mods -- setViewJudgeGazeCtrlWork is hookable
inline void setViewJudgeGazeCtrlWork(GazeCtrlWork* gazeCtrlWork, uint32_t viewJudge) {
    AOM_MOD_HOOK(setViewJudgeGazeCtrlWork, gazeCtrlWork, viewJudge);
    gazeCtrlWork->viewJudge = viewJudge;
}

// Exact port of setNextDistGazeCtrlWork (PREVIEW GAMECORE 0x401E9340):
// UPGRADED: mods -- setNextDistGazeCtrlWork is hookable
inline void setNextDistGazeCtrlWork(float nextDist, GazeCtrlWork* gazeCtrlWork) {
    AOM_MOD_HOOK(setNextDistGazeCtrlWork, nextDist, gazeCtrlWork);
    gazeCtrlWork->nextDist = nextDist;
}

// Exact port of setValidPosGazeCtrlWork (PREVIEW GAMECORE 0x401E9348):
// UPGRADED: mods -- setValidPosGazeCtrlWork is hookable
inline void setValidPosGazeCtrlWork(GazeCtrlWork* gazeCtrlWork, uint32_t validPos) {
    AOM_MOD_HOOK(setValidPosGazeCtrlWork, gazeCtrlWork, validPos);
    gazeCtrlWork->validPos = validPos;
}

// Exact port of setGazeCoffGazeCtrlWork (PREVIEW GAMECORE 0x401E93D0):
// UPGRADED: mods -- setGazeCoffGazeCtrlWork is hookable
inline void setGazeCoffGazeCtrlWork(float coefficient, GazeCtrlWork* gazeCtrlWork) {
    AOM_MOD_HOOK(setGazeCoffGazeCtrlWork, coefficient, gazeCtrlWork);
    gazeCtrlWork->gazeCoff = coefficient;
}

}  // namespace gamecore

#include "../boss/bird.h"
// === end transitional wrapper ===
