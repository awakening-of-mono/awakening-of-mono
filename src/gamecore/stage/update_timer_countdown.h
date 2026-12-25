#pragma once
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "load_area_group_data_struct.h"
#include "fixed_area_def_struct.h"
#include "seamless_stage_env_struct.h"

// Unknown GAMECORE functions in 0x4011exxx-0x4011fxxx range
// These functions work with grid/tile system, camera tracking, and data structures

// Globals
namespace gamecore {
extern std::int32_t& stageChipTable;   // Grid data base (0x402097F0)
extern std::int32_t& stageChipCountX;  // Grid width
extern std::int32_t& stageChipCountZ;  // Grid height

// Grid position globals
extern float& stageChipSizeX;     // Grid X scale
extern float& stageChipSizeZ;     // Grid Y scale
extern float& stageOriginWorldX;  // Grid X offset
extern float& stageOriginWorldZ;  // Grid Y offset

// Camera/position tracking
extern float camFinalizerPosX;  // Current position X
extern float camFinalizerPosZ;  // Current position Z

// Counter/timestamp globals

// Special sentinel value
extern int32_t DldSysUndefSymbol;  // Null/invalid marker
}

// Exact port of updateTimerCountdown (PREVIEW GAMECORE 0x4011EF90)
// Name invented: not in the binary
// UPGRADED: mods -- updateTimerCountdown is hookable
// Unnamed local: 0x4011EF90 is in no preview symbol table, and the two clamp pairs below have
// no name either -- every cell here comes from its own HI16/LO16 relocation addend.
inline void updateTimerCountdown() {
    AOM_MOD_HOOK(updateTimerCountdown);
    int32_t* const counter = &zfogRampFrames();               // gcGlobalVar+0x85C
    int32_t* const zfogNear = &seamlessHighModelDispDist();   // gcGlobalVar+0x7BC
    int32_t* const zfogNearT = &zfogLastChipBase();           // gcGlobalVar+0x7C4
    int32_t* const zfogFar = &seamlessMiddleModelDispDist();  // gcGlobalVar+0x7C0
    int32_t* const zfogFarT = &zfogLastChipCount();           // gcGlobalVar+0x7C8

    if (*counter != 0) {  // 4011EFA4/A8
        // 4011EFB4/BC: HI16+LO16 against sect=11 (NOBITS), addend 0x4A04 -> .bss 0x4020FA00 +
        // 0x4A04.  Same cell SetSeamlessZFogDist writes at 0x40120DC8.
        float* const dist = &zfogNearBias();  // gcGlobalVar+0x858
        *dist = *dist + seamlessZFogDist();   // 4011EFC0/C4/C8
        ::manager::setZFogFar(*dist);         // 4011EFCC, f12 = the NEW value

        const int32_t next = *counter - 1;  // 4011EFD4/EC
        const int32_t nearT = *zfogNearT;   // 4011EFE4
        const int32_t nearV = *zfogNear;    // 4011EFE8
        *counter = next;                    // 4011EFF8 (delay, always)
        if (nearT < nearV || next == 0) {   // 4011EFF0/F4 and 4011EFFC
            *zfogNear = nearT;              // 4011F004
        }

        const int32_t farT = *zfogFarT;      // 4011F014
        const int32_t farV = *zfogFar;       // 4011F018
        if (farT < farV || *counter == 0) {  // 4011F01C/20 and 4011F028/2C
            *zfogFar = farT;                 // 4011F024 or 4011F038
        }
        return;
    }

    const int32_t nearT = *zfogNearT;  // 4011F04C
    if (nearT != *zfogNear) {          // 4011F050/54
        *zfogNear = nearT;             // 4011F058
    }
    const int32_t farT = *zfogFarT;  // 4011F068
    if (farT != *zfogFar) {          // 4011F06C/70
        *zfogFar = farT;             // 4011F078
    }
}

namespace gamecore {
inline void fillAreaGroupGridRect(std::uint32_t rectAddr, std::uint32_t node);
}

