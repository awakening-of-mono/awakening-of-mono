// Co-op streaming (PC upgrade, setting coop; no PS2 equivalent): both streamers run the game's own
// decision for P2's centre as well as P1's and keep the union loaded; and the AOM_DIAG_COOPSTREAM probe.
#pragma once
#include "../../gamecore/boot/gc_global_var_struct.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <SDL.h>
#include <cstring>
#include "../../kernel/platform/coop_stream_backend.h"
#include "../../gamecore/stage/stage_context_struct.h"
#include "../../gamecore/stage/load_area_group_data_struct.h"
#include "../../gamecore/stage/seamless_stage_decls.h"
#include "../../gamecore/stage/seamless_stage_env_struct.h"
#include "../../manager/camera/camera_obj_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

inline void processGridAreaWithTileTypes(int centerChipX, int centerChipZ, int chipX, int chipZ);  // 0x4011D858
inline void computeListDiffCallbacks(std::int32_t* prevList, std::int32_t* curList, void (*onAdded)(std::int32_t),
                                     void (*onRemoved)(std::int32_t), bool removeFirst);  // 0x401273F0
inline void threadedDispatchCall(std::int32_t segment);                                   // 0x40129C30
inline void stageGridCoordClamp(std::int32_t outList, std::int32_t srcList);              // 0x401276E8
inline void loadStageSegments4Slot(std::uint32_t segment);
inline void unloadStageSegments3Slot(std::uint32_t segment);
inline void unloadStageSegments(std::uint32_t segment);
inline int32_t getSegmentIndexFromCoords(int, int x, int z);  // stage/segment_variation_swap.h

namespace kernel {
inline void GetQuaternionByDegEulerYXZ(float* q, float xDeg, float yDeg, float zDeg);  // kernel/math/quaternion.h
}

namespace gamecore {

inline void computeStageGridNeighbors(std::int32_t* outList, std::int32_t* srcList);  // 0x40124C98
inline void setupEntityStageStreaming(std::int32_t segment);                          // 0x40129CA8
inline void loadStageSegments1Slot(std::int32_t segment);                             // 0x40123E40
inline void unloadStageSegments1Slot(std::int32_t segment);                           // 0x40124030
inline void extractGridCellTiles(std::uint32_t centerChipX, std::uint32_t centerChipZ, int chipX, int chipZ);
inline void loadStageSegments3Slot(std::uint32_t segment);
inline void scrRun();

inline void getStageChipID(float* pos, int* outChipX, int* outChipZ);  // stage/stage_area_queries.h
inline std::int32_t GAMEUTIL_get_player_obj();                         // game_util/gameutil_queries.h

namespace coop_stream_detail {

using ::kernel::ps2mem::ps2ptr;

inline constexpr std::uint32_t kCentre =
    (cell::gamecore::gcGlobalVar +
     offsetof(::gamecore::GcGlobalVar, cameraPos));  // gcGlobalVar+0x340, the streaming centre (eye)
inline constexpr std::uint32_t kCovered =
    cell::gamecore::stageCoveredChipList;  // computeStageGridNeighbors' covered list
inline constexpr std::uint32_t kCoveredN = cell::gamecore::stageGridCoveredCount;  // and its count
inline constexpr std::uint32_t kNearStore = cell::gamecore::stageNearAreaStore;
inline constexpr std::uint32_t kFarStore = cell::gamecore::stageFarAreaStore;
inline constexpr int kFarWords = 8;
inline constexpr int kDiffCap = 8;  // computeListDiffCallbacks collects the additions in 8 words

// The far decision (stageGridCoordClamp) takes PS2 addresses: P1's previous far list, P2's far
// output (its hysteresis reads the previous result there) and P2's previous far list.
inline std::int32_t* farLists() {
    static const std::uintptr_t s = [] {
        const std::uintptr_t p = ::kernel::ps2mem::createPartition(3 * kFarWords * 4, 0x10);
        ::kernel::platform::coop::fillList(reinterpret_cast<std::int32_t*>(p), 3 * kFarWords);
        return p;
    }();
    return reinterpret_cast<std::int32_t*>(s);
}
inline std::int32_t* p1FarPrev() {
    return farLists();
}
inline std::int32_t* p2FarOut() {
    return farLists() + kFarWords;
}
inline std::int32_t* p2FarPrev() {
    return farLists() + 2 * kFarWords;
}
inline std::int32_t addr(const std::int32_t* p) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p)));
}

inline const float* objectPosition(std::uint32_t obj) {
    if (obj == 0)
        return nullptr;
    const std::uint32_t lc = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<std::uint8_t>(obj))));
    ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
    if (lc == 0 || lcObj->posPtr.addr == 0)
        return nullptr;
    return ps2ptr<float>(lcObj->posPtr.addr);
}

