#pragma once

#include <cstddef>
#include <cstdint>
#include <SDL.h>

#include "../../kernel/math/vu0_intrinsics.h"
#include "sprite_part_tex_backend.h"
#include "sprite_menu_layer_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {

extern int32_t DldSysUndefSymbol;

// Exact port of menuUiSetupMain (RETAIL MANAGER 0x40297120), unnamed FUN_4028df60
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028DF60 -- the retail per-object sizes (0x77/0x4F/0x4B)
// UPGRADED: mods -- menuUiSetupMain is hookable
// The work size the create block's layout needs; it also zeroes every part record's +0xC.
inline int32_t menuUiSetupMain(const uint32_t* block) {
    AOM_MOD_HOOK(menuUiSetupMain, block);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t sentinel = static_cast<uint32_t>(DldSysUndefSymbol);
    auto ref = [&](uint32_t at, uint32_t off) -> uint32_t {
        const uint32_t b = *ps2ptr<uint32_t>(at) & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t o = b ? *ps2ptr<uint32_t>(at - b) : 0u;
        return (o != 0 && o != sentinel) ? *ps2ptr<uint32_t>(o + off) : 0u;
    };
    const uint32_t layoutRef = block[1];
    uint32_t rec = ref(layoutRef, offsetof(::kernel::SheetHeader, dataAdrs));
    const int32_t layerCount = static_cast<int32_t>(ref(layoutRef, offsetof(::kernel::SheetHeader, count)));
    int32_t size = layerCount * 119;
    for (int32_t k = 0; k < layerCount; ++k, rec += 24) {
        uint32_t part = ref(rec, offsetof(::kernel::SheetHeader, dataAdrs));
        const int32_t partCount = static_cast<int32_t>(ref(rec, offsetof(::kernel::SheetHeader, count)));
        size += partCount * 79;
        int32_t live = 0;
        // 0x4029727c..0x402972b8 also decode the +104 / +108 refs and discard the results.
        for (int32_t j = 0; j < partCount; ++j, part += 128) {
            const int32_t id = static_cast<int32_t>(ps2ptr<::manager::SpriteMenuPartsDef>(part)->selectId);
            ps2ptr<::manager::SpriteMenuPartsDef>(part)->value = 0;
            if (id >= 0)
                ++live;
        }
        size += live * 75;
    }
    return size;
}

}  // namespace manager
