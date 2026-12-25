#pragma once
#include "gcmaingp_task_decl.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../stage/load_area_group_data_struct.h"
#include "../stage/seamless_stage_env_struct.h"

// 0x4011CF78, defined at global scope.
inline void multiTilePlacementWithCollision(int* cellList, int cellCount, int minChipX, int minChipZ, int spanX,
                                            std::int32_t spanZ, uint64_t centerChipX, uint64_t centerChipZ, int chipX,
                                            int chipZ);

namespace gamecore {

// Exact port of extractGridCellTiles (PREVIEW GAMECORE 0x4011DDC8), unnamed FUN_4011ddc8
// Name invented: not in the binary
// UPGRADED: mods -- extractGridCellTiles is hookable
inline void extractGridCellTiles(uint32_t centerChipX, uint32_t centerChipZ, int chipX, int chipZ) {
    AOM_MOD_HOOK(extractGridCellTiles, centerChipX, centerChipZ, chipX, chipZ);
    int32_t idx = -1;  // 0x4011DE00..DE4C
    if (chipX >= 0 && chipX < stageChipCountX && chipZ >= 0 && chipZ < stageChipCountZ) {
        idx = chipZ * stageChipCountX + chipX;
    }
    const LoadAreaGroupData* const info = ::kernel::ps2mem::ps2ptr<const LoadAreaGroupData>(static_cast<uint32_t>(
        ::kernel::ps2mem::ps2ptr<const SeamlessStageChip>(static_cast<uint32_t>(stageChipTable))[idx]
            .areaGroup));  // 0x4011DE70

    int32_t total = 0;  // s6, 0x4011DEA0..DEB8
    for (int32_t k = info->rectCount - 1; k >= 0; --k)
        total += ::kernel::ps2mem::ps2ptr<const int16_t>(info->rects + static_cast<uint32_t>(k) * 8)[2];

    int32_t* const buf =
        static_cast<int32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, total << 4, 0x10));  // 0x4011DEC8

    int32_t minX = 9999, minZ = 9999, maxX = -1, maxZ = -1;  // s2, s1, s4, s3
    int32_t out = 0;                                         // t5
    const int32_t n = info->rectCount;
    for (int32_t j = 0, k = n - 1; j < n; ++j, --k) {                      // 0x4011DEF8..DF84
        const int16_t* const r = ::kernel::ps2mem::ps2ptr<const int16_t>(  // k-th rect, 8-byte records at +0x18
            info->rects + static_cast<uint32_t>(k) * 8);
        for (int32_t i = 0; i < r[2]; ++i) {  // 0x4011DF10
            int32_t* const e = buf + out * 4;
            ++out;
            e[0] = r[0] + i;
            e[1] = r[1];
        }
        const int32_t x = r[0], z = r[1], xe = r[0] + r[2];
        if (x < minX)
            minX = x;  // 0x4011DF78 movn s2
        if (maxX < xe)
            maxX = xe;  // 0x4011DF70 movn s4
        if (z < minZ)
            minZ = z;  // 0x4011DF7C movn s1
        if (maxZ < z)
            maxZ = z;  // 0x4011DF74 movn s3
    }

    ::multiTilePlacementWithCollision(buf, total, minX, minZ, (maxX - minX) + 1, (maxZ - minZ) + 1,
                                      static_cast<uint64_t>(centerChipX), static_cast<uint64_t>(centerChipZ), chipX,
                                      chipZ);  // 0x4011DFB4
    ::kernel::iosFree(buf);                    // 0x4011DFE8
}

}  // namespace gamecore
