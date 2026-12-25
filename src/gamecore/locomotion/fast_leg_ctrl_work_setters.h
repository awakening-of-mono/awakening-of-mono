#pragma once

#include <cstdint>
#include "../motion/move_ctrl_work_struct.h"

namespace gamecore {

// Exact port of setDashFastLegCtrlWork (PREVIEW GAMECORE 0x401E8938):
// UPGRADED: mods -- setDashFastLegCtrlWork is hookable
inline void setDashFastLegCtrlWork(int legCtrlWork, uint32_t dash) {
    AOM_MOD_HOOK(setDashFastLegCtrlWork, legCtrlWork, dash);
    FastLegCtrlWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::FastLegCtrlWork>(static_cast<std::uint32_t>(legCtrlWork));
    work->dash = dash;
}

// Exact port of getChkColWidth (PREVIEW GAMECORE 0x401E8988)
// UPGRADED: mods -- getChkColWidth is hookable
inline float getChkColWidth(int32_t obj) {
    AOM_MOD_HOOK(getChkColWidth, obj);
    return *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(obj + 0xcc));
}

// Exact port of setFinalAttainWalkFastLegCtrlWork (PREVIEW GAMECORE 0x401E8940):
// UPGRADED: mods -- setFinalAttainWalkFastLegCtrlWork is hookable
inline void setFinalAttainWalkFastLegCtrlWork(int legCtrlWork, uint32_t finalAttainWalk) {
    AOM_MOD_HOOK(setFinalAttainWalkFastLegCtrlWork, legCtrlWork, finalAttainWalk);
    FastLegCtrlWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::FastLegCtrlWork>(static_cast<std::uint32_t>(legCtrlWork));
    work->finalAttainWalk = finalAttainWalk;
}

// Exact port of setBackFastLegCtrlWork (PREVIEW GAMECORE 0x401E8960):
// UPGRADED: mods -- setBackFastLegCtrlWork is hookable
inline void setBackFastLegCtrlWork(int legCtrlWork, uint32_t back) {
    AOM_MOD_HOOK(setBackFastLegCtrlWork, legCtrlWork, back);
    FastLegCtrlWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::FastLegCtrlWork>(static_cast<std::uint32_t>(legCtrlWork));
    work->back = back;
}

// Exact port of setNotFastTurnFastLegCtrlWork (PREVIEW GAMECORE 0x401E8968):
// UPGRADED: mods -- setNotFastTurnFastLegCtrlWork is hookable
inline void setNotFastTurnFastLegCtrlWork(int legCtrlWork, uint32_t notFastTurn) {
    AOM_MOD_HOOK(setNotFastTurnFastLegCtrlWork, legCtrlWork, notFastTurn);
    FastLegCtrlWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::FastLegCtrlWork>(static_cast<std::uint32_t>(legCtrlWork));
    work->notFastTurn = notFastTurn;
}

// Exact port of setRunStopTurnFastLegCtrlWork (PREVIEW GAMECORE 0x401E8970):
// UPGRADED: mods -- setRunStopTurnFastLegCtrlWork is hookable
inline void setRunStopTurnFastLegCtrlWork(int legCtrlWork, uint32_t runStopTurn) {
    AOM_MOD_HOOK(setRunStopTurnFastLegCtrlWork, legCtrlWork, runStopTurn);
    FastLegCtrlWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::FastLegCtrlWork>(static_cast<std::uint32_t>(legCtrlWork));
    work->runStopTurn = runStopTurn;
}

// Exact port of setWalkStopTurnFastLegCtrlWork (PREVIEW GAMECORE 0x401E8978):
// UPGRADED: mods -- setWalkStopTurnFastLegCtrlWork is hookable
inline void setWalkStopTurnFastLegCtrlWork(int legCtrlWork, uint32_t walkStopTurn) {
    AOM_MOD_HOOK(setWalkStopTurnFastLegCtrlWork, legCtrlWork, walkStopTurn);
    FastLegCtrlWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::FastLegCtrlWork>(static_cast<std::uint32_t>(legCtrlWork));
    work->walkStopTurn = walkStopTurn;
}

// Exact port of setRunStopTurnAngleFastLegCtrlWork (RETAIL GAMECORE 0x40207C58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E8990 -- one multiply by 0x3C8EFA35 instead of *pi/180
// UPGRADED: mods -- setRunStopTurnAngleFastLegCtrlWork is hookable
inline void setRunStopTurnAngleFastLegCtrlWork(float angleDeg, uint8_t* work) {
    AOM_MOD_HOOK(setRunStopTurnAngleFastLegCtrlWork, angleDeg, work);
    FastLegCtrlWork* const fast = reinterpret_cast<FastLegCtrlWork*>(work);
    fast->runStopTurnAngle = angleDeg * 0x1.1df46ap-6f;  // 0x3C8EFA35
}

}  // namespace gamecore
