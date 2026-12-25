#pragma once
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

// Unknown GAMECORE functions in 0x4011bxxx range
// These functions work with grid coordinates and object spawning

// createScriptObj (MANAGER 0x4027FEE8, 0x4011BE50 / 0x4011BF1C) binds link_bridges.h's
// ::gamecore::createScriptObj; a2 is `lw a2,776(s6)`, the gcGlobalVar+0x308 pool cell.

// Globals at 0x40100000+ range (GAMECORE data section)
namespace gamecore {
// Grid system globals
extern std::int32_t& stageOriginCellX;  // Grid X offset base
extern std::int32_t& stageOriginCellZ;  // Grid Y offset base
extern std::int32_t& stageAreaCountZ;   // Grid Y extent
extern std::int32_t& stageAreaCellsX;   // Grid X cell size (divisor)
extern std::int32_t& stageAreaCellsZ;   // Grid Y cell size (divisor)
}

// Exact port of spawnGridObjectsAlongDirection (RETAIL GAMECORE 0x4011F150)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011BD60 -- the pool cell is gcGlobalVar+0x308
// UPGRADED: mods -- spawnGridObjectsAlongDirection is hookable
inline void spawnGridObjectsAlongDirection(uint64_t layer, int axis, int posX, int posZ, int span) {
    AOM_MOD_HOOK(spawnGridObjectsAlongDirection, layer, axis, posX, posZ, span);
    int cellX, cellZ;
    void* work;

    if (axis == 0) {
        // Horizontal spawn (along X axis at fixed Y)
        int end_x = posX + span;

        // Calculate grid Y coordinate
        if (gamecore::stageAreaCellsZ == 0) {
            // Trap - division by zero (hardware trap in original)
            return;
        }
        cellZ = gamecore::stageOriginCellZ + (gamecore::stageAreaCountZ - posZ / gamecore::stageAreaCellsZ);

        // Spawn objects along X
        while (posX < end_x) {
            if (gamecore::stageAreaCellsX == 0) {
                return;  // Trap
            }
            cellX = gamecore::stageOriginCellX + posX / gamecore::stageAreaCellsX;
            posX = posX + 1;

            // Allocate work buffer (type 0x32d48, size 32, align 16)
            work = ::kernel::iosMallocAlign(::kernel::rootPtn, 0x20, 0x10);

            // Store grid coordinates
            reinterpret_cast<int32_t*>(work)[0] = cellX;
            reinterpret_cast<int32_t*>(work)[1] = -cellZ;

            // Create grid object
            ::gamecore::createScriptObj(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::stageTexLoadTask),
                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(work)), gcGlobal()->rootPtn, 0x1000u, 0, 1,
                static_cast<uintptr_t>(0), 0);  // 0x4011BE50
        }
    } else if (axis == 1) {
        // Vertical spawn (along Y axis at fixed X)
        int end_y = posZ + span;

        // Calculate grid X coordinate
        if (gamecore::stageAreaCellsX == 0) {
            return;  // Trap
        }
        cellX = gamecore::stageOriginCellX + posX / gamecore::stageAreaCellsX;

        // Spawn objects along Y
        while (posZ < end_y) {
            if (gamecore::stageAreaCellsZ == 0) {
                return;  // Trap
            }
            cellZ = gamecore::stageOriginCellZ + (gamecore::stageAreaCountZ - posZ / gamecore::stageAreaCellsZ);
            posZ = posZ + 1;

            // Allocate work buffer
            work = ::kernel::iosMallocAlign(::kernel::rootPtn, 0x20, 0x10);

            // Store grid coordinates
            reinterpret_cast<int32_t*>(work)[0] = cellX;
            reinterpret_cast<int32_t*>(work)[1] = -cellZ;

            // Create grid object
            ::gamecore::createScriptObj(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::stageTexLoadTask),
                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(work)), gcGlobal()->rootPtn, 0x1000u, 0, 1,
                static_cast<uintptr_t>(0), 0);  // 0x4011BF1C
        }
    }
}
