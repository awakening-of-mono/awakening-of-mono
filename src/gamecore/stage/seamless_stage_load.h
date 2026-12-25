#pragma once
#include "seamless_stage_decls.h"
#include "load_area_group_data_struct.h"
#include "../../manager/model/disp_model_class_struct.h"
#include <cmath>  // std::fabs, for deactivateStaleSeamlessStageEntries below
#include "../../kernel/platform/coop_stream_backend.h"
#include <cstring>  // std::memset -- reloc name 'memset' at InitSeamlessStageLoad's 0x401236f8
#include "../../kernel/memory/ps2_memory.h"

inline void activateGridTileIfState3or6(int layer, int chipX, int chipZ);
namespace kernel::platform {
inline bool terrainFarPastPs2Background(int x, int z, int cx, int cz);
inline int& terrainFarCells();
inline int& terrainFarPs2Reach();
inline int* terrainFarStreamCentre();
inline int& terrainFarHeldReach();
inline void terrainFadeIn(std::uint32_t matBlock);
inline bool& lodCrossfadeOn();
inline void lodXfadeArrive(std::uint32_t matBlock);
inline void lodXfadeLeave(std::uint32_t matBlock);
inline void lodXfadeDrop(std::uint32_t matBlock);
inline bool terrainCellSeen(int x, int z);
inline bool terrainPastDisc(int x, int z, int cx, int cz);
}

namespace gamecore {
inline bool terrainBandKeeps(int32_t objHandle, int32_t siblingHandle, int32_t objType, int32_t cellX,
                             int32_t cellZ);  // stage/terrain_band_backend.h

// Exact port of getStageChipID (PREVIEW GAMECORE 0x4011BA68)

// Exact port of getStageAreaIndexByPos (PREVIEW GAMECORE 0x4011BB38)
// UPGRADED: mods -- getStageAreaIndexByPos is hookable
inline int getStageAreaIndexByPos(float* pos) {
    AOM_MOD_HOOK(getStageAreaIndexByPos, pos);
    if (stageAreaCellsX == 0) {
        return -1;  // trap(7) divide-by-zero guard
    }
    int cellX = static_cast<int>(::vu0::ps2_div((-pos[0] - stageOriginWorldX), stageChipSizeX));
    int areaX = cellX / stageAreaCellsX;
    int cellZ = static_cast<int>(::vu0::ps2_div((-pos[2] - stageOriginWorldZ), stageChipSizeZ));
    int areaZ = (stageAreaCountZ - cellZ / stageAreaCellsZ) - 1;
    if (areaX < 0 || areaX >= stageAreaCountX) {
        areaX = -1;
    }
    if (areaZ < 0 || areaZ >= stageAreaCountZ) {
        areaZ = -1;
    }
    if (areaX >= 0) {
        if (areaX >= stageChipCountX) {
            return -1;
        }
        if (areaZ < 0) {
            return -1;
        }
        if (areaZ < stageChipCountZ) {
            return areaZ * stageChipCountX + areaX;
        }
    }
    return -1;
}

// Exact port of unlinkSeamlessStageObject (RETAIL GAMECORE 0x4011F030)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011BC48 -- returns 1 after the unlink, 0 when the state is neither 3 nor 6
// UPGRADED: mods -- unlinkSeamlessStageObject is hookable
// UNRECOVERABLE: nothing here -- the single argument is an integer register (a0) and there is no
// FP register use at all.
//
// No null guard: callers pass a raw grid slot that can hold 0, and the first load reads through it;
// ps2ptr sends that read to the low-RAM shadow, as the console reads page 0.
inline int32_t unlinkSeamlessStageObject(uint32_t entryAddr) {
    AOM_MOD_HOOK(unlinkSeamlessStageObject, entryAddr);
    SeamlessStageEnv& env = *seamlessStageEnv();
    SeamlessStageObjEntry* entry = ::kernel::ps2mem::ps2ptr<SeamlessStageObjEntry>(entryAddr);
    const int32_t cellX = entry->cellX;  // +0x00
    const int32_t cellZ = entry->cellZ;  // +0x04
    int32_t cellIdx = -1;
    if (cellX >= 0) {
        const int32_t gridW = env.chipGridWidth;
        if (cellX < gridW) {
            if (cellZ >= 0 && cellZ < env.chipGridHeight) {
                cellIdx = cellZ * gridW + cellX;
            }
        }
    }
    const int32_t objType = entry->objType;  // +0x08
    SeamlessStageChip* const grid =
        ::kernel::ps2mem::ps2ptr<SeamlessStageChip>(static_cast<std::uint32_t>(env.stageChipParam));
    int32_t state = 7;
    if (cellIdx != -1) {
        state = grid[cellIdx].objState[objType] & ::gamecore::kStageChipStatMask;
    }

    if (state != 3) {
        int32_t state2 = 7;
        if (cellIdx != -1) {
            state2 = grid[cellIdx].objState[objType] & ::gamecore::kStageChipStatMask;
        }
        if (state2 != 6)
            return 0;
    }
    const uint32_t next = entry->next;
    const uint32_t prev = entry->prev;
    if (env.objListHead == entryAddr) {
        env.objListHead = prev;
    }
    if (next != 0) {
        ::kernel::ps2mem::ps2ptr<SeamlessStageObjEntry>(next)->prev = prev;
    }
    if (prev != 0) {
        ::kernel::ps2mem::ps2ptr<SeamlessStageObjEntry>(prev)->next = next;
    }
    env.objCount--;
    return 1;
}

// Exact port of EntrySeamlessStageObject (RETAIL GAMECORE 0x40120058)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011CC68 -- material block flags +0x260, bit 4 is HIDDEN
// UPGRADED: terrain_fade -- a chip with no sibling chip, outside the PS2 pair's square around the stream corner, fades in
// UPGRADED: lod_crossfade -- a chip terrain_fade does not fade dithers in; a drawn sibling it hides dithers out
// UPGRADED: terrain_detail -- under the constant haze a chip whose sibling is in leaves it in: the two are a pair of the detailed zone's band (terrainBandKeeps), and terrainBandTick takes the one to go
// UPGRADED: mods -- EntrySeamlessStageObject is hookable
inline void EntrySeamlessStageObject(int32_t objHandle, int32_t loadState, int32_t cellX, int32_t cellZ,
                                     int32_t objType, int32_t slotStateHi) {
    AOM_MOD_HOOK(EntrySeamlessStageObject, objHandle, loadState, cellX, cellZ, objType, slotStateHi);
    SeamlessStageEnv& env = *seamlessStageEnv();

    // 0x4011cca4-0x4011ccec
    int32_t cellIdx = -1;
    if (cellX >= 0) {
        int32_t gridW = env.chipGridWidth;  // 0x4011ccb4 lw v1,72(a0)
        if (cellX < gridW) {
            if (cellZ >= 0 && cellZ < env.chipGridHeight) {  // 0x4011cccc lw v0,76(a0)
                cellIdx = cellZ * gridW + cellX;             // 0x4011ccd0 mult a0,s1,v1 / addu
            }
        }
    }

    // 0x4011ccf0-0x4011cd18
    void* tag = ::kernel::ps2mem::ps2ptr<void>(::kernel::rootPtn);  // KERNEL DATA import `rootPtn`
    const int32_t siblingOf[2] = {1, 0};                            // sp[0..1] <- 0x4020B688
    SeamlessStageObjEntry* entry = reinterpret_cast<SeamlessStageObjEntry*>(
        ::kernel::iosMallocAlign(static_cast<::ios::Partition>(reinterpret_cast<std::uintptr_t>(tag)), 28, 16));
    const uint32_t entryAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(entry));

