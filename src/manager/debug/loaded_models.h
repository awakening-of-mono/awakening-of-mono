#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace manager {

struct LoadedModelInfo {
    std::string stem;           // NMO stem (model name), e.g. "mino_a_statue"
    uint32_t hash = 0;          // NICO content hash (dispobj_def shObj+4)
    int group = -1;             // NICO group the def came from (-1 = unknown / legacy set)
    float x = 0, y = 0, z = 0;  // world translation (negated render frame)
    bool placed = false;        // true = resolved layout placement; false = origin default
    bool instance = false;      // true = extra shared-mesh instance
    uint32_t lc = 0;            // layout-class instance address (GetLayoutClass(obj)), 0 if none
    int type = -1;              // object type byte (obj+8)
    uint32_t model = 0;         // NMO model header (*(*(lc+0x144))+0x20), 0 if none
};

// One shared registry (function-local static -> single definition across TUs).
inline std::vector<LoadedModelInfo>& loadedModels() {
    static std::vector<LoadedModelInfo> v;
    return v;
}

}  // namespace manager
