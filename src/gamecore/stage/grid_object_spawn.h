#pragma once
#include <cstdint>
#include "seamless_stage_env_struct.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

// Unknown GAMECORE functions in 0x4011cxxx range
// These functions work with grid-based tile system operations

// Globals at 0x40100000+ range (GAMECORE data section)
namespace gamecore {
// Grid system globals
extern std::int32_t& stageChipTable;    // Grid data base pointer (0x402097F0)
extern std::int32_t& stageOriginCellX;  // Grid X offset base
extern std::int32_t& stageOriginCellZ;  // Grid Y offset base
extern std::int32_t& stageAreaCountZ;   // Grid Y extent
extern std::int32_t& stageAreaCellsX;   // Grid X cell size (divisor)
extern std::int32_t& stageAreaCellsZ;   // Grid Y cell size (divisor)
extern std::int32_t& stageChipCountX;   // Grid width (cells)
extern std::int32_t& stageChipCountZ;   // Grid height (cells)
}

// Exact port of spawnGridObjectAtPixelCoords (PREVIEW GAMECORE 0x4011C840)
// Name invented: not in the binary
// UPGRADED: mods -- spawnGridObjectAtPixelCoords is hookable
inline void spawnGridObjectAtPixelCoords(int pixelX, int pixelY) {
    AOM_MOD_HOOK(spawnGridObjectAtPixelCoords, pixelX, pixelY);
    // Calculate grid X from pixel X
    if (gamecore::stageAreaCellsX == 0) {
        return;  // Trap: division by zero
    }
    int grid_x = gamecore::stageOriginCellX + pixelX / gamecore::stageAreaCellsX;

    // Calculate grid Y from pixel Y (inverted)
    if (gamecore::stageAreaCellsZ == 0) {
        return;  // Trap: division by zero
    }
    int grid_y = gamecore::stageOriginCellZ + (gamecore::stageAreaCountZ - pixelY / gamecore::stageAreaCellsZ);

    // Allocate work buffer (type 0x32d48, size 32, align 16)
    int32_t* work = reinterpret_cast<int32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 0x20, 0x10));

    // Store grid coordinates
    work[0] = grid_x;
    work[1] = -grid_y;  // Negated Y

    ::gamecore::createScriptObj(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::stageTexUnloadTask),
        static_cast<unsigned int>(reinterpret_cast<uintptr_t>(work)), gcGlobal()->rootPtn, 0x1000u, 0, 1, 0ULL,
        0);  // 0x4011C8E4
}

// Exact port of modifyGridTileStatesLine (PREVIEW GAMECORE 0x4011C568)
// Name invented: not in the binary
// UPGRADED: mods -- modifyGridTileStatesLine is hookable
inline void modifyGridTileStatesLine(uint64_t paramsAddr) {
    AOM_MOD_HOOK(modifyGridTileStatesLine, paramsAddr);
    int32_t result_index = -1;
    int32_t* params = reinterpret_cast<int32_t*>(paramsAddr);

    int layer = params[0];
    int direction = params[1];
    int start_x = params[2];
    int start_y = params[3];
    int count = params[4];

    // Handed on as a 4-byte word (t1), so it is a low-4GB arena block, one
    // per call (several may wait at once; the arena has no free): the loader writes it through that word across the sleeps.
    int32_t* const status_buffer = static_cast<int32_t*>(::kernel::ps2mem::mallocAlign(0, 16, 16));

    if (direction == 0) {
        // Horizontal mode: iterate along X at fixed Y

        // Calculate starting grid index
        if (start_x >= 0 && start_x < gamecore::stageChipCountX) {
            if (start_y >= 0 && start_y < gamecore::stageChipCountZ) {
                result_index = start_y * gamecore::stageChipCountX + start_x;
            } else {
                result_index = -1;
            }
        } else {
            result_index = -1;
        }

        // Process each cell in horizontal line
        for (int i = 0; i < count; i++) {
            int check_x = start_x + i;
            int cell_index;

            // Bounds check for this cell
            if (check_x < 0) {
                cell_index = -1;
            } else if (check_x < gamecore::stageChipCountX) {
                if (start_y < 0) {
                    cell_index = -1;
                } else if (start_y < gamecore::stageChipCountZ) {
                    cell_index = start_y * gamecore::stageChipCountX + check_x;
                } else {
                    cell_index = -1;
                }
            } else {
                cell_index = -1;
            }

            // Get tile state (low 4 bits)
            uint32_t tile_state;
            if (cell_index == -1) {
                tile_state = 7;  // Invalid cell state
            } else {
                // Read state from grid data: base + cell_index * 0x18 + layer * 4 + 8
                tile_state =
                    static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<gamecore::SeamlessStageChip>(
                                              static_cast<std::uint32_t>(cell_index * 0x18 + gamecore::stageChipTable))
                                              ->objState[layer]) &
                    ::gamecore::kStageChipStatMask;
            }

            // Check if tile is in state 1 (available for modification)
            if (tile_state != 1) {
                result_index = -1;
                break;
            }

            // Set tile to state 2 (occupied/modified)
            uint32_t* tile_flags = reinterpret_cast<uint32_t*>(
                &::kernel::ps2mem::ps2ptr<gamecore::SeamlessStageChip>(
                     static_cast<std::uint32_t>(cell_index * 0x18 + gamecore::stageChipTable))
                     ->objState[layer]);
            *tile_flags = (*tile_flags & ~::gamecore::kStageChipStatMask) | 2;
        }
    } else if (direction == 1) {
        // Vertical mode: iterate along Y at fixed X
        result_index = start_x * gamecore::stageChipCountZ + start_y;

        for (int i = 0; i < count; i++) {
            int check_y = start_y + i;
            int cell_index;

            // Bounds check for this cell
            if (start_x < 0) {
                cell_index = -1;
            } else if (start_x < gamecore::stageChipCountX) {
                if (check_y < 0) {
                    cell_index = -1;
                } else if (check_y < gamecore::stageChipCountZ) {
                    cell_index = check_y * gamecore::stageChipCountX + start_x;
                } else {
                    cell_index = -1;
                }
            } else {
                cell_index = -1;
            }

            // Get tile state
            uint32_t tile_state;
            if (cell_index == -1) {
                tile_state = 7;
            } else {
                tile_state =
                    static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<gamecore::SeamlessStageChip>(
                                              static_cast<std::uint32_t>(cell_index * 0x18 + gamecore::stageChipTable))
                                              ->objState[layer]) &
                    ::gamecore::kStageChipStatMask;
            }

            if (tile_state != 1) {
                result_index = -1;
                break;
            }

            // Set tile to state 2
            uint32_t* tile_flags = reinterpret_cast<uint32_t*>(
                &::kernel::ps2mem::ps2ptr<gamecore::SeamlessStageChip>(
                     static_cast<std::uint32_t>(cell_index * 0x18 + gamecore::stageChipTable))
                     ->objState[layer]);
            *tile_flags = (*tile_flags & ~::gamecore::kStageChipStatMask) | 2;
        }
    }

    // Trigger tile update if successful
    if (result_index != -1) {
        ::manager::sheetMgrMapDataLoad(seamlessSheetMgr(),                                                 // a0
                                       seamlessMapLayerTable()[layer],                                     // a1
                                       seamlessMapDirectionTable()[direction],                             // a2
                                       result_index,                                                       // a3
                                       count,                                                              // t0
                                       static_cast<int32_t>(reinterpret_cast<uintptr_t>(status_buffer)));  // t1

        // Wait for completion (status >= 0xDEAF + 2)
        while (static_cast<uint32_t>(status_buffer[0] - 0xDEAF) > 1) {
            ::kernel::isysSleepSubThread();  // 0x4011c808, reloc-named
        }
    }

    // Free parameter block
    ::kernel::iosFree(reinterpret_cast<void*>(paramsAddr));
}

