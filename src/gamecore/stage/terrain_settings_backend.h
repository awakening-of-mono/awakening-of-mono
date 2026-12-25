#pragma once
// terrain_detail / terrain_far changed while the game runs (PC upgrade): the debug menu's sliders and the
// Options menu's Terrain Detail / Terrain Distance both come through here.
#include <algorithm>
#include <string>
#include "../../kernel/platform/settings_backend.h"

namespace manager {
inline void sheetReqPoolForTerrain();  // asset/sheet_backend.h
}

namespace gamecore {

inline void forceLoadSeamlessStage();  // stage/stage_chip_area_query.h

// toDefault: the setting is cleared rather than saved, so the file follows the default.
// Name invented: not in the binary
inline void setTerrainDetail(int n, bool toDefault = false) {
    namespace kp = ::kernel::platform;
    kp::terrainDetailShift() = toDefault ? kp::kTerrainDetailDefault : std::clamp(n, 0, kp::kTerrainDetailMax);
    kp::SettingsBackend::get().save("terrain_detail", toDefault ? "" : std::to_string(kp::terrainDetailShift()));
    ::manager::sheetReqPoolForTerrain();
    forceLoadSeamlessStage();
}

// No reload: the stage re-scans its grid once the haze has moved (cameraman_doit.h).
// Name invented: not in the binary
inline void setTerrainFar(int n, bool toDefault = false) {
    namespace kp = ::kernel::platform;
    kp::terrainFarCells() = toDefault ? kp::kTerrainFarDefault : std::clamp(n, 0, kp::kTerrainFarMax);
    kp::SettingsBackend::get().save("terrain_far", toDefault ? "" : std::to_string(kp::terrainFarCells()));
    ::manager::sheetReqPoolForTerrain();
}

}  // namespace gamecore
