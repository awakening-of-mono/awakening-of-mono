#pragma once

#include <cstdint>
#include "../../manager/input/pad_manager_data.h"

namespace manager {
void sheetMgrAllReqWait(std::int32_t status);
void sheetMgrSpecialFsStart(std::uint32_t name, std::int32_t mode, std::int32_t status);
void sheetMgrSpecialFsEnd(std::uint32_t name, std::int32_t status);
}

namespace gamecore {

// Exact port of gameflowMpegCancelChk (PREVIEW GAMECORE 0x401157D8) -- checks the MPEG-skip button.
// UPGRADED: mods -- gameflowMpegCancelChk is hookable
inline bool gameflowMpegCancelChk() {
    AOM_MOD_HOOK(gameflowMpegCancelChk);
    return (::manager::padManagerData()->state.pressed >> 11) & 1;
}

// Exact port of gameflowSelectGameoverMenu (PREVIEW GAMECORE 0x40115948) -- whole function, 3 instructions:
// UPGRADED: mods -- gameflowSelectGameoverMenu is hookable
inline void gameflowSelectGameoverMenu(uint32_t selection) {
    AOM_MOD_HOOK(gameflowSelectGameoverMenu, selection);
    reinterpret_cast<uint32_t&>(gameOverSelection()) = selection;
}

// Exact port of menuSelected (PREVIEW GAMECORE 0x4013BAE8) -- the whole function, three
// UPGRADED: mods -- menuSelected is hookable
inline uint32_t menuSelected() {
    AOM_MOD_HOOK(menuSelected);
    return reinterpret_cast<uint32_t&>(bootLanguageChosen());
}

// UNRECOVERABLE: the ORDER of `obj` relative to the six floats in the C source.  PS2 EABI
// draws GPR and FP argument registers from INDEPENDENT pools, so `f(void*, float x6)`,
// `f(float x6, void*)` and every interleaving compile to byte-identical PS2 code
// (a0 + f12..f17).  Nothing in any disassembly of 0x40115958 or of its call sites can
// distinguish them.  THIS IS A CHOICE: obj FIRST, then the six floats in f12..f17 order.
// TIE-BREAKER: every call site passes the object first (gameflow/st_opflow.h,
// gameflow/boss_flow.h, demo/st_jumphokoraflow.h, stage/world_layout_segment_dispatch.h).
// ⚠ The pools are NOT independent on x64, so every call site must agree with this order
// (see crossFileNeeded in the handoff).
//
// Exact port of gameflowSetPos (PREVIEW GAMECORE 0x40115958).
// UPGRADED: mods -- gameflowSetPos is hookable
inline void gameflowSetPos(void* obj, float posX, float posY, float posZ, float rotYDeg, float rotXDeg, float rotZDeg) {
    AOM_MOD_HOOK(gameflowSetPos, obj, posX, posY, posZ, rotYDeg, rotXDeg, rotZDeg);
    float position[4];
    float quat[4];

    position[0] = -posX;
    position[1] = posY;
    position[2] = -posZ;
    position[3] = 1.0f;

    ::kernel::GetQuaternionByDegEulerYXZ(quat, rotYDeg, -rotXDeg, rotZDeg);

    DebugSetObjectGeometry(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(obj)), quat, position);
}

// Exact port of gameflowGetAutoLoadStart (PREVIEW GAMECORE 0x40115AD0) -- whole function, 3 instructions:
// UPGRADED: mods -- gameflowGetAutoLoadStart is hookable
inline void* gameflowGetAutoLoadStart() {
    AOM_MOD_HOOK(gameflowGetAutoLoadStart);
    return reinterpret_cast<void*>(static_cast<uintptr_t>(0x40209540u));
}

// Exact port of gameflowGetJumpSekiban (PREVIEW GAMECORE 0x40115B40) -- whole function, 3 instructions:
// UPGRADED: mods -- gameflowGetJumpSekiban is hookable
inline std::int32_t gameflowGetJumpSekiban() {
    AOM_MOD_HOOK(gameflowGetJumpSekiban);
    return jumpSekiban();
}

// Exact port of gameflowSetJumpSekiban (PREVIEW GAMECORE 0x40115B50) -- whole function, 3 instructions:
// UPGRADED: mods -- gameflowSetJumpSekiban is hookable
inline void gameflowSetJumpSekiban(uint32_t value) {
    AOM_MOD_HOOK(gameflowSetJumpSekiban, value);
    reinterpret_cast<uint32_t&>(jumpSekiban()) = value;
}

}  // namespace gamecore

#include "../demo/demo_common.h"

#include "gameflow_sheet_mgr_waits.h"
// === end transitional wrapper ===
