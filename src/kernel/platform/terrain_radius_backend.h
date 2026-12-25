#pragma once
// Terrain Distance / Terrain Detail above 0 (PC upgrade, no PS2 equivalent; user 2026-12-19).
// The haze is a constant circle around the eye, and inside it a chip
// changes only as the eye nears it:
//   the haze    the zFog far stays where Terrain Distance puts it, whatever the zone (terrainRadiusHaze);
//   loading     the stream is a disc that reaches past what the picture shows in front of the haze (terrainDisc), and
//               after a load the screen stays black until it has settled (terrainLoadHolds, fadeTickProc);
//   detail      the high-poly zone ends in a band where a chip's plain and detailed copies, both resident, share the
//               pixels by distance (terrainBandStep; the renderer asks terrainBandDraw);
//   downgrades  a chip in view in front of the haze is not dropped, and goes back to its plain copy out of view.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "settings_backend.h"

namespace kernel::platform {

// The view the stream's tick works with.
inline constexpr float kTerrainViewWiden = 1.15f;    // a turning camera sees past it before the next tick
inline constexpr float kTerrainViewHeight = 400.0f;  // a cell's chip is taken to lie within this of the eye's height
struct TerrainView {
    float V[16] = {};            // world to view: translation in row 3, looking down +z
    float tx = 1.0f, ty = 1.0f;  // tangents of the half view angles
    float eye[3] = {0.0f, 0.0f, 0.0f};
    bool set = false;
    bool cut = false;  // this tick's picture does not follow the last one's: the eye moved over kLodXfadeCutMove
};
inline TerrainView& terrainView() {
    static TerrainView s;
    return s;
}
inline void terrainViewSet(const float* V, float tanHalfX, float tanHalfY) {
    TerrainView& v = terrainView();
    std::memcpy(v.V, V, sizeof v.V);
    v.tx = tanHalfX > 0.0f && tanHalfX < 10.0f ? tanHalfX : 1.0f;
    v.ty = tanHalfY > 0.0f && tanHalfY < 10.0f ? tanHalfY : 1.0f;
    float moved = 0.0f;
    for (int i = 0; i < 3; ++i) {
        const float e = -(V[12] * V[i * 4] + V[13] * V[i * 4 + 1] + V[14] * V[i * 4 + 2]);
        moved += (e - v.eye[i]) * (e - v.eye[i]);
        v.eye[i] = e;
    }
    v.cut = !v.set || !(moved <= kLodXfadeCutMove * kLodXfadeCutMove);
    v.set = true;
}
// The stream's radius around its corner, in cells, for a haze at `end`: what the widest ray of the picture shows in front
// of the haze, which ends at a view depth, and a cell more: the eye is at most 0.82 of one from the corner.
inline constexpr float kTerrainViewTan = 0.376f;  // the follow camera's vertical half angle
inline float terrainDisc(float end) {
    const TerrainView& v = terrainView();
    const float ty = kTerrainViewTan, tx = ty * v.tx / v.ty;
    const float depth = end - *reinterpret_cast<const float*>(::cell::manager::zFogFarMargin);
    const float cell = std::fabs(*reinterpret_cast<const float*>(::cell::gamecore::stageChipSizeX));
    return cell > 0.0f ? depth * std::sqrt(1.0f + tx * tx + ty * ty) / cell + 1.0f : 0.0f;
}
// World x / z of the centre of grid cell (x, z), -(index * size + origin), and its half sides.
inline void terrainCellCentre(int x, int z, float& cx, float& cz, float& halfX, float& halfZ) {
    auto f32 = [](std::uintptr_t a) { return *reinterpret_cast<const float*>(a); };
    const float sx = f32(::cell::gamecore::stageChipSizeX), sz = f32(::cell::gamecore::stageChipSizeZ);
    cx = -((static_cast<float>(x) + 0.5f) * sx + f32(::cell::gamecore::stageOriginWorldX));
    cz = -((static_cast<float>(z) + 0.5f) * sz + f32(::cell::gamecore::stageOriginWorldZ));
    halfX = 0.5f * std::fabs(sx);
    halfZ = 0.5f * std::fabs(sz);
}
// Horizontal distance from the eye to the nearest and the farthest point of the cell.
inline void terrainCellDistance(int x, int z, float& nearest, float& farthest) {
    const TerrainView& v = terrainView();
    float cx, cz, hx, hz;
    terrainCellCentre(x, z, cx, cz, hx, hz);
    const float dx = std::fabs(v.eye[0] - cx), dz = std::fabs(v.eye[2] - cz);
    const float nx = std::max(dx - hx, 0.0f), nz = std::max(dz - hz, 0.0f);
    nearest = std::sqrt(nx * nx + nz * nz);
    farthest = std::sqrt((dx + hx) * (dx + hx) + (dz + hz) * (dz + hz));
}
// View depth of the cell's nearest point (its footprint, kTerrainViewHeight above and below the eye) when any of it
// lies in the widened view, else 1e30.
inline float terrainCellDepth(int x, int z) {
    const TerrainView& v = terrainView();
    float cx, cz, hx, hz;
    terrainCellCentre(x, z, cx, cz, hx, hz);
    const float c[3] = {cx, v.eye[1], cz};
    const float e[3] = {hx, kTerrainViewHeight, hz};
    const float* V = v.V;
    // Largest value over the box of the linear form k (k[0..2] . p + k[3]), and its smallest with `lowest`.
    auto bound = [&](const float* k, bool lowest) {
        const float m = k[0] * c[0] + k[1] * c[1] + k[2] * c[2] + k[3];
        const float r = std::fabs(k[0]) * e[0] + std::fabs(k[1]) * e[1] + std::fabs(k[2]) * e[2];
        return lowest ? m - r : m + r;
    };
    const float depth[4] = {V[2], V[6], V[10], V[14]};
    const float side[4] = {V[0], V[4], V[8], V[12]};
    const float up[4] = {V[1], V[5], V[9], V[13]};
    if (bound(depth, false) <= 0.0f)
        return 1e30f;
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        float kx[4], ky[4];
        for (int i = 0; i < 4; ++i) {
            kx[i] = v.tx * kTerrainViewWiden * depth[i] + static_cast<float>(sgn) * side[i];
            ky[i] = v.ty * kTerrainViewWiden * depth[i] + static_cast<float>(sgn) * up[i];
        }
        if (bound(kx, false) < 0.0f || bound(ky, false) < 0.0f)
            return 1e30f;
    }
    return std::max(bound(depth, true), 0.0f);
}

