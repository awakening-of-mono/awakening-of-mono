#pragma once
// Host glue: the planes of the mods' water bodies, for the reflection layer.
// The game's lakes reflect through models of their own: their map chips and sky models carry surfaces
// named Water_Ref_*, the nearby scenery already mirrored about the lake's height, drawn with the ordinary camera into
// display layers 12/13 (the 256 x 256 target reflectionBegin clears; layer 15 samples it). Nothing of that exists
// around a mod body, so gs_mesh_backend.h draws the frame's own static models mirrored about the body's plane into
// those layers instead, in a frame whose display list held no reflection model of the game's. The mods' water backend fills the list; it stays empty with no mod.
#include <vector>

namespace kernel {
namespace platform {

struct WaterReflectPlane {
    float y = 0;                           // the surface height
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;  // the body's bounding box
};

inline std::vector<WaterReflectPlane>& waterReflectPlanes() {
    static std::vector<WaterReflectPlane> v;
    return v;
}

}  // namespace platform
}  // namespace kernel
