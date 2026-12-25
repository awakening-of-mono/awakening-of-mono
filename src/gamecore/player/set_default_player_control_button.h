#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

// The five `extern uint64_t uRam4023C804/80C/814/81C/824` declarations that stood here are GONE.
// They named RETAIL cells, had no definition anywhere in src/, and existed only to receive
// Ghidra's mis-decode of an unaligned-copy idiom -- see setDefaultPlayerControlButton below.

// Exact port of setDefaultPlayerControlButton (PREVIEW GAMECORE 0x4010BA70)
// UPGRADED: mods -- setDefaultPlayerControlButton is hookable
inline void setDefaultPlayerControlButton(uint64_t buttonSheet) {
    AOM_MOD_HOOK(setDefaultPlayerControlButton, buttonSheet);
    // buttonSheet is the _PlayerControlButtonContext sheet header; the source is its row data, not the header.
    const void* src = ::kernel::ps2mem::ps2ptr<const void>(
        reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<uintptr_t>(buttonSheet))->dataAdrs);
    void* dst = reinterpret_cast<void*>(&gcGlobal()->playerControlButtonContext[0]);  // gcGlobalVar+0x314
    std::memcpy(dst, src, 40);  // five 8-byte ldl/ldr -> sdl/sdr pairs, offsets 0..39
}

// Exact port of getFadeValue (PREVIEW GAMECORE 0x4010BBD8)
// UPGRADED: mods -- getFadeValue is hookable
inline float getFadeValue() {
    AOM_MOD_HOOK(getFadeValue);
    return screenFadeValue();
}

}  // namespace gamecore

#include "../demo/demo_common.h"
// === end transitional wrapper ===
