#pragma once

#include <cstdint>
#include <cstring>                           // std::memcpy (ScrSpriteParamSetup work-block copy)
#include "../../kernel/memory/ios_malloc.h"  // kernel::iosFree — ScrSpriteParamSetup's tail-call (0x40003B38)
#include "scr_sprite_param_struct.h"

namespace gamecore {

inline void scrSpriteParamEndCb_linkimpl(std::uint32_t fn, std::uint32_t arg);  // link/link_bridges.h

// Exact port of ScrSpriteParamSetup (PREVIEW GAMECORE 0x401A7148):
// UPGRADED: mods -- ScrSpriteParamSetup is hookable
// Copy 16 bytes work -> frame, then tail-call iosFree(work).
// Note: despite the jal instruction, this function does not return a value.
inline void ScrSpriteParamSetup(void* frame, void* work) {
    AOM_MOD_HOOK(ScrSpriteParamSetup, frame, work);
    // 401a7150-7170: copy EXACTLY 16 bytes (two 8-byte ldl/ldr + sdl/sdr pairs) work -> frame.
    if (frame && work)
        std::memcpy(frame, work, 16);
    // 401a7174/7178: daddu a0,a1,zero ; j iosFree  — tail-call free of the work block.
    ::kernel::iosFree(work);
}

// Exact port of ScrSpriteParamEnd (PREVIEW GAMECORE 0x401A7180):
// UPGRADED: mods -- ScrSpriteParamEnd is hookable
inline void ScrSpriteParamEnd(ScrSpriteParam* params, void* callbackArg) {
    AOM_MOD_HOOK(ScrSpriteParamEnd, params, callbackArg);
    if (params == nullptr)
        return;
    if (params->doneCell != 0) {  // 401a718c/7198/719c
        *::kernel::ps2mem::ps2ptr<uint32_t>(params->doneCell) = 1;
    }
    // 401a71a0/71ac: endCallback is a PS2 code address, so the jalr goes through the host seam.
    if (params->endCallback != 0) {
        scrSpriteParamEndCb_linkimpl(params->endCallback,
                                     static_cast<uint32_t>(reinterpret_cast<uintptr_t>(callbackArg)));
    }
}

}  // namespace gamecore