struct TerrainRadius {
    float end = 0.0f;      // the zFog far in force, 0: the game's own
    int ready = 0;         // ticks in a row the stream had nothing left to do
    bool waiting = false;  // fadeTickProc holds the screen black for the stream
    int held = 0;          // ticks it has
    bool jump = false;     // the stream corner moved over 2 cells this tick: a load or a cut
    int corner[2] = {-1000, -1000};
};
inline TerrainRadius& terrainRadius() {
    static TerrainRadius s;
    return s;
}
// Whether any of cell (x, z) shows in front of the haze: what changes there is seen.
inline bool terrainCellSeen(int x, int z) {
    const TerrainRadius& r = terrainRadius();
    const TerrainView& v = terrainView();
    if (!terrainRadiusOn() || r.end <= 0.0f || !v.set)
        return false;
    const float depth = r.end - *reinterpret_cast<const float*>(::cell::manager::zFogFarMargin);
    const float tx = v.tx * kTerrainViewWiden, ty = v.ty * kTerrainViewWiden;
    float nearest, farthest;
    terrainCellDistance(x, z, nearest, farthest);
    return nearest < depth * std::sqrt(1.0f + tx * tx + ty * ty) && terrainCellDepth(x, z) < depth;
}
// A stream tick around the corner (cx, cz): `want` is the zFog far Terrain Distance gives (0: the radius is not in
// force), `ground` the one the radii in force have ground for. The haze moves only when the setting does: in at
// kTerrainHazeIn units a tick, out at kTerrainHazeOut once the new ground is in.
inline constexpr float kTerrainHazeIn = 12.0f, kTerrainHazeOut = 3.0f;
inline void terrainRadiusHaze(float want, float ground, int cx, int cz) {
    TerrainRadius& r = terrainRadius();
    r.jump = std::abs(cx - r.corner[0]) > 2 || std::abs(cz - r.corner[1]) > 2;
    r.corner[0] = cx;
    r.corner[1] = cz;
    if (want <= 0.0f) {
        r.end = 0.0f;
        return;
    }
    if (r.jump || r.waiting) {
        r.end = want;
        return;
    }
    if (r.end <= 0.0f)
        r.end = std::min(want, *reinterpret_cast<const float*>(::cell::manager::zFogFar));
    const float goal = std::min(want, ground);
    if (r.end > want)
        r.end = std::max(want, r.end - kTerrainHazeIn);
    else if (r.end < goal && r.ready > 0)
        r.end = std::min(goal, r.end + kTerrainHazeOut);
}
// The zFog far a reload's tile pass sets: the haze in force, else the game's value.
inline float terrainHazeLimit(float zFogFar) {
    const TerrainRadius& r = terrainRadius();
    return terrainRadiusOn() && r.end > 0.0f ? r.end : zFogFar;
}
// Whether a pass has chips out in the square |d + 0.5| <= reach around the corner: held, asked for or loading.
inline bool terrainStreamBusy(int cx, int cz, int reach, std::uint32_t (*state)(int x, int z, int layer)) {
    for (const TerrainFarCell& k : terrainFarHeld())
        if (k.wanted)
            return true;
    for (int z = cz - reach; z < cz + reach; ++z)
        for (int x = cx - reach; x < cx + reach; ++x)
            for (int layer = 0; layer < 2; ++layer)
                if (const std::uint32_t s = state(x, z, layer); s == 1 || s == 2)
                    return true;
    return false;
}

