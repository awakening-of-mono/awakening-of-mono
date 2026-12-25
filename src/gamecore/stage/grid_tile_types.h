#pragma once
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <vector>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "seamless_stage_env_struct.h"
#include "load_area_group_data_struct.h"
#include "terrain_far_corner_backend.h"

namespace manager {
inline void setZFogFar(float value);
}
namespace kernel::platform {
inline int terrainDetailRing(int r1);
inline bool terrainRadiusOn();
inline bool terrainPastDisc(int x, int z, int cx, int cz);
inline bool terrainFarPastPs2Background(int x, int z, int cx, int cz);
inline bool terrainFarPassAsks(int x, int z, int layer, int cx, int cz, std::uint32_t state);
inline bool terrainFarHolds(int x, int z, int layer);
inline float terrainHazeLimit(float zFogFar);
}

// Unknown GAMECORE functions in 0x4011dxxx range
// These functions implement complex grid/tile placement algorithms

// Globals
namespace gamecore {
extern std::int32_t& stageChipTable;   // Grid data base pointer (0x402097F0)
extern std::int32_t& stageChipCountX;  // Grid width (cells)
extern std::int32_t& stageChipCountZ;  // Grid height (cells)

// searchGridForMatchingTiles callees, declared here rather than pulling in stage.h.
int32_t SeamlessStageLoadComplete();
void forceLoadSeamlessStage();  // (0x40121298)
extern void scrRun();           // canonical: gamecore/script/scr_condition.h (0x40187200)
void deactivateStaleSeamlessStageEntries(int32_t centreChipX, int32_t centreChipZ, int32_t refCellX, int32_t refCellZ);
// 0x4011dff0
}

// Every grid cell lookup below is the inlined sequence of 0x4011BF64..0x4011BFE0: the index is -1
// outside [0, stageChipCountX) x [0, stageChipCountZ), and a -1 cell reads as tile state 7.

