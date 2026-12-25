#pragma once
// The Lua `water` table: water bodies a mod declares. The Lua side lives in
// mod_water_lua_backend.cpp (built with /EHs); the game side is gamecore/stage/mod_water_backend.h in main.cpp's unity build, which registers its dispatch. Without one (test_kernel) every call
// that needs the game raises.
#include <cstdint>
#include <string>
#include <vector>

struct lua_State;

namespace kernel {
namespace platform {

// A body of water: its area on the ground (an axis-aligned box, a circle or a polygon, world x and z), the surface
// height and a current (world units per second along x and z) that carries a swimmer.
struct WaterBody {
    enum Kind : std::int32_t { kBox = 0, kCircle = 1, kPolygon = 2 };
    std::string owner;  // the mod's key
    std::string name;
    std::int32_t kind = kBox;
    float x = 0, z = 0;      // a box's or circle's centre
    float w = 0, d = 0;      // a box's size along x and z
    float r = 0;             // a circle's radius
    std::vector<float> pts;  // a polygon's corners, x z pairs
    float y = 0;             // the surface
    float currentX = 0, currentZ = 0;
    // bed = "lake": the ground under the surface inside the area answers with the game's lake-bed material
    bool bedLake = false;
    // The surface model (`surface`): a layout object one unit across, placed as placed.add places one, at the
    // area's centre and the surface's height, scaled to the area (a polygon's bounding box). surfaceId: its
    // placed.add id once placed. surfLake: the game's lake material (without an object, the game's own lake surface
    // object fitted to the area); texStages: stages held while the body exists, so the game textures its model
    // imports by name stay loaded (with surfLake, the stage exporting the lake's).
    bool hasSurface = false;
    std::string surfObject, surfPart, surfMod, surfGroup;
    std::int32_t surfIndex = 0, surfStage = -1;
    bool surfLake = false;
    // which lake's layers: the lakeside surface's three (lake = true), or all of Pelagia's or Avion's lake
    enum LakeSet : std::int32_t { kLakeShore = 0, kLakePelagia = 1, kLakeAvion = 2 };
    std::int32_t surfLakeSet = kLakeShore;
    std::vector<std::int32_t> texStages;
    std::string surfaceId;
    std::uint32_t serial = 0;  // the game side's number for this add
};

// One request from Lua to the game side.
struct WaterCall {
    std::string op;
    std::string owner;
    std::string name;
    WaterBody body;
    float x = 0, z = 0;
    std::vector<double> out;
    std::vector<std::string> outNames;
    std::string outStr;
    std::string err;
};
using WaterDispatch = bool (*)(WaterCall& c);

// Whether (x, z) is inside the body's area.
inline bool waterBodyHolds(const WaterBody& b, float x, float z) {
    switch (b.kind) {
    case WaterBody::kBox:
        return x >= b.x - b.w * 0.5f && x <= b.x + b.w * 0.5f && z >= b.z - b.d * 0.5f && z <= b.z + b.d * 0.5f;
    case WaterBody::kCircle:
        return (x - b.x) * (x - b.x) + (z - b.z) * (z - b.z) <= b.r * b.r;
    default: {
        // even-odd rule over the corners
        bool in = false;
        const std::size_t n = b.pts.size() / 2;
        for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
            const float xi = b.pts[2 * i], zi = b.pts[2 * i + 1], xj = b.pts[2 * j], zj = b.pts[2 * j + 1];
            if ((zi > z) != (zj > z) && x < (xj - xi) * (z - zi) / (zj - zi) + xi)
                in = !in;
        }
        return in;
    }
    }
}

// The area's bounding box: centre and size along x and z.
inline void waterBodyBounds(const WaterBody& b, float& cx, float& cz, float& sx, float& sz) {
    switch (b.kind) {
    case WaterBody::kBox:
        cx = b.x, cz = b.z, sx = b.w, sz = b.d;
        return;
    case WaterBody::kCircle:
        cx = b.x, cz = b.z, sx = sz = 2.0f * b.r;
        return;
    default: {
        float x0 = b.pts[0], x1 = b.pts[0], z0 = b.pts[1], z1 = b.pts[1];
        for (std::size_t i = 0; i + 1 < b.pts.size(); i += 2) {
            x0 = b.pts[i] < x0 ? b.pts[i] : x0;
            x1 = b.pts[i] > x1 ? b.pts[i] : x1;
            z0 = b.pts[i + 1] < z0 ? b.pts[i + 1] : z0;
            z1 = b.pts[i + 1] > z1 ? b.pts[i + 1] : z1;
        }
        cx = (x0 + x1) * 0.5f, cz = (z0 + z1) * 0.5f, sx = x1 - x0, sz = z1 - z0;
        return;
    }
    }
}

void modWaterSetDispatch(WaterDispatch fn);
// A request from host code (the workbench's preview); false with c.err set, or when there is no game side.
bool modWaterRun(WaterCall& c);
// Adds `water` to a new mod state.
void modWaterOpen(lua_State* L);
// Before a state closes: its bodies go.
void modWaterForget(lua_State* L);

}  // namespace platform
}  // namespace kernel