// P2's streaming centre: P2's position while P2 is registered. Not P2's camera eye, the analogue of
// P1's centre: after a seamless re-seat of P1 that eye followed P1 for over 1000 frames (the
// measurement in the design doc), which would unload P2's surroundings.
inline bool p2Centre(float* out) {
    namespace C = ::kernel::platform::coop;
    // Online every machine streams around its own player only.
    if (!::kernel::platform::coopOn() || C::playerObject(1) == 0 || C::isRemote(1))
        return false;
    const float* p = objectPosition(C::playerObject(1));
    if (p == nullptr)
        return false;
    out[0] = p[0], out[1] = p[1], out[2] = p[2], out[3] = 1.0f;
    return true;
}

inline void copyList(std::int32_t* dst, const std::int32_t* src, int cap) {
    int i = 0;
    for (; i < cap && src[i] >= 0; ++i)
        dst[i] = src[i];
    dst[i] = -1;
}

// A in-place union: `dst` (terminated, room for cap + 1) gains src's entries it lacks.
inline void unite(std::int32_t* dst, const std::int32_t* src, int cap) {
    int n = ::kernel::platform::coop::listLength(dst, cap);
    for (int i = 0; src[i] >= 0 && n < cap; ++i)
        if (!::kernel::platform::coop::listHas(dst, cap, src[i])) {
            dst[n++] = src[i];
            dst[n] = -1;
        }
}

// The segment record's flag word, resolved as computeStageGridNeighbors resolves it.
inline std::uint32_t segmentFlagCell(std::int32_t seg) {
    const std::uint32_t ref =
        static_cast<std::uint32_t>(reinterpret_cast<std::int32_t&>(stageLayoutData())) +
        static_cast<std::uint32_t>((seg >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask) * 0x9Cu +
        8u;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
    if (base == 0 || base == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol))
        return 0;
    const std::uint32_t rec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                              tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    return rec +
           static_cast<std::uint32_t>((static_cast<std::int32_t>(static_cast<std::uint32_t>(seg) << 27) >> 27) * 0x3C) +
           4u;
}

inline void setCovered(std::int32_t seg, bool on) {
    if (const std::uint32_t f = segmentFlagCell(seg)) {
        const std::uint32_t w = *ps2ptr<std::uint32_t>(f);
        *ps2ptr<std::uint32_t>(f) = on ? (w | 2u) : (w & ~2u);
    }
}

// Runs `decide` with P2's centre as the streaming centre and P2's covered list in the PS2 cells, then
// gives both back to P1 and sets the covered flag of every P1 entry again (P2's pass clears the
// flags of P2's previous list, which can hold P1's).
template <typename F> inline void asPlayer2(const float* eye, F&& decide) {
    namespace C = ::kernel::platform::coop;
    C::StreamState& st = C::stream();
    alignas(16) float centre[4];
    std::memcpy(centre, ps2ptr<float>(kCentre), 16);
    std::int32_t p1Cov[C::kCoveredCap + 1];
    copyList(p1Cov, ps2ptr<std::int32_t>(kCovered), C::kCoveredCap);
    const std::int32_t p1Count = *ps2ptr<std::int32_t>(kCoveredN);
    copyList(ps2ptr<std::int32_t>(kCovered), st.covered, C::kCoveredCap);
    *ps2ptr<std::int32_t>(kCoveredN) = st.coveredCount;
    ps2ptr<float>(kCentre)[0] = eye[0];
    ps2ptr<float>(kCentre)[2] = eye[2];
    {
        const C::VariationScope variation(st.p2Variation >= 0 ? st.p2Variation : C::variationCell());
        decide();
    }
    std::memcpy(ps2ptr<float>(kCentre), centre, 16);
    copyList(st.covered, ps2ptr<std::int32_t>(kCovered), C::kCoveredCap);
    st.coveredCount = *ps2ptr<std::int32_t>(kCoveredN);
    copyList(ps2ptr<std::int32_t>(kCovered), p1Cov, C::kCoveredCap);
    *ps2ptr<std::int32_t>(kCoveredN) = p1Count;
    for (std::int32_t i = 0; i < p1Count && i < C::kCoveredCap; ++i)
        setCovered(p1Cov[i], true);
}

inline const std::int32_t* playerList(int list, int player) {
    namespace C = ::kernel::platform::coop;
    C::StreamState& st = C::stream();
    if (list == 0)
        return st.nearPrev[player];
    return player == 0 ? p1FarPrev() : p2FarOut();
}

