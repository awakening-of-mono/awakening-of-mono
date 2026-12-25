#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <SDL.h>
#include "debug_hooks_backend.h"
#include "../manager/geometry/layout_class_struct.h"
#include "../manager/camera/camera_obj_struct.h"

namespace kernel {
inline int isysGroupCollect(int32_t groupId, int32_t* out, int maxN);
}

namespace aom::dbg {

#if AOM_DEBUG_TOOLS

inline bool nonfiniteMapped(std::uint32_t a, std::uint32_t n) {
    return a >= 0x10000u && kernel::ps2mem::isMapped(static_cast<std::uintptr_t>(a), n);
}

// One named cell: n floats at a PS2 address.
inline void nonfiniteCheck(std::uint32_t frame, int slot, const char* name, std::uint32_t addr, int n) {
    static bool s_bad[16] = {};
    if (!nonfiniteMapped(addr, static_cast<std::uint32_t>(n * 4)))
        return;
    const float* f = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(addr));
    bool bad = false;
    for (int i = 0; i < n; ++i)
        bad |= !std::isfinite(f[i]) || std::fabs(f[i]) > 1e6f;
    if (bad && !s_bad[slot]) {
        char buf[512];
        int k = std::snprintf(buf, sizeof(buf), "[nonfinite] frame=%u %s @%08x first bad:", frame, name, addr);
        for (int i = 0; i < n && k > 0 && k < static_cast<int>(sizeof(buf)) - 16; ++i)
            k += std::snprintf(buf + k, sizeof(buf) - static_cast<std::size_t>(k), " %g", static_cast<double>(f[i]));
        SDL_Log("%s", buf);
    } else if (!bad && s_bad[slot]) {
        SDL_Log("[nonfinite] frame=%u %s @%08x finite again", frame, name, addr);
    }
    s_bad[slot] = bad;
}

inline void nonfiniteTripwire(std::uint32_t frame, std::uint32_t camObj, const std::uint8_t* ctx) {
    if (!AOM_DBG_ON(DiagNonfinite))
        return;
    auto lw = [](std::uint32_t a) -> std::uint32_t {
        return nonfiniteMapped(a, 4) ? *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(a)) : 0u;
    };
    std::int32_t pl[2] = {0, 0};
    const std::int32_t obj =
        ::kernel::isysGroupCollect(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)), pl, 2) > 0
            ? pl[0]
            : 0;  // player group
    if (obj) {
        const std::uint32_t cc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        uint8_t* const lc = reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
        if (cc) {
            nonfiniteCheck(frame, 0, "player cc+0x134 root pos",
                           lw(cc + static_cast<std::uint32_t>(offsetof(::manager::LayoutClass, posPtr))), 4);
            nonfiniteCheck(frame, 1, "player cc+0x13C root quat",
                           lw(cc + static_cast<std::uint32_t>(offsetof(::manager::LayoutClass, quatPtr))), 4);
        }
        if (lc)
            nonfiniteCheck(frame, 2, "player lc+0x40 pos",
                           static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                               reinterpret_cast<::manager::LayoutClass*>(lc)->rootPos)),
                           4);
    }
    if (camObj) {
        nonfiniteCheck(frame, 3, "camobj+0x1E0 eye",
                       camObj + static_cast<std::uint32_t>(offsetof(::manager::CameraObj, position)), 4);
        nonfiniteCheck(frame, 4, "camobj+0x1F0 dir",
                       camObj + static_cast<std::uint32_t>(offsetof(::manager::CameraObj, direction)), 4);
        nonfiniteCheck(frame, 5, "camobj+0x200 up",
                       camObj + static_cast<std::uint32_t>(offsetof(::manager::CameraObj, upDirection)), 4);
    }
    if (ctx) {
        const std::uint32_t c = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(ctx));
        nonfiniteCheck(frame, 6, "ctx+0x140 eye", c + 0x140, 4);
        nonfiniteCheck(frame, 7, "ctx+0x1A0 view", c + 0x1A0, 16);
        nonfiniteCheck(frame, 8, "ctx+0x1E0 proj", c + 0x1E0, 16);
        nonfiniteCheck(frame, 9, "ctx+0x5A0 world->clip", c + 0x5A0, 16);
    }
}

#else
inline void nonfiniteTripwire(std::uint32_t, std::uint32_t, const std::uint8_t*) {}
#endif

}  // namespace aom::dbg
