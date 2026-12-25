#pragma once
// The stream's half of the band at the detailed zone's edge (PC upgrade, no PS2 equivalent;
// kernel/platform/terrain_radius_backend.h): which chips keep both copies, and when one of them goes.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/coop_view_backend.h"
#include "../../kernel/platform/terrain_radius_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/model/disp_model_class_struct.h"
#include "seamless_stage_env_struct.h"
#include "seamless_stage_load.h"

namespace gamecore {

// A pair is kept where the constant haze is in force with Terrain Detail above 0, in one view.
// Name invented: not in the binary
inline bool terrainBandOn() {
    return ::kernel::platform::terrainRadiusOn() && ::kernel::platform::terrainDetailShift() > 0 &&
           !::kernel::platform::coop::view().split;
}

// The material block of a chip's layout object.
// Name invented: not in the binary
inline uint32_t terrainBandBlock(int32_t objHandle) {
    return objHandle == 0
               ? 0u
               : ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))
                     ->dispBlock.addr;
}

// EntrySeamlessStageObject: whether the chip just in and its sibling both stay, as a pair that starts on the sibling's
// picture.
// Name invented: not in the binary
inline bool terrainBandKeeps(int32_t objHandle, int32_t siblingHandle, int32_t objType, int32_t cellX, int32_t cellZ) {
    namespace kp = ::kernel::platform;
    if (!terrainBandOn() || objHandle == 0 || siblingHandle == 0)
        return false;
    const SeamlessStageEnv& env = *seamlessStageEnv();
    const SeamlessStageChip* const grid =
        ::kernel::ps2mem::ps2ptr<const SeamlessStageChip>(static_cast<uint32_t>(env.stageChipParam));
    if (cellX < 0 || cellX >= env.chipGridWidth || cellZ < 0 || cellZ >= env.chipGridHeight ||
        (grid[cellZ * env.chipGridWidth + cellX].objState[1 - objType] & kStageChipStatMask) != 3)
        return false;
    kp::TerrainBandPair p;
    p.x = cellX;
    p.z = cellZ;
    p.chip[objType] = terrainBandBlock(objHandle);
    p.chip[1 - objType] = terrainBandBlock(siblingHandle);
    if (p.chip[0] == 0 || p.chip[1] == 0)
        return false;
    p.lo = p.hi = objType == 0 ? 0.0f : 1.0f;
    if (kp::TerrainBandPair* const old = kp::terrainBandFind(cellX, cellZ))
        *old = p;
    else
        kp::terrainBand().pairs.push_back(p);
    return true;
}

// One stream tick around the corner (chipX, chipZ): the pairs' shares move, and a copy that shows no pixel and is not
// its ring's goes, by the steps EntrySeamlessStageObject takes on a sibling.
// Name invented: not in the binary
inline void terrainBandTick(int32_t chipX, int32_t chipZ) {
    namespace kp = ::kernel::platform;
    using ::kernel::ps2mem::ps2ptr;
    const bool on = terrainBandOn();
    std::vector<kp::TerrainBandPair>& pairs = kp::terrainBand().pairs;
    if (!on && pairs.empty())
        return;
    const int32_t high = seamlessHighModelDispDist();
    const int32_t middle = std::max(seamlessMiddleModelDispDist(), 0);
    const int32_t detail = high + std::min<int32_t>(kp::terrainDetailRing(high), middle);
    kp::terrainBandEdge(detail, high + middle, ::stageChipSizeX());
    const SeamlessStageEnv& env = *seamlessStageEnv();
    SeamlessStageChip* const grid = ps2ptr<SeamlessStageChip>(static_cast<uint32_t>(env.stageChipParam));
    for (std::size_t i = 0; i < pairs.size();) {
        kp::TerrainBandPair& p = pairs[i];
        SeamlessStageChip& chip = grid[p.z * env.chipGridWidth + p.x];
        bool both = true;
        for (int layer = 0; layer < 2; ++layer)
            both = both && (chip.objState[layer] & kStageChipStatMask) == 3 && chip.objEntry[layer] != 0 &&
                   terrainBandBlock(ps2ptr<SeamlessStageObjEntry>(chip.objEntry[layer])->objHandle) == p.chip[layer];
        if (!both) {
            pairs.erase(pairs.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        const bool inRing = std::fabs(static_cast<float>(p.x - chipX) + 0.5f) <= static_cast<float>(detail) &&
                            std::fabs(static_cast<float>(p.z - chipZ) + 0.5f) <= static_cast<float>(detail);
        if (on)
            kp::terrainBandStep(p);
        else
            p.lo = p.hi = inRing ? 1.0f : 0.0f;
        const int gone = inRing && p.lo >= 1.0f ? 1 : !inRing && p.skipsDetailed() ? 0 : -1;
        if (gone < 0) {
            ++i;
            continue;
        }
        const int32_t x = p.x, z = p.z;
        const uint32_t block = p.chip[gone];
        pairs.erase(pairs.begin() + static_cast<std::ptrdiff_t>(i));
        unlinkSeamlessStageObject(chip.objEntry[gone]);
        ::activateGridTileIfState3or6(gone, x, z);
        ps2ptr<::manager::DispModelClass>(block)->dispFlags |= static_cast<uint64_t>(::manager::kDispModelHidden);
    }
}

}  // namespace gamecore