// The variation a listed segment is to hold: its player's (P1's is `p1Variation`, P2's what P2's
// area scripts set). A segment both players list keeps what it holds when that is either player's.
inline std::int32_t wantedVariation(int list, std::int32_t seg, std::int32_t p1Variation) {
    namespace C = ::kernel::platform::coop;
    const C::StreamState& st = C::stream();
    const std::int32_t p2Variation = st.p2Variation;
    if (!st.p2Streams || p2Variation < 0 || p2Variation == p1Variation)
        return p1Variation;
    const bool p1 = C::listHas(playerList(list, 0), C::kAreaListCap, seg);
    const bool p2 = C::listHas(playerList(list, 1), C::kAreaListCap, seg);
    if (p2 && !p1)
        return p2Variation;
    if (p1 && p2) {
        const int i = C::findLoadedVariation(list, seg);
        if (i >= 0 && (st.loaded[i].variation == p1Variation || st.loaded[i].variation == p2Variation))
            return st.loaded[i].variation;
    }
    return p1Variation;
}

// The union diff's callbacks: a segment loads with its player's variation and unloads with the one
// it was loaded with.
inline void addNear(std::int32_t seg) {
    namespace C = ::kernel::platform::coop;
    const std::int32_t v = wantedVariation(0, seg, C::variationCell());
    {
        const C::VariationScope scope(v);
        ::threadedDispatchCall(seg);
    }
    C::noteLoadedVariation(0, seg, v);
}
inline void removeNear(std::int32_t seg) {
    namespace C = ::kernel::platform::coop;
    {
        const C::VariationScope scope(C::loadedVariation(0, seg));
        ::gamecore::setupEntityStageStreaming(seg);
    }
    C::forgetLoadedVariation(0, seg);
}
inline void addFar(std::int32_t seg) {
    namespace C = ::kernel::platform::coop;
    const std::int32_t v = wantedVariation(1, seg, C::variationCell());
    {
        const C::VariationScope scope(v);
        ::gamecore::loadStageSegments1Slot(seg);
    }
    C::noteLoadedVariation(1, seg, v);
}
inline void removeFar(std::int32_t seg) {
    namespace C = ::kernel::platform::coop;
    {
        const C::VariationScope scope(C::loadedVariation(1, seg));
        ::gamecore::unloadStageSegments1Slot(seg);
    }
    C::forgetLoadedVariation(1, seg);
}

// segmentVariationSwapTask's two passes for the listed segments that do not hold the variation they
// are to hold: the new variation's slots load, the script threads run, the old ones release, so a
// stage both variations hold never reaches a zero count. Runs on a script thread (it yields).
inline void reconcileVariations(std::int32_t p1Variation) {
    namespace C = ::kernel::platform::coop;
    C::StreamState& st = C::stream();
    struct Change {
        int list;
        std::int32_t seg, from, to;
    } changes[C::kSegmentVariationCap];
    int n = 0;
    for (int list = 0; list < 2; ++list) {
        const std::int32_t* store = list == 0 ? st.nearStore : st.farStore;
        for (int i = 0; i < C::kAreaListCap && store[i] >= 0 && n < C::kSegmentVariationCap; ++i) {
            const std::int32_t from = C::loadedVariation(list, store[i]);
            const std::int32_t to = wantedVariation(list, store[i], p1Variation);
            if (from != to)
                changes[n++] = {list, store[i], from, to};
        }
    }
    if (n == 0)
        return;
    for (int i = 0; i < n; ++i) {
        const C::VariationScope scope(changes[i].to);
        if (changes[i].list == 0) {
            ::loadStageSegments4Slot(static_cast<std::uint32_t>(changes[i].seg));
            ::gamecore::loadStageSegments3Slot(static_cast<std::uint32_t>(changes[i].seg));
        } else {
            ::gamecore::loadStageSegments1Slot(changes[i].seg);
        }
    }
    ::gamecore::scrRun();
    for (int i = 0; i < n; ++i) {
        {
            const C::VariationScope scope(changes[i].from);
            if (changes[i].list == 0) {
                ::unloadStageSegments3Slot(static_cast<std::uint32_t>(changes[i].seg));
                ::unloadStageSegments(static_cast<std::uint32_t>(changes[i].seg));
            } else {
                ::gamecore::unloadStageSegments1Slot(changes[i].seg);
            }
        }
        C::noteLoadedVariation(changes[i].list, changes[i].seg, changes[i].to);
        SDL_Log("[coop-stream] segment %d (%s) variation %d -> %d", changes[i].seg >> 15,
                changes[i].list == 0 ? "near" : "far", changes[i].from, changes[i].to);
    }
}

