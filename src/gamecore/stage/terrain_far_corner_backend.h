#pragma once
// terrain_far: the map chips the widened stream never asks for. The retail disc's i1_sk set (chips x and z 48..53,
// the map's south-east corner) holds 69 of its 72 models whose section entry lands in strings, so the game's own work
// size (modelGetWorkSize) is 0x4884E331 or worse and their module object cannot be made (exit 108). The PS2's pair
// reaches none of them from ground Wander can stand on.

namespace kernel::platform {

// Name invented: not in the binary
inline bool terrainFarUnusedCornerChip(int x, int z) {
    return x >= 48 && x <= 53 && z >= 48 && z <= 53;
}

}  // namespace kernel::platform