// Exact port of activateGridTileIfState3or6 (PREVIEW GAMECORE 0x4011CA70)
// Name invented: not in the binary
// UPGRADED: mods -- activateGridTileIfState3or6 is hookable
inline void activateGridTileIfState3or6(int layer, int chipX, int chipZ) {
    AOM_MOD_HOOK(activateGridTileIfState3or6, layer, chipX, chipZ);
    // Calculate grid index from coordinates
    int cell_index;
    if (chipX < 0) {
        cell_index = -1;
    } else if (chipX < gamecore::stageChipCountX) {
        if (chipZ < 0) {
            cell_index = -1;
        } else {
            cell_index = chipZ * gamecore::stageChipCountX + chipX;
            if (chipZ >= gamecore::stageChipCountZ) {
                cell_index = -1;
            }
        }
    } else {
        cell_index = -1;
    }

    // Get tile state
    uint32_t tile_state;
    if (cell_index == -1) {
        tile_state = 7;
    } else {
        tile_state = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<gamecore::SeamlessStageChip>(
                                               static_cast<std::uint32_t>(cell_index * 0x18 + gamecore::stageChipTable))
                                               ->objState[layer]) &
                     ::gamecore::kStageChipStatMask;
    }

    // Only proceed if state is 3 or 6
    if (tile_state != 3) {
        // Check for state 6
        uint32_t tile_state2;
        if (cell_index == -1) {
            tile_state2 = 7;
        } else {
            tile_state2 =
                static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<gamecore::SeamlessStageChip>(
                                          static_cast<std::uint32_t>(cell_index * 0x18 + gamecore::stageChipTable))
                                          ->objState[layer]) &
                ::gamecore::kStageChipStatMask;
        }
        if (tile_state2 != 6) {
            return;
        }
    }

    // Allocate work buffer (type 0x32d48, size 16, align 16)
    int32_t* work = reinterpret_cast<int32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 0x10, 0x10));

    // Fill work buffer
    work[0] = layer;       // layer
    work[1] = cell_index;  // tile index
    work[2] = 0;           // flags

    // Check tile state again for flag
    uint32_t final_state;
    if (cell_index == -1) {
        final_state = 7;
    } else {
        final_state =
            static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<gamecore::SeamlessStageChip>(
                                      static_cast<std::uint32_t>(cell_index * 0x18 + gamecore::stageChipTable))
                                      ->objState[layer]) &
            ::gamecore::kStageChipStatMask;
    }
    work[3] = (final_state == 6) ? 1 : 0;

    // Set tile state to 4
    uint32_t* tile_flags = reinterpret_cast<uint32_t*>(
        &::kernel::ps2mem::ps2ptr<gamecore::SeamlessStageChip>(
             static_cast<std::uint32_t>((cell_index * 2 + cell_index) * 8 + gamecore::stageChipTable))
             ->objState[layer]);
    *tile_flags = (*tile_flags & ~::gamecore::kStageChipStatMask) | 4;

    ::gamecore::createScriptObj(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::removeGridTileObject),
        static_cast<unsigned int>(reinterpret_cast<uintptr_t>(work)), gcGlobal()->rootPtn, 0x1000u, 0, 1, 0ULL, 0);

    spawnGridObjectAtPixelCoords(chipX, chipZ);
}

#include "../boss/leo.h"
// === end transitional wrapper ===