// Exact port of gridCellMatchesTilePattern (PREVIEW GAMECORE 0x4011BF60)
// Name invented: not in the binary
// UPGRADED: terrain_detail -- terrainDetailRing's cells move from the middle radius to the high one; their sum is kept
// UPGRADED: terrain_far -- past the PS2's background distance, or anywhere under the constant haze (terrainRadiusOn), the identity gate lets cells through, a cell with no chip for its ring takes the other one, the game disc's broken corner chips are never asked for, and the stream's corners are cut (terrainPastDisc)
// UPGRADED: mods -- gridCellMatchesTilePattern is hookable
inline int32_t gridCellMatchesTilePattern(int x, int y, int layer, int centerX, int centerY, int refX, int refY) {
    AOM_MOD_HOOK(gridCellMatchesTilePattern, x, y, layer, centerX, centerY, refX, refY);
    int32_t cellIdxXY = (x < 0 || x >= gamecore::stageChipCountX || y < 0 || y >= gamecore::stageChipCountZ
                             ? -1
                             : y * gamecore::stageChipCountX + x);
    if (cellIdxXY < 0) {
        return 0;
    }

    uint32_t state =
        (cellIdxXY == -1 ? 7u
                         : static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                                     static_cast<uint32_t>(cellIdxXY * 0x18 + gamecore::stageChipTable))
                                                     ->objState[layer]) &
                               ::gamecore::kStageChipStatMask);
    if (state != 0 && state != 5) {
        return 0;
    }

    int32_t tileInfoXY = ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                             static_cast<uint32_t>(cellIdxXY * 0x18 + gamecore::stageChipTable))
                             ->areaGroup;
    int tile_type = (tileInfoXY != 0) ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(tileInfoXY)) : 0;

    if (static_cast<uint32_t>(tile_type) >= 6) {
        return 0;
    }

    const bool beyondPs2 = ::kernel::platform::terrainRadiusOn() ||
                           ::kernel::platform::terrainFarPastPs2Background(x, y, centerX, centerY);
    if (beyondPs2 && (::kernel::platform::terrainFarUnusedCornerChip(x, y) ||
                      ::kernel::platform::terrainPastDisc(x, y, centerX, centerY)))
        return 0;
    if (tile_type == 1 && !beyondPs2) {
        // 0x4011c080: pure identity check, no radius test.
        int32_t cellIdxRef =
            (refX < 0 || refX >= gamecore::stageChipCountX || refY < 0 || refY >= gamecore::stageChipCountZ
                 ? -1
                 : refY * gamecore::stageChipCountX + refX);
        // NO -1 guard here -- matches the binary (see comment block above).
        int32_t tileInfoRef = ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                  static_cast<uint32_t>(cellIdxRef * 0x18 + gamecore::stageChipTable))
                                  ->areaGroup;
        return (tileInfoXY == tileInfoRef) ? 1 : 0;
    }

    if ((tile_type == 2 || tile_type == 3) && !beyondPs2) {
        // 0x4011c0f8: gate on tile identity OR has_region_data, else fall into the radius test.
        int32_t cellIdxRef =
            (refX < 0 || refX >= gamecore::stageChipCountX || refY < 0 || refY >= gamecore::stageChipCountZ
                 ? -1
                 : refY * gamecore::stageChipCountX + refX);
        // NO -1 guard here -- matches the binary (see comment block above).
        int32_t tileInfoRef = ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                  static_cast<uint32_t>(cellIdxRef * 0x18 + gamecore::stageChipTable))
                                  ->areaGroup;
        if (tileInfoXY != tileInfoRef) {
            int32_t hasRegionData = ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                        static_cast<uint32_t>(cellIdxXY * 0x18 + gamecore::stageChipTable))
                                        ->seesOutside;
            if (hasRegionData == 0) {
                return 0;
            }
        }
        // fall through to the shared radius test (tile_type 0/4/5 land here directly)
    }

    // 0x4011c17c/0x4011c380/0x4011c428: shared radius test for tile_type 0, 2, 3, 4, 5.
    int dx = x - centerX;
    int dy = y - centerY;
    int32_t r1i = seamlessHighModelDispDist();  // gcGlobalVar+0x7BC
    const int32_t detail =
        std::min<int32_t>(::kernel::platform::terrainDetailRing(r1i), std::max(seamlessMiddleModelDispDist(), 0));
    r1i += detail;
    float r1 = static_cast<float>(r1i);

    if (layer == 0) {
        // Under the constant haze a cell with no detailed file (state 5) goes on to its middle chip.
        if (std::fabs(static_cast<float>(dx) + 0.5f) <= r1 && std::fabs(static_cast<float>(dy) + 0.5f) <= r1)
            return state == 5 && ::kernel::platform::terrainRadiusOn() ? 0 : 1;
        // A cell with no middle chip (state 5 after its request found no file) that the PS2's
        // background covered: its detailed chip stands in, out to the middle ring's edge.
        if (!beyondPs2 || (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                                     static_cast<uint32_t>(cellIdxXY * 0x18 + gamecore::stageChipTable))
                                                     ->objState[1]) &
                           ::gamecore::kStageChipStatMask) != 5u)
            return 0;
        const float outer = static_cast<float>(r1i + seamlessMiddleModelDispDist() - detail);
        return (std::fabs(static_cast<float>(dx) + 0.5f) <= outer && std::fabs(static_cast<float>(dy) + 0.5f) <= outer)
                   ? 1
                   : 0;
    }

    bool dxInner = std::fabs(static_cast<float>(dx) + 0.5f) <= r1;
    bool dyInner = std::fabs(static_cast<float>(dy) + 0.5f) <= r1;
    if (dxInner && dyInner) {
        // terrain_detail moved this cell into the detailed ring, but it has no detailed chip (state 5
        // after its request found no file): its middle chip stays.
        const float ps2R1 = static_cast<float>(seamlessHighModelDispDist());
        if (detail <= 0 ||
            (std::fabs(static_cast<float>(dx) + 0.5f) <= ps2R1 && std::fabs(static_cast<float>(dy) + 0.5f) <= ps2R1) ||
            (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                       static_cast<uint32_t>(cellIdxXY * 0x18 + gamecore::stageChipTable))
                                       ->objState[0]) &
             ::gamecore::kStageChipStatMask) != 5u)
            return 0;  // inner exclusion box -- too close
    }

    int32_t r2i = seamlessMiddleModelDispDist() - detail;  // gcGlobalVar+0x7C0
    float totalR = static_cast<float>(r1i + r2i);          // int sum, THEN converted to float
    if (std::fabs(static_cast<float>(dx) + 0.5f) > totalR)
        return 0;
    if (std::fabs(static_cast<float>(dy) + 0.5f) > totalR)
        return 0;
    return 1;
}

inline void multiTilePlacementWithCollision(int* cellList, int cellCount, int minChipX, int minChipZ, int spanX,
                                            std::int32_t spanZ, uint64_t centerChipX, uint64_t centerChipZ, int chipX,
                                            int chipZ);

