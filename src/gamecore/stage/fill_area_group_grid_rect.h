#pragma once

#include <cstdint>
#include "load_area_group_data_struct.h"
#include "seamless_stage_env_struct.h"

namespace gamecore {

// Exact port of fillAreaGroupGridRect (PREVIEW GAMECORE 0x4011F718), unnamed FUN_4011f718
// Name invented: not in the binary
// UPGRADED: mods -- fillAreaGroupGridRect is hookable
inline void fillAreaGroupGridRect(std::uint32_t rectAddr, std::uint32_t node) {
    AOM_MOD_HOOK(fillAreaGroupGridRect, rectAddr, node);
    const std::uintptr_t rect = rectAddr;

    for (std::int32_t z = ::kernel::ps2mem::ps2ptr<const AreaGroupRect>(rect)->z;
         z < ::kernel::ps2mem::ps2ptr<const AreaGroupRect>(rect)->z +
                 ::kernel::ps2mem::ps2ptr<const AreaGroupRect>(rect)->depth;
         ++z) {  // 0x4011F71C..F8BC
        for (std::int32_t x = ::kernel::ps2mem::ps2ptr<const AreaGroupRect>(rect)->x;
             x < ::kernel::ps2mem::ps2ptr<const AreaGroupRect>(rect)->x +
                     ::kernel::ps2mem::ps2ptr<const AreaGroupRect>(rect)->width;
             ++x) {  // 0x4011F748..F890
            if (::kernel::ps2mem::ps2ptr<SeamlessStageChip>(
                    reinterpret_cast<const std::uint32_t&>(::stageChipTable()) +
                    static_cast<std::uint32_t>((x < 0 || x >= ::stageChipCountX() || z < 0 || z >= ::stageChipCountZ()
                                                    ? -1
                                                    : z * ::stageChipCountX() + x)) *
                        0x18u)
                    ->areaGroup != 0)
                continue;                                                           // 0x4011F7C4
            ::kernel::ps2mem::ps2ptr<SeamlessStageChip>(
                reinterpret_cast<const std::uint32_t&>(::stageChipTable()) +
                static_cast<std::uint32_t>((x < 0 || x >= ::stageChipCountX() || z < 0 || z >= ::stageChipCountZ()
                                                ? -1
                                                : z * ::stageChipCountX() + x)) *
                    0x18u)
                ->areaGroup = static_cast<std::int32_t>(node);  // 0x4011F81C
            ::kernel::ps2mem::ps2ptr<SeamlessStageChip>(
                reinterpret_cast<const std::uint32_t&>(::stageChipTable()) +
                static_cast<std::uint32_t>((x < 0 || x >= ::stageChipCountX() || z < 0 || z >= ::stageChipCountZ()
                                                ? -1
                                                : z * ::stageChipCountX() + x)) *
                    0x18u)
                ->seesOutside = reinterpret_cast<const AreaGroupRect*>(rect)->seesOutside;  // 0x4011F868
        }
    }
}

}  // namespace gamecore