// Exact port of buildTileDataStruct (PREVIEW GAMECORE 0x4011F8D0)
// Name invented: not in the binary
// UPGRADED: mods -- buildTileDataStruct is hookable
inline void buildTileDataStruct(int fixedAreaDef) {
    AOM_MOD_HOOK(buildTileDataStruct, fixedAreaDef);
    uint32_t srcU = 0;
    {
        const uint32_t ref =
            static_cast<uint32_t>(fixedAreaDef) + offsetof(::gamecore::FixedAreaDef, groupRef);  // 4011f8fc
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
            srcU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    }
    const int32_t src_data = static_cast<int32_t>(srcU);

    uint32_t* tile_struct = reinterpret_cast<uint32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 0x24, 0x10));

    // Fill structure from source
    tile_struct[7] = fixedAreaDef;  // Back-reference
    ::gamecore::FixedAreaDef* const def =
        ::kernel::ps2mem::ps2ptr<::gamecore::FixedAreaDef>(static_cast<std::uint32_t>(fixedAreaDef));
    tile_struct[3] = static_cast<uint32_t>(def->highModelDispDist);
    tile_struct[4] = static_cast<uint32_t>(def->middleModelDispDist);
    // 4011F950/58 HI16+LO16 sect=5 addend 0x9C8 -> the tile list head at gcGlobalVar+0x7B8.
    uint32_t* const tileListHead = &loadAreaGroupDataHead();
    tile_struct[8] = *tileListHead;  // 4011F978/7C

    uint32_t countU = 0;
    {
        const uint32_t ref =
            static_cast<uint32_t>(fixedAreaDef) + offsetof(::gamecore::FixedAreaDef, groupRef);  // 4011f984
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
            countU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count;
    }
    const int32_t count = static_cast<int32_t>(countU);

    *tileListHead = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(tile_struct));  // 4011F980
    tile_struct[5] = count;
    tile_struct[0] = static_cast<uint32_t>(def->tileType);

    // Allocate rectangle array (count * 0xc bytes) — 0x4011f9e8 jal, same &rootPtn operand
    int16_t* rect_array = reinterpret_cast<int16_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, count * 0xc, 0x10));
    tile_struct[6] = reinterpret_cast<uintptr_t>(rect_array);

    // Copy and transform rectangles
    for (int i = 0; i < count; i++) {
        const ::gamecore::FixedAreaGroupDef* const src_rect =
            ::kernel::ps2mem::ps2ptr<::gamecore::FixedAreaGroupDef>(static_cast<std::uint32_t>(src_data + i * 0x18));
        ::gamecore::AreaGroupRect* const dst_rect = reinterpret_cast<::gamecore::AreaGroupRect*>(rect_array + i * 6);

        dst_rect->x = src_rect->x;
        // Invert Y: (grid_height - src_y) - src_h
        dst_rect->z = static_cast<int16_t>(gamecore::stageChipCountZ) - src_rect->z - src_rect->depth;
        dst_rect->width = src_rect->width;
        dst_rect->depth = src_rect->depth;
        dst_rect->seesOutside = src_rect->seesOutside;

        ::gamecore::fillAreaGroupGridRect(  // 0x4011FA54
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(dst_rect)),
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(tile_struct)));
    }
}