// reconcileVariations from the stream task, holding the swap task off as the swap holds the stream.
inline void reconcileFromStream() {
    std::int32_t* const ready = &segmentStreamReady();
    const std::int32_t was = *ready;
    *ready = 0;
    reconcileVariations(::kernel::platform::coop::variationCell());
    *ready = was;
}

// HOST CHOICE: stream passes P2 may stand in a cell with no near-area segment before the stuck line is logged.
inline constexpr int kStuckAreaPasses = 300;

// One [coop] line per stuck stretch: P2's cell resolves to no segment under P2's variation, so P2's near list
// keeps the last cell's areas and P2 meets the edge of their collision.
inline void noteP2AreaLookup(const float* eye) {
    namespace C = ::kernel::platform::coop;
    static int passes = 0;
    const C::StreamState& st = C::stream();
    const std::uint32_t info = static_cast<std::uint32_t>(reinterpret_cast<std::int32_t&>(stageManagerState()));
    if (info == 0)
        return;
    const ::gamecore::StageManagerStateRec* const sm = ps2ptr<const ::gamecore::StageManagerStateRec>(info);
    const float chipW = sm->chipWidth, chipH = sm->chipHeight;
    const std::int32_t stepX = static_cast<std::int32_t>(::vu0::ps2_div(chipW, static_cast<float>(sm->chipDivX)));
    const std::int32_t stepZ = static_cast<std::int32_t>(::vu0::ps2_div(chipH, static_cast<float>(sm->chipDivZ)));
    if (stepX == 0 || stepZ == 0)
        return;
    const std::int32_t cx = static_cast<std::int32_t>(chipW * static_cast<float>(sm->chipsX) * 0.5f - eye[0]) / stepX;
    const std::int32_t cz = static_cast<std::int32_t>(eye[2] + chipH * static_cast<float>(sm->chipsY) * 0.5f) / stepZ;
    const std::int32_t variation = st.p2Variation >= 0 ? st.p2Variation : C::variationCell();
    std::int32_t seg;
    {
        const C::VariationScope scope(variation);
        seg = ::getSegmentIndexFromCoords(0, cx, cz);
    }
    if (seg >= 0) {
        passes = 0;
        return;
    }
    if (++passes == kStuckAreaPasses)
        SDL_Log("[coop] player 2's cell %d,%d at (%.1f, %.1f) has had no near area under variation %d (P1's %d) for "
                "%d passes; its near list keeps %d %d",
                cx, cz, eye[0], eye[2], variation, C::variationCell(), kStuckAreaPasses, st.nearPrev[1][0] >> 15,
                st.nearPrev[1][1] >> 15);
}

}  // namespace coop_stream_detail

// segmentVariationSwapTask, once the stream is idle: while the stores are united, P1's new variation
// reaches the segments P1 holds and P2's keep theirs (false: not handled, the task runs its own).
inline bool aom_coopSegmentVariationSwap(std::int32_t variation) {
    namespace C = ::kernel::platform::coop;
    if (!C::stream().areaUnion)
        return false;
    using ::kernel::ps2mem::ps2ptr;
    std::int32_t* const ready = &segmentStreamReady();
    std::int32_t* const busy = &segmentVariationSwapBusy();
    *ready = 0;
    *busy = 1;
    SDL_Log("[coop-stream] player 1's variation %d -> %d", C::variationCell(), variation);
    coop_stream_detail::reconcileVariations(variation);
    C::variationCell() = variation;
    *busy = 0;
    *ready = 1;
    return true;
}

// The event scripts' pass for player 2 reached a segment-variation record (link/bridges/coop_hints.h).
inline void aom_coopNotePlayer2Variation(std::int32_t variation) {
    namespace C = ::kernel::platform::coop;
    C::StreamState& st = C::stream();
    if (!st.areaUnion || st.p2Variation == variation)
        return;
    SDL_Log("[coop-stream] player 2's variation %d -> %d", st.p2Variation, variation);
    st.p2Variation = variation;
}