    // 0x4011cd24-0x4011cd50
    entry->objHandle = objHandle;   // +0x0c
    entry->loadState = loadState;   // +0x10
    entry->cellX = cellX;           // +0x00
    entry->cellZ = cellZ;           // +0x04
    entry->objType = objType;       // +0x08
    entry->next = 0;                // +0x14
    entry->prev = env.objListHead;  // +0x18
    if (env.objListHead != 0) {     // 0x4011cd4c bnel
        ::kernel::ps2mem::ps2ptr<SeamlessStageObjEntry>(env.objListHead)->next = entryAddr;
    }

    // 0x4011cd5c-0x4011cd94.  cellIdx is NOT re-checked here; -1 addresses grid-0x18.
    SeamlessStageChip* grid =
        ::kernel::ps2mem::ps2ptr<SeamlessStageChip>(static_cast<std::uint32_t>(env.stageChipParam));
    env.objCount++;                               // 0x4011cd6c/7c/84
    env.objListHead = entryAddr;                  // 0x4011cd8c
    grid[cellIdx].objEntry[objType] = entryAddr;  // 0x4011cd94

    // 0x4011cd9c-0x4011cdd0
    int32_t* slotState = &grid[cellIdx].objState[objType];
    *slotState = (*slotState & ::gamecore::kStageChipStatMask) | (slotStateHi << ::gamecore::kStageChipStatHiShift);
    *slotState = (*slotState & ~::gamecore::kStageChipStatMask) | 0x03;