// Exact port of processGridAreaWithTileTypes (RETAIL GAMECORE 0x40120C48)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011D858 -- a reload also sets the z-fog far plane from the new radius
// UPGRADED: fog_far -- the z-fog far plane takes only fog_far's share of the widen
// UPGRADED: terrain_far -- under the constant haze the z-fog far plane stays at it (terrainHazeLimit), and every zone's cells are the square
// UPGRADED: mods -- processGridAreaWithTileTypes is hookable
inline void processGridAreaWithTileTypes(int centerChipX, int centerChipZ, int chipX, int chipZ) {
    AOM_MOD_HOOK(processGridAreaWithTileTypes, centerChipX, centerChipZ, chipX, chipZ);
    // 0x4011d858/60/68/78: two cached radius halves, summed.
    int32_t radius = seamlessHighModelDispDist()       // gcGlobalVar+0x7BC
                     + seamlessMiddleModelDispDist();  // gcGlobalVar+0x7C0

    int cellIdx = (chipX < 0 || chipX >= gamecore::stageChipCountX || chipZ < 0 || chipZ >= gamecore::stageChipCountZ
                       ? -1
                       : chipZ * gamecore::stageChipCountX + chipX);
    int32_t tileInfoPtr = ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                              static_cast<uint32_t>(cellIdx * 0x18 + gamecore::stageChipTable))
                              ->areaGroup;

    // 0x4011d938-0x4011d968: gcGlobalVar+0x7D4 is a one-shot "radius needs refresh" trigger.
    if (seamlessReloadRequest() != 0) {               // gcGlobalVar+0x7D4
        int32_t lastChipBase = zfogLastChipBase();    // gcGlobalVar+0x7C4
        int32_t lastChipCount = zfogLastChipCount();  // gcGlobalVar+0x7C8
        seamlessHighModelDispDist() = lastChipBase;
        seamlessMiddleModelDispDist() = lastChipCount;
        radius = lastChipBase + lastChipCount;
        zfogRampFrames() = 0;  // gcGlobalVar+0x85C
        const float cell = ::stageChipSizeX();
        const int32_t fogRadius =
            lastChipBase == ::kernel::platform::fogFarTarget()[0] &&
                    lastChipCount == ::kernel::platform::fogFarTarget()[1]
                ? radius - (::kernel::platform::terrainFarApplied() - ::kernel::platform::fogFarApplied())
                : radius;
        ::manager::setZFogFar(::kernel::platform::terrainHazeLimit(
            ::vu0::ps2_fadd(::vu0::ps2_fmul(cell, 0.5f), ::vu0::ps2_fmul(cell, static_cast<float>(fogRadius - 1)))));
    }

    // 0x4011d9a0-0x4011d9c4: tile_type = *tileInfoPtr, or 0 when there is no tile info.
    int tile_type = (tileInfoPtr != 0) ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(tileInfoPtr)) : 0;

    const bool closedSquare = ::kernel::platform::terrainRadiusOn() && tileInfoPtr != 0 &&
                              ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                  static_cast<uint32_t>(cellIdx * 0x18 + gamecore::stageChipTable))
                                      ->seesOutside == 0;
    if (tile_type < 1 || tile_type > 3 || closedSquare) {
        // 0x4011dca0-0x4011dd98: square region centred on (centerChipX, centerChipZ), radius `radius`
        // (not doubled), clamped to the grid.  Width/height passed to the placement call are
        // the raw clamped extents -- this call site does NOT add 1.
        int min_y = centerChipZ - radius;
        int min_x = centerChipX - radius;
        int max_y = centerChipZ + radius;
        int max_x = centerChipX + radius;
        if (max_y > gamecore::stageChipCountZ - 1)
            max_y = gamecore::stageChipCountZ - 1;
        if (max_x > gamecore::stageChipCountX - 1)
            max_x = gamecore::stageChipCountX - 1;
        if (min_y < 0)
            min_y = 0;
        if (min_x < 0)
            min_x = 0;

        int height = max_y - min_y;
        int width = max_x - min_x;
        int cell_count = width * height;

        // Allocate cell list (16 bytes per entry)
        int32_t* cell_list =
            reinterpret_cast<int32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, cell_count * 0x10, 0x10));

        // Fill cell list
        int list_idx = 0;
        for (int y = min_y; y < max_y; y++) {
            for (int x = min_x; x < max_x; x++) {
                cell_list[list_idx * 4 + 0] = x;
                cell_list[list_idx * 4 + 1] = y;
                list_idx++;
            }
        }

        // 0x4011dd84-0x4011dd90: 10 args -- (list, count, min_x, min_y, width, height,
        // centerChipX, centerChipZ, chipX, chipZ); iosFree(cell_list) right after.
        multiTilePlacementWithCollision(cell_list, cell_count, min_x, min_y, width, height, centerChipX, centerChipZ,
                                        chipX, chipZ);
        ::kernel::iosFree(cell_list);
        return;
    }

    // Tile type 1-3: has_region_data gates rect-list vs. a second square region.
    int has_region_data = ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                              static_cast<uint32_t>(cellIdx * 0x18 + gamecore::stageChipTable))
                              ->seesOutside;

    if (has_region_data == 0) {
        // 0x4011db30-0x4011dc58: accumulate bounds + total cell count from tileInfoPtr's
        // rectangle list, then fill cell_list from those same rectangles.
        int rect_count =
            ::kernel::ps2mem::ps2ptr<::gamecore::LoadAreaGroupData>(static_cast<uint32_t>(tileInfoPtr))->rectCount;
        int16_t* rects = ::kernel::ps2mem::ps2ptr<int16_t>(static_cast<uint32_t>(static_cast<uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::LoadAreaGroupData>(static_cast<uint32_t>(tileInfoPtr))
                ->rects)));  // 0x4011DB38 lw t1,24(s7)

        // Calculate bounds and total cells from rectangles
        int32_t min_x = 9999, max_x = -1, min_y = 9999, max_y = -1;
        int total_cells = 0;

        for (int i = 0; i < rect_count; i++) {
            int16_t rx = rects[i * 6 + 0];
            int16_t ry = rects[i * 6 + 1];
            int16_t rw = rects[i * 6 + 2];
            int16_t rh = rects[i * 6 + 3];

            int rect_right = rx + rw;
            int rect_bottom = ry + rh;

            if (rx < min_x)
                min_x = rx;
            if (rect_right > max_x)
                max_x = rect_right;
            if (ry < min_y)
                min_y = ry;
            if (rect_bottom > max_y)
                max_y = rect_bottom;

            total_cells += rw * rh;
        }

        // Allocate and fill cell list from rectangles
        int32_t* cell_list =
            reinterpret_cast<int32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, total_cells * 0x10, 0x10));

        int list_idx = 0;
        for (int i = 0; i < rect_count; i++) {
            int16_t rx = rects[i * 6 + 0];
            int16_t ry = rects[i * 6 + 1];
            int16_t rw = rects[i * 6 + 2];
            int16_t rh = rects[i * 6 + 3];

            for (int y = ry; y < ry + rh; y++) {
                for (int x = rx; x < rx + rw; x++) {
                    cell_list[list_idx * 4 + 0] = x;
                    cell_list[list_idx * 4 + 1] = y;
                    list_idx++;
                }
            }
        }

        // 0x4011dc58-0x4011dc84: this branch and the has_region_data!=0 branch below share
        // ONE call site (0x4011dc84); both add +1 to width/height there.
        int width = max_x - min_x + 1;
        int height = max_y - min_y + 1;
        multiTilePlacementWithCollision(cell_list, total_cells, min_x, min_y, width, height, centerChipX, centerChipZ,
                                        chipX, chipZ);
        ::kernel::iosFree(cell_list);
    } else {
        // 0x4011dca0-equivalent second square region (0x4011da34..0x4011dc84): same centre/
        // radius shape as the type<1||>3 case above, sharing the +1'd call site with the
        // rect-list branch just above.
        int min_y = centerChipZ - radius;
        int min_x = centerChipX - radius;
        int max_y = centerChipZ + radius;
        int max_x = centerChipX + radius;

        // Clamp to grid bounds
        if (min_y < 0)
            min_y = 0;
        if (max_y > gamecore::stageChipCountZ - 1)
            max_y = gamecore::stageChipCountZ - 1;
        if (max_x > gamecore::stageChipCountX - 1)
            max_x = gamecore::stageChipCountX - 1;
        if (min_x < 0)
            min_x = 0;

        int cell_count = (max_x - min_x) * (max_y - min_y);

        int32_t* cell_list =
            reinterpret_cast<int32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, cell_count * 0x10, 0x10));

        int list_idx = 0;
        for (int y = min_y; y < max_y; y++) {
            for (int x = min_x; x < max_x; x++) {
                cell_list[list_idx * 4 + 0] = x;
                cell_list[list_idx * 4 + 1] = y;
                list_idx++;
            }
        }

        int width = max_x - min_x;
        int height = max_y - min_y;
        multiTilePlacementWithCollision(cell_list, cell_count, min_x, min_y, width + 1, height + 1, centerChipX,
                                        centerChipZ, chipX, chipZ);
        ::kernel::iosFree(cell_list);
    }
}

