#pragma once
// Terrain Distance above 0 (PC upgrade, no PS2 equivalent; playtest #98): the stone arches of the long bridge behind
// the shrine are laid out by stages the PS2 streams in only with the 150-unit segments beside them, in view. Outside
// the shrine (segment variation 0) the stream keeps the segment with the first 28 in its near list while any of them
// can show in front of the haze. The rest of what it lays out, the shrine's outer walls among it, stays undrawn until
// the game's own list has a segment that lays it out.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/coop_stream_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/platform/terrain_radius_backend.h"
#include "../boot/gc_global_var_struct.h"
#include "../path/isys_path_obj_struct.h"
#include "stage_align_param_struct.h"
#include "stage_data_struct.h"
#include "stage_layout_info_struct.h"
#include "stage_layout_struct.h"

inline int32_t getSegmentIndexFromCoords(int, int x, int z);  // stage/segment_variation_swap.h

namespace gamecore {

inline constexpr int kBridgeArchesStage = 372;    // the segment's sub-stage in variation 0
inline constexpr int32_t kBridgeArchesArea = 45;  // the shrine's square

struct BridgeArches {
    bool early = false;                 // the stage is laid out, or still leaving, for our entry alone
    bool south = false, north = false;  // the game's own list has segments of the shrine's square on that side
    bool alone = false;                 // the square was last kept for our entry, with none of the game's own
    std::uint32_t frame = 0xFFFFFFFFu;  // the frame `hidden` is for
    int count = 0;
    std::uint32_t hidden[24] = {};
};
// Name invented: not in the binary
inline BridgeArches& bridgeArches() {
    static BridgeArches s;
    return s;
}

// Adds the segment to nearList (computeStageGridNeighbors' output, at most 4 entries and a negative one); prevList is
// the list in force.
// Name invented: not in the binary
inline void bridgeArchesNear(int32_t* nearList, int32_t* prevList) {
    constexpr int32_t kWorldStage = 1;  // curStage of the open world
    // Inside the segment: the arches from z -438 to -1181, and the shrine's outer walls.
    constexpr float kSegmentX = -225.0f, kSegmentZ = -525.0f;
    constexpr float kMinX = -460.0f, kMaxX = -140.0f, kMinZ = -1181.0f, kMaxZ = -150.0f;  // the box of its models
    constexpr int32_t kBridgeArea = 35;                         // its own stage, 346, lays the same arches out
    constexpr int32_t kSlot = 1, kNorthSlots = 8;               // ours in the square; from 8 on, stages 374 and 375
    constexpr float kLoadAhead = 100.0f, kKeepBehind = 100.0f;  // units past the haze
    constexpr int kStoreCopy = 5;                               // words computeListDiffCallbacks copies to prevList
    // The garbage partition's largest free block it is taken above and let go below; its sheets take up to 2 MB.
    constexpr uint32_t kTakeAbove = ::kernel::platform::kTerrainDetailKeep, kKeepAbove = 2000000u;
    BridgeArches& b = bridgeArches();
    auto area = [](int32_t s) { return (s >> kStageSegAreaShift) & kStageSegAreaMask; };
    auto slot = [](int32_t s) { return s & kStageSegSlotMask; };
    auto ours = [&](int32_t s) { return area(s) == kBridgeArchesArea && slot(s) == kSlot; };
    bool listed = false, bridge = false, bridgeBefore = false, held = false;
    const bool southBefore = b.south, northBefore = b.north;
    b.south = b.north = false;
    int n = 0;
    for (; nearList[n] >= 0; ++n) {
        listed |= ours(nearList[n]);
        bridge |= area(nearList[n]) == kBridgeArea;
        if (area(nearList[n]) == kBridgeArchesArea)
            (slot(nearList[n]) < kNorthSlots ? b.south : b.north) = true;
    }
    for (const int32_t* p = prevList; *p >= 0; ++p) {
        held |= ours(*p);
        bridgeBefore |= area(*p) == kBridgeArea;
    }
    if (b.south || b.north)
        b.alone = false;
    if (b.early && !held) {
        const uint32_t* const sd = gcGetStageData(kBridgeArchesStage);
        b.early = sd != nullptr && reinterpret_cast<const StageData*>(sd)->refCount != 0;
    }
    if (b.early && ((b.south && !southBefore) || (b.north && !northBefore)))
        ::kernel::platform::sceneryFadeArm();  // what was undrawn fades in
    if (listed) {
        b.early = false;
        return;
    }
    const GcGlobalVar* const gc = gcGlobal();
    if (::kernel::platform::terrainFarCells() <= 0 || ::kernel::platform::coopOn() || gc->curStage != kWorldStage ||
        ::segmentVariation() != 0 || n >= kStoreCopy)
        return;
    if (bridge && !b.south && !b.north && (bridgeBefore || !held))
        return;
    const ::kernel::platform::TerrainRadius& r = ::kernel::platform::terrainRadius();
    if (r.end > 0.0f) {
        const ::kernel::platform::TerrainView& v = ::kernel::platform::terrainView();
        const float tx = v.tx * ::kernel::platform::kTerrainViewWiden,
                    ty = v.ty * ::kernel::platform::kTerrainViewWiden;
        const float reach = r.end * std::sqrt(1.0f + tx * tx + ty * ty) + kLoadAhead + (held ? kKeepBehind : 0.0f);
        const float dx = std::max({gc->cameraPos[0] - kMaxX, kMinX - gc->cameraPos[0], 0.0f});
        const float dz = std::max({gc->cameraPos[2] - kMaxZ, kMinZ - gc->cameraPos[2], 0.0f});
        if (dx * dx + dz * dz > reach * reach)
            return;
    } else if (!held) {
        return;  // no haze in force (a film, a closed area): what is held stays
    }
    uint32_t freeBytes = 0, largest = 0;
    ::kernel::platform::terrainGarbageFree(freeBytes, largest);
    if (largest < (held ? kKeepAbove : kTakeAbove))
        return;
    const StageAlignParam* const info = reinterpret_cast<const StageAlignParam*>(
        static_cast<std::uintptr_t>(static_cast<uint32_t>(::stageManagerState())));
    if (info->subDivX <= 0 || info->subDivZ <= 0)
        return;
    const float stepX = info->chipWidth / static_cast<float>(info->subDivX);
    const float stepZ = info->chipHeight / static_cast<float>(info->subDivZ);
    const int32_t seg = getSegmentIndexFromCoords(
        0, static_cast<int32_t>((info->chipWidth * static_cast<float>(info->chipCountX) * 0.5f - kSegmentX) / stepX),
        static_cast<int32_t>((info->chipHeight * static_cast<float>(info->chipCountZ) * 0.5f + kSegmentZ) / stepZ));
    if (seg < 0)
        return;
    if (!held)
        b.early = true;
    b.alone = !b.south && !b.north;
    nearList[n] = seg;
    nearList[n + 1] = -1;
    prevList[kStoreCopy] = -1;  // the copy of a full list has no end mark; nothing else uses the word
}

// Whether updatePathInfo leaves path object `obj` out: the shrine square's, laid out for our entry alone. A row of its
// table holds the 4 areas the game's near list can have.
// Name invented: not in the binary
inline bool bridgeArchesPath(const ISysPathObj* obj) {
    BridgeArches& b = bridgeArches();
    if (::kernel::platform::coop::stream().areaUnion)
        b.alone = false;  // each player's own list, without our entry, picks the path objects (coop_path_backend.h)
    return b.alone && obj->pathInfo38.pathData->areaType == kBridgeArchesArea;
}

// Whether layout object `obj` is one the stage laid out ahead of the game: all of its rows' objects but, where the
// game's list has the square's north side, the lower walls. The arches are made by a row's script, not rows.
// Name invented: not in the binary
inline bool bridgeArchesHides(std::uint32_t obj) {
    using ::kernel::ps2mem::ps2ptr;
    BridgeArches& b = bridgeArches();
    if (!b.early || b.south)
        return false;
    const std::uint32_t now = ::kernel::platform::terrainFadeFrame();
    if (b.frame != now) {
        constexpr char kLowerWalls[] = "HOME_EXTERIOR";
        b.frame = now;
        b.count = 0;
        // A back reference's sheet header, 0 while unresolved, and the record it names.
        auto sheet = [](std::uint32_t at) -> std::uint32_t {
            const ::kernel::ps2mem::BackRef<void> ref = *ps2ptr<::kernel::ps2mem::BackRef<void>>(at);
            const std::uint32_t h = ref.back() != 0 ? *ps2ptr<std::uint32_t>(at - ref.back()) : 0u;
            return h == static_cast<std::uint32_t>(DldSysUndefSymbol) ? 0u : h;
        };
        auto record = [&sheet](std::uint32_t at) -> std::uint32_t {
            const std::uint32_t base = sheet(at);
            if (base == 0)
                return 0;
            const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(base);
            return h->dataAdrs + ps2ptr<::kernel::ps2mem::BackRef<void>>(at)->index() * h->type->recordSize;
        };
        const uint32_t* const sd = gcGetStageData(kBridgeArchesStage);
        if (sd == nullptr || reinterpret_cast<const StageData*>(sd)->refCount == 0)
            return false;
        const std::uint32_t layout = record(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(sd)) +
                                            static_cast<std::uint32_t>(offsetof(StageData, layoutRef)));
        const std::uint32_t rows = layout != 0 ? sheet(layout) : 0u;
        if (rows == 0)
            return false;
        const std::uint32_t first = record(layout);
        for (std::uint32_t i = 0; i < ps2ptr<::kernel::SheetHeader>(rows)->count && b.count < 24; ++i) {
            const std::uint32_t at = first + i * static_cast<std::uint32_t>(sizeof(StageLayout));
            const std::uint32_t made = ps2ptr<StageLayout>(at)->loadedObj;
            const std::uint32_t def = sheet(at + static_cast<std::uint32_t>(offsetof(StageLayout, gameObjectRef)));
            const std::uint32_t name = def != 0 ? ps2ptr<::kernel::SheetHeader>(def)->name : 0u;
            if (made == 0 || (b.north && name >= 0x10000u && ::kernel::ps2mem::isMapped(name, sizeof kLowerWalls) &&
                              std::memcmp(ps2ptr<const char>(name), kLowerWalls, sizeof kLowerWalls) == 0))
                continue;
            b.hidden[b.count++] = made;
        }
    }
    return std::find(b.hidden, b.hidden + b.count, obj) != b.hidden + b.count;
}

}  // namespace gamecore