// cameraGridTrackingLoop, before P1's tile pass: the same pass for P2's centre, with P2's own
// crossing hysteresis. Loading only; deactivateStaleSeamlessStageEntries (P1's pass) keeps what
// either centre keeps.
inline void aom_coopStreamChips() {
    namespace C = ::kernel::platform::coop;
    using ::kernel::ps2mem::ps2ptr;
    C::StreamState& st = C::stream();
    alignas(16) float eye[4];
    if (!coop_stream_detail::p2Centre(eye) || seamlessStageEnv()->isSeamlessStage == 0) {
        st.chipValid = false;
        st.prevX = st.prevZ = -1.0f;
        st.prevInfo = 0;
        return;
    }
    int32_t chip[2];
    getStageChipID(eye, &chip[0], &chip[1]);
    const float fx = ::vu0::ps2_div((-eye[0] - ::stageOriginWorldX()), ::stageChipSizeX());
    const float fz = ::vu0::ps2_div((-eye[2] - ::stageOriginWorldZ()), ::stageChipSizeZ());
    const int32_t cx = static_cast<int32_t>(fx), cz = static_cast<int32_t>(fz);
    if (!(cx >= 0 && cx < ::stageChipCountX() && cz >= 0 && cz < ::stageChipCountZ())) {
        st.chipValid = false;
        return;
    }
    const int32_t cell = cz * ::stageChipCountX() + cx;
    const int32_t info = ps2ptr<const ::gamecore::SeamlessStageChip>(static_cast<uint32_t>(::stageChipTable()) +
                                                                     static_cast<uint32_t>(cell * 0x18))
                             ->areaGroup;
    const int32_t type =
        (info != 0) ? ps2ptr<const ::gamecore::LoadAreaGroupData>(static_cast<uint32_t>(info))->tileType : 0;
    st.chip[0] = chip[0];
    st.chip[1] = chip[1];
    st.chip[2] = cx;
    st.chip[3] = cz;
    st.chipValid = true;
    st.eye[0] = fx;
    st.eye[1] = fz;
    // The zfog chip pair cameraGridTrackingLoop takes for P1's centre, here for P2's.
    if (type >= 1 && type <= 4)
        st.ps2Reach = ps2ptr<const ::gamecore::LoadAreaGroupData>(static_cast<uint32_t>(info))->highModelDispDist +
                      ps2ptr<const ::gamecore::LoadAreaGroupData>(static_cast<uint32_t>(info))->middleModelDispDist;
    else if (type == 0 || type == 5)
        st.ps2Reach = seamlessHighModelDispDistDefault() + seamlessMiddleModelDispDistDefault();

    const float baseX = static_cast<float>(cx), baseZ = static_cast<float>(cz);
    const float prevRelX = st.prevX - baseX, curX = fx - baseX;
    const float prevRelZ = st.prevZ - baseZ, curZ = fz - baseZ;
    const bool crossX = (curX < 0.42f && 0.42f <= prevRelX) || (0.58f < curX && prevRelX <= 0.58f);
    const bool crossZ = (curZ < 0.42f && 0.42f <= prevRelZ) || (0.58f < curZ && prevRelZ <= 0.58f);
    const bool again = seamlessReloadRequest() != 0 || info != st.prevInfo || crossX || crossZ;
    if (seamlessStageManagerPaused() == 0 && again) {
        if (type == 5)
            extractGridCellTiles(static_cast<uint32_t>(chip[0]), static_cast<uint32_t>(chip[1]), cx, cz);
        else
            ::processGridAreaWithTileTypes(chip[0], chip[1], cx, cz);
    }
    st.prevX = fx;
    st.prevZ = fz;
    st.prevInfo = info;
}

