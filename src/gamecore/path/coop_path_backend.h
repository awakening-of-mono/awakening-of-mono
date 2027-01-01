#pragma once
// Split-screen co-op (PC upgrade, setting coop; no PS2 equivalent): one path area table per player. The stream lays
// out both players' squares, up to 8, and a row of the table holds 4, so updatePathInfo builds player 1's rows in the
// PS2 cell and player 2's in a table of its own, each from the squares of that player's own near list. A horse left in
// a square only the other player holds also gets the squares that lead her out of it (coopPathHorseWay). With one
// player there is one table, the cell, and nothing is left out.
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/coop_stream_backend.h"
#include "../boot/gc_global_var_struct.h"
#include "../stage/stage_align_param_struct.h"
#include "../stage/stage_layout_info_struct.h"
#include "isys_path_obj_struct.h"
#include "path_info_struct.h"
#include "user_path_work_struct.h"

namespace manager {
::manager::CharacterClass* GetCharacterClass(std::uint8_t* obj);
}

namespace gamecore {

inline uint64_t SCRGetFirstObj(uint32_t listAddr);
inline int32_t GetStageAreaNumberByPos(void* pos);

inline constexpr int kPathRows = 4;
inline constexpr int kPathHorseRow = 1;
inline constexpr int kPathRowSquares = 4;  // PathInfo::rec00

struct CoopPath {
    bool split = false;   // both tables are in force
    bool filter = false;  // rows take listed squares only: while split, and after it until player 2's squares are gone
    int clean = 0;        // rebuilds since a square was left out
    // The squares each table is built from, and those its horse row is.
    int areaCount[2] = {}, horseCount[2] = {};
    std::int32_t areas[2][::kernel::platform::coop::kAreaListCap] = {};
    std::int32_t horseAreas[2][kPathRowSquares] = {};
    PathInfo* table2 = nullptr;     // PS2-addressable: getPathInfo's callers keep its address in a word
    std::uint32_t charaClass2 = 0;  // player 2's pathInfoPlayerCharaClass
};
// Name invented: not in the binary
inline CoopPath& coopPath() {
    static CoopPath s;
    return s;
}

// Name invented: not in the binary
inline bool coopPathHas(int player, std::int32_t area) {
    const CoopPath& c = coopPath();
    for (int i = 0; i < c.areaCount[player]; ++i)
        if (c.areas[player][i] == area)
            return true;
    return false;
}

// The square `obj` stands in, -1 without one.
// Name invented: not in the binary
inline std::int32_t coopPathSquareOf(std::uint32_t obj) {
    if (obj == 0)
        return -1;
    const ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
    return cc->layout.posPtr.addr != 0 ? GetStageAreaNumberByPos(::kernel::ps2mem::ps2ptr<void>(
                                             static_cast<std::uint32_t>(cc->layout.posPtr.addr)))
                                       : -1;
}

// Player `p`'s horse row is the player's own squares. One player's called horse walks straight through a square that is
// no longer loaded; in co-op the other player can hold it, walls and all, and she needs its paths to get out. Then the
// row is the squares, 4 at most and no more points than a point list holds, that join hers to her player's over shared
// sides, with as many of the player's own as fit. Where none join, the player's own.
// Name invented: not in the binary
inline void coopPathHorseWay(int p, std::uint32_t player, std::uint32_t horse) {
    CoopPath& c = coopPath();
    c.horseCount[p] = 0;
    for (int i = 0; i < c.areaCount[p] && i < kPathRowSquares; ++i)
        c.horseAreas[p][c.horseCount[p]++] = c.areas[p][i];
    const std::int32_t from = coopPathSquareOf(horse);
    if (from < 0 || c.areaCount[p] == 0 || coopPathHas(p, from) || !coopPathHas(1 - p, from))
        return;
    const std::int32_t stands = coopPathSquareOf(player);
    const std::int32_t to = coopPathHas(p, stands) ? stands : c.areas[p][0];
    const int perRow =
        ::kernel::ps2mem::ps2ptr<const StageAlignParam>(static_cast<std::uint32_t>(::stageManagerState()))->chipCountX;
    if (perRow <= 0)
        return;

    constexpr int kMax = 2 * kPathRowSquares;
    std::int32_t square[kMax];
    int points[kMax] = {}, n = 0, own = 0;
    for (int q : {p, 1 - p})
        for (int i = 0; i < c.areaCount[q] && n < kMax; ++i) {
            bool listed = false;
            for (int k = 0; k < n; ++k)
                listed |= square[k] == c.areas[q][i];
            if (!listed)
                square[n++] = c.areas[q][i];
            if (q == p)
                own = n;
        }
    std::int32_t node = ::kernel::isysGroupForFirst(
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->pathObjGroup0) + kPathHorseRow * 4u));
    std::int32_t last = 0;
    for (; node != 0; node = ::kernel::isysGroupForNext(node)) {
        last = node;
        const ISysPathObj* const obj = ::kernel::ps2mem::ps2ptr<const ISysPathObj>(static_cast<std::uint32_t>(node));
        for (int k = 0; k < n; ++k)
            if (square[k] == obj->hostArea && obj->pathInfo38.pointDataHeader.addr != 0)
                points[k] += static_cast<int>(
                    *::kernel::ps2mem::ps2ptr<const std::uint32_t>(obj->pathInfo38.pointDataHeader.addr));
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);

    auto touch = [&](int a, int b) {
        const int dx = square[a] % perRow - square[b] % perRow, dz = square[a] / perRow - square[b] / perRow;
        return dx * dx + dz * dz == 1;
    };
    constexpr int kListPoints = static_cast<int>(sizeof(UserPathPointList::entries04) / sizeof(UserPathPointEntry));
    unsigned best = 0;
    int bestOwn = 0;
    for (unsigned set = 1; set < (1u << n); ++set) {
        int count = 0, ownIn = 0, sum = 0;
        unsigned ends = 0, reached = 0;
        for (int k = 0; k < n; ++k) {
            if ((set >> k & 1u) == 0)
                continue;
            ++count;
            ownIn += k < own;
            sum += points[k];
            ends |= square[k] == from ? 1u : 0u;
            ends |= square[k] == to ? 2u : 0u;
            if (square[k] == from)
                reached = 1u << k;
        }
        if (count > kPathRowSquares || ends != 3u || sum > kListPoints || ownIn <= bestOwn)
            continue;
        for (int step = 1; step < count; ++step)
            for (int a = 0; a < n; ++a)
                for (int b = 0; b < n; ++b)
                    if ((reached >> a & 1u) != 0 && (set >> b & 1u) != 0 && touch(a, b))
                        reached |= 1u << b;
        if (reached != set)
            continue;
        best = set;
        bestOwn = ownIn;
    }
    if (best == 0)
        return;
    c.horseCount[p] = 0;
    for (int k = 0; k < n; ++k)
        if ((best >> k & 1u) != 0)
            c.horseAreas[p][c.horseCount[p]++] = square[k];
}

