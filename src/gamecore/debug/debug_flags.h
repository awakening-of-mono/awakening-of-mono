#pragma once

#include <cstdint>
#include "../../kernel/platform/platform_backend.h"
#include "../../manager/character/character_class_struct.h"

namespace manager {
inline int32_t iosInitKPrintfContext3D(float* ctx, const float* pos, int32_t alpha, int32_t dynamics, float r, float g,
                                       float b, float a);
inline int32_t createScriptObj(int32_t p1, int32_t p2, int32_t pool, int32_t paramData, int32_t extraSize, int32_t p6,
                               int32_t p7, int32_t p8);
}

namespace render {
inline void debugAnimatedTextLoop(uint64_t* textParams);
}  // namespace render

namespace gamecore {

// Exact port of DebugDispMotionTurnRequest (RETAIL GAMECORE 0x40107AB0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40107238 -- character class offsets
// UPGRADED: mods -- DebugDispMotionTurnRequest is hookable
inline int DebugDispMotionTurnRequest(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(DebugDispMotionTurnRequest, charClass);
    int turnRequest = charClass->motionDirRequest;
    bool validRequest = (turnRequest >= 1 && turnRequest <= 5);

    extern std::uint8_t* const gcGlobalVar;

    // Relocation at 0x40107264: sect=5 symBase=0x40208df0, truetarget=0x40208df0 (offset 0)
    // 0x40208df0 is the sect=5 data section base; gcGlobalVar starts 0x210 bytes after.
    int stateFlag = *reinterpret_cast<int*>(static_cast<std::uintptr_t>(cell::gamecore::statusMode));
    if (!(validRequest && (stateFlag == 1 || stateFlag == 2))) {
        return 0;
    }

    ::debugMotionTurnTextWork()[turnRequest].posAddr = charClass->layout.posPtr.addr;

    short charaType = charClass->characterType;
    if (charaType != 2 && charaType != 3 && charaType != 4) {
        return 0;
    }

    // UNRECOVERABLE: the RETURN VALUE of the three early exits.  0x40107238 has zero callers in
    // any of the three preview images (exhaustive J-type scan of GAMECORE for a j/jal landing on
    // it: 0 hits), and the binary's `jr ra` at 0x40107308 leaves whatever the last compare put in
    // v0 -- 0 via 0x40107270, 1 via 0x40107278, 3 via 0x401072b8.  Those are residue, not chosen
    // values, so the source's return type is undecidable; `void` fits the evidence equally well.
    // CHOICE: keep the existing host `int` signature and return 0.  Tie-breaker: there are no host
    // call sites either, and 0 is the only one of the three residues that also reads as "nothing
    // created" beside the createScriptObj handle returned below.
    //
    // 0x401072fc `j 0x4007fee8` is R_MIPS_26 sect=0 name='createScriptObj' (MANAGER 0x4027FEE8),
    // a tail call: a0=0x40104798 debugAnimatedTextLoop, a1=0x40208e20+turnRequest*0x30, a2=&rootPtn,
    // a3=4096, t0=0, t1=1, t2=0, t3=0.  The entry is passed as a raw PS2 address;
    // link/bridges/resolve_host_thread_entry.h is
    // where a host mapping for 0x40104798 would go.
    return ::manager::createScriptObj(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::debugAnimatedTextLoop),
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&::debugMotionTurnTextWork()[turnRequest])),
        ::kernel::rootPtn, 4096, 0, 1, 0, 0);
}

// Exact port of AI_DebugArrow (RETAIL GAMECORE 0x4019A5E0)
// UPGRADED: mods -- AI_DebugArrow is hookable
inline void AI_DebugArrow() {
    AOM_MOD_HOOK(AI_DebugArrow);
}

// Exact port of AIDebug_GetAdvertiseLoopFlag (RETAIL GAMECORE 0x4019A640)
// UPGRADED: mods -- AIDebug_GetAdvertiseLoopFlag is hookable
inline int AIDebug_GetAdvertiseLoopFlag() {
    AOM_MOD_HOOK(AIDebug_GetAdvertiseLoopFlag);
    return 0;
}

// Exact port of AIDebug_GetAdvertisePauseFlag (RETAIL GAMECORE 0x4019A648)
// UPGRADED: mods -- AIDebug_GetAdvertisePauseFlag is hookable
inline int AIDebug_GetAdvertisePauseFlag() {
    AOM_MOD_HOOK(AIDebug_GetAdvertisePauseFlag);
    return 0;
}

// Exact port of AIDebug_SetAdvertisePauseFlag (RETAIL GAMECORE 0x4019A650)
// UPGRADED: mods -- AIDebug_SetAdvertisePauseFlag is hookable
inline void AIDebug_SetAdvertisePauseFlag(int flag) {
    AOM_MOD_HOOK(AIDebug_SetAdvertisePauseFlag, flag);
}

// Exact port of DebugPrintf3D_InitContext (PREVIEW GAMECORE 0x40106C78).  FIXED 2026-08-18:
// UPGRADED: mods -- DebugPrintf3D_InitContext is hookable
inline int32_t DebugPrintf3D_InitContext(float* ctx, const float* pos) {
    AOM_MOD_HOOK(DebugPrintf3D_InitContext, ctx, pos);
    return ::manager::iosInitKPrintfContext3D(ctx, pos, 0, 1, 0.5f, 0.75f, 1.0f, 1.0f);
}

}  // namespace gamecore

#include "../ai/ai_debug.h"
#include "debug_status_mode_accessors.h"
#include "debug_disp_type_accessors.h"
#include "../ui/map_menu.h"

#include "../boss/boss_common.h"
#include "../horse/horse_common.h"
#include "../player/player_common.h"
// === end transitional wrapper ===

// Exact port of is_disp_debug_object_info (PREVIEW GAMECORE 0x40107060).
// UPGRADED: mods -- is_disp_debug_object_info is hookable
inline void* is_disp_debug_object_info() {
    AOM_MOD_HOOK(is_disp_debug_object_info);
    // sect 5 base 0x40208DF0 + addend 0x10.
    return reinterpret_cast<void*>(&dispDebugObjectInfo());
}

// Exact port of getGetMutekiMode (PREVIEW GAMECORE 0x40107080)
// UPGRADED: mods -- getGetMutekiMode is hookable
inline void* getGetMutekiMode() {
    AOM_MOD_HOOK(getGetMutekiMode);
    return reinterpret_cast<void*>(&mutekiMode());
}