// stageSegmentStreamTask's near and far passes while P2 streams (false: not handled, the task
// runs its own). Each player's decision runs with that player's previous lists; one diff of the
// union list loads and unloads, so a segment both need loads once.
inline bool aom_coopStreamAreas(std::int32_t* nearList, std::int32_t* farList) {
    namespace C = ::kernel::platform::coop;
    namespace D = coop_stream_detail;
    using ::kernel::ps2mem::ps2ptr;
    C::StreamState& st = C::stream();
    alignas(16) float eye[4];
    const bool p2 = coop_stream_detail::p2Centre(eye);
    if (!p2 && !st.areaUnion)
        return false;
    if (!st.areaUnion) {
        D::copyList(st.nearStore, ps2ptr<std::int32_t>(D::kNearStore), 5);
        D::copyList(st.farStore, ps2ptr<std::int32_t>(D::kFarStore), 5);
        D::copyList(st.nearPrev[0], st.nearStore, C::kAreaListCap);
        D::copyList(D::p1FarPrev(), st.farStore, D::kFarWords - 1);
        C::fillList(st.nearPrev[1], C::kAreaListCap + 1);
        C::fillList(D::p2FarOut(), D::kFarWords);
        C::fillList(D::p2FarPrev(), D::kFarWords);
        C::fillList(st.covered, C::kCoveredCap + 1);
        st.coveredCount = 0;
        st.loadedCount = 0;
        for (int list = 0; list < 2; ++list)
            for (int i = 0; i < C::kAreaListCap; ++i) {
                const std::int32_t seg = (list == 0 ? st.nearStore : st.farStore)[i];
                if (seg < 0)
                    break;
                C::noteLoadedVariation(list, seg, C::variationCell());
            }
        st.p2Variation = C::variationCell();
        st.areaUnion = true;
        SDL_Log("[coop-stream] area lists united (P2 streams)");
    }
    st.p2Streams = p2;

    std::int32_t nearUnion[C::kAreaListCap + 1];
    ::gamecore::computeStageGridNeighbors(nearList, st.nearPrev[0]);
    D::copyList(st.nearPrev[0], nearList, 7);
    D::copyList(nearUnion, nearList, 7);
    if (p2) {
        D::asPlayer2(eye, [&] { ::gamecore::computeStageGridNeighbors(st.nearPrev[1], st.nearPrev[1]); });
        D::unite(nearUnion, st.nearPrev[1], D::kDiffCap);
        D::noteP2AreaLookup(eye);
    }
#if AOM_DEBUG_TOOLS
    if (AOM_DBG_ON(DiagCoopstream)) {
        static std::int32_t s_last[C::kAreaListCap + 1] = {-2};
        bool same = true;
        for (int i = 0; i <= C::kAreaListCap && same; ++i) {
            same = s_last[i] == nearUnion[i] || (s_last[i] < 0 && nearUnion[i] < 0);
            if (nearUnion[i] < 0)
                break;
        }
        if (!same || C::listLength(st.nearStore, C::kAreaListCap) != C::listLength(nearUnion, C::kAreaListCap)) {
            char t[4][160];
            const std::int32_t* ls[4] = {nearList, st.nearPrev[1], nearUnion, st.nearStore};
            for (int k = 0; k < 4; ++k) {
                int n = 0;
                t[k][0] = 0;
                for (int i = 0; i < 9 && ls[k][i] >= 0; ++i)
                    n += std::snprintf(t[k] + n, sizeof(t[k]) - n, " %d", ls[k][i] >> 15);
            }
            SDL_Log("[coop-stream] near p1=[%s] p2=[%s] union=[%s] store=[%s]", t[0], t[1], t[2], t[3]);
            D::copyList(s_last, nearUnion, C::kAreaListCap);
        }
    }
#endif
    ::computeListDiffCallbacks(st.nearStore, nearUnion, &D::addNear, &D::removeNear, true);
    D::copyList(st.nearStore, nearUnion, C::kAreaListCap);

    std::int32_t farUnion[C::kAreaListCap + 1];
    ::stageGridCoordClamp(D::addr(farList), D::addr(D::p1FarPrev()));
    D::copyList(D::p1FarPrev(), farList, D::kFarWords - 1);
    D::copyList(farUnion, farList, 7);
    if (p2) {
        D::asPlayer2(eye, [&] { ::stageGridCoordClamp(D::addr(D::p2FarOut()), D::addr(D::p2FarPrev())); });
        D::copyList(D::p2FarPrev(), D::p2FarOut(), D::kFarWords - 1);
        D::unite(farUnion, D::p2FarOut(), D::kDiffCap);
    }
    ::computeListDiffCallbacks(st.farStore, farUnion, &D::addFar, &D::removeFar, false);
    D::copyList(st.farStore, farUnion, C::kAreaListCap);
    D::reconcileFromStream();

    if (!p2) {
        // P2 left: its covered flags go, unless P1 covers the segment, and the PS2 stores take
        // the (now P1-only) lists back.
        const std::int32_t* p1Cov = ps2ptr<std::int32_t>(D::kCovered);
        const std::int32_t p1Count = *ps2ptr<std::int32_t>(D::kCoveredN);
        for (int i = 0; st.covered[i] >= 0 && i < C::kCoveredCap; ++i) {
            bool p1Has = false;
            for (std::int32_t k = 0; k < p1Count && k < C::kCoveredCap; ++k)
                p1Has = p1Has || p1Cov[k] == st.covered[i];
            if (!p1Has)
                D::setCovered(st.covered[i], false);
        }
        D::copyList(ps2ptr<std::int32_t>(D::kNearStore), st.nearStore, 4);
        D::copyList(ps2ptr<std::int32_t>(D::kFarStore), st.farStore, 4);
        st.loadedCount = 0;
        st.p2Variation = -1;
        st.areaUnion = false;
        SDL_Log("[coop-stream] area lists back to P1 only");
    }
    return true;
}