// updatePathInfo, before the rows: which squares each table takes this tick. Returns how many tables to build.
// Name invented: not in the binary
inline int coopPathBegin() {
    namespace C = ::kernel::platform::coop;
    CoopPath& c = coopPath();
    const C::StreamState& st = C::stream();
    constexpr int kDrainRebuilds = 300;  // a square still loading when player 2 left appears late
    c.split = st.areaUnion;
    c.clean = c.split ? 0 : c.clean + 1;
    c.filter = c.split || (c.filter && c.clean < kDrainRebuilds);
    if (!c.filter)
        return 1;
    const std::int32_t* const lists[2] = {c.split ? st.nearPrev[0] : &stageNearAreaStore(), st.nearPrev[1]};
    for (int p = 0; p < (c.split ? 2 : 1); ++p) {
        c.areaCount[p] = 0;
        for (int i = 0; i < C::kAreaListCap && lists[p][i] >= 0; ++i)
            c.areas[p][c.areaCount[p]++] = (lists[p][i] >> kStageSegAreaShift) & kStageSegAreaMask;
    }
    if (!c.split)
        return 1;
    if (c.table2 == nullptr)
        c.table2 = reinterpret_cast<PathInfo*>(::kernel::ps2mem::createPartition(kPathRows * sizeof(PathInfo), 0x10));
    const std::uint32_t player2 = C::playerObject(1);
    coopPathHorseWay(0, pathInfoPlayerObj(),
                     C::horseRunningAs(0, static_cast<std::uint32_t>(SCRGetFirstObj(static_cast<std::uint32_t>(
                                              reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))))));
    coopPathHorseWay(1, player2, C::horseRunningAs(1, C::state().horseObj[1]));
    c.charaClass2 = player2 != 0 ? static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                                       ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(player2))))
                                 : 0u;
    return 2;
}

// Name invented: not in the binary
inline PathInfo* coopPathTable(int player) {
    return player == 0 ? pathAreaTable() : coopPath().table2;
}

// Whether `player`'s row, with `count` records so far, leaves path object `obj` out: its square is not one of the
// row's, or the row is full. An object laid out for no square (a stage of its own) goes in both tables.
// Name invented: not in the binary
inline bool coopPathLeavesOut(int player, int row, const ISysPathObj* obj, int count) {
    CoopPath& c = coopPath();
    if (!c.filter)
        return false;
    bool has = obj->hostArea < 0;
    if (c.split && row == kPathHorseRow) {
        for (int i = 0; i < c.horseCount[player]; ++i)
            has |= c.horseAreas[player][i] == obj->hostArea;
    } else {
        has |= coopPathHas(player, obj->hostArea);
    }
    if (has && count < kPathRowSquares)
        return false;
    c.clean = 0;
    return true;
}

// The table a path work reads. The running thread's player: a horse is its player's, a colossus its target's, anything
// else player 1's. Rows other than the horses' take the other player's table while only that one has the square the
// reader stands in.
// Name invented: not in the binary
inline PathInfo* coopPathTableOf(const UserPathWork* work) {
    if (!coopPath().split)
        return pathAreaTable();
    int player = ::kernel::platform::coop::activePlayer() == 1 ? 1 : 0;
    const std::int32_t area = static_cast<std::int32_t>(work->stageArea);
    if (work->areaIdx != kPathHorseRow && !coopPathHas(player, area) && coopPathHas(1 - player, area))
        player = 1 - player;
    return coopPathTable(player);
}

// The character class the horses' path rays pass through: their own player's.
// Name invented: not in the binary
inline std::uint32_t coopPathPlayerCharaClass() {
    return coopPath().split && ::kernel::platform::coop::activePlayer() == 1 ? coopPath().charaClass2
                                                                             : pathInfoPlayerCharaClass();
}

}  // namespace gamecore