// fadeTickProc: whether a fade-in it is about to start (`fadingIn`) waits with the screen black, until the stream has
// had nothing left to do for kTerrainLoadReady ticks, or kTerrainLoadMax ticks have passed.
inline constexpr int kTerrainLoadReady = 3, kTerrainLoadMax = 900;
inline bool terrainLoadHolds(bool fadingIn) {
    TerrainRadius& r = terrainRadius();
    auto i32 = [](std::uintptr_t a) { return *reinterpret_cast<const std::int32_t*>(a); };
    if (fadingIn && !r.waiting)
        r.ready = r.held = 0;
    r.waiting = fadingIn && terrainRadiusOn() && i32(::cell::gamecore::stageChipTable) != 0 &&
                i32(::cell::gamecore::seamlessStageManagerPaused) == 0 && r.ready < kTerrainLoadReady &&
                ++r.held <= kTerrainLoadMax;
    return r.waiting;
}

// ---- The band at the high-poly zone's edge ----
// A cell of the detailed ring whose plain chip was in first keeps both. The detailed copy's share of the pixels goes
// by their distance from the eye, 0 from the zone's edge out to 1 a band's width nearer; while the cell is in view no
// pixel's share falls. Once the whole chip is past the band the plain copy goes.
inline constexpr float kTerrainBandCells = 1.0f;         // the band's width
inline constexpr float kTerrainEdgeOut = 0.5f;           // units a tick the edge moves out when the ring widens
inline constexpr float kTerrainBandStep = 1.0f / 30.0f;  // the most a bound moves a tick
struct TerrainBandPair {
    int x = 0, z = 0;
    std::uint32_t chip[2] = {0, 0};  // material blocks by layer: [0] detailed, [1] plain
    float reach = 0.0f;              // the edge less the distance to the cell's nearest point
    float lo = 0.0f, hi = 0.0f;      // bounds of the share: hi rises for a copy that came in late, lo ends the pair
    float nearest = 0.0f;
    bool skipsDetailed() const { return lo <= 0.0f && (hi <= 0.0f || reach <= 0.0f); }
};
struct TerrainBand {
    std::vector<TerrainBandPair> pairs;
    float edge = 0.0f;   // the zone's edge, units from the eye
    float width = 1.0f;  // the band's, units
};
inline TerrainBand& terrainBand() {
    static TerrainBand s;
    return s;
}
inline TerrainBandPair* terrainBandFind(int x, int z) {
    for (TerrainBandPair& p : terrainBand().pairs)
        if (p.x == x && p.z == z)
            return &p;
    return nullptr;
}
// A chip's model goes (unregisterDisplayObject): its sibling draws whole.
inline void terrainBandForget(std::uint32_t matBlock) {
    std::vector<TerrainBandPair>& v = terrainBand().pairs;
    if (!v.empty())
        v.erase(std::remove_if(
                    v.begin(), v.end(),
                    [matBlock](const TerrainBandPair& p) { return p.chip[0] == matBlock || p.chip[1] == matBlock; }),
                v.end());
}
// The zone's edge this tick for a detailed ring of `detail` cells in a stream of `reach`: as the haze ends 1.5 cells
// inside the stream, so a new row has the same ride to load in. A ring as wide as the stream has no edge.
inline void terrainBandEdge(int detail, int reach, float cell) {
    TerrainBand& b = terrainBand();
    const float want = detail >= reach ? 2.0f * static_cast<float>(reach) * cell
                                       : std::max((static_cast<float>(detail) - 1.5f) * cell, 0.0f);
    b.width = kTerrainBandCells * cell;
    b.edge = want <= b.edge || b.edge <= 0.0f || terrainView().cut || terrainRadius().waiting
                 ? want
                 : std::min(want, b.edge + kTerrainEdgeOut);
}
// One tick of a pair. A time fade (terrain_fade, lod_crossfade) on either copy ends before the share moves.
inline void terrainBandStep(TerrainBandPair& p) {
    const TerrainBand& b = terrainBand();
    float farthest;
    terrainCellDistance(p.x, p.z, p.nearest, farthest);
    const float reach = b.edge - p.nearest;
    if (terrainView().cut || terrainRadius().waiting || !terrainCellSeen(p.x, p.z)) {
        p.reach = reach;
        p.hi = 1.0f;
        p.lo = p.nearest + reach - farthest >= b.width ? 1.0f : 0.0f;
        return;
    }
    for (const std::uint32_t m : p.chip)
        if (terrainFadeStarts().count(m) != 0 || lodXfade().arrivals.count(m) != 0)
            return;
    p.reach = std::max(p.reach, reach);
    p.hi = std::min(p.hi + kTerrainBandStep, 1.0f);
    if (p.lo > 0.0f || p.nearest + p.reach - farthest >= b.width)
        p.lo = std::min(p.lo + kTerrainBandStep, p.hi);
}