    // 0x4011cdd8-0x4011cdf4
    int32_t siblingSlot = siblingOf[objType];
    const uint32_t sibling = grid[cellIdx].objEntry[siblingSlot];
    int32_t siblingHandle = 0;
    if (sibling != 0) {
        siblingHandle = ::kernel::ps2mem::ps2ptr<SeamlessStageObjEntry>(sibling)->objHandle;  // 0x4011cdf4
    }
    if (sibling == 0 && objHandle != 0 && ::kernel::platform::terrainFarCells() > 0) {
        const int* const c = ::kernel::platform::terrainFarStreamCentre();
        const float reach = static_cast<float>(::kernel::platform::terrainFarPs2Reach());
        if (std::fabs(static_cast<float>(cellX - c[0]) + 0.5f) > reach ||
            std::fabs(static_cast<float>(cellZ - c[1]) + 0.5f) > reach)
            ::kernel::platform::terrainFadeIn(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))
                    ->dispBlock.addr);
    }
    if (terrainBandKeeps(objHandle, siblingHandle, objType, cellX, cellZ))
        return;
    if (objHandle != 0 && ::kernel::platform::lodCrossfadeOn())
        ::kernel::platform::lodXfadeArrive(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))
                ->dispBlock.addr);

    // 0x4011cdf8-0x4011ce30
    int32_t state = 7;
    if (cellIdx != -1) {
        state = grid[cellIdx].objState[siblingSlot] & ::gamecore::kStageChipStatMask;
    }

    if (state == 3) {
        // 0x4011ce38-0x4011ce6c: the cascade is recomputed, and is used unguarded at -1.
        int32_t idx2 = -1;
        if (cellX >= 0) {
            int32_t gridW = env.chipGridWidth;
            if (cellX < gridW) {
                if (cellZ >= 0 && cellZ < env.chipGridHeight) {
                    idx2 = cellZ * gridW + cellX;
                }
            }
        }
        // 0x4011ce8c/0x4011ce90
        unlinkSeamlessStageObject(grid[idx2].objEntry[siblingSlot]);
        // 0x4011ce9c: a0 = s4 (sibling slot), a1 = s2, a2 = s1
        ::activateGridTileIfState3or6(siblingSlot, cellX, cellZ);
        if (siblingHandle != 0) {
            uint32_t node =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(siblingHandle)))
                    ->dispBlock.addr;
            uint64_t* bits = &::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(node)->dispFlags;
            if (::kernel::platform::lodCrossfadeOn() && (*bits & ::manager::kDispModelHidden) == 0)
                ::kernel::platform::lodXfadeLeave(node);
            *bits = *bits | static_cast<uint64_t>(::manager::kDispModelHidden);
        }
    } else {
        // 0x4011cec8-0x4011cef4: the state is re-read from the same sibling slot.
        int32_t state2 = 7;
        if (cellIdx != -1) {
            state2 = grid[cellIdx].objState[siblingSlot] & ::gamecore::kStageChipStatMask;
        }
        if (state2 == 4) {
            if (siblingHandle != 0) {
                uint32_t node =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(siblingHandle)))
                        ->dispBlock.addr;
                uint64_t* bits = &::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(node)->dispFlags;
                if (::kernel::platform::lodCrossfadeOn() && (*bits & ::manager::kDispModelHidden) == 0)
                    ::kernel::platform::lodXfadeLeave(node);
                *bits = *bits | static_cast<uint64_t>(::manager::kDispModelHidden);
            }
        } else {
            if (siblingHandle != 0) {
                uint32_t node =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(siblingHandle)))
                        ->dispBlock.addr;
                uint64_t* bits = &::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(node)->dispFlags;
                *bits = *bits & ~static_cast<uint64_t>(::manager::kDispModelHidden);
            }
        }
    }
}

// Exact port of SeamlessStageLoadComplete (PREVIEW GAMECORE 0x4011E718)
// UPGRADED: mods -- SeamlessStageLoadComplete is hookable
inline int32_t SeamlessStageLoadComplete() {
    AOM_MOD_HOOK(SeamlessStageLoadComplete);
    SeamlessStageEnv& env = *seamlessStageEnv();

    // Early exit: if grid pointer is null, return 1 (complete by default)
    if (env.stageChipParam == 0) {
        return 1;
    }

    // Early exit: if gridSizeZ <= 0, return 1
    if (env.chipGridHeight <= 0) {
        return 1;
    }

    // Triple nested loop: Z × X × objType (0..2)
    for (int32_t cellZ = 0; cellZ < env.chipGridHeight; cellZ++) {
        for (int32_t cellX = 0; cellX < env.chipGridWidth; cellX++) {
            // Validate cell bounds (same logic as EntrySeamlessStageObject)
            int32_t cellIdx = -1;
            if (cellX >= 0 && cellX < env.chipGridWidth && cellZ >= 0 && cellZ < env.chipGridHeight) {
                cellIdx = cellZ * env.chipGridWidth + cellX;
            }

            // Check both slots (0, 1) — 0x40121c90 `slti v0,a2,2`
            for (int32_t objType = 0; objType < 2; objType++) {
                // Get cell flags
                int32_t flags = 7;  // Default (complete)
                if (cellIdx != -1) {
                    flags = ::kernel::ps2mem::ps2ptr<SeamlessStageChip>(
                                static_cast<std::uint32_t>(env.stageChipParam))[cellIdx]
                                .objState[objType] &
                            ::gamecore::kStageChipStatMask;
                }

                // Check for incomplete states
                if (flags == 1 || flags == 2 || flags == 4) {
                    return 0;  // Not complete
                }
            }
        }
    }

    // All cells complete
    return 1;
}