// stageUnloadSegmentLists, after it emptied the stores: P2's lists go with them.
inline void aom_coopAreaListsCleared() {
    namespace C = ::kernel::platform::coop;
    namespace D = coop_stream_detail;
    C::StreamState& st = C::stream();
    if (!st.areaUnion)
        return;
    C::fillList(st.nearStore, C::kAreaListCap + 1);
    C::fillList(st.farStore, C::kAreaListCap + 1);
    C::fillList(st.nearPrev[0], C::kAreaListCap + 1);
    C::fillList(st.nearPrev[1], C::kAreaListCap + 1);
    C::fillList(D::farLists(), 3 * D::kFarWords);
    C::fillList(st.covered, C::kCoveredCap + 1);
    st.coveredCount = 0;
    st.loadedCount = 0;
}

#if AOM_DEBUG_TOOLS
namespace coop_stream_diag {

using ::kernel::ps2mem::ps2ptr;

// The chip, the seamless cell and its tile type for an eye, as cameraGridTrackingLoop computes them.
inline void describeCentre(const float* eye, char* out, std::size_t n) {
    float e[4] = {eye[0], eye[1], eye[2], 1.0f};
    int chipX = 0, chipZ = 0;
    getStageChipID(e, &chipX, &chipZ);
    const float fx = ::vu0::ps2_div((-e[0] - ::stageOriginWorldX()), ::stageChipSizeX());
    const float fz = ::vu0::ps2_div((-e[2] - ::stageOriginWorldZ()), ::stageChipSizeZ());
    const int cx = static_cast<int>(fx), cz = static_cast<int>(fz);
    int type = -1;
    std::uint32_t info = 0;
    const std::uint32_t grid = reinterpret_cast<std::uint32_t&>(::stageChipTable());
    if (grid != 0 && cx >= 0 && cx < ::stageChipCountX() && cz >= 0 && cz < ::stageChipCountZ()) {
        info = static_cast<std::uint32_t>(ps2ptr<const ::gamecore::SeamlessStageChip>(
                                              grid + static_cast<std::uint32_t>((cz * ::stageChipCountX() + cx) * 0x18))
                                              ->areaGroup);
        type = info != 0 ? ps2ptr<const ::gamecore::LoadAreaGroupData>(info)->tileType : 0;
    }
    std::snprintf(out, n, "eye=(%.0f,%.0f,%.0f) chip=(%d,%d) cell=(%d,%d) frac=(%.2f,%.2f) type=%d info=%08x", e[0],
                  e[1], e[2], chipX, chipZ, cx, cz, fx - cx, fz - cz, type, info);
}

inline int listToText(const std::int32_t* list, int cap, char* out, std::size_t n) {
    int len = 0, k = 0;
    out[0] = 0;
    for (; k < cap; ++k) {
        const std::int32_t v = list[k];
        if (v < 0)
            break;
        len += std::snprintf(out + len, n - static_cast<std::size_t>(len), "%s%d/%d.%d", k ? " " : "", v >> 15,
                             (v >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask, v & 0x1F);
        if (static_cast<std::size_t>(len) >= n - 16)
            break;
    }
    return k;
}

}  // namespace coop_stream_diag

// runtime::frameEnd, AOM_COOP_P2_WARP=<frame>,<x>,<y>,<z>[,<yaw>][;...] (a test tool, up to four moves in frame
// order): puts P2 there at that frame, its orientation kept or turned to <yaw> degrees, the way st_reloadtask's
// re-seat moves P1. In P2's context the main cameraman is P2's, so the reset that follows is P2's camera's.
inline void aom_coopP2WarpTick(unsigned frame) {
    using ::kernel::ps2mem::ps2ptr;
    namespace C = ::kernel::platform::coop;
    struct Move {
        std::int32_t at;
        float to[3];
        float yaw = 0.0f;
        bool turn = false;
    };
    static Move s_moves[4];
    static int s_count = -1, s_next = 0;
    if (s_count < 0) {
        s_count = 0;
        for (const char* w = std::getenv("AOM_COOP_P2_WARP"); w != nullptr && *w != 0 && s_count < 4;) {
            Move& m = s_moves[s_count];
            const int got = std::sscanf(w, "%d,%f,%f,%f,%f", &m.at, &m.to[0], &m.to[1], &m.to[2], &m.yaw);
            if (got < 4)
                break;
            m.turn = got == 5;
            ++s_count;
            w = std::strchr(w, ';');
            if (w != nullptr)
                ++w;
        }
    }
    const std::uint32_t p2obj = C::playerObject(1);
    if (s_next >= s_count || static_cast<std::int32_t>(frame) < s_moves[s_next].at || p2obj == 0)
        return;
    const Move& mv = s_moves[s_next++];
    const float* const s_to = mv.to;
    const std::uint32_t lc = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<std::uint8_t>(p2obj))));
    ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
    if (lc == 0 || lcObj->quatPtr.addr == 0)
        return;
    alignas(16) float q[4], p[4] = {s_to[0], s_to[1], s_to[2], 1.0f};
    std::memcpy(q, ps2ptr<float>(lcObj->quatPtr.addr), 16);
    if (mv.turn)
        ::kernel::GetQuaternionByDegEulerYXZ(q, 0.0f, mv.yaw, 0.0f);
    const C::Scope scope(1);
    ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(p2obj));
    DebugSetObjectGeometry(p2obj, q, p);
    ::reset_game_camera(static_cast<char*>(::get_game_camera(::gamecore::get_main_cameraman())));
    SDL_Log("[ss-stream] f=%u P2 put at (%.1f,%.1f,%.1f)", frame, p[0], p[1], p[2]);
}

