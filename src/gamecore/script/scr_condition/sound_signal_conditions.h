#pragma once
#include "scr_condition_decls.h"
#include "../../player/weapon/arrow_node_struct.h"

// is_playing_lws_movie_now_game_camera -- PREVIEW GAMECORE 0x401CDCB0.
int32_t is_playing_lws_movie_now_game_camera(void* cameraman);
// ---------------------------------------------------------------------------------------------

namespace gamecore {

// Each handler is a script-VM wrapper that forwards to a lower-level helper.

// Exact port of existSoundBow (RETAIL GAMECORE 0x40134708)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012FD20 -- arrow record fields moved, the stuck flag is a halfword at +0xA0
// UPGRADED: mods -- existSoundBow is hookable
inline uint32_t existSoundBow() {
    AOM_MOD_HOOK(existSoundBow);
    ::kernel::isysGetThisSubThread();
    int32_t node = reinterpret_cast<const int32_t&>(arrowActiveHead());
    while (node != 0) {
        ArrowNode* n = ::kernel::ps2mem::ps2ptr<ArrowNode>(static_cast<uint32_t>(node));
        if (n->kind == kArrowKindSoundBow && n->state == kArrowStateFlight) {
            return 1;
        }
        node = static_cast<int32_t>(n->next.addr);
    }
    return 0;
}

// Exact port of bgmScriptSendSoundSignal (PREVIEW GAMECORE 0x4012C618).
// UPGRADED: mods -- bgmScriptSendSoundSignal is hookable
// Sets a bit in the BGM signal mask (GAMECORE sect11 base 0x4020FA00 + addend 0x4CB0 = 0x402146B0).
// UNRECOVERABLE: the return type (v0 holds temp; void, tie-broken by contrast with sibling
// bgmScriptRecvSoundSignal which deliberately loads v0 when returning).
inline void bgmScriptSendSoundSignal(uint32_t signal) {
    AOM_MOD_HOOK(bgmScriptSendSoundSignal, signal);
    // GAMECORE sect11 (NOBITS) base 0x4020FA00 + addend 0x4CB0.
    int32_t* maskPtr = &soundSignalMask();
    *maskPtr = *maskPtr | static_cast<int32_t>(1u << (signal & 0x1f));
}

// Exact port of bgmScriptRecvSoundSignal (PREVIEW GAMECORE 0x4012C638):
// UPGRADED: mods -- bgmScriptRecvSoundSignal is hookable
// Tests-and-clears one bit of the BGM signal mask.
// Cell address is GAMECORE sect11 base 0x4020FA00 + addend 0x4CB0 = 0x402146B0.
inline uint32_t bgmScriptRecvSoundSignal(uint32_t signal) {
    AOM_MOD_HOOK(bgmScriptRecvSoundSignal, signal);
    // GAMECORE sect11 (NOBITS) base 0x4020FA00 + addend 0x4CB0.
    int32_t* maskPtr = &soundSignalMask();
    int32_t mask = *maskPtr;
    uint32_t result = (static_cast<int32_t>(mask) >> (signal & 0x1f)) & 1;
    if (result != 0) {
        *maskPtr = mask ^ (1 << (signal & 0x1f));
    }
    return result;
}

// Exact port of SCRConditionSoundSignal (PREVIEW GAMECORE 0x402089D0):
// UPGRADED: mods -- SCRConditionSoundSignal is hookable
inline uint32_t SCRConditionSoundSignal(uint64_t scriptObj, uint32_t signal) {
    AOM_MOD_HOOK(SCRConditionSoundSignal, scriptObj, signal);
    return bgmScriptRecvSoundSignal(signal);
}

// Exact port of SCRConditionExistSoundBow (RETAIL GAMECORE 0x40220608)
// UPGRADED: mods -- SCRConditionExistSoundBow is hookable
inline uint32_t SCRConditionExistSoundBow() {
    AOM_MOD_HOOK(SCRConditionExistSoundBow);
    return existSoundBow();
}

}  // namespace gamecore