// Exact port of deactivateStaleSeamlessStageEntries (PREVIEW GAMECORE 0x4011DFF0)
// Name invented: not in the binary
// UPGRADED: terrain_far -- keeps the type-3 cells gridCellMatchesTilePattern streams past the PS2's background distance
// UPGRADED: terrain_far -- the type-5 rect drop, the type 1-3 area-group drop and the type-3 drop keep every chip inside terrainFarHeldReach, the radius drop one past the PS2 pair's square but inside it
// UPGRADED: coop -- while P2 streams, an entry is dropped only when P2's centre would drop it too
// UPGRADED: lod_crossfade -- a chip it drops dithers out when unregisterDisplayObject hides it
// UPGRADED: terrain_far -- under the constant haze a chip past the stream's disc is dropped, but one in view in front of the haze only once out of view
// UPGRADED: mods -- deactivateStaleSeamlessStageEntries is hookable
inline void deactivateStaleSeamlessStageEntries(int32_t centreChipX, int32_t centreChipZ, int32_t refCellX,
                                                int32_t refCellZ) {
    AOM_MOD_HOOK(deactivateStaleSeamlessStageEntries, centreChipX, centreChipZ, refCellX, refCellZ);
    SeamlessStageEnv& env = *seamlessStageEnv();
    SeamlessStageChip* const grid =
        ::kernel::ps2mem::ps2ptr<SeamlessStageChip>(static_cast<uint32_t>(env.stageChipParam));

    struct Centre {
        int32_t chipX, chipZ, refCellIdx, refTileInfo, tileType;
    };
    // 0x4011e098/0x4011e0e4: the reference cell's +0x10 word is read unguarded (grid-8 at -1).
    auto centreOf = [&](int32_t chipX, int32_t chipZ, int32_t cellX, int32_t cellZ) {
        Centre c{chipX, chipZ, -1, 0, 0};
        c.refCellIdx = (cellX >= 0 && cellX < env.chipGridWidth && cellZ >= 0 && cellZ < env.chipGridHeight)
                           ? cellZ * env.chipGridWidth + cellX
                           : -1;
        c.refTileInfo = grid[c.refCellIdx].areaGroup;
        c.tileType = (c.refTileInfo != 0)
                         ? ::kernel::ps2mem::ps2ptr<LoadAreaGroupData>(static_cast<uint32_t>(c.refTileInfo))->tileType
                         : 0;
        return c;
    };
    const Centre p1 = centreOf(centreChipX, centreChipZ, refCellX, refCellZ);
    if (static_cast<uint32_t>(p1.tileType) >= 6) {
        return;
    }

    // Whether the pass for centre `c` drops an entry whose state is not 6.
    auto stale = [&](const Centre& c, const SeamlessStageObjEntry* entry, int32_t cellIdx) -> bool {
        if (static_cast<uint32_t>(c.tileType) >= 6)
            return false;
        if (::kernel::platform::terrainPastDisc(entry->cellX, entry->cellZ, c.chipX, c.chipZ))
            return true;
        // Inside terrainFarHeldReach's square, and past the PS2 pair's when `pastOnly`.
        auto held = [&](bool pastOnly) {
            const int32_t reach = ::kernel::platform::terrainFarHeldReach();
            if (reach <= 0)
                return false;
            const float ax = std::fabs(static_cast<float>(entry->cellX - c.chipX) + 0.5f);
            const float az = std::fabs(static_cast<float>(entry->cellZ - c.chipZ) + 0.5f);
            const float ps2 = static_cast<float>(::kernel::platform::terrainFarPs2Reach());
            return (!pastOnly || ax > ps2 || az > ps2) && ax <= static_cast<float>(reach) &&
                   az <= static_cast<float>(reach);
        };
        // 0x4011e2a0 / 0x4011e624: kept when both |d + 0.5| are within *(0x402097BC) + *(0x402097C0).
        auto outside = [&]() {
            const int32_t r1i = seamlessHighModelDispDist();
            const int32_t r2i = seamlessMiddleModelDispDist();
            const float totalR = static_cast<float>(r1i + r2i);
            const int dx = entry->cellX - c.chipX;
            const int dy = entry->cellZ - c.chipZ;
            return !(std::fabs(static_cast<float>(dx) + 0.5f) <= totalR &&
                     std::fabs(static_cast<float>(dy) + 0.5f) <= totalR) &&
                   !held(true);
        };
        if (c.tileType == 1 || c.tileType == 2 || c.tileType == 3) {
            // 0x4011e118
            const int32_t tileInfoEntry = grid[cellIdx].areaGroup;
            if (tileInfoEntry != c.refTileInfo && grid[c.refCellIdx].seesOutside == 0)
                return !held(false);
            return outside();
        }
        if (c.tileType == 5) {
            // 0x4011e368: the reference tile's rect list gates every entry; no radius check.
            const uintptr_t info = static_cast<uintptr_t>(static_cast<uint32_t>(c.refTileInfo));
            const LoadAreaGroupData* const infoObj =
                ::kernel::ps2mem::ps2ptr<LoadAreaGroupData>(static_cast<uint32_t>(info));
            const int32_t rectCount = infoObj->rectCount;                                    // 0x4011e42c
            const int16_t* rects = ::kernel::ps2mem::ps2ptr<const int16_t>(infoObj->rects);  // 0x4011e438
            for (int32_t i = 0; i < rectCount; i++) {
                const int16_t rx = rects[i * 4 + 0];
                const int16_t ry = rects[i * 4 + 1];
                const int16_t rw = rects[i * 4 + 2];
                if (entry->cellX >= rx && entry->cellX < rx + rw && entry->cellZ == ry)
                    return false;
            }
            return !held(false);
        }
        // 0x4011e4c8: tile_type 0 or 4 gates on the entry's own cell.
        const int32_t tileInfoEntry = grid[cellIdx].areaGroup;
        const int32_t entryTileType =
            (tileInfoEntry != 0)
                ? ::kernel::ps2mem::ps2ptr<LoadAreaGroupData>(static_cast<uint32_t>(tileInfoEntry))->tileType
                : 0;
        if (entryTileType == 3 && grid[cellIdx].seesOutside == 0 &&
            !::kernel::platform::terrainFarPastPs2Background(entry->cellX, entry->cellZ, c.chipX, c.chipZ))
            return !held(false);
        return outside();
    };

    const int32_t* const centre2 = ::kernel::platform::coop::chipCentre();
    const Centre p2 = centre2 != nullptr ? centreOf(centre2[0], centre2[1], centre2[2], centre2[3]) : p1;

    uint32_t ea = env.objListHead;
    while (ea != 0) {
        SeamlessStageObjEntry* const entry = ::kernel::ps2mem::ps2ptr<SeamlessStageObjEntry>(ea);
        const int32_t cellIdx = (((entry->cellX) >= 0 && (entry->cellX) < env.chipGridWidth && (entry->cellZ) >= 0 &&
                                  (entry->cellZ) < env.chipGridHeight)
                                     ? (entry->cellZ) * env.chipGridWidth + (entry->cellX)
                                     : -1);
        const bool dead =
            ((cellIdx != -1)
                 ? (static_cast<uint32_t>(grid[cellIdx].objState[entry->objType]) & ::gamecore::kStageChipStatMask)
                 : 7u) == 6;
        if (dead || (stale(p1, entry, cellIdx) && (centre2 == nullptr || stale(p2, entry, cellIdx)) &&
                     !::kernel::platform::terrainCellSeen(entry->cellX, entry->cellZ))) {
            unlinkSeamlessStageObject(ea);
            SeamlessStageObjEntry* const unlinked = ::kernel::ps2mem::ps2ptr<SeamlessStageObjEntry>(ea);
            if (::kernel::platform::lodCrossfadeOn() && unlinked->objHandle != 0)
                ::kernel::platform::lodXfadeDrop(
                    ::manager::GetLayoutClass(
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(unlinked->objHandle)))
                        ->dispBlock.addr);
            ::activateGridTileIfState3or6(unlinked->objType, unlinked->cellX, unlinked->cellZ);
        }
        ea = entry->prev;
    }
}