// Exact port of multiTilePlacementWithCollision (PREVIEW GAMECORE 0x4011CF78), unnamed FUN_4011cf78
// Name invented: not in the binary
// UPGRADED: terrain_far -- a matched cell is asked for only when cameraGridTrackingLoop's pass lets it through (terrainFarPassAsks)
inline void spawnGridObjectsAlongDirection(uint64_t layer, int axis, int posX, int posZ, int span);
inline void multiTilePlacementWithCollision(int* cellList, int cellCount, int minChipX, int minChipZ, int spanX,
                                            std::int32_t spanZ, uint64_t centerChipX, uint64_t centerChipZ, int chipX,
                                            int chipZ) {
    const int32_t* const list = cellList;
    const int32_t count = cellCount;
    const int32_t baseX = minChipX;
    const int32_t baseZ = minChipZ;
    const int32_t width = spanX;
    const int32_t height = static_cast<int32_t>(spanZ);
    const int32_t centerX = static_cast<int32_t>(centerChipX);
    const int32_t centerZ = static_cast<int32_t>(centerChipZ);

    std::vector<int32_t> map(static_cast<std::size_t>((width > 0 && height > 0) ? width * height : 0));

    // 1. 0x4011CFF8..0x4011D040
    for (int32_t z = 0; z < height; ++z)
        for (int32_t x = 0; x < width; ++x)
            map[static_cast<std::size_t>(x * height + z)] = -1;

    // 2. 0x4011D044..0x4011D158
    for (int32_t z = 0; z < height; ++z) {
        for (int32_t x = 0; x < width; ++x) {
            for (int32_t i = 0; i < count; ++i) {
                const int32_t* const e = list + i * 4;
                if (baseX + x != e[0] || baseZ + z != e[1])
                    continue;
                for (int32_t layer = 0; layer < 2; ++layer) {
                    if (gridCellMatchesTilePattern(baseX + x, baseZ + z, layer, centerX, centerZ, chipX,
                                                   chipZ) != 0) {  // 0x4011D0F8
                        const ::gamecore::SeamlessStageChip* const cell =
                            ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                static_cast<uint32_t>(((baseZ + z) * gamecore::stageChipCountX + baseX + x) * 0x18 +
                                                      gamecore::stageChipTable));
                        map[static_cast<std::size_t>(x * height + z)] =
                            ::kernel::platform::terrainFarPassAsks(baseX + x, baseZ + z, layer, centerX, centerZ,
                                                                   static_cast<uint32_t>(cell->objState[layer]) &
                                                                       ::gamecore::kStageChipStatMask)
                                ? layer
                                : -1;
                        break;
                    }
                    map[static_cast<std::size_t>(x * height + z)] = -1;
                }
                break;
            }
        }
    }

    // 3. 0x4011D15C..0x4011D3A0
    uint32_t head = 0;  // s8+12
    for (int32_t z = 0; z < height; ++z) {
        for (int32_t x = 0; x < width; ++x) {
            const int32_t v = map[static_cast<std::size_t>(x * height + z)];
            if (v < 0)
                continue;  // 0x4011D194
            int32_t hLen = 0;
            for (int32_t s = x;;) {  // 0x4011D1B4..D1D4
                ++s;
                ++hLen;
                if (s >= width || map[static_cast<std::size_t>(s * height + z)] != v)
                    break;
            }
            int32_t vLen = 0;
            for (int32_t s = z;;) {  // 0x4011D1FC..D21C
                ++s;
                ++vLen;
                if (s >= height || map[static_cast<std::size_t>(x * height + s)] != v)
                    break;
            }
            const int32_t dir = (hLen < vLen) ? 1 : 0;  // 0x4011D22C slt s2
            const int32_t len = dir ? vLen : hLen;      // 0x4011D240 movz s1

            int32_t* const r = static_cast<int32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 24, 4));  // 0x4011D260
            const uint32_t ra = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(r));
            r[0] = dir;
            r[1] = map[static_cast<std::size_t>(x * height + z)];
            r[2] = baseX + x;
            r[4] = len;
            r[5] = 0;
            r[3] = baseZ + z;
            if (head == 0) {  // 0x4011D2A8
                head = ra;
            } else {
                uint32_t tail = head;
                while (::kernel::ps2mem::ps2ptr<int32_t>(tail)[5] != 0)
                    tail = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<int32_t>(tail)[5]);
                ::kernel::ps2mem::ps2ptr<int32_t>(tail)[5] = static_cast<int32_t>(ra);  // 0x4011D2C8 / 0x4011D2EC
            }
            if (dir == 0) {
                for (int32_t k = 0; k < len; ++k)
                    map[static_cast<std::size_t>((x + k) * height + z)] = -2;  // 0x4011D318
            } else {
                for (int32_t k = 0; k < len; ++k)
                    map[static_cast<std::size_t>(x * height + (z + k))] = -2;  // 0x4011D360
            }
        }
    }

    // 4. 0x4011D3A4..0x4011D7EC
    for (int32_t pass = 0; pass < 2; ++pass) {
        for (int32_t dir = 0; dir < 2; ++dir) {
            for (uint32_t ea = head; ea != 0; ea = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<int32_t>(ea)[5])) {
                int32_t* const r = ::kernel::ps2mem::ps2ptr<int32_t>(ea);
                if (r[1] != pass || r[0] != dir)
                    continue;  // 0x4011D3D4 / D3E0

                int32_t freeCells = 0;                // t7
                for (int32_t i = 0; i < r[4]; ++i) {  // 0x4011D410
                    if (const int32_t c = ((r[2] + (dir == 0 ? i : 0)) < 0 ||
                                                   (r[2] + (dir == 0 ? i : 0)) >= gamecore::stageChipCountX ||
                                                   (r[3] + (dir == 1 ? i : 0)) < 0 ||
                                                   (r[3] + (dir == 1 ? i : 0)) >= gamecore::stageChipCountZ
                                               ? -1
                                               : (r[3] + (dir == 1 ? i : 0)) * gamecore::stageChipCountX +
                                                     (r[2] + (dir == 0 ? i : 0)));
                        (c == -1 ? 7u
                                 : static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                                             static_cast<uint32_t>(c * 0x18 + gamecore::stageChipTable))
                                                             ->objState[r[1]]) &
                                       ::gamecore::kStageChipStatMask) == 0)
                        ++freeCells;
                }

                bool emptied = false;
                for (int32_t i = 0;; ++i) {  // 0x4011D4D0
                    if (const int32_t c = ((r[2] + (dir == 0 ? i : 0)) < 0 ||
                                                   (r[2] + (dir == 0 ? i : 0)) >= gamecore::stageChipCountX ||
                                                   (r[3] + (dir == 1 ? i : 0)) < 0 ||
                                                   (r[3] + (dir == 1 ? i : 0)) >= gamecore::stageChipCountZ
                                               ? -1
                                               : (r[3] + (dir == 1 ? i : 0)) * gamecore::stageChipCountX +
                                                     (r[2] + (dir == 0 ? i : 0)));
                        (c == -1 ? 7u
                                 : static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                                             static_cast<uint32_t>(c * 0x18 + gamecore::stageChipTable))
                                                             ->objState[r[1]]) &
                                       ::gamecore::kStageChipStatMask) != 5)
                        break;
                    if (dir != 0)
                        ++r[3];
                    else
                        ++r[2];
                    if (--r[4] <= 0) {
                        emptied = true;
                        break;
                    }
                }
                if (emptied)
                    continue;
                for (int32_t i = r[4] - 1;; --i) {  // 0x4011D5C0
                    if (const int32_t c = ((r[2] + (dir == 0 ? i : 0)) < 0 ||
                                                   (r[2] + (dir == 0 ? i : 0)) >= gamecore::stageChipCountX ||
                                                   (r[3] + (dir == 1 ? i : 0)) < 0 ||
                                                   (r[3] + (dir == 1 ? i : 0)) >= gamecore::stageChipCountZ
                                               ? -1
                                               : (r[3] + (dir == 1 ? i : 0)) * gamecore::stageChipCountX +
                                                     (r[2] + (dir == 0 ? i : 0)));
                        (c == -1 ? 7u
                                 : static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                                             static_cast<uint32_t>(c * 0x18 + gamecore::stageChipTable))
                                                             ->objState[r[1]]) &
                                       ::gamecore::kStageChipStatMask) != 5)
                        break;
                    if (--r[4] <= 0) {
                        emptied = true;
                        break;
                    }
                }
                if (emptied || freeCells == 0 || r[4] <= 0)
                    continue;  // 0x4011D670 / D67C

                const uintptr_t grid = static_cast<uintptr_t>(static_cast<uint32_t>(::gamecore::stageChipTable));
                for (int32_t i = 0; i < r[4]; ++i) {  // 0x4011D6A0
                    ::gamecore::SeamlessStageChip* const chip = ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                        grid +
                        static_cast<intptr_t>(((r[2] + (dir == 0 ? i : 0)) < 0 ||
                                                       (r[2] + (dir == 0 ? i : 0)) >= gamecore::stageChipCountX ||
                                                       (r[3] + (dir == 1 ? i : 0)) < 0 ||
                                                       (r[3] + (dir == 1 ? i : 0)) >= gamecore::stageChipCountZ
                                                   ? -1
                                                   : (r[3] + (dir == 1 ? i : 0)) * gamecore::stageChipCountX +
                                                         (r[2] + (dir == 0 ? i : 0)))) *
                            0x18);
                    std::int32_t& w = chip->objState[r[1]];
                    w = static_cast<std::int32_t>((static_cast<std::uint32_t>(w) & 0xFFFFFFF0u) | 1u);
                }

                const int32_t layer = r[1], d = r[0], x0 = r[2], z0 = r[3], n = r[4];
                spawnGridObjectsAlongDirection(static_cast<uint64_t>(layer), d, x0, z0, n);  // 0x4011D764
                int32_t* const work =
                    static_cast<int32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 32, 16));  // 0x4011D778
                work[0] = layer;
                work[1] = d;
                work[2] = x0;
                work[3] = z0;
                work[4] = n;
                ::gamecore::createScriptObj(  // 0x4011D7B8
                    ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::modifyGridTileStatesLine),
                    static_cast<uint32_t>(reinterpret_cast<uintptr_t>(work)), gcGlobal()->rootPtn, 0x1000u, 0, 1,
                    static_cast<uintptr_t>(0), 0);
            }
        }
    }

    // 5. 0x4011D7F4..0x4011D818
    for (uint32_t ea = head; ea != 0;) {
        const uint32_t next = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<int32_t>(ea)[5]);
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<int32_t>(ea));
        ea = next;
    }
}