// Identified as: Tile info structure creator (type 5)
// Exact port of createTileInfoType5 (PREVIEW GAMECORE 0x4011FC20)
// Name invented: not in the binary
// UPGRADED: mods -- createTileInfoType5 is hookable
//   Creates a type-5 tile info structure and assigns it to a grid cell.
//   Used for special tile types with simplified rectangle data.
inline void createTileInfoType5(int* tileDef) {
    AOM_MOD_HOOK(createTileInfoType5, tileDef);
    const ::gamecore::LoadAreaDef* const def = reinterpret_cast<const ::gamecore::LoadAreaDef*>(tileDef);
    uint32_t srcU = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&def->groupRef));  // 4011fc50
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
            srcU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    }
    const ::gamecore::LoadAreaGroupDef* const src_rects = ::kernel::ps2mem::ps2ptr<::gamecore::LoadAreaGroupDef>(srcU);

    // Allocate tile info — 0x4011fc98 jal iosMallocAlign, a0 = &rootPtn (HI16/LO16 at 0x4011fc8c/94)
    uint32_t* tile_info = reinterpret_cast<uint32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 0x24, 0x10));

    // Initialize to defaults
    tile_info[1] = 0xffffffff;
    tile_info[2] = 0xffffffff;
    tile_info[3] = 0;
    tile_info[4] = 0;
    tile_info[7] = 0;
    // 4011FCB0 LO16 sect=5 addend 0x9C8 -- the SAME tile list head buildTileDataStruct uses.
    uint32_t* const tileListHead = &loadAreaGroupDataHead();
    tile_info[8] = *tileListHead;                                                   // 4011FCD8/DC
    *tileListHead = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(tile_info));  // 4011FCE0

    // Set type 5 and copy params
    tile_info[0] = 5;
    tile_info[1] = def->cellX;
    tile_info[2] = gamecore::stageChipCountZ - def->cellZ - 1;
    tile_info[3] = def->highModelDispDist;
    tile_info[4] = def->middleModelDispDist;

    uint32_t countU = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&def->groupRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
            countU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count;
    }
    const int32_t count = static_cast<int32_t>(countU);
    tile_info[5] = count;

    // Allocate simplified rect array (count * 8 bytes) — 0x4011fd60 jal, same &rootPtn operand
    int16_t* rect_array = reinterpret_cast<int16_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, count * 8, 0x10));
    tile_info[6] = reinterpret_cast<uintptr_t>(rect_array);

    // Copy rect data with Y inversion
    for (int i = 0; i < count; i++) {
        rect_array[i * 4 + 0] = src_rects[i].x;
        rect_array[i * 4 + 1] = static_cast<int16_t>(gamecore::stageChipCountZ) - src_rects[i].z - 1;
        rect_array[i * 4 + 2] = src_rects[i].width;
    }

    // Assign to grid cell
    int cell_x = def->cellX;
    int cell_y = gamecore::stageChipCountZ - def->cellZ - 1;
    int cell_idx = -1;
    if (cell_x >= 0 && cell_x < gamecore::stageChipCountX && cell_y >= 0 && cell_y < gamecore::stageChipCountZ)
        cell_idx = cell_y * gamecore::stageChipCountX + cell_x;

    ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
        static_cast<uint32_t>(cell_idx * 0x18 + gamecore::stageChipTable))
        ->areaGroup = static_cast<std::int32_t>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(tile_info)));  // 0x4011FE30 sw s0,16(v1)
}

// Exact port of dualListIterator (PREVIEW GAMECORE 0x4011FE48)
// Name invented: not in the binary
// UPGRADED: mods -- dualListIterator is hookable
inline void dualListIterator(int stageDesc) {
    AOM_MOD_HOOK(dualListIterator, stageDesc);
    const uint32_t link1 = static_cast<uint32_t>(stageDesc) + 0x44u;
    const uint32_t link2 = static_cast<uint32_t>(stageDesc) + 0x48u;
    uint32_t data1U = 0;
    {
        const uint32_t ref = link1;  // 4011fe4c
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
            data1U = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    }
    uint32_t data2U = 0;
    {
        const uint32_t ref = link2;  // 4011feac
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
            data2U = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    }
    uint32_t count1U = 0;
    {
        const uint32_t ref = link1;
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
            count1U = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count;
    }
    uint32_t count2U = 0;
    {
        const uint32_t ref = link2;
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
            count2U = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count;
    }
    const int32_t data1 = static_cast<int32_t>(data1U);
    const int32_t data2 = static_cast<int32_t>(data2U);
    const int32_t count1 = static_cast<int32_t>(count1U);
    const int32_t count2 = static_cast<int32_t>(count2U);

    // Process first list
    for (int i = 0; i < count1; i++) {
        buildTileDataStruct(data1 + i * 0x14);
    }

    // Process second list
    for (int i = 0; i < count2; i++) {
        createTileInfoType5(::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(data2 + i * 0x14)));
    }
}

#include "../camera/cameraman_doit.h"
// === end transitional wrapper ===