// Namespace scope, not block scope: a BARE block-scope declaration seen before the `inline`
// definition names `::allocSeamlessStageRectNode`, not `gamecore::allocSeamlessStageRectNode`, so the call
// below would never reach the body at :896.
void allocSeamlessStageRectNode(void* element);  // RETAIL GAMECORE 0x40122d78, defined below
void allocSeamlessStageCellNode(void* element);  // RETAIL GAMECORE 0x401230c8, defined below

// Exact port of allocSeamlessStageNodes (RETAIL GAMECORE 0x401232F0), unnamed FUN_401232f0:
// Name invented: not in the binary
// UPGRADED: mods -- allocSeamlessStageNodes is hookable
inline void allocSeamlessStageNodes(void* stageDesc) {
    AOM_MOD_HOOK(allocSeamlessStageNodes, stageDesc);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(gamecore::DldSysUndefSymbol);
    const uint32_t field1 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stageDesc)) +
                            offsetof(SeamlessStageDesc, rectElemsRef);  // a2
    const uint32_t field2 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stageDesc)) +
                            offsetof(SeamlessStageDesc, cellElemsRef);  // a0

    uint32_t tag = *ps2ptr<uint32_t>(field1);
    uint32_t c = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                     ? *ps2ptr<uint32_t>(field1 - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                     : 0u;
    const uint32_t arrayBase1 = (c != 0 && c != undef) ? ps2ptr<::kernel::SheetHeader>(c)->dataAdrs : 0u;  // a3

    tag = *ps2ptr<uint32_t>(field2);
    c = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
            ? *ps2ptr<uint32_t>(field2 - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
            : 0u;
    const uint32_t arrayBase2 = (c != 0 && c != undef) ? ps2ptr<::kernel::SheetHeader>(c)->dataAdrs : 0u;  // s3

    tag = *ps2ptr<uint32_t>(field1);
    c = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
            ? *ps2ptr<uint32_t>(field1 - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
            : 0u;
    const int32_t count1 =
        (c != 0 && c != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(c)->count) : 0;  // a1

    tag = *ps2ptr<uint32_t>(field2);
    c = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
            ? *ps2ptr<uint32_t>(field2 - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
            : 0u;
    const int32_t count2 =
        (c != 0 && c != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(c)->count) : 0;  // s2

    // 0x40123430..50: loop over array1, stride 0x14, calling allocSeamlessStageRectNode per element.
    if (count1 > 0) {
        uint8_t* elem = ps2ptr<uint8_t>(arrayBase1);
        for (int32_t i = 0; i < count1; ++i) {
            allocSeamlessStageRectNode(elem);
            elem += 20;
        }
    }

    // 0x4012345c..7c: loop over array2, stride 0x14, calling allocSeamlessStageCellNode per element.
    if (count2 > 0) {
        uint8_t* elem = ps2ptr<uint8_t>(arrayBase2);
        for (int32_t i = 0; i < count2; ++i) {
            allocSeamlessStageCellNode(elem);
            elem += 20;
        }
    }
}

// Exact port of fillSeamlessGridRectCells (RETAIL GAMECORE 0x40122BC0)
// Name invented: not in the binary
// UNRECOVERABLE: signature — a0 and a1 are both integer registers (no FP use anywhere), but
// both hold POINTERS. The types (void*/uint8_t*/int32_t*) and whether they're const are
// undecidable from the binary. Chosen: void* for both (widest type, least commitment), with
// the caller's own cast deciding const-ness.
//
// BUILD: RETAIL. Confirmed by: (1) the address 0x40122bc0 has no preview equivalent (task
// briefing states this explicitly); (2) the global struct address 0x4023cd28 is the retail
// seamless env (preview's is 0x402097e8, a 0x1B540 delta that would shift this function to
// preview ~0x40121680, which does NOT match any preview FUN_* in the symbol table); (3) the
// caller allocSeamlessStageRectNode is also retail-only and is already ported with the retail banner.
inline void fillSeamlessGridRectCells(void* rectPtr, void* nodePtr) {
    SeamlessStageEnv& env = *seamlessStageEnv();
    SeamlessStageChip* const grid =
        ::kernel::ps2mem::ps2ptr<SeamlessStageChip>(static_cast<std::uint32_t>(env.stageChipParam));

    const SeamlessStageRectNode* const rect = static_cast<const SeamlessStageRectNode*>(rectPtr);

    // 0x40122bc4-0x40122bd8: read rect fields, early-exit for empty Y range.
    int16_t y_start = rect->cellZ;
    int16_t height = rect->depth;
    if (y_start >= y_start + height) {
        return;
    }

    // 0x40122be0-0x40122c08: read X fields, early-exit for empty X range.
    uint16_t x_start = rect->cellX;
    uint16_t width = rect->width;
    int16_t x_start_s = static_cast<int16_t>(x_start);  // sign-extended for comparison
    int16_t width_s = static_cast<int16_t>(width);
    if (x_start_s >= x_start_s + width_s) {
        return;
    }

    // 0x40122d04: read the value field (written to +0x14).
    uint32_t value = rect->seesOutside;

    // 0x40122bf0 (outer loop label): a3 runs from y_start to y_start+height-1.
    for (int16_t y = y_start; y < y_start + height; ++y) {
        // 0x40122c18 (inner loop label): a2 runs from x_start to x_start+width-1.
        for (int16_t x = x_start_s; x < x_start_s + width_s; ++x) {
            // 0x40122c18-0x40122c4c: compute cellIdx, or -1 if out of bounds.
            int32_t cellIdx = -1;
            if (x >= 0 && x < env.chipGridWidth && y >= 0 && y < env.chipGridHeight) {
                cellIdx = y * env.chipGridWidth + x;
            }

            // 0x40122c50-0x40122c6c: check if grid[cellIdx*0x18+0x10] is already occupied.
            // If it's non-null, skip this cell (the test at 0x40122c6c bne v1,zero branches
            // to the bottom of the loop, reading the next x/width values for the continue).
            if (grid[cellIdx].areaGroup != 0) {
                continue;  // 0x40122c6c bne v1,zero,0x40122d20
            }

            // 0x40122c74-0x40122cc4: re-compute cellIdx (the cascade is repeated; reproduced
            // as-is, matching the binary's redundant recalculation).
            int32_t cellIdx2 = -1;
            if (x >= 0 && x < env.chipGridWidth && y >= 0 && y < env.chipGridHeight) {
                cellIdx2 = y * env.chipGridWidth + x;
            }

            // 0x40122cc4: write nodePtr to grid[cellIdx*0x18+0x10].
            grid[cellIdx2].areaGroup =
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodePtr)));

            // 0x40122cc0-0x40122d10: re-compute cellIdx a THIRD time, write value to +0x14.
            int32_t cellIdx3 = -1;
            if (x >= 0 && x < env.chipGridWidth && y >= 0 && y < env.chipGridHeight) {
                cellIdx3 = y * env.chipGridWidth + x;
            }
            grid[cellIdx3].seesOutside = static_cast<int32_t>(value);
        }
    }
}