// Exact port of searchGridForMatchingTiles (PREVIEW GAMECORE 0x4011E8B0)
// Name invented: not in the binary
// UPGRADED: terrain_far -- a cell cameraGridTrackingLoop's tile pass still holds (terrainFarHolds) does not force a reload
// UPGRADED: mods -- searchGridForMatchingTiles is hookable
// TRUE extent is [0x4011e8b0, 0x4011ef8c) -- 438
inline void searchGridForMatchingTiles(int centerChipX, int centerChipZ, int chipX, int chipZ) {
    AOM_MOD_HOOK(searchGridForMatchingTiles, centerChipX, centerChipZ, chipX, chipZ);
    // 0x4011e8e8-0x4011e918: do-while-style wait, entered via a jump straight to the
    // condition check (so the kick call never runs before the first check).
    while (::gamecore::SeamlessStageLoadComplete() == 0) {
        // 0x4011e8f0: deactivateStaleSeamlessStageEntries (0x4011dff0, ported in
        // seamless_stage_load.h).
        ::gamecore::deactivateStaleSeamlessStageEntries(centerChipX, centerChipZ, chipX, chipZ);
        ::gamecore::scrRun();
    }

    // 0x4011e95c-0x4011e984: tile_type = *tileInfoPtr at (chipX, chipZ), or 0.
    int cell_idx = (chipX < 0 || chipX >= gamecore::stageChipCountX || chipZ < 0 || chipZ >= gamecore::stageChipCountZ
                        ? -1
                        : chipZ * gamecore::stageChipCountX + chipX);
    const uint32_t tile_info =
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                  static_cast<uint32_t>(cell_idx * 0x18 + gamecore::stageChipTable))
                                  ->areaGroup);  // 4011e974 lw v1,16(v1)

    int tile_type = 0;
    if (tile_info != 0) {
        tile_type = *::kernel::ps2mem::ps2ptr<int32_t>(tile_info);
    }

    if (tile_type < 1) {
        // 0x4011ede0-0x4011ef60: square region, Y outer / X inner, no pre-clamp -- relies on
        // calc_grid_index returning -1 for out-of-range cells (matches the old body's shape).
        int radius = seamlessMiddleModelDispDist();  // gcGlobalVar+0x7C0

        for (int y = centerChipZ - radius; y < centerChipZ + radius; y++) {
            for (int x = centerChipX - radius; x < centerChipX + radius; x++) {
                int cidx = (x < 0 || x >= gamecore::stageChipCountX || y < 0 || y >= gamecore::stageChipCountZ
                                ? -1
                                : y * gamecore::stageChipCountX + x);
                if (cidx < 0)
                    continue;

                // Check both layers (0 and 1)
                for (int layer = 0; layer < 2; layer++) {
                    // 0x4011ee90: gridCellMatchesTilePattern (0x4011bf60, ported above).
                    std::int32_t check =
                        gridCellMatchesTilePattern(x, y, layer, centerChipX, centerChipZ, chipX, chipZ);
                    if (check != 0) {
                        uint32_t state =
                            (cidx == -1 ? 7u
                                        : static_cast<uint32_t>(
                                              ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                                  static_cast<uint32_t>(cidx * 0x18 + gamecore::stageChipTable))
                                                  ->objState[layer]) &
                                              ::gamecore::kStageChipStatMask);
                        if (state == 0 && !::kernel::platform::terrainFarHolds(x, y, layer)) {
                            // 0x4011ebd8: Found matching tile
                            ::gamecore::forceLoadSeamlessStage();
                            return;
                        }
                    }
                }
            }
        }
        return;
    }

    if (tile_type < 4) {
        // 0x4011ebf8-0x4011ec5c: Type 1-3, rectangle list from tile_info (12-byte/6×int16
        // stride: rx,ry,rw,rh at +0/+2/+4/+6), Y outer / X inner -- unchanged from the old body.
        cell_idx = (chipX < 0 || chipX >= gamecore::stageChipCountX || chipZ < 0 || chipZ >= gamecore::stageChipCountZ
                        ? -1
                        : chipZ * gamecore::stageChipCountX + chipX);
        int32_t tile_data = ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                static_cast<uint32_t>(cell_idx * 0x18 + gamecore::stageChipTable))
                                ->areaGroup;

        int rect_count =
            ::kernel::ps2mem::ps2ptr<::gamecore::LoadAreaGroupData>(static_cast<uint32_t>(tile_data))->rectCount;
        int16_t* rects = ::kernel::ps2mem::ps2ptr<int16_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::LoadAreaGroupData>(static_cast<uint32_t>(tile_data))->rects);

        for (int r = 0; r < rect_count; r++) {
            int16_t rx = rects[r * 6 + 0];
            int16_t ry = rects[r * 6 + 1];
            int16_t rw = rects[r * 6 + 2];
            int16_t rh = rects[r * 6 + 3];

            for (int y = ry; y < ry + rh; y++) {
                for (int x = rx; x < rx + rw; x++) {
                    int cidx = (x < 0 || x >= gamecore::stageChipCountX || y < 0 || y >= gamecore::stageChipCountZ
                                    ? -1
                                    : y * gamecore::stageChipCountX + x);
                    if (cidx < 0)
                        continue;

                    for (int layer = 0; layer < 2; layer++) {
                        // gridCellMatchesTilePattern (0x4011bf60, ported above).
                        std::int32_t check =
                            gridCellMatchesTilePattern(x, y, layer, centerChipX, centerChipZ, chipX, chipZ);
                        if (check != 0) {
                            uint32_t state =
                                (cidx == -1 ? 7u
                                            : static_cast<uint32_t>(
                                                  ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                                      static_cast<uint32_t>(cidx * 0x18 + gamecore::stageChipTable))
                                                      ->objState[layer]) &
                                                  ::gamecore::kStageChipStatMask);
                            if (state == 0 && !::kernel::platform::terrainFarHolds(x, y, layer)) {
                                ::gamecore::forceLoadSeamlessStage();
                                return;
                            }
                        }
                    }
                }
            }
        }
        return;
    }

    if (tile_type == 5) {
        cell_idx = (chipX < 0 || chipX >= gamecore::stageChipCountX || chipZ < 0 || chipZ >= gamecore::stageChipCountZ
                        ? -1
                        : chipZ * gamecore::stageChipCountX + chipX);
        int32_t tile_data = ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                static_cast<uint32_t>(cell_idx * 0x18 + gamecore::stageChipTable))
                                ->areaGroup;

        int rect_count =
            ::kernel::ps2mem::ps2ptr<::gamecore::LoadAreaGroupData>(static_cast<uint32_t>(tile_data))->rectCount;
        int16_t* rects = ::kernel::ps2mem::ps2ptr<int16_t>(static_cast<uint32_t>(
            static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::gamecore::LoadAreaGroupData>(static_cast<uint32_t>(tile_data))->rects) +
            rect_count * 8 - 8));

        int16_t rw = rects[2];
        if (rw > 0) {
            for (int entryIdx = 0; entryIdx < rect_count; entryIdx++) {
                int16_t rx = rects[0];
                int16_t ry = rects[1];

                for (int i = 0; i < rw; i++) {
                    int check_x = rx + i;
                    int cidx = (check_x < 0 || check_x >= gamecore::stageChipCountX || ry < 0 ||
                                        ry >= gamecore::stageChipCountZ
                                    ? -1
                                    : ry * gamecore::stageChipCountX + check_x);
                    if (cidx < 0)
                        continue;

                    for (int layer = 0; layer < 2; layer++) {
                        // gridCellMatchesTilePattern (0x4011bf60, ported above).
                        std::int32_t check =
                            gridCellMatchesTilePattern(check_x, ry, layer, centerChipX, centerChipZ, chipX, chipZ);
                        if (check != 0) {
                            uint32_t state =
                                (cidx == -1 ? 7u
                                            : static_cast<uint32_t>(
                                                  ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                                      static_cast<uint32_t>(cidx * 0x18 + gamecore::stageChipTable))
                                                      ->objState[layer]) &
                                                  ::gamecore::kStageChipStatMask);
                            if (state == 0 && !::kernel::platform::terrainFarHolds(check_x, ry, layer)) {
                                ::gamecore::forceLoadSeamlessStage();
                                return;
                            }
                        }
                    }
                }
            }
        }
        return;
    }

    // 0x4011ede4: Type 4 or other (any value != 5 and >= 4): shares the type-0 square-search
    // body above (the binary branches straight into that shared block; duplicated here to
    // match the C-level `if` cascade rather than a `goto`).
    int radius = seamlessMiddleModelDispDist();  // gcGlobalVar+0x7C0

    for (int y = centerChipZ - radius; y < centerChipZ + radius; y++) {
        for (int x = centerChipX - radius; x < centerChipX + radius; x++) {
            int cidx = (x < 0 || x >= gamecore::stageChipCountX || y < 0 || y >= gamecore::stageChipCountZ
                            ? -1
                            : y * gamecore::stageChipCountX + x);
            if (cidx < 0)
                continue;

            for (int layer = 0; layer < 2; layer++) {
                // gridCellMatchesTilePattern (0x4011bf60, ported above).
                std::int32_t check = gridCellMatchesTilePattern(x, y, layer, centerChipX, centerChipZ, chipX, chipZ);
                if (check != 0) {
                    uint32_t state =
                        (cidx == -1
                             ? 7u
                             : static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageChip>(
                                                         static_cast<uint32_t>(cidx * 0x18 + gamecore::stageChipTable))
                                                         ->objState[layer]) &
                                   ::gamecore::kStageChipStatMask);
                    if (state == 0 && !::kernel::platform::terrainFarHolds(x, y, layer)) {
                        ::gamecore::forceLoadSeamlessStage();
                        return;
                    }
                }
            }
        }
    }
}