// For the renderer, per draw of a chip with material block `matBlock`. A chip in no pair draws as ever (kWhole). Of a
// pair, the picture goes from the plain copy (share 0) to the detailed one (1), where the share is
// max(lo, min(hi, (edge - r) / width)) and r the pixel's distance from the eye; kSkip: no pixel. One view only: in
// split screen no pair is kept.
struct TerrainBandDraw {
    enum Kind { kWhole, kSkip, kIn, kOut } kind = kWhole;
    float edge = 0.0f, width = 1.0f, lo = 0.0f, hi = 1.0f;
};
inline TerrainBandDraw terrainBandDraw(std::uint32_t matBlock) {
    const TerrainBand& b = terrainBand();
    for (const TerrainBandPair& p : b.pairs) {
        if (p.chip[0] != matBlock && p.chip[1] != matBlock)
            continue;
        const bool detailed = p.chip[0] == matBlock;
        TerrainBandDraw d{TerrainBandDraw::kWhole, p.nearest + p.reach, b.width, p.lo, p.hi};
        if (p.skipsDetailed())
            d.kind = detailed ? TerrainBandDraw::kSkip : TerrainBandDraw::kWhole;
        else if (p.lo >= 1.0f)
            d.kind = detailed ? TerrainBandDraw::kWhole : TerrainBandDraw::kSkip;
        else
            d.kind = detailed ? TerrainBandDraw::kIn : TerrainBandDraw::kOut;
        return d;
    }
    return {};
}

}  // namespace kernel::platform
