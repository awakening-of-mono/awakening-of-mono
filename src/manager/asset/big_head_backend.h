#pragma once
// Big head (PC easter egg, link/bridges/big_head.h): the palettes whose head entries the cheat scaled, so the skinning
// can undo the scale on the normals (the lit loop reads them unnormalised), and the cloth hung on the head can draw
// grown (geometry/cloth_mesh_backend.h). Empty while no head is scaled.
#include <cstdint>
#include <cstring>
#include <vector>

namespace manager {
namespace big_head {

struct Scaled {
    std::uint32_t palette = 0;  // lc+0x160
    int head = -1;              // the KAO entry
    float headMat[16] = {};     // what the cheat wrote there: a palette rebuilt since is not scaled
    std::vector<float> normal;  // per entry: 1 / the scale
    float k = 1.0f;
    float joint[3] = {};              // KAO's world position, the point the head grows about
    std::vector<std::int32_t> cloth;  // the mesh objects of the cloth grids hung on the head
};

inline std::vector<Scaled>& scaled() {
    static std::vector<Scaled> v;
    return v;
}

// The normals' per-entry factor for `mats` (the palette at `palette`, `bones` entries); nullptr when the cheat did not
// scale it.
inline const float* normalScale(std::uint32_t palette, const float* mats, int bones) {
    for (const Scaled& s : scaled())
        if (s.palette == palette && s.head < bones && static_cast<int>(s.normal.size()) >= bones &&
            std::memcmp(mats + s.head * 16, s.headMat, sizeof s.headMat) == 0)
            return s.normal.data();
    return nullptr;
}

// The scale and joint of cloth mesh `mesh` (meshDisp's world-space vertices), while the palette of its owner still
// holds the cheat's scale; false otherwise. Its normals need nothing: a uniform scale keeps their direction.
inline bool clothScale(std::int32_t mesh, float& k, float joint[3]) {
    for (const Scaled& s : scaled())
        for (const std::int32_t m : s.cloth)
            if (m == mesh &&
                std::memcmp(reinterpret_cast<const float*>(static_cast<std::uintptr_t>(s.palette)) + s.head * 16,
                            s.headMat, sizeof s.headMat) == 0) {
                k = s.k;
                std::memcpy(joint, s.joint, sizeof s.joint);
                return true;
            }
    return false;
}

}  // namespace big_head
}  // namespace manager