// runtime::frameEnd, AOM_DIAG_COOPSTREAM: one block every 30 frames and on every change of the entry set.
inline void aom_coopStreamDiag(unsigned frame) {
    namespace D = coop_stream_diag;
    using ::kernel::ps2mem::ps2ptr;
    namespace C = ::kernel::platform::coop;
    static std::uint32_t s_lastHash = 0;
    // The seamless-stage entry list (env +0x94): cell, layer, load state.
    char entries[2048];
    int elen = 0, count = 0, perLayer[2] = {};
    std::uint32_t hash = 2166136261u;
    for (std::uint32_t ea = stageAlignParamListHead(); ea != 0 && count < 400;
         ea = ps2ptr<const ::gamecore::SeamlessStageObjEntry>(ea)->prev) {
        const ::gamecore::SeamlessStageObjEntry* const e = ps2ptr<const ::gamecore::SeamlessStageObjEntry>(ea);
        const std::int32_t x = e->cellX, z = e->cellZ, l = e->objType, st = e->loadState;
        ++count;
        if (l >= 0 && l < 2)
            ++perLayer[l];
        hash = (hash ^ static_cast<std::uint32_t>(x * 4096 + z * 4 + l)) * 16777619u;
        if (elen < static_cast<int>(sizeof(entries)) - 24)
            elen += std::snprintf(entries + elen, sizeof(entries) - static_cast<std::size_t>(elen), " %d,%d:%d%s", x, z,
                                  l, st == 0 ? "" : "*");
    }
    entries[elen] = 0;
    if (frame % 30 != 0 && hash == s_lastHash)
        return;
    const bool changed = hash != s_lastHash;
    s_lastHash = hash;

    char c1[192] = "-", c2[192] = "-";
    D::describeCentre(&gcGlobal()->cameraPos[0], c1, sizeof(c1));
    const C::ViewState& v = C::view();
    if (v.cameraObj != 0)
        D::describeCentre(ps2ptr<::manager::CameraObj>(v.cameraObj)->position, c2, sizeof(c2));
    const float* p1 = coop_stream_detail::objectPosition(static_cast<std::uint32_t>(GAMEUTIL_get_player_obj()));
    const float* p2 = coop_stream_detail::objectPosition(C::playerObject(1));
    SDL_Log("[ss-stream] f=%u p1=(%.1f,%.1f,%.1f) p2=(%.1f,%.1f,%.1f) r=%d+%d", frame, p1 ? p1[0] : 0.0f,
            p1 ? p1[1] : 0.0f, p1 ? p1[2] : 0.0f, p2 ? p2[0] : 0.0f, p2 ? p2[1] : 0.0f, p2 ? p2[2] : 0.0f,
            seamlessHighModelDispDist(), seamlessMiddleModelDispDist());
    SDL_Log("[ss-stream] f=%u centre1 %s", frame, c1);
    SDL_Log("[ss-stream] f=%u centre2 %s", frame, c2);
    char nearT[256], farT[256], covT[256];
    D::listToText(C::areaStore(0, &stageNearAreaStore()), 16, nearT, sizeof(nearT));
    D::listToText(C::areaStore(1, &stageFarAreaStore()), 16, farT, sizeof(farT));
    D::listToText(&stageCoveredChipList(), 6, covT, sizeof(covT));
    SDL_Log("[ss-stream] f=%u area near=[%s] far=[%s] covered=[%s] coveredCount=%d", frame, nearT, farT, covT,
            stageGridCoveredCount());
    SDL_Log("[ss-stream] f=%u chips %d (layer0 %d, layer1 %d)%s%s", frame, count, perLayer[0], perLayer[1],
            changed ? " changed:" : "", changed ? entries : "");
}
#endif

}  // namespace gamecore
