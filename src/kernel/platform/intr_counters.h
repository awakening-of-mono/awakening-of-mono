#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace kernel {

// Exact port of getIntrGpCount (PREVIEW KERNEL 0x40015D30) -- `ld v0,0(v1)` on the sect-5 cell
// UPGRADED: mods -- getIntrGpCount is hookable
inline int64_t& getIntrGpCount() {
    AOM_MOD_HOOK(getIntrGpCount);
    return intrGpCount();
}

// Exact port of getVIntrCnt (PREVIEW KERNEL 0x4001A2F0)
// UPGRADED: mods -- getVIntrCnt is hookable
inline int32_t getVIntrCnt() {
    AOM_MOD_HOOK(getVIntrCnt);
    return vIntrCount();  // 4001a2f0..f8 lui/addiu/lw
}

// The count is the vscheduler's VBlank counter (initTimingSystem 0x4001BBE4..EC). Rule 4(a)
// boundary: runtime.h's frame boundary raises the host VBlank (one field per host frame headless, the
// elapsed 59.94 Hz fields windowed; the debug transport adds fields to the count at its rate). A
// record is 8 bytes: +0 the count at the base, +4 a float offset in seconds.

// Exact port of setVIntrBaseTime (RETAIL KERNEL 0x4001B838)
// UPGRADED: mods -- setVIntrBaseTime is hookable
inline void setVIntrBaseTime(std::uint32_t* rec) {
    AOM_MOD_HOOK(setVIntrBaseTime, rec);
    rec[1] = 0;
    rec[0] = static_cast<std::uint32_t>(getVIntrCnt());
}

// Exact port of getVIntrDiffTime (RETAIL KERNEL 0x4001B850)
// UPGRADED: mods -- getVIntrDiffTime is hookable
inline float getVIntrDiffTime(const std::uint32_t* rec) {
    AOM_MOD_HOOK(getVIntrDiffTime, rec);
    const float fields =
        static_cast<float>(static_cast<std::int32_t>(static_cast<std::uint32_t>(getVIntrCnt()) - rec[0]));
    const bool hz50 = ::kernel::platform::displaymode() == 1;
    const float whole = static_cast<float>(::vu0::ps2_cvt_w_s(fields * (hz50 ? 0.02f : 0x1.11570ap-6f)));
    const float part = (fields - whole * (hz50 ? 50.0f : 59.94f)) * (hz50 ? 0.02f : 0x1.11570ap-6f);
    float offset;
    std::memcpy(&offset, &rec[1], sizeof offset);
    return (whole + part) + offset;
}

// Exact port of addVIntrTime (RETAIL KERNEL 0x4001B928)
// UPGRADED: mods -- addVIntrTime is hookable
// Sets the offset so that getVIntrDiffTime reads `seconds` now.
inline float addVIntrTime(std::uint32_t* rec, float seconds) {
    AOM_MOD_HOOK(addVIntrTime, rec, seconds);
    const float fields =
        static_cast<float>(static_cast<std::int32_t>(static_cast<std::uint32_t>(getVIntrCnt()) - rec[0]));
    const bool hz50 = ::kernel::platform::displaymode() == 1;
    const float whole = static_cast<float>(::vu0::ps2_cvt_w_s(fields * (hz50 ? 0.02f : 0x1.11570ap-6f)));
    const float part = (fields - whole * (hz50 ? 50.0f : 59.94f)) * (hz50 ? 0.02f : 0x1.11570ap-6f);
    const float offset = seconds - (whole + part);
    std::memcpy(&rec[1], &offset, sizeof offset);
    return offset;
}
}  // namespace kernel