// Exact port of allocSeamlessStageRectNode (RETAIL GAMECORE 0x40122D78)
// Name invented: not in the binary
inline void allocSeamlessStageRectNode(void* elemPtr) {
    using ::kernel::ps2mem::ps2ptr;
    SeamlessStageRectGroup* const elem = static_cast<SeamlessStageRectGroup*>(elemPtr);
    SeamlessStageEnv& env = *seamlessStageEnv();
    const uint32_t undef = static_cast<uint32_t>(gamecore::DldSysUndefSymbol);
    const uint32_t field4 =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(elemPtr)) + offsetof(SeamlessStageRectGroup, rectsRef);  // s0

    uint32_t tag = *ps2ptr<uint32_t>(field4);
    uint32_t c = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                     ? *ps2ptr<uint32_t>(field4 - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                     : 0u;
    const uint32_t subArrayBase = (c != 0 && c != undef) ? ps2ptr<::kernel::SheetHeader>(c)->dataAdrs : 0u;  // s3

    // 0x40122de8-0x40122e28: allocate the 36-byte node, copy fields, push onto the list.
    void* const pool = ::kernel::ps2mem::ps2ptr<void>(::kernel::rootPtn);
    LoadAreaGroupData* node = static_cast<LoadAreaGroupData*>(
        ::kernel::iosMallocAlign(static_cast<::ios::Partition>(reinterpret_cast<std::uintptr_t>(pool)), 36, 16));

    node->rectElem = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(elem));
    node->highModelDispDist = static_cast<int32_t>(elem->highModelDispDist);
    node->middleModelDispDist = static_cast<int32_t>(elem->middleModelDispDist);

    uint32_t* const listHeadCell = &loadAreaGroupDataHead();
    node->next = *listHeadCell;
    *listHeadCell = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));

    tag = *ps2ptr<uint32_t>(field4);  // 0x40122E2C
    c = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
            ? *ps2ptr<uint32_t>(field4 - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
            : 0u;
    const int32_t count = (c != 0 && c != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(c)->count) : 0;

    // 0x40122e6c-0x40122e9c: node.count, node[0] = elem+8, allocate count*12 bytes.
    node->rectCount = count;
    node->tileType = static_cast<int32_t>(elem->tileType);

    SeamlessStageRectNode* outArray = static_cast<SeamlessStageRectNode*>(::kernel::iosMallocAlign(
        static_cast<::ios::Partition>(reinterpret_cast<std::uintptr_t>(pool)), static_cast<size_t>(count) * 12, 16));
    node->rects = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(outArray));

    // 0x40122ea0-0x40122f14: walk subArray (24-byte stride) -> outArray (12-byte stride).
    if (count > 0) {
        const SeamlessStageRectSource* src = ps2ptr<SeamlessStageRectSource>(subArrayBase);
        SeamlessStageRectNode* dst = outArray;
        const uint16_t gridSizeZ16 = static_cast<uint16_t>(env.chipGridHeight);  // s4+0x4c

        int32_t i = 0;
        for (;;) {
            dst->cellX = src->cellX;
            uint16_t a = src->cellZ;
            uint16_t b = src->depth;
            dst->cellZ = static_cast<int16_t>(static_cast<uint16_t>(gridSizeZ16 - a - b));
            dst->width = src->width;
            dst->depth = static_cast<int16_t>(src->depth);
            dst->seesOutside = src->seesOutside;

            ++src;
            fillSeamlessGridRectCells(dst, node);
            ++dst;

            ++i;
            int32_t liveCount = node->rectCount;
            if (i >= liveCount)
                break;
        }
    }
}

