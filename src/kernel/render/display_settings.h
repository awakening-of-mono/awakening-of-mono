#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of getAntiAlias (PREVIEW KERNEL 0x40014F90):
// UPGRADED: mods -- getAntiAlias is hookable
//   HI16/LO16 sect=11 (.bss, base 0x40036C40) addend 0x20000 - 0xC08 = 0x40056038, the word
//   iosSetScreenEnv sets to 1 at 40014E70 and the CRTC worker reads at 400142cc.
inline int32_t& getAntiAlias() {
    AOM_MOD_HOOK(getAntiAlias);
    return screenAntiAlias();
}

// Exact port of getScreenOffsetX (PREVIEW KERNEL 0x40014F70):
// UPGRADED: mods -- getScreenOffsetX is hookable
inline int32_t& getScreenOffsetX() {
    AOM_MOD_HOOK(getScreenOffsetX);
    return ::screenOffsetX();
}

// Exact port of getScreenOffsetY (PREVIEW KERNEL 0x40014F80):
// UPGRADED: mods -- getScreenOffsetY is hookable
inline int32_t& getScreenOffsetY() {
    AOM_MOD_HOOK(getScreenOffsetY);
    return ::screenOffsetY();
}

// The screen env's two CRTC display records (env+24, stride 56), the PMODE..BGCOLOR doublewords
// iosBuildScreenDCs builds and the CRTC upload (KERNEL 0x40014DE8) sends.
// Name invented: not in the binary
inline std::uint64_t* crtcDispRecord(int32_t i) {
    return reinterpret_cast<std::uint64_t*>(
        static_cast<std::uintptr_t>(cell::kernel::crtcDispRecords + static_cast<std::uint32_t>(i) * 56u));
}

// env+140: bit 0 picks the record the CRTC upload sends; the upload flips it.
// Name invented: not in the binary
inline int32_t& crtcFieldSelect() {
    return crtcFieldSelectWord();
}

}  // namespace kernel
