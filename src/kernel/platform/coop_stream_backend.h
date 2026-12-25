#pragma once
// Split-screen co-op (PC upgrade, setting coop): the world stays loaded where either player is. Both
// streamers run the game's decision for P1's centre (the camera eye, gcGlobalVar+0x340) and for
// P2's (P2's position) and load the union:
// the terrain chips (cameraGridTrackingLoop) keep an entry while either centre keeps it, and the
// area stages (stageSegmentStreamTask) diff one union list, which needs longer stores than the
// PS2's 6-word lists, so they live here while P2 streams.
#include <cstdint>
#include <cstring>
#include "../memory/ps2_memory.h"
#include "coop_view_backend.h"
#include "settings_backend.h"  // coopOn

namespace kernel {
namespace platform {
namespace coop {

inline constexpr int kAreaListCap = 16;  // two 2x2 neighbourhoods plus slack, then the terminator
inline constexpr int kCoveredCap = 8;
inline constexpr int kSegmentVariationCap = 2 * kAreaListCap;

// The segment variation (segmentVariation) picks each chip's slot table. With one value for the
// world, player 1 in the shrine hall (variation 2) streams player 2's area without its colossus, so
// while P2 streams each listed segment keeps the variation it was loaded with, and is loaded with its
// player's: P1's (the cell) or P2's (what P2's area scripts set).
struct SegmentVariation {
    std::int32_t list = 0;  // 0 near, 1 far
    std::int32_t segment = -1;
    std::int32_t variation = 0;
};

struct StreamState {
    // Terrain chips: P2's chip and seamless cell this frame (valid while P2 streams), and the
    // hysteresis cameraGridTrackingLoop keeps in fiber locals for P1.
    bool chipValid = false;
    std::int32_t chip[4] = {0, 0, -1, -1};  // chip x, z, seamless cell x, z
    float prevX = -1.0f, prevZ = -1.0f;
    std::int32_t prevInfo = 0;
    // far_tint: P2's position in grid cells and the PS2's own reach there (r1 + r2 of its chip's zfog pair).
    float eye[2] = {0.0f, 0.0f};
    std::int32_t ps2Reach = 0;
    // Area stages: while `areaUnion` the stores below stand for the PS2 near/far stores
    // (0x40238AC8 / 0x40238AB0) for every reader.
    bool areaUnion = false;
    std::int32_t nearStore[kAreaListCap + 1] = {};
    std::int32_t farStore[kAreaListCap + 1] = {};
    // Each player's own last decision (the "previous list" argument of the decision calls).
    std::int32_t nearPrev[2][kAreaListCap + 1] = {};
    std::int32_t farPrev[2][kAreaListCap + 1] = {};
    // P2's covered list (the PS2 keeps one, at 0x40238B98 with its count at 0x4022D268) and count.
    std::int32_t covered[kCoveredCap + 1] = {};
    std::int32_t coveredCount = 0;
    // While the stores are united: whether P2 streams this pass, P2's variation (-1 until set) and
    // the variation each listed segment was loaded with.
    bool p2Streams = false;
    std::int32_t p2Variation = -1;
    SegmentVariation loaded[kSegmentVariationCap];
    int loadedCount = 0;
};

inline StreamState& stream() {
    static StreamState s;
    return s;
}

// P2's {chip x, chip z, cell x, cell z} for the chip union, or null when only P1 streams.
inline const std::int32_t* chipCentre() {
    const StreamState& s = stream();
    return s.chipValid ? s.chip : nullptr;
}

// far_tint: the far mark's centre (grid cells) and reach for the half this frame renders. P1's ring
// (cameraGridTrackingLoop's stream eye and reach) marks P2's whole view as past the reach when P2 is
// away, so the glare covers P2's half; P2's frame takes P2's own while P2 streams.
inline void farMarkCentre(const float* p1Pos, int p1Reach, float* pos, int& reach) {
    const StreamState& s = stream();
    const ViewState& v = view();
    const bool p2 = v.split && v.player == 1 && s.chipValid && s.ps2Reach > 0;
    pos[0] = p2 ? s.eye[0] : p1Pos[0];
    pos[1] = p2 ? s.eye[1] : p1Pos[1];
    reach = p2 ? s.ps2Reach : p1Reach;
}

inline void fillList(std::int32_t* list, int n) {
    for (int i = 0; i < n; ++i)
        list[i] = -1;
}

inline int listLength(const std::int32_t* list, int cap) {
    int n = 0;
    while (n < cap && list[n] >= 0)
        ++n;
    return n;
}

inline bool listHas(const std::int32_t* list, int cap, std::int32_t v) {
    for (int i = 0; i < cap && list[i] >= 0; ++i)
        if (list[i] == v)
            return true;
    return false;
}

// The area store a reader walks: the union store while P2 streams, else the PS2 cell.
inline std::int32_t* areaStore(int which, std::int32_t* ps2) {
    StreamState& s = stream();
    return s.areaUnion ? (which == 0 ? s.nearStore : s.farStore) : ps2;
}

// The two centres' chips do not fit the garbage partition above terrain_far 2 (measured at Valus with
// P2 in the shrine: terrain_detail 2 / terrain_far 2 keeps 10.3 MB free, terrain_far 4 runs it out),
// so while P2 streams the chip pass widens by at most 2 cells.
inline constexpr int kCoopTerrainFarCap = 2;
inline int streamFarCells() {
    const int far = terrainFarCells();
    return stream().chipValid && far > kCoopTerrainFarCap ? kCoopTerrainFarCap : far;
}

inline std::int32_t& variationCell() {
    return reinterpret_cast<std::int32_t&>(segmentVariation());
}

inline int findLoadedVariation(int list, std::int32_t segment) {
    const StreamState& s = stream();
    for (int i = 0; i < s.loadedCount; ++i)
        if (s.loaded[i].list == list && s.loaded[i].segment == segment)
            return i;
    return -1;
}

// The variation `segment` of the near (0) or far (1) list was loaded with: the cell when the stores
// are not united or the segment has no record.
inline std::int32_t loadedVariation(int list, std::int32_t segment) {
    const StreamState& s = stream();
    const int i = s.areaUnion ? findLoadedVariation(list, segment) : -1;
    return i >= 0 ? s.loaded[i].variation : variationCell();
}

inline void noteLoadedVariation(int list, std::int32_t segment, std::int32_t variation) {
    StreamState& s = stream();
    int i = findLoadedVariation(list, segment);
    if (i < 0 && s.loadedCount < kSegmentVariationCap)
        i = s.loadedCount++;
    if (i >= 0)
        s.loaded[i] = {list, segment, variation};
}

inline void forgetLoadedVariation(int list, std::int32_t segment) {
    StreamState& s = stream();
    const int i = findLoadedVariation(list, segment);
    if (i >= 0)
        s.loaded[i] = s.loaded[--s.loadedCount];
}

// The cell holds `variation` while the scope lives (a segment's load, unload or decision).
struct VariationScope {
    std::int32_t saved;
    explicit VariationScope(std::int32_t variation) : saved(variationCell()) { variationCell() = variation; }
    ~VariationScope() { variationCell() = saved; }
    VariationScope(const VariationScope&) = delete;
    VariationScope& operator=(const VariationScope&) = delete;
};

// P1's previous near list, the decision's own argument: the PS2 store with one centre.
inline std::int32_t* areaPrev(std::int32_t* ps2) {
    StreamState& s = stream();
    return s.areaUnion ? s.nearPrev[0] : ps2;
}

}  // namespace coop
}  // namespace platform
}  // namespace kernel