// Exact port of allocSeamlessStageCellNode (RETAIL GAMECORE 0x401230C8)
// Name invented: not in the binary
inline void allocSeamlessStageCellNode(void* elemPtr) {
    using ::kernel::ps2mem::ps2ptr;
    const SeamlessStageCellGroup* const elem = static_cast<const SeamlessStageCellGroup*>(elemPtr);
    SeamlessStageEnv& env = *seamlessStageEnv();
    const uint32_t undef = static_cast<uint32_t>(gamecore::DldSysUndefSymbol);
    const uint32_t field16 =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(elemPtr)) + offsetof(SeamlessStageCellGroup, runsRef);  // s2

    uint32_t tag = *ps2ptr<uint32_t>(field16);
    uint32_t c = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                     ? *ps2ptr<uint32_t>(field16 - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                     : 0u;
    const uint32_t subArrayBase = (c != 0 && c != undef) ? ps2ptr<::kernel::SheetHeader>(c)->dataAdrs : 0u;  // s3

    // 0x40123138-0x401231fc: allocate the 36-byte node, push onto the shared global list,
    // then fill fields from elem and env (dead -1/0 initializers elided, see banner above).
    void* const pool = ::kernel::ps2mem::ps2ptr<void>(::kernel::rootPtn);
    LoadAreaGroupData* node = static_cast<LoadAreaGroupData*>(
        ::kernel::iosMallocAlign(static_cast<::ios::Partition>(reinterpret_cast<std::uintptr_t>(pool)), 36, 16));

    node->tileType = 5;
    node->cellX = elem->cellX;
    node->cellZ = env.chipGridHeight - elem->cellZ - 1;
    node->highModelDispDist = elem->highModelDispDist;
    node->middleModelDispDist = elem->middleModelDispDist;
    node->rectElem = 0;

    uint32_t* const listHeadCell = &loadAreaGroupDataHead();
    node->next = *listHeadCell;
    *listHeadCell = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));

    tag = *ps2ptr<uint32_t>(field16);  // 0x401231BC
    c = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
            ? *ps2ptr<uint32_t>(field16 - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
            : 0u;
    const int32_t count = (c != 0 && c != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(c)->count) : 0;
    node->rectCount = count;

    // 0x40123200-0x4012320c: allocate count*8 bytes (unconditionally, matching the binary).
    SeamlessStageCellNode* outArray = static_cast<SeamlessStageCellNode*>(::kernel::iosMallocAlign(
        static_cast<::ios::Partition>(reinterpret_cast<std::uintptr_t>(pool)), static_cast<size_t>(count) * 8, 16));
    node->rects = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(outArray));

    // 0x40123220-0x4012326c: walk subArray (12-byte stride) -> outArray (8-byte stride), no
    // per-element callee (unlike allocSeamlessStageRectNode).
    if (count > 0) {
        const SeamlessStageCellSource* src = ps2ptr<SeamlessStageCellSource>(subArrayBase);
        SeamlessStageCellNode* dst = outArray;
        int32_t i = 0;
        for (;;) {
            uint16_t v = src->cellX;
            ++i;
            dst->cellX = v;
            uint16_t z = src->cellZ;
            uint16_t zInv = static_cast<uint16_t>(static_cast<uint16_t>(env.chipGridHeight) - z - 1);
            dst->cellZ = zInv;
            uint16_t w = src->width;
            ++src;
            dst->width = w;
            int32_t liveCount = node->rectCount;
            ++dst;
            if (i >= liveCount)
                break;
        }
    }

    // 0x4012326c-0x401232a8: cell index from (elem+0, Z-inverted elem+4), or -1 if OOB.
    int32_t cellZ = env.chipGridHeight - elem->cellZ - 1;
    int32_t cellX = elem->cellX;
    int32_t idx = -1;
    if (cellX >= 0 && cellX < env.chipGridWidth && cellZ >= 0 && cellZ < env.chipGridHeight) {
        idx = cellZ * env.chipGridWidth + cellX;
    }

    SeamlessStageChip* const base8 =
        ::kernel::ps2mem::ps2ptr<SeamlessStageChip>(static_cast<std::uint32_t>(env.stageChipParam));
    base8[idx].areaGroup = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node)));
}

inline int gcCreateScriptObj(void* entry, void* parent, int pool, int stackSize, int extraSize, int priority,
                             void* name);

// Exact port of InitSeamlessStageLoad (RETAIL GAMECORE 0x40123498)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011FFF0 -- builds the area nodes and rect fill (allocSeamlessStageNodes); tracking thread via gcCreateScriptObj, 0x2000 stack
// UPGRADED: mods -- InitSeamlessStageLoad is hookable
inline void InitSeamlessStageLoad(void* stageDesc) {
    AOM_MOD_HOOK(InitSeamlessStageLoad, stageDesc);
    SeamlessStageEnv& env = *seamlessStageEnv();

    const SeamlessStageDesc* desc = static_cast<const SeamlessStageDescHolder*>(stageDesc)->stageDesc.get();

    // 401234c8 `sw zero,0(a2)` -- before both guards.
    env.isSeamlessStage = 0;

    if (desc->areaCountX == 0) {
        return;
    }
    if (desc->areaCountZ == 0) {
        return;
    }

    env.sheetMgr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(stageDesc));
    env.stageDesc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(desc));

    env.stageOriginCellX = desc->originCellX;
    env.stageOriginCellZ = desc->originCellZ;
    env.stageAreaCountX = desc->areaCountX;
    env.stageAreaCountZ = desc->areaCountZ;

    env.stageOriginWorldX = desc->originCellSizeX * static_cast<float>(desc->originCellX);
    env.stageOriginWorldZ = desc->originCellSizeZ * static_cast<float>(desc->originCellZ);

    env.stageAreaCellsX = desc->areaCellsX;
    env.stageAreaCellsZ = desc->areaCellsZ;
    env.stageChipSizeX = desc->chipSizeX;
    env.stageChipSizeZ = desc->chipSizeZ;

    env.chipGridWidth = desc->areaCountX * desc->areaCellsX;
    env.controlObject = 0;
    env.chipGridHeight = desc->areaCountZ * desc->areaCellsZ;
    env.stageChipNum = env.chipGridWidth * env.chipGridHeight;

    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    const std::uint32_t linkA =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(desc)) + offsetof(SeamlessStageDesc, rectElemsRef);
    const std::uint32_t linkB =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(desc)) + offsetof(SeamlessStageDesc, cellElemsRef);
    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(linkA);
        const std::uint32_t obj = tag.back() != 0 ? *ps2ptr<std::uint32_t>(linkA - tag.back()) : 0u;
        env.rectElemArray = (obj != 0 && obj != undef) ? ps2ptr<::kernel::SheetHeader>(obj)->dataAdrs : 0u;
    }
    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(linkA);
        const std::uint32_t obj = tag.back() != 0 ? *ps2ptr<std::uint32_t>(linkA - tag.back()) : 0u;
        env.rectElemCount = (obj != 0 && obj != undef) ? ps2ptr<::kernel::SheetHeader>(obj)->count : 0u;
    }
    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(linkB);
        const std::uint32_t obj = tag.back() != 0 ? *ps2ptr<std::uint32_t>(linkB - tag.back()) : 0u;
        env.cellElemArray = (obj != 0 && obj != undef) ? ps2ptr<::kernel::SheetHeader>(obj)->dataAdrs : 0u;
    }
    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(linkB);
        const std::uint32_t obj = tag.back() != 0 ? *ps2ptr<std::uint32_t>(linkB - tag.back()) : 0u;
        env.cellElemCount = (obj != 0 && obj != undef) ? ps2ptr<::kernel::SheetHeader>(obj)->count : 0u;
    }

    // 401236b8/c0 reloc name 'rootPtn'.
    void* const rootPtn = ::kernel::ps2mem::ps2ptr<void>(::kernel::rootPtn);
    env.stageChipParam = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(
        static_cast<::ios::Partition>(reinterpret_cast<std::uintptr_t>(rootPtn)), env.stageChipNum * 24, 16)));
    std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(env.stageChipParam)), 0,
                static_cast<std::size_t>(env.stageChipNum * 24));

    // Each state word gets two stores, `& ~0xF` then `& 0xF`; 40123798 `addiu v1,v1,4` folds the
    // second state word's +0x0c into the base.
    if (env.stageChipNum > 0) {
        for (int32_t i = 0; i < env.stageChipNum; i++) {
            SeamlessStageChip* const cell =
                reinterpret_cast<SeamlessStageChip*>(static_cast<std::uintptr_t>(env.stageChipParam)) + i;
            const std::int32_t slot0 = static_cast<std::int32_t>(cell->objEntry[0]);
            if (slot0 != 0) {
                ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(slot0)));
            }
            cell->objEntry[0] = 0;
            {
                std::int32_t* const f = &cell->objState[0];
                *f = *f & ~::gamecore::kStageChipStatMask;
                *f = *f & ::gamecore::kStageChipStatMask;
            }
            const std::int32_t slot1 = static_cast<std::int32_t>(cell->objEntry[1]);
            if (slot1 != 0) {
                ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(slot1)));
            }
            cell->objEntry[1] = 0;
            {
                std::int32_t* const f = &cell->objState[1];
                *f = *f & ~::gamecore::kStageChipStatMask;
                *f = *f & ::gamecore::kStageChipStatMask;
            }
            cell->areaGroup = 0;
        }
    }

    env.isSeamlessStage = 1;

    allocSeamlessStageNodes(const_cast<SeamlessStageDesc*>(desc));

    if (env.stageChipParam != 0) {
        ::gamecore::gcCreateScriptObj(
            ::kernel::ps2mem::ps2ptr<void>(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::cameraGridTrackingLoop)),
            nullptr, static_cast<int>(reinterpret_cast<std::uintptr_t>(rootPtn)), 0x2000, 0, 1,
            ::kernel::ps2mem::ps2ptr<void>(
                static_cast<std::uint32_t>(cell::gamecore::strStSeamlessStageLoad)));  // "st_SeamlessStageLoad"
    }
}
}  // namespace gamecore
