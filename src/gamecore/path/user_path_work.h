#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "user_path_work_struct.h"
#include "coop_path_backend.h"
#include "../script/scr_data_ctrl_work_struct.h"

namespace manager {

std::uint8_t* getPointData(std::uint8_t* array, std::int32_t index);        // 0x402E3C80
std::uint8_t* getConnectLineArray(std::uint8_t* base, std::int32_t index);  // 0x402E3CC0
std::uint8_t* getLineData(std::uint8_t* array, std::int32_t index);         // 0x402E3D18

int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}

namespace gamecore {
inline std::int32_t pathWorkRouteSearch(void* pathWork);

inline std::uint32_t getColiGroupByUserPathWork(std::uint8_t* obj);

inline std::int32_t GetStageAreaNumberByPos(void* pos);

inline void updateAttackWork(std::uint64_t, std::uint32_t);

inline void createAttackWork(void*);

inline int64_t pathWorkRayProbe(std::uint8_t* work, void* startPos, void* endPos);
}  // namespace gamecore

extern int selectNearestTarget(void* a0, int a1, int a2, int a3, int t0);

extern std::int32_t check_distance_within_range(const float* point, const float* lineA, const float* lineB,
                                                float range);

inline void resetTwoFields(std::uint8_t* obj);

inline void setSelfColAndNearMinDist(::gamecore::UserPathWork* obj, float minDist, std::int32_t config);
inline void setReductionCosUserPathWork(::gamecore::UserPathWork* pathWork, float angle);
inline void setRealColJudgeFunc(::gamecore::UserPathWork* obj, std::uint32_t funcPtr);

namespace gamecore {

// Providers of these three are LATER in the TU than this file, so their canonical
// declarations are not visible at createUserPathWork below.  The inline specifier is
// load-bearing, for the reason resetTwoFields above records.
inline void setSearchPointMax(::gamecore::UserPathWork* work, int maxValue);
inline void setPathRayWideParam(std::uint8_t* work, int param, float floatValue);
inline void setPlayerWayColCheckPathWork(::gamecore::UserPathWork* work, int value);
inline void resetUserPathWork(std::uint8_t* ownerObj, std::uint8_t* pathWork);  // 0x401D9B50
inline void setAngleStabilizeYPathWork(std::uint8_t* pathWork, int flag);       // 0x401D9CC0
inline void setAttainRangeData(float innerRadius, float outerRadius, float halfArcAngle, float rangeHeight,
                               std::intptr_t pathInfo,
                               const void* rangeData);  // 0x401D9DA8

// Exact port of createUserPathWork (RETAIL GAMECORE 0x401F39D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D59A0 -- user path work offsets; the retail
// setters (reduction cos, self-col/near min dist, search point max, ray wide param, player-way
// col check, real-col judge func) are called in the retail order
// UPGRADED: mods -- createUserPathWork is hookable
// UNRECOVERABLE: the relative ORDER of the GPR (a0/a1/a2) and FP (f12/f13) parameters.
// PS2 EABI draws the two pools independently, so floats-first and pointers-first compile
// to byte-identical PS2 code.  CHOICE, tie-broken by CLAUDE.md rule 8 ("keep existing call
// sites consistent"): FLOATS FIRST -- eight of the nine live call sites already spell it
// that way.  WHICH POOL each value arrives in is NOT undecidable and is not covered here.
inline void createUserPathWork(float passageRange, float attainRange, std::uintptr_t ownerObj, std::uintptr_t pathWork,
                               std::int32_t index) {
    AOM_MOD_HOOK(createUserPathWork, passageRange, attainRange, ownerObj, pathWork, index);
    extern std::uint8_t* const gcGlobalVar;

    std::uint8_t* const work = reinterpret_cast<std::uint8_t*>(pathWork);
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);

    std::uint8_t* const indexedGlobal =
        reinterpret_cast<uint8_t*>(&gcGlobal()->pathObjGroup0) + (static_cast<std::uint32_t>(index) << 2);
    std::uint8_t* const link1 = reinterpret_cast<std::uint8_t*>(&workObj->attainLinked);

    // `sw`: an 8-byte store here would land on the index the next line writes.
    workObj->pathObjGroup.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(indexedGlobal));
    workObj->areaIdx = index;
    workObj->pointListCount = 0;
    workObj->sortedListCount = 0;
    workObj->passageCallBack = 0;
    workObj->passageCallBackParam = 0;
    workObj->createTempAttain = 0;

    const float zero = 0.0f;
    const float pi = 0x1.921fb4p+1f;  // 0x40490FDA

    ::manager::InitTwoWayLink(workObj->attainLink, link1);
    workObj->attainLinked = 0;

    resetUserPathWork(reinterpret_cast<std::uint8_t*>(ownerObj), work);
    setPassageRangeData(passageRange, attainRange, workObj);
    setAttainRangeData(zero, zero, zero, zero, reinterpret_cast<std::intptr_t>(work), ::ZeroVector);
    setRouteMinAngle(static_cast<int>(reinterpret_cast<std::uintptr_t>(work)), zero);
    setSearchRouteMaxAngle(work, pi);
    ::setReductionCosUserPathWork(workObj, pi);

    // The rodata word is 0x7FFFFFFF, the R5900's largest finite float; the host's largest finite
    // float keeps every comparison against it.
    const float maxFinite = 3.4028235e38f;
    ::setSelfColAndNearMinDist(workObj, maxFinite, 0);
    setSearchRadius(::vu0::ps2_sqrt(maxFinite), static_cast<int>(reinterpret_cast<std::uintptr_t>(work)));
    setSearchPointMax(workObj, 896);

    setStabilizeYPathWork(static_cast<int>(reinterpret_cast<std::uintptr_t>(work)), 0);
    setRayByRealColPathWork(work, 0);
    setPassageWideRayPathWork(work, 0);
    setAngleStabilizeYPathWork(work, 0);
    setExecRayChkPathWork(static_cast<int>(reinterpret_cast<std::uintptr_t>(work)), 1);

    // 0xFFFFFFFF: the R5900's most negative finite float.
    setPathRayWideParam(work, 0, -3.4028235e38f);

    setForceRouteAttrPathWork(work, 0);
    setRouteColCheckPathWork(static_cast<int>(reinterpret_cast<std::uintptr_t>(work)), 1);
    setRouteLockPathWork(workObj, 0);
    setPlayerWayColCheckPathWork(workObj, 0);
    setFollowModePathWork(workObj, 0);
    ::setRealColJudgeFunc(workObj, 0u);
}

extern "C" std::int32_t setDataHeaderFromAreaIdx(std::uint8_t*);  // 0x401d9b48

// Exact port of execPointListSort (RETAIL GAMECORE 0x401F4758)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D6678 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- execPointListSort is hookable
inline void execPointListSort(void* pathWorkRaw, void* list, void* pos) {
    AOM_MOD_HOOK(execPointListSort, pathWorkRaw, list, pos);
    ::gamecore::UserPathWork* const pathWork = reinterpret_cast<::gamecore::UserPathWork*>(pathWorkRaw);
    ::gamecore::UserPathWork* const work = pathWork;                                                   // a3
    ::gamecore::UserPathPointList* const outList = static_cast<::gamecore::UserPathPointList*>(list);  // t0
    const float* const refPos = static_cast<const float*>(pos);                                        // s8

    // 0x401D66C0..0x401D66E8: area = 0x40230BF8 + work[0x3C2C] * 152.  The stride
    // is built as ((idx*4 + idx) * 4 - idx) * 8 = idx * 152, and 152 is 4 entries
    // of 36 bytes plus the count word at +0x90.
    const float radius = work->searchRadius;  // 0x401D66C4
    ::gamecore::PathInfo* const area = &::gamecore::coopPathTableOf(work)[work->areaIdx];

    // 0x401D66CC: the count is cleared before the entry count is even tested.
    outList->count = 0;
    ::gamecore::UserPathPointEntry* const entries = outList->entries04;  // s5

    const float radiusSq = radius * radius;  // f20

    std::int32_t found = 0;  // s4

    // 0x401D66EC loads the entry count once; 0x401D67C8 reloads the SAME cell
    // after the inner loop clobbers a1.  Nothing on either path writes it, so the
    // two reads are the same value.
    const std::int32_t entryCount = area->entryCount;
    if (entryCount > 0) {  // blez
        const ::gamecore::PathAreaInfo* const recs = area->rec00;
        for (std::int32_t i = 0; i < entryCount; ++i) {
            const ::gamecore::PathAreaInfo* const entry = &recs[i];
            const ::gamecore::PathDataHead* const idHolder = ::kernel::ps2mem::ps2ptr<const ::gamecore::PathDataHead>(
                static_cast<std::uint32_t>(entry->pathData.addr));  // 0x401D6714 lw
            const std::uint32_t* const listCount = reinterpret_cast<const std::uint32_t*>(
                static_cast<std::uintptr_t>(entry->pointDataHeader.addr));  // 0x401D6718 lw
            // NOTE the `lw s3,28(a0)` at 0x401D6720 is a PLAIN-branch delay slot,
            // so it runs even when the branch is taken; it is dead in that case.
            if (listCount == nullptr) {
                continue;
            }
            const std::int32_t areaId = idHolder->areaType;
            if (*listCount == 0) {  // 0x401D6728
                continue;
            }
            // 0x401D6730/0x401D6734: the write cursor is re-derived from the
            // running accepted count at every outer iteration.
            ::gamecore::UserPathPointEntry* cursor = entries + found;  // s0
            std::uint32_t pt = 0;                                      // s2
            do {
                const float* const point =
                    reinterpret_cast<const float*>(getPointDataByAreaIdx(work, static_cast<std::int32_t>(pt),
                                                                         areaId));  // 0x401D6750
                const float dx = refPos[0] - point[0];
                const float dy = refPos[1] - point[1];
                const float dz = refPos[2] - point[2];
                const float dist2 = dx * dx + dy * dy + dz * dz;
                if (dist2 <= radiusSq) {                                   // c.ole.s / bc1f
                    cursor->distSq = dist2;                                // 0x401D67A0
                    ++found;                                               // 0x401D67A4
                    cursor->pointIdx = static_cast<std::int16_t>(pt);      // 0x401D67A8 sh
                    cursor->areaType = static_cast<std::int16_t>(areaId);  // 0x401D67AC sh
                    ++cursor;                                              // 0x401D67B0
                }
                ++pt;
                // 0x401D67B4/0x401D67BC: the point count is RE-READ every
                // iteration and the compare is UNSIGNED (sltu).
            } while (pt < *listCount);
        }
    }

    // 0x401D67DC..0x401D6894: selection sort by ascending dist2.
    if (found != 0) {
        std::int32_t i = 0;  // s2
        for (;;) {
            // 0x401D67FC seeds `best` with i, and 0x401D67F0 skips the whole
            // min-search when i+1 is not below `found` -- 0x401D6840 then leaves
            // both swap pointers at entry[i], i.e. a self-swap.
            std::int32_t best = i;  // v1 / 8
            for (std::uint32_t j = static_cast<std::uint32_t>(i) + 1; j < static_cast<std::uint32_t>(found); ++j) {
                if (entries[j].distSq < entries[best].distSq) {  // c.olt.s
                    best = static_cast<std::int32_t>(j);
                }
            }
            // 0x401D6854..0x401D6884: an 8-byte swap through the sp+0 scratch,
            // spelled with unaligned ldl/ldr + sdl/sdr pairs.
            ::gamecore::UserPathPointEntry* const lhs = entries + i;
            ::gamecore::UserPathPointEntry* const rhs = entries + best;
            std::uint8_t tmp[8];
            std::memcpy(tmp, lhs, 8);
            std::memcpy(lhs, rhs, 8);
            std::memcpy(rhs, tmp, 8);
            // 0x401D6888..0x401D6894: one increment per pass, so the published
            // count ends at `found`.
            outList->count = outList->count + 1;
            ++i;  // 0x401D6848
            if (!(static_cast<std::uint32_t>(i) < static_cast<std::uint32_t>(found))) {
                break;  // 0x401D6864 sltu
            }
        }
    }
}

// Exact port of appendPassageEntry (PREVIEW GAMECORE 0x401DBCC8)
// (unnamed file-static, 26 instructions,
// Name invented: not in the binary
// UPGRADED: mods -- appendPassageEntry is hookable
inline std::int32_t appendPassageEntry(void* pathWork, std::int32_t pointIdx, std::int32_t areaIdx, void* goalPos,
                                       std::int32_t lineIdx) {
    AOM_MOD_HOOK(appendPassageEntry, pathWork, pointIdx, areaIdx, goalPos, lineIdx);
    std::uint8_t* const work = static_cast<std::uint8_t*>(pathWork);  // t2
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    ::gamecore::PassageWork* const passages = workObj->passages;
    bool appended = false;  // 0x401DBCCC v0

    const std::int32_t count = workObj->passageCount;  // a0
    if (static_cast<std::uint32_t>(count) < 19u) {     // 0x401DBCD4 sltiu
        ::gamecore::PassageWork* entry = nullptr;      // t1
        if (count < 20) {                              // 0x401DBCD8 slti
            entry = passages + count;
        }
        std::uint8_t pos[16];
        std::memcpy(pos, goalPos, 16);                          // 0x401DBCF4 lq v1,0(a3)
        entry->rayCut = 1;                                      // 0x401DBCFC
        appended = true;                                        // 0x401DBD00
        std::memcpy(entry->pos, pos, 16);                       // 0x401DBD04 sq
        entry->pointIdx = static_cast<std::int16_t>(pointIdx);  // 0x401DBD08
        entry->areaIdx = areaIdx;                               // 0x401DBD0C
        entry->lineIdx = static_cast<std::int16_t>(lineIdx);    // 0x401DBD10
        entry->routeEnd = 0;                                    // 0x401DBD14
        entry->lock = 0;                                        // 0x401DBD18
        workObj->passageCount = workObj->passageCount + 1;      // 0x401DBD1C..24
    }
    return appended;
}

// Exact port of appendPassageFromPoint (PREVIEW GAMECORE 0x401DBD30)
// (unnamed file-static, 60 instructions,
// Name invented: not in the binary
// UPGRADED: mods -- appendPassageFromPoint is hookable
inline void appendPassageFromPoint(void* pathWork, std::int32_t pointIdx, std::int32_t areaIdx, std::int32_t lineIdx) {
    AOM_MOD_HOOK(appendPassageFromPoint, pathWork, pointIdx, areaIdx, lineIdx);
    std::uint8_t* const work = static_cast<std::uint8_t*>(pathWork);  // s0
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    ::gamecore::PassageWork* const passages = workObj->passages;

    const ::gamecore::UserPathPointData* const pointData =
        static_cast<const ::gamecore::UserPathPointData*>(getPointDataByAreaIdx(workObj, pointIdx, areaIdx));  // v1
    if (pointData == nullptr) {  // 0x401DBD60 beql
        return;
    }

    bool appended = false;                             // 0x401DBD74 a1
    const std::int32_t count = workObj->passageCount;  // a0
    if (static_cast<std::uint32_t>(count) < 19u) {     // 0x401DBD6C sltiu
        ::gamecore::PassageWork* entry = nullptr;      // a0
        if (count < 20) {                              // 0x401DBD78 slti
            entry = passages + count;
        }
        std::uint8_t pos[16];
        std::memcpy(pos, pointData->pos, 16);                   // 0x401DBD90 lq v1,0(v1)
        entry->rayCut = 1;                                      // 0x401DBD98
        appended = true;                                        // 0x401DBD9C
        std::memcpy(entry->pos, pos, 16);                       // 0x401DBDA0 sq
        entry->pointIdx = static_cast<std::int16_t>(pointIdx);  // 0x401DBDA4
        entry->areaIdx = areaIdx;                               // 0x401DBDA8
        entry->lineIdx = static_cast<std::int16_t>(lineIdx);    // 0x401DBDAC
        entry->routeEnd = 0;                                    // 0x401DBDB0
        entry->lock = 0;                                        // 0x401DBDB4
        workObj->passageCount = workObj->passageCount + 1;      // 0x401DBDB8..C0
    }
    if (!appended) {  // 0x401DBDC4 beql
        return;
    }

    // 0x401DBDCC: re-read the (now incremented) count and mark entry count-1 as
    // consumed.  The bounds pair `slti v1,20` + `sltu v1,count` is the same guard
    // getPassageWork applies, inlined here.
    const std::int32_t freshCount = workObj->passageCount;                            // a0
    const std::int32_t last = freshCount - 1;                                         // 0x401DBDD0 v1
    ::gamecore::PassageWork* slot = nullptr;                                          // a0
    if (last < 20 &&                                                                  // 0x401DBDD4 slti
        static_cast<std::uint32_t>(last) < static_cast<std::uint32_t>(freshCount)) {  // 0x401DBDE0 sltu
        slot = passages + last;
    }
    slot->routeEnd = 1;  // 0x401DBDF8/FC
}

// Exact port of markPassageConsumed (PREVIEW GAMECORE 0x401DBE20)
// (unnamed file-static, SIX instructions and a
// Name invented: not in the binary
// UPGRADED: mods -- markPassageConsumed is hookable
// leaf -- no frame at all; 0x401DBE30 `jr ra` with 0x401DBE34 in the delay slot,
// and 0x401DBE38 opens the next function).  Republishes the live position
// quadword at +0x30 and +0x50 and invalidates the cached index at +0x40.
inline void markPassageConsumed(::gamecore::UserPathWork* pathWork) {
    AOM_MOD_HOOK(markPassageConsumed, pathWork);
    ::gamecore::UserPathWork* const work = pathWork;  // a0
    std::uint8_t pos[16];
    std::memcpy(pos, work->pos, 16);              // 0x401DBE20 lq v0,0(a0)
    work->attainSweepIdx = -1;                    // 0x401DBE24/28
    std::memcpy(work->tmpBasePos, pos, 16);       // 0x401DBE2C sq
    std::memcpy(work->passageStartPos, pos, 16);  // 0x401DBE34 sq (delay slot)
}

// Exact port of pathWorkDirectProbe (RETAIL GAMECORE 0x401F51F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D7020 -- user path work offsets; both probes go
// through pathWorkRayProbe, the goal probe runs only with exec-ray-check set, and on the horse
// path type a current point flagged at +0x1E bit 0 blocks the direct goal shortcut
// UPGRADED: mods -- pathWorkDirectProbe is hookable
inline std::int32_t pathWorkDirectProbe(void* pathWork) {
    AOM_MOD_HOOK(pathWorkDirectProbe, pathWork);
    std::uint8_t* const work = static_cast<std::uint8_t*>(pathWork);  // s0
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    ::gamecore::PassageWork* const passages = workObj->passages;
    std::uint8_t* const goalPos = reinterpret_cast<std::uint8_t*>(&workObj->goalPos[0]);

    auto append = [passages, workObj](const void* pos, std::int32_t pointIdx, std::int32_t areaIdx) -> std::int32_t {
        const std::int32_t count = workObj->passageCount;
        if (!(static_cast<std::uint32_t>(count) < 19u)) {
            return 0;
        }
        ::gamecore::PassageWork* entry = nullptr;
        if (count < 20) {
            entry = passages + count;
        }
        std::uint8_t q[16];
        std::memcpy(q, pos, 16);
        entry->rayCut = 1;
        std::memcpy(entry->pos, q, 16);
        entry->pointIdx = static_cast<std::int16_t>(pointIdx);
        entry->areaIdx = areaIdx;
        entry->lineIdx = -1;
        entry->routeEnd = 0;
        entry->lock = 0;
        workObj->passageCount = workObj->passageCount + 1;
        return 1;
    };
    auto markLast = [passages, workObj]() {
        const std::int32_t count = workObj->passageCount;
        const std::int32_t last = count - 1;
        ::gamecore::PassageWork* slot = nullptr;
        if (last < 20 && static_cast<std::uint32_t>(last) < static_cast<std::uint32_t>(count)) {
            slot = passages + last;
        }
        slot->routeEnd = 1;
    };
    auto republish = [workObj]() {
        std::uint8_t cur[16];
        std::memcpy(cur, workObj->pos, 16);
        workObj->attainSweepIdx = -1;
        std::memcpy(workObj->tmpBasePos, cur, 16);
        std::memcpy(workObj->passageStartPos, cur, 16);
    };

    bool goalClear = false;      // sp+0
    bool routeFound = false;     // s4
    bool routeRan = false;       // s5
    bool pointClear = false;     // s6
    std::int32_t resolved = 0;   // s7
    std::int32_t pointHeld = 0;  // s8

    if (workObj->directProbeDone != 0) {
        return workObj->directProbeFound;
    }
    workObj->directProbeDone = 1;
    workObj->passageCount = 0;
    if (workObj->execRayChk != 0) {
        goalClear = pathWorkRayProbe(work, work, goalPos) == 0;
    }

    const std::int32_t routePointIdx = workObj->routePointIdx;
    const std::int32_t routeAreaIdx = workObj->routeAreaIdx;
    if (routePointIdx != -1 && routeAreaIdx != -1) {
        ::gamecore::UserPathPointData* const pointData =
            static_cast<::gamecore::UserPathPointData*>(getPointDataByAreaIdx(workObj, routePointIdx, routeAreaIdx));
        if (workObj->areaIdx == 1) {
            pointHeld = pointData->flags & 1;
        }
        pointClear = pathWorkRayProbe(work, work, pointData) == 0;
        const std::int32_t nearPointIdx = workObj->nearPointIdx;
        const std::int32_t nearAreaIdx = workObj->nearAreaIdx;
        if (nearPointIdx != -1 && nearAreaIdx != -1) {
            const std::uint8_t* const nearData =
                static_cast<std::uint8_t*>(getPointDataByAreaIdx(workObj, nearPointIdx, nearAreaIdx));
            if (nearData != nullptr && append(nearData, nearPointIdx, nearAreaIdx) != 0) {
                markLast();
            }
            routeRan = true;
            routeFound = pathWorkRouteSearch(work) != 0;
        }
    }

    if (routeRan && !routeFound) {
        workObj->directProbeFound = 0;
        workObj->passageCount = 0;
        return 0;
    }
    if (routeFound) {
        resolved = pathWorkFinalResolve(workObj, workObj->nearPointIdx, workObj->nearAreaIdx, workObj->routePointIdx,
                                        workObj->routeAreaIdx);
    }

    if (resolved == 0) {
        if (goalClear && pointHeld == 0) {
            workObj->passageCount = 0;
            append(goalPos, workObj->routePointIdx, workObj->routeAreaIdx);
            workObj->directProbeFound = 1;
            republish();
            return 1;
        }
        if (pointClear) {
            const std::int32_t pointIdx = workObj->routePointIdx;
            const std::int32_t areaIdx = workObj->routeAreaIdx;
            workObj->passageCount = 0;
            const std::uint8_t* const pointData =
                static_cast<std::uint8_t*>(getPointDataByAreaIdx(workObj, pointIdx, areaIdx));
            if (pointData != nullptr && append(pointData, pointIdx, areaIdx) != 0) {
                markLast();
            }
            republish();
            append(goalPos, workObj->routePointIdx, workObj->routeAreaIdx);
            workObj->directProbeFound = 1;
            return 1;
        }
    }

    if (routeFound) {
        republish();
        workObj->directProbeFound = 1;
        return 1;
    }
    workObj->directProbeFound = 0;
    workObj->passageCount = 0;
    return 0;
}

// Exact port of getColiGroupByUserPathWork (RETAIL GAMECORE 0x401FAC70)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DBC90 -- the groups are gcGlobalVar+0x238/+0x234 and any other mode is 0
// UPGRADED: mods -- getColiGroupByUserPathWork is hookable
inline std::uint32_t getColiGroupByUserPathWork(std::uint8_t* objRaw) {
    AOM_MOD_HOOK(getColiGroupByUserPathWork, objRaw);
    ::gamecore::UserPathWork* const obj = reinterpret_cast<::gamecore::UserPathWork*>(objRaw);
    extern std::uint8_t* const gcGlobalVar;
    const std::int32_t mode = obj->areaIdx;
    if (mode == 0)
        return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup));
    if (mode == 1)
        return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseColiGroup));
    return 0;
}

inline void pathWorkRouteComplete(void* pathWork, std::int32_t horsePath);
inline void horsePathWallCorrect(std::uint8_t* work, void* owner);
inline bool pathDetectCollision(std::uint8_t* work, float* outPos, const float* from, const void* to,
                                std::uint32_t coliGroup);
inline bool pathDetectCollision2(std::uint8_t* work, float* outPos, const float* from, const float* to,
                                 std::uint32_t coliGroup);
inline int64_t pathWorkDirectRayProbe(std::uint8_t* work, void* startPos, void* endPos);
inline bool pathWorkWideRayProbe(std::uint8_t* work, void* startPos, void* endPos);
inline bool pathWorkHasWideRay(const ::gamecore::UserPathWork* work);
inline int32_t _getStopCtrlModeBaseMoveWork(const char* moveWork);
SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);
}  // namespace gamecore
namespace manager {
extern std::int64_t ClipCollisionDirectCallBackOneObj(unsigned char* outResult, float const* dirVec, float* rayStruct,
                                                      unsigned long long layoutHandle, int cb1, int cb2, int cb3,
                                                      int cbParam);
inline int32_t ReconstructCollisionEdgeLinkDBVWallFinder(int32_t finder, int32_t* collisionDB);
inline bool ClipEdgeLinkDBFinder(float* workPt, int32_t p2, const float* start, int32_t edgeLinkDB, float f12);
}  // namespace manager
inline std::int32_t checkPathCollision(const float* startPos, const float* ptrCenter, const float* endPos,
                                       const ::gamecore::UserPathLineData* rangeRec, std::uint8_t* work);
inline std::int32_t pathCollisionWrapperVariant(const float* startPos, const float* ptrCenter, const float* endPos,
                                                const ::gamecore::UserPathLineData* rangeRec, std::uint8_t* work);
namespace kernel {
void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);
}  // namespace kernel
namespace gamecore {

// Exact port of processUserPathWorkState (RETAIL GAMECORE 0x401F5600)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D7450 -- takes the owner object; the head entry is
// re-probed with the path work's ray probes, the horse type re-checks its goal and, after the route
// step, pulls its single entry back from walls (pathDetectCollision2, horsePathWallCorrect)
// UPGRADED: mods -- processUserPathWorkState is hookable
inline std::int32_t processUserPathWorkState(void* pathWork, void* owner) {
    AOM_MOD_HOOK(processUserPathWorkState, pathWork, owner);
    std::uint8_t* const work = static_cast<std::uint8_t*>(pathWork);  // s3
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    ::gamecore::PassageWork* const passages = workObj->passages;

    std::int32_t count = workObj->passageCount;
    if (count == 0) {
        if (pathWorkDirectProbe(work) == 0) {
            return 0;
        }
        count = workObj->passageCount;
        if (count == 0) {
            return 0;
        }
    }

    if (workObj->followMode != 0) {
        if (static_cast<std::uint32_t>(count) < 2u) {
            return 1;
        }
        // Keep only the tail entry, at slot 0.
        const std::int32_t last = count - 1;
        ::gamecore::PassageWork* const dst = (count != 0) ? passages : nullptr;
        ::gamecore::PassageWork* src = nullptr;
        if (last < 20 && static_cast<std::uint32_t>(last) < static_cast<std::uint32_t>(count)) {
            src = passages + last;
        }
        std::memcpy(dst, src, 32);
        workObj->passageCount = 1;
        return 1;
    }

    if (workObj->directProbeDone == 0) {
        ::gamecore::PassageWork* const head = (0u < static_cast<std::uint32_t>(count)) ? passages : nullptr;  // s4
        if (head == nullptr) {
            return 0;
        }
        bool replan = false;
        if (head->routeEnd != 0 && pathWorkDirectRayProbe(work, work, head) != 0) {
            replan = true;
        } else if (pathWorkWideRayProbe(work, work, head)) {
            replan = true;
        } else if (workObj->areaIdx == 1 && workObj->execRayChk != 0 &&
                   pathWorkRayProbe(work, work, reinterpret_cast<std::uint8_t*>(&workObj->goalPos[0])) == 0) {
            replan = true;
        } else {
            const std::int32_t nearPointIdx = workObj->nearPointIdx;
            const std::int16_t headPointIdx = head->pointIdx;
            if (nearPointIdx != -1 && headPointIdx != -1 && nearPointIdx != headPointIdx &&
                ::selectNearestTarget(work, nearPointIdx, workObj->nearAreaIdx, headPointIdx, head->areaIdx) != 0) {
                ::gamecore::PathNode* const nodeTable = ::kernel::ps2mem::ps2ptr<::gamecore::PathNode>(
                    static_cast<std::uint32_t>(cell::gamecore::pathNodeTable));
                std::int32_t node = lookupPathPointByAreaIdx(workObj, head->pointIdx, head->areaIdx);
                for (;;) {
                    const ::gamecore::PathNode* const rec = &nodeTable[node];
                    if (node == rec->parentNode) {
                        break;
                    }
                    const ::gamecore::UserPathLineData* const lineData =
                        static_cast<const ::gamecore::UserPathLineData*>(
                            getLineDataByAreaIdx(workObj, rec->lineIdx, static_cast<std::uint32_t>(rec->areaIdx)));
                    if (lineData != nullptr && !(lineData->priority < 129u)) {
                        if (rec->lineIdx != head->lineIdx) {
                            replan = true;
                            break;
                        }
                        const std::int16_t parent = rec->parentNode;
                        if (parent == nodeTable[parent].parentNode) {
                            break;
                        }
                    }
                    node = rec->parentNode;
                }
            }
        }
        if (replan && pathWorkDirectProbe(work) == 0) {
            return 0;
        }
        count = workObj->passageCount;
    }

    if (count == 1) {
        if (std::memcmp(reinterpret_cast<std::uint8_t*>(&workObj->goalPos[0]), passages[0].pos, 12) == 0) {
            horsePathWallCorrect(work, owner);
            return 1;
        }
        count = workObj->passageCount;
    }
    if (count == 0) {
        return 0;
    }
    if (std::memcmp(reinterpret_cast<std::uint8_t*>(&workObj->goalPos[0]), passages[count - 1].pos, 12) != 0) {
        pathWorkRouteSearch(work);
    }
    pathWorkRouteComplete(work, (workObj->areaIdx == 1) ? 1 : 0);
    if (workObj->areaIdx != 1) {
        return 1;
    }

    count = workObj->passageCount;
    if (workObj->userPathMode == kUserPathModeAttain && static_cast<std::uint32_t>(count) < 4u &&
        !(static_cast<std::uint32_t>(count) < 2u)) {
        ::gamecore::PassageWork* const e0 = passages;  // count >= 2
        ::gamecore::PassageWork* const e1 = &passages[1];
        alignas(16) float hit[4];  // sp+0
        const std::uint32_t coliGroup = getPathColiGroupByType(1);
        if (pathDetectCollision2(work, hit, reinterpret_cast<const float*>(e0), reinterpret_cast<const float*>(e1),
                                 coliGroup) &&
            !pathWorkWideRayProbe(work, work, hit)) {
            const std::int16_t pointIdx = e0->pointIdx;
            const std::int32_t areaIdx = e0->areaIdx;
            e0->pointIdx = pointIdx;
            e0->areaIdx = areaIdx;
            e0->lineIdx = -1;
            e0->rayCut = 1;
            std::memcpy(e0->pos, hit, 16);
            e0->routeEnd = 0;
            e0->lock = 0;
            workObj->passageCount = 1;
            std::memcpy(workObj->attainPos, hit, 16);
            std::memcpy(workObj->goalPos, hit, 16);
            workObj->routePointIdx = e0->pointIdx;
            workObj->routeAreaIdx = e0->areaIdx;
            if (workObj->attainMode == 0) {
                ::manager::CharacterClass* const cls = ::manager::GetCharacterClass(static_cast<std::uint8_t*>(owner));
                ::gamecore::SCRDataCtrlWork* const ctrl = getSCRDataCtrlWork(owner);
                const std::int32_t stopMode =
                    _getStopCtrlModeBaseMoveWork(reinterpret_cast<const char*>(ctrl->moveCtrlWork));
                if (static_cast<std::int32_t>(cls->controlMode) != stopMode && workObj->passageCount != 0) {
                    ::gamecore::PassageWork* const passage0 = getPassageWork(work, 0u);
                    passage0->lock = 1;
                }
            }
        }
        pathWorkRouteComplete(work, 0);
    }
    horsePathWallCorrect(work, owner);
    return 1;
}

// Exact port of pathWorkEntryValidate (RETAIL GAMECORE 0x401F6870)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D8458 -- the entry point comes from getNearPoint
// (mode 1) and is kept at the two retail indices +0x88/+0x8C; the route point is then the nearest
// reachable point of the sorted list from it, falling back to the entry point
// UPGRADED: mods -- pathWorkEntryValidate is hookable
inline void pathWorkEntryValidate(void* pathWork) {
    AOM_MOD_HOOK(pathWorkEntryValidate, pathWork);
    std::uint8_t* const work = static_cast<std::uint8_t*>(pathWork);
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    std::int32_t entryPointIdx = -1;  // sp+0
    std::int32_t entryAreaIdx = -1;   // sp+4
    std::uint8_t* const list = reinterpret_cast<std::uint8_t*>(&workObj->sortedListCount);
    std::uint8_t* const entryPos = reinterpret_cast<std::uint8_t*>(&workObj->goalPos[0]);

    workObj->wayFinish = 0;
    workObj->passageCount = 0;
    if (getNearPoint(work, 1, &entryPointIdx, &entryAreaIdx, reinterpret_cast<std::uint8_t*>(&workObj->pointListCount),
                     work, 0, 0) == 0) {
        workObj->routeAreaIdx = -1;
        workObj->wayForRoute = 0;
        workObj->routePointIdx = -1;
        return;
    }
    workObj->entryPointIdx = entryPointIdx;
    workObj->entryAreaIdx = entryAreaIdx;
    workObj->wayForRoute = 1;
    // `lq` through the result with no null test, as the binary has it.
    const void* const entryData =
        getPointDataByAreaIdx(workObj, static_cast<std::uint32_t>(entryPointIdx), entryAreaIdx);
    std::memcpy(workObj->attainPos, entryData, 16);
    std::memcpy(entryPos, entryData, 16);

    execPointListSort(work, list, entryPos);
    const std::int32_t searchMode = (workObj->followMode == 0) ? 1 : 0;
    if (getNearPoint(work, 0, &workObj->routePointIdx, &workObj->routeAreaIdx, list, entryPos, searchMode, 1) == 0) {
        workObj->routePointIdx = entryPointIdx;
        workObj->routeAreaIdx = entryAreaIdx;
    }
}

// Exact port of pathWorkDistanceCheck (RETAIL GAMECORE 0x401F6D68)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D8828 -- user path work offsets
// (unnamed file-static of this TU, 123
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- pathWorkDistanceCheck is hookable
inline std::int32_t pathWorkDistanceCheck(void* pathWork) {
    AOM_MOD_HOOK(pathWorkDistanceCheck, pathWork);
    std::uint8_t* const work = static_cast<std::uint8_t*>(pathWork);  // a0
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    ::gamecore::PassageWork* const passages = workObj->passages;

    const std::int32_t count = workObj->passageCount;  // v1 -> t4
    if (count != 0) {                                  // 0x401D8830
        std::int32_t i = 0;                            // t2
        ::gamecore::PassageWork* cursor = passages;    // t3
        for (;;) {
            // 0x401D8848..0x401D8864: getPassageWork's bounds pair, inlined.  Out
            // of range leaves the slot pointer at 0 and the `lw` below still runs;
            // transcribed as the binary has it -- the two guards keep i in [0,18].
            ::gamecore::PassageWork* slot = nullptr;                                  // v0
            if (i < 20 &&                                                             // slti
                static_cast<std::uint32_t>(i) < static_cast<std::uint32_t>(count)) {  // sltu
                slot = cursor;
            }
            const std::int32_t sel = slot->areaIdx;  // t1, 0x401D8870
            if (sel >= 0) {                          // 0x401D8874 bltzl
                // 0x401D887C..0x401D88D4: scan the current area's records.
                const ::gamecore::PathAreaInfo* match = nullptr;  // v0
                ::gamecore::PathInfo* const area = &::gamecore::coopPathTableOf(workObj)[workObj->areaIdx];
                const std::int32_t recCount = area->entryCount;         // 0x401D8898
                if (recCount > 0) {                                     // 0x401D889C blez
                    const ::gamecore::PathAreaInfo* rec = area->rec00;  // a2
                    for (std::int32_t k = 0; k < recCount; ++k) {
                        // `lw v1,0(a1)` is a 4-BYTE PS2 pointer; a host 8-byte
                        // read would swallow the neighbouring word.
                        const std::uint32_t hdr = rec->pathData.addr;
                        if (sel ==
                            ::kernel::ps2mem::ps2ptr<const ::gamecore::PathDataHead>(static_cast<std::uint32_t>(hdr))
                                ->areaType) {
                            match = rec;  // 0x401D8868/6C
                            break;
                        }
                        ++rec;  // 0x401D88D0
                    }
                }
                if (match == nullptr) {  // 0x401D88D8
                    return 0;            // 0x401D8970/74
                }
            }
            ++i;                                                                         // 0x401D8878 / 0x401D88E0
            if (!(static_cast<std::uint32_t>(i) < static_cast<std::uint32_t>(count))) {  // 0x401D88E8
                break;
            }
            ++cursor;  // 0x401D88F0
        }
    }

    // 0x401D88F4: the near point selector.
    const std::int32_t nearSel = workObj->nearAreaIdx;    // t0
    if (nearSel >= 0) {                                   // 0x401D88F8 bltzl
        const ::gamecore::PathAreaInfo* match = nullptr;  // v0
        ::gamecore::PathInfo* const area = &::gamecore::coopPathTableOf(workObj)[workObj->areaIdx];
        const std::int32_t recCount = area->entryCount;
        if (recCount > 0) {                                     // 0x401D8928 blez
            const ::gamecore::PathAreaInfo* rec = area->rec00;  // a2 / a3
            for (std::int32_t k = 0; k < recCount; ++k) {
                const std::uint32_t hdr = rec->pathData.addr;
                if (nearSel == ::kernel::ps2mem::ps2ptr<const ::gamecore::PathDataHead>(static_cast<std::uint32_t>(hdr))
                                   ->areaType) {
                    match = rec;  // 0x401D8984/88
                    break;
                }
                ++rec;  // 0x401D8960
            }
        }
        if (match == nullptr) {  // 0x401D8968 bnel
            return 0;            // 0x401D8970/74
        }
    }

    // 0x401D8998: the route point selector.
    const std::int32_t routeSel = workObj->routeAreaIdx;  // a2
    if (routeSel < 0) {                                   // 0x401D8998 bltz
        return 1;                                         // 0x401D8A10/14
    }
    const ::gamecore::PathAreaInfo* match = nullptr;  // v0
    ::gamecore::PathInfo* const area = &::gamecore::coopPathTableOf(workObj)[workObj->areaIdx];
    const std::int32_t recCount = area->entryCount;
    if (recCount > 0) {                                     // 0x401D89C8 blez
        const ::gamecore::PathAreaInfo* rec = area->rec00;  // a0 / a1
        for (std::int32_t k = 0; k < recCount; ++k) {
            const std::uint32_t hdr = rec->pathData.addr;
            if (routeSel ==
                ::kernel::ps2mem::ps2ptr<const ::gamecore::PathDataHead>(static_cast<std::uint32_t>(hdr))->areaType) {
                match = rec;  // 0x401D8990/94
                break;
            }
            ++rec;  // 0x401D8A00
        }
    }
    if (match == nullptr) {  // 0x401D8A08
        return 0;            // 0x401D8970/74
    }
    return 1;  // 0x401D8A10/14
}

// Exact port of pathWorkClearEntries (PREVIEW GAMECORE 0x401DC260)
// (unnamed file-static of this TU, 49
// Name invented: not in the binary
// UPGRADED: mods -- pathWorkClearEntries is hookable
inline std::int32_t pathWorkClearEntries(::gamecore::UserPathWork* pathWork, void* goalPos, std::int16_t lineIdx,
                                         std::uint32_t areaIdx) {
    AOM_MOD_HOOK(pathWorkClearEntries, pathWork, goalPos, lineIdx, areaIdx);
    ::gamecore::UserPathWork* const work = pathWork;  // s2

    // 0x401DC274/78: a1 <- a2 and a2 <- a3 before the call, i.e. the caller's
    // lineIdx/areaIdx pair passes straight through.
    const ::gamecore::UserPathLineData* const lineData =
        static_cast<const ::gamecore::UserPathLineData*>(getLineDataByAreaIdx(work, lineIdx, areaIdx));  // s0
    if (lineData == nullptr) {                                                                           // 0x401DC29C
        return 0;  // 0x401DC300/04
    }

    // 0x401DC2A4 / 0x401DC2B8: the line's two endpoint records.  a2 is the
    // caller's areaIdx on both, and a1 is the halfword at +0x00 / +0x02.  Both
    // calls run before either result is tested.
    std::uint8_t* const ptA =
        static_cast<std::uint8_t*>(getPointDataByAreaIdx(work, lineData->pointA,
                                                         static_cast<std::int32_t>(areaIdx)));  // s3
    std::uint8_t* const ptB =
        static_cast<std::uint8_t*>(getPointDataByAreaIdx(work, lineData->pointB,
                                                         static_cast<std::int32_t>(areaIdx)));  // v0
    if (ptA == nullptr) {                                                                       // 0x401DC2C0 beql
        return 0;                                                                               // 0x401DC304
    }
    if (ptB == nullptr) {  // 0x401DC2C8
        return 0;          // 0x401DC300/04
    }

    // 0x401DC2F4 tail call: a0 = the caller's goalPos, a1/a2 = the two endpoints,
    // f12 = the line record's own width at +0x14.
    return ::check_distance_within_range(static_cast<const float*>(goalPos), reinterpret_cast<const float*>(ptA),
                                         reinterpret_cast<const float*>(ptB), lineData->width);
}

// 0x401D8F90.  Its provider collision/test_perpendicular_offset_collision.h is
// ACTIVE but is included AFTER this file, so the same non-inline-declaration trap
// applies here as to pathWorkRouteComplete above.
inline std::int32_t validateTriangleGeometryForCollision(std::uint8_t* obj, ::manager::CharacterClass* ctx1,
                                                         ::manager::CharacterClass* ctx2);

// 0x401d68d0.  Its provider animation/update_animation_slots.h is ACTIVE but is
// included AFTER this file, so the same non-inline-declaration trap applies.
inline void updateAnimationSlots(void* a0);

// Exact port of updateUserPathWork (RETAIL GAMECORE 0x401F3BA8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D5B20 -- user path work offsets; a change of the
// exec-ray-check flag re-probes, the horse type follows an attainment object only when its class byte
// +0x10C0 is set, the collision fallbacks take the path work, and mode 1 probes the goal through
// pathWorkRayProbe and rebuilds from the retail entry indices +0x88/+0x8C
// UPGRADED: mods -- updateUserPathWork is hookable
inline void updateUserPathWork(std::uintptr_t ownerObj, std::uintptr_t pathWorkAddr) {
    AOM_MOD_HOOK(updateUserPathWork, ownerObj, pathWorkAddr);
    using namespace vu0;

    void* const owner = reinterpret_cast<void*>(ownerObj);  // s7
    std::uint8_t* const s1 = reinterpret_cast<std::uint8_t*>(pathWorkAddr);
    ::gamecore::UserPathWork* const s1Obj = reinterpret_cast<::gamecore::UserPathWork*>(s1);
    ::manager::CharacterClass* const s6 =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ownerObj)));

    s1Obj->directProbeDone = 0;
    s1Obj->routeSearchDone = 0;
    std::memcpy(s1Obj->prevPos, s1Obj->pos, 16);
    s1Obj->nowPassagePointIdx = 0xffffffffu;
    s1Obj->nowPassageAreaIdx = 0xffffffffu;
    std::memcpy(s1Obj->pos, ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(s6->layout.posPtr.addr)),
                16);
    {
        const vec4f q =
            load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(s6->layout.quatPtr.addr)));
        const vec4f sq = vmul(q, q);
        vec4f r = vmr32(q);
        const vec4f m1 = vmul(r, q);
        r = vmr32(r);
        const vec4f m2 = vmul(r, q);
        vec4f dir;
        dir.z = (VF00.z - sq.x) - sq.y;
        dir.y = m1.y + m1.w;
        dir.x = m2.x - m2.y;
        dir.w = VF00.w - VF00.w;
        const float two = VF00.w + VF00.w;
        dir.x *= two;
        dir.y *= two;
        dir.z *= two;
        dir.z += VF00.w;
        store(s1Obj->frontDir, dir);
    }

    // Both stores sit in jal delay slots: +0x3AC takes the old +0x3A8 and +0x3A8 the new area, both
    // before setDataHeaderFromAreaIdx runs.
    const std::uint32_t prevArea = static_cast<std::uint32_t>(s1Obj->stageArea);
    const std::int32_t area = GetStageAreaNumberByPos(s1);
    s1Obj->prevStageArea = prevArea;
    s1Obj->stageArea = static_cast<std::uint32_t>(area);
    setDataHeaderFromAreaIdx(s1);

    if (pathWorkDistanceCheck(s1) == 0) {
        const std::int32_t prevMode = s1Obj->prevUserPathMode;
        s1Obj->entryAreaIdx = 0xffffffffu;
        s1Obj->routePointIdx = 0xffffffffu;
        s1Obj->routeAreaIdx = 0xffffffffu;
        s1Obj->nearPointIdx = 0xffffffffu;
        s1Obj->nearAreaIdx = 0xffffffffu;
        s1Obj->lastPassagePointIdx = 0xffffffffu;
        s1Obj->lastPassageAreaIdx = 0xffffffffu;
        s1Obj->nowPassagePointIdx = 0xffffffffu;
        s1Obj->nowPassageAreaIdx = 0xffffffffu;
        s1Obj->entryPointIdx = 0xffffffffu;
        if (prevMode == 0) {
            s1Obj->wayFinish = 0;
            pathWorkDirectProbe(s1);
        } else if (prevMode == 1) {
            resetPassageWork(s1Obj);
        }
    }

    std::uint8_t* const list = reinterpret_cast<std::uint8_t*>(&s1Obj->pointListCount);
    execPointListSort(s1, list, s1);
    std::int32_t* const nearPointIdx = &s1Obj->nearPointIdx;
    std::int32_t* const nearAreaIdx = &s1Obj->nearAreaIdx;
    const std::int32_t prevPointIdx = *nearPointIdx;
    const std::int32_t prevAreaIdx = *nearAreaIdx;
    getNearPoint(s1, 0, nearPointIdx, nearAreaIdx, list, s1, (s1Obj->followMode == 0) ? 1 : 0, 0);
    // When the pair moved, keep the old pair if it is closer than the new one by more than 0.5.
    if (prevPointIdx != -1 && prevAreaIdx != -1 && *nearPointIdx != prevPointIdx && *nearAreaIdx != prevAreaIdx &&
        ::evaluatePathEvent(s1, prevPointIdx, static_cast<std::uint32_t>(prevAreaIdx), s1, 0, 1, 0, nullptr) != 0) {
        const std::uint8_t* const newPt =
            static_cast<std::uint8_t*>(getPointDataByAreaIdx(s1Obj, *nearPointIdx, *nearAreaIdx));
        const std::uint8_t* const oldPt =
            static_cast<std::uint8_t*>(getPointDataByAreaIdx(s1Obj, prevPointIdx, prevAreaIdx));
        if (newPt != nullptr && oldPt != nullptr) {
            const vec4f dn = vsub(load(s1Obj->pos), load(newPt));
            const float distNew = vsqrt(dot3(dn, dn)) + 0.5f;
            const vec4f dold = vsub(load(s1Obj->pos), load(oldPt));
            const float distOld = vsqrt(dot3(dold, dold));
            if (distOld < distNew) {
                *nearPointIdx = prevPointIdx;
                *nearAreaIdx = prevAreaIdx;
            }
        }
    }

    if (s1Obj->prevExecRayChk != s1Obj->execRayChk) {
        s1Obj->wayFinish = 0;
        pathWorkDirectProbe(s1);
    }

    std::int32_t attainObj = s1Obj->attainObj;
    if (attainObj != 0 && s1Obj->attainLinked == 0) {
        s1Obj->attainObj = 0;
        attainObj = 0;
    }
    if (attainObj != 0) {
        ::manager::CharacterClass* const cc =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(attainObj)));
        vec4f goal =
            vadd(load(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cc->layout.posPtr.addr))),
                 load(s1Obj->attainOffset));
        goal.w = 1.0f;
        alignas(16) std::uint8_t goalBuf[16];
        store(goalBuf, goal);
        if ((s1Obj->areaIdx != 1 || cc->hasParentGeometry != 0) &&
            std::memcmp(reinterpret_cast<std::uint8_t*>(&s1Obj->goalPos[0]), goalBuf, 12) != 0) {
            s1Obj->attainUpdate = 1;
            std::memcpy(s1Obj->attainPos, goalBuf, 16);
            s1Obj->tempAttain = 0;
            s1Obj->wayFinish = 0;
        }
    }

    std::int32_t mode = s1Obj->userPathMode;
    if (mode == kUserPathModeAttain && static_cast<std::int32_t>(s1Obj->attainUpdate) != 0) {
        std::uint8_t* const goalPos = reinterpret_cast<std::uint8_t*>(&s1Obj->attainPos[0]);   // s3
        std::uint8_t* const list2 = reinterpret_cast<std::uint8_t*>(&s1Obj->sortedListCount);  // s4
        execPointListSort(s1, list2, goalPos);
        // UNRECOVERABLE: sp+0x10 / sp+0x14 are getNearPoint's outputs and are committed below even on the
        // paths where no call wrote them (stale stack in the binary).  CHOICE: 0; tie-breaker: deterministic.
        std::int32_t outPointIdx = 0;
        std::int32_t outAreaIdx = 0;
        for (std::int32_t attempts = 0;;) {
            if (getNearPoint(s1, 0, &outPointIdx, &outAreaIdx, list2, goalPos, (s1Obj->followMode == 0) ? 1 : 0, 1) !=
                0) {
                if (outPointIdx == s1Obj->routePointIdx && outAreaIdx == s1Obj->routeAreaIdx) {
                    ::gamecore::PassageWork* const tail =
                        getPassageWork(s1, static_cast<std::uint32_t>(s1Obj->passageCount) - 1u);
                    if (tail != nullptr) {
                        bool accept;
                        if (std::memcmp(reinterpret_cast<std::uint8_t*>(&s1Obj->goalPos[0]), tail->pos, 12) != 0) {
                            accept = s1Obj->execRayChk == 0 && s1Obj->areaIdx == 1;
                        } else {
                            const std::int16_t tailLine = tail->lineIdx;
                            const std::int32_t tailArea = tail->areaIdx;
                            const ::gamecore::UserPathLineData* const lineData =
                                static_cast<const ::gamecore::UserPathLineData*>(
                                    getLineDataByAreaIdx(s1Obj, static_cast<std::uint32_t>(tailLine), tailArea));
                            accept = s1Obj->passageCount != 1 || lineData == nullptr || lineData->priority < 129u ||
                                     pathWorkClearEntries(s1Obj, goalPos, tailLine, tailArea) != 0;
                            if (std::memcmp(reinterpret_cast<std::uint8_t*>(&s1Obj->prevAttainDir[0]),
                                            reinterpret_cast<std::uint8_t*>(&s1Obj->attainDir[0]), 12) != 0 &&
                                s1Obj->attainDirOn != 0) {
                                accept = false;
                            }
                        }
                        if (accept) {
                            std::memcpy(tail->pos, goalPos, 16);
                            s1Obj->attainUpdate = 0;
                        }
                    }
                } else {
                    for (std::uint32_t idx = 0; idx < static_cast<std::uint32_t>(s1Obj->passageCount); ++idx) {
                        ::gamecore::PassageWork* const entry = getPassageWork(s1, idx);
                        if (entry->routeEnd != 0 && outPointIdx == static_cast<std::int32_t>(entry->pointIdx) &&
                            outAreaIdx == entry->areaIdx) {
                            s1Obj->passageCount = idx + 1;
                            appendPassageEntry(s1, s1Obj->routePointIdx, s1Obj->routeAreaIdx, goalPos, -1);
                            s1Obj->attainUpdate = 0;
                            break;
                        }
                    }
                }
                break;
            }
            std::int32_t probe = s1Obj->createTempAttain;
            if (probe == 0) {
                break;
            }
            if (attempts == 0) {
                bool hit = false;
                if (probe == 1) {
                    const std::uint32_t coli = getPathColiGroupByType(static_cast<std::uint32_t>(s1Obj->areaIdx));
                    if (pathDetectCollision(s1, reinterpret_cast<float*>(goalPos), reinterpret_cast<const float*>(s1),
                                            goalPos, coli)) {
                        s1Obj->tempAttain = 1;
                        hit = true;
                    } else {
                        probe = s1Obj->createTempAttain;
                    }
                }
                if (!hit) {
                    if (probe != 2) {
                        break;
                    }
                    const std::uint32_t coli = getPathColiGroupByType(static_cast<std::uint32_t>(s1Obj->areaIdx));
                    if (!pathDetectCollision2(s1, reinterpret_cast<float*>(goalPos), reinterpret_cast<const float*>(s1),
                                              reinterpret_cast<const float*>(goalPos), coli)) {
                        break;
                    }
                    s1Obj->tempAttain = 1;
                }
            }
            ++attempts;
            if (attempts >= 2) {
                break;
            }
        }
        s1Obj->routeAreaIdx = outAreaIdx;
        s1Obj->routePointIdx = outPointIdx;
        std::memcpy(s1Obj->goalPos, s1Obj->attainPos, 16);
        mode = s1Obj->userPathMode;
    }

    if (mode != s1Obj->prevUserPathMode) {
        if (mode == kUserPathModeAttain) {
            s1Obj->wayFinish = 0;
            pathWorkDirectProbe(s1);
            mode = s1Obj->userPathMode;
        } else if (mode < kUserPathModeRoute) {
            if (mode == kUserPathModeNone) {
                s1Obj->wayFinish = 0;
            }
        } else if (mode == kUserPathModeRoute) {
            pathWorkEntryValidate(s1);
            mode = s1Obj->userPathMode;
        }
    }

    if (mode == kUserPathModeAttain) {
        bool run = true;
        if (static_cast<std::int32_t>(s1Obj->attainUpdate) != 0) {
            s1Obj->wayFinish = 0;
            run = pathWorkDirectProbe(s1) != 0;
        }
        if (run && s1Obj->wayFinish == 0) {
            processUserPathWorkState(s1, owner);
        }
        mode = s1Obj->userPathMode;
    } else if (mode == kUserPathModeRoute) {
        std::int32_t ranged = s1Obj->wayForRoute;
        if (ranged == 0 && s1Obj->passageCount == 0) {
            pathWorkEntryValidate(s1);
            ranged = s1Obj->wayForRoute;
        }
        if (ranged != 0) {
            if (pathWorkRayProbe(s1, s1, reinterpret_cast<std::uint8_t*>(&s1Obj->goalPos[0])) != 0) {
                processUserPathWorkState(s1, owner);
            } else {
                s1Obj->wayForRoute = 0;
                s1Obj->routeAreaIdx = -1;
                s1Obj->routePointIdx = -1;
                resetPassageWork(s1Obj);
                appendPassageFromPoint(s1, s1Obj->entryPointIdx, s1Obj->entryAreaIdx, -1);
                markPassageConsumed(s1Obj);
            }
            ranged = s1Obj->wayForRoute;
        }
        if (ranged == 0) {
            updateAnimationSlots(s1);
        }
        mode = s1Obj->userPathMode;
    }

    if (mode == kUserPathModeAttain) {
        s1Obj->attainUpdate = 0;
    }
    if (mode != kUserPathModeNone) {
        ::gamecore::PassageWork* const head = getPassageWork(s1, 0);
        if (head == nullptr) {
            mode = s1Obj->userPathMode;
        } else {
            while (validateTriangleGeometryForCollision(s1, s6, s6) != 0) {
            }
            mode = s1Obj->userPathMode;
            if (mode == kUserPathModeRoute && s1Obj->wayForRoute != 0 &&
                (s1Obj->passageCount == 0 || s1Obj->routePointIdx == static_cast<std::int32_t>(head->pointIdx))) {
                s1Obj->wayForRoute = 0;
                s1Obj->routeAreaIdx = -1;
                s1Obj->routePointIdx = -1;
                resetPassageWork(s1Obj);
                appendPassageFromPoint(s1, static_cast<std::int32_t>(head->pointIdx), head->areaIdx, -1);
                markPassageConsumed(s1Obj);
                mode = s1Obj->userPathMode;
            }
        }
    }

    const std::int32_t rayFlag = s1Obj->execRayChk;
    std::memcpy(s1Obj->prevAttainDir, s1Obj->attainDir, 16);
    s1Obj->prevUserPathMode = mode;
    s1Obj->prevExecRayChk = rayFlag;
}

// Exact port of pathWorkCanSkipEntry (RETAIL GAMECORE 0x401F8170)
// Name invented: not in the binary
// The head passage entry may be dropped when neither leg to the next entry hits the self-col object
// and the next entry is not further off the forward axis (or the turn stays inside the reduction cos).
inline bool pathWorkCanSkipEntry(std::uint8_t* work) {
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    ::gamecore::PassageWork* const passages = workObj->passages;
    using namespace vu0;

    const std::int32_t count = workObj->passageCount;
    ::gamecore::PassageWork* const e0 = (count != 0) ? passages : nullptr;                                  // s2
    ::gamecore::PassageWork* const e1 = (1u < static_cast<std::uint32_t>(count)) ? &passages[1] : nullptr;  // s1
    alignas(16) std::uint8_t outHit[80];

    std::int32_t selfCol = workObj->selfCol;
    if (selfCol != 0 && ::manager::ClipCollisionDirectCallBackOneObj(
                            outHit, reinterpret_cast<const float*>(work), reinterpret_cast<float*>(e1),
                            static_cast<unsigned long long>(static_cast<std::uint32_t>(selfCol)), 0, 0, 0, 0) != 0) {
        return false;
    }
    selfCol = workObj->selfCol;
    if (selfCol != 0 && ::manager::ClipCollisionDirectCallBackOneObj(
                            outHit, reinterpret_cast<const float*>(e0), reinterpret_cast<float*>(e1),
                            static_cast<unsigned long long>(static_cast<std::uint32_t>(selfCol)), 0, 0, 0, 0) != 0) {
        return false;
    }
    const float cosLimit = workObj->reductionCos;
    if (cosLimit == -1.0f) {
        return true;
    }
    const vec4f toE0 = normalize3(vsub(load(e0), load(workObj->pos)));  // sp+160
    const vec4f toE1 = normalize3(vsub(load(e1), load(workObj->pos)));  // sp+176
    const float dot0 = dot3(load(workObj->frontDir), toE0);
    const float dot1 = dot3(load(workObj->frontDir), toE1);
    if (!(dot0 <= dot1) && !(cosLimit <= dot1)) {
        return false;
    }

    vec4f nextDir;  // sp+192
    if (static_cast<std::uint32_t>(count) < 3u) {
        if (workObj->attainDirOn == 0) {
            return true;
        }
        nextDir = load(workObj->attainDir);
    } else {
        ::gamecore::PassageWork* const e2 = (2u < static_cast<std::uint32_t>(count)) ? &passages[2] : nullptr;
        nextDir = normalize3(vsub(load(e2), load(e1)));
    }
    const vec4f leg = normalize3(vsub(load(e1), load(e0)));  // sp+208
    const float turn1 = dot3(toE1, nextDir);
    const float turn0 = dot3(leg, nextDir);
    if (turn0 <= turn1) {
        return true;
    }
    return cosLimit <= turn1;
}

// Exact port of pathWorkRouteComplete (RETAIL GAMECORE 0x401F5D70)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D7A40 -- user path work offsets; always works on the
// first two passage entries, the horse type keeps a held point pair, every drop needs
// pathWorkCanSkipEntry, and the wide-ray checks go through the path work's own ray probes
// UPGRADED: mods -- pathWorkRouteComplete is hookable
inline void pathWorkRouteComplete(void* pathWork, std::int32_t horsePath) {
    AOM_MOD_HOOK(pathWorkRouteComplete, pathWork, horsePath);
    std::uint8_t* const work = static_cast<std::uint8_t*>(pathWork);  // s0
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    ::gamecore::PassageWork* const passages = workObj->passages;

    auto dropHead = [passages, workObj]() -> std::int32_t {
        std::int32_t count = workObj->passageCount;
        if (count == 0) {
            return count;
        }
        if (count - 1 != 0) {
            ::gamecore::PassageWork* src = &passages[1];
            for (std::uint32_t i = 0;;) {
                std::uint64_t q[4];
                std::memcpy(q, src, 32);
                ++i;
                std::memcpy(src - 1, q, 32);
                (src - 1)->lock = 0;
                count = workObj->passageCount;
                ++src;
                if (!(i < static_cast<std::uint32_t>(count - 1))) {
                    break;
                }
            }
        }
        workObj->passageCount = count - 1;
        return count - 1;
    };
    auto republish = [workObj]() {
        std::uint8_t cur[16];
        std::memcpy(cur, workObj->pos, 16);
        workObj->attainSweepIdx = -1;
        std::memcpy(workObj->tmpBasePos, cur, 16);
        std::memcpy(workObj->passageStartPos, cur, 16);
    };

    if (workObj->execRayChk == 0) {
        return;
    }
    std::int32_t count = workObj->passageCount;
    if (static_cast<std::uint32_t>(count) < 2u) {
        return;
    }
    if ((count != 0 ? passages : nullptr)->lock != 0) {
        return;
    }
    for (;;) {
        ::gamecore::PassageWork* const e0 = (count != 0) ? passages : nullptr;                                  // s3
        ::gamecore::PassageWork* const e1 = (1u < static_cast<std::uint32_t>(count)) ? &passages[1] : nullptr;  // s5
        ::gamecore::UserPathLineData* const line0 = static_cast<::gamecore::UserPathLineData*>(
            getLineDataByAreaIdx(workObj, static_cast<std::uint32_t>(e0->lineIdx),
                                 e0->areaIdx));  // s2
        ::gamecore::UserPathLineData* const line1 = static_cast<::gamecore::UserPathLineData*>(
            getLineDataByAreaIdx(workObj, static_cast<std::uint32_t>(e1->lineIdx),
                                 e1->areaIdx));  // s4
        if (e0->rayCut == 0) {
            return;
        }
        count = workObj->passageCount;
        if (horsePath != 0 && static_cast<std::uint32_t>(count) < 4u) {
            const ::gamecore::UserPathPointData* const p0 = static_cast<const ::gamecore::UserPathPointData*>(
                getPointDataByAreaIdx(workObj, static_cast<std::uint32_t>(e0->pointIdx), e0->areaIdx));
            const ::gamecore::UserPathPointData* const p1 = static_cast<const ::gamecore::UserPathPointData*>(
                getPointDataByAreaIdx(workObj, static_cast<std::uint32_t>(e1->pointIdx), e1->areaIdx));
            if (p0 != nullptr && (p0->flags & 1) != 0) {
                if (p1 == nullptr || (p1->flags & 1) == 0) {
                    return;
                }
            }
            count = workObj->passageCount;
        }

        const bool wide0 = line0 != nullptr && !(line0->priority < 129u);
        const bool wide1 = line1 != nullptr && !(line1->priority < 129u);
        if (count == 2 &&
            std::memcmp(reinterpret_cast<std::uint8_t*>(&workObj->goalPos[0]), passages[1].pos, 12) == 0 && wide0) {
            if (::checkPathCollision(reinterpret_cast<const float*>(work), reinterpret_cast<const float*>(e0),
                                     reinterpret_cast<const float*>(e1), line0, work) == 0) {
                return;
            }
            if (pathWorkCanSkipEntry(work) == 0) {
                return;
            }
            e1->lineIdx = e0->lineIdx;
            dropHead();
            republish();
            return;
        }
        if (line0 != nullptr) {
            if (wide0) {
                return;
            }
        } else if (wide1) {
            if (::pathCollisionWrapperVariant(reinterpret_cast<const float*>(work), reinterpret_cast<const float*>(e0),
                                              reinterpret_cast<const float*>(e1), line1, work) == 0) {
                return;
            }
            if (pathWorkCanSkipEntry(work) == 0) {
                return;
            }
            count = dropHead();
            republish();
            if (static_cast<std::uint32_t>(count) < 2u) {
                return;
            }
            continue;
        }
        if (wide1) {
            return;
        }

        if (pathWorkWideRayProbe(work, work, e1)) {
            if (pathWorkHasWideRay(workObj) == 0) {
                return;
            }
            count = workObj->passageCount;
            if (pathWorkDirectRayProbe(work, work, (1u < static_cast<std::uint32_t>(count)) ? &passages[1] : nullptr) !=
                0) {
                return;
            }
            count = workObj->passageCount;
            if (pathWorkWideRayProbe(work, work, (0u < static_cast<std::uint32_t>(count)) ? passages : nullptr)) {
                return;
            }
            count = workObj->passageCount;
            if (!pathWorkWideRayProbe(work, (0u < static_cast<std::uint32_t>(count)) ? passages : nullptr,
                                      (1u < static_cast<std::uint32_t>(count)) ? &passages[1] : nullptr)) {
                return;
            }
        }
        if (pathWorkCanSkipEntry(work) == 0) {
            return;
        }
        count = dropHead();
        republish();
        if (static_cast<std::uint32_t>(count) < 2u) {
            return;
        }
    }
}

// Exact port of horsePathWallCorrect (RETAIL GAMECORE 0x401F8448)
// Name invented: not in the binary
// On the horse path type with a single passage entry: if the straight run to that entry meets a
// wall edge of the character's edge-link DB, and the wall faces the run or both side rays (offset by
// the class half width) hit walls on opposite sides, the entry is pulled back to 0.1 short of the
// hit and becomes the goal; unless the attain mode is set or the move work is already stopped, the
// first passage entry is locked.
inline void horsePathWallCorrect(std::uint8_t* work, void* owner) {
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    ::gamecore::PassageWork* const passages = workObj->passages;
    using namespace vu0;

    if (workObj->areaIdx != 1) {
        return;
    }
    if (workObj->passageCount != 1) {
        return;
    }
    const float radius = 3.0f;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(static_cast<std::uint8_t*>(owner));
    ::gamecore::PassageWork* const slot0 = (workObj->passageCount != 0) ? passages : nullptr;

    alignas(16) std::uint8_t hit[32];     // sp+0: hit position, sp+16: wall normal
    alignas(16) std::uint8_t target[16];  // sp+32
    alignas(16) std::uint8_t dir[16];     // sp+48
    alignas(16) std::uint8_t hitA[32];    // sp+64
    alignas(16) std::uint8_t hitB[32];    // sp+96
    std::memcpy(target,
                ::kernel::ps2mem::ps2ptr<const std::uint8_t>(
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(slot0))),
                16);
    reinterpret_cast<float*>(target)[1] = reinterpret_cast<const float*>(work)[1];

    const std::int32_t edgeDB = cc->collisionEdgeLinkDB;
    ::manager::ReconstructCollisionEdgeLinkDBVWallFinder(edgeDB, &cc->collisionFinderCount);
    if (!::manager::ClipEdgeLinkDBFinder(reinterpret_cast<float*>(hit),
                                         static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(work)),
                                         reinterpret_cast<const float*>(target), cc->collisionEdgeLinkDB, radius)) {
        return;
    }

    bool pull = false;  // s7
    store(dir, normalize3(vsub(load(target), load(workObj->pos))));
    std::uint32_t minDotBits = 0xbf708fb2u;  // -0.94
    float minDot;
    std::memcpy(&minDot, &minDotBits, 4);
    if (dot3(load(dir), load(hit + 16)) < minDot) {
        pull = true;
    } else {
        vec4f side = cross3(load(dir), load(::YUnitVector));
        side.w = 0.0f;
        side = normalize3(side);
        const float halfWidth = cc->collisionSphereRadius;
        side.x *= halfWidth;
        side.y *= halfWidth;
        side.z *= halfWidth;
        // aFrom / bFrom reach ClipEdgeLinkDBFinder as 32-bit words: PS2-addressable, not host stack.
        static thread_local const std::uintptr_t s_from = ::kernel::ps2mem::createPartition(32, 0x10);
        std::uint8_t* const aFrom = reinterpret_cast<std::uint8_t*>(s_from);  // sp+128
        std::uint8_t* const bFrom = aFrom + 16;                               // sp+144
        alignas(16) std::uint8_t aTo[16];                                     // sp+160
        alignas(16) std::uint8_t bTo[16];                                     // sp+176
        store(aFrom, vadd(load(workObj->pos), side));
        store(aTo, vadd(load(target), side));
        store(bFrom, vsub(load(workObj->pos), side));
        store(bTo, vsub(load(target), side));
        const bool wallA = ::manager::ClipEdgeLinkDBFinder(
            reinterpret_cast<float*>(hitA), static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(aFrom)),
            reinterpret_cast<const float*>(aTo), cc->collisionEdgeLinkDB, radius);
        const bool wallB = ::manager::ClipEdgeLinkDBFinder(
            reinterpret_cast<float*>(hitB), static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(bFrom)),
            reinterpret_cast<const float*>(bTo), cc->collisionEdgeLinkDB, radius);
        if (wallA && wallB) {
            alignas(16) float quat[4];  // sp+224
            ::kernel::GetQuaternionByAxisDirZY(quat, reinterpret_cast<const float*>(dir), ::YUnitVector);

            // The quaternion's first matrix row; the binary transposes the rotation, so the X of each
            // transformed normal is that row dotted with it.
            vec4f vf11 = load(quat);
            const vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};
            vec4f acc = vopmula(vf11, vf12);
            vf11 = {acc.x, acc.y, acc.z, vf11.w};
            const vec4f vf10 = vmadd(acc, vf11, vf12);
            const vec4f vf13 = vmul(vf11, vf10);
            acc = vopmula(vf11, vf10);
            vec4f vf15 = vmaddbc_w(acc, vf10, vf11);
            vec4f vf16 = vmsubbc_w(acc, vf10, vf11);
            acc = vopmula(vf13, vf12);
            vec4f vf17 = vmadd(acc, vf13, vf12);
            acc = vopmula(vf15, vf12);
            vf15 = vmadd(acc, VF00, VF00);
            vec4f vf14 = vsub(vf12, vf17);
            vf17 = vmove_yz(vf17, vf14);
            vf14 = vmove_y(vf14, vf16);
            vf16 = vmove_y(vf16, vf15);
            vf15 = vmove_y(vf15, vf17);
            vf14 = vmove_z(vf14, vf15);
            const vec4f row0 = vf14;
            const vec4f nA = load(hitA + 16);
            const vec4f nB = load(hitB + 16);
            const float xA = row0.x * nA.x + row0.y * nA.y + row0.z * nA.z;
            const float xB = row0.x * nB.x + row0.y * nB.y + row0.z * nB.z;
            if (0.0f < xA && xB < 0.0f) {
                pull = true;
            }
        }
    }
    if (!pull) {
        return;
    }

    vec4f back = normalize3(vsub(load(workObj->pos), load(hit)));
    back.x *= 0.1f;
    back.y *= 0.1f;
    back.z *= 0.1f;
    alignas(16) std::uint8_t goal[16];  // sp+208
    store(goal, vadd(load(hit), back));
    reinterpret_cast<float*>(goal)[3] = 1.0f;

    ::gamecore::PassageWork* const entry = passages;
    const std::int32_t nearPointIdx = workObj->nearPointIdx;
    const std::int32_t nearAreaIdx = workObj->nearAreaIdx;
    entry->rayCut = 1;
    entry->pointIdx = static_cast<std::int16_t>(nearPointIdx);
    entry->areaIdx = nearAreaIdx;
    entry->lineIdx = -1;
    std::memcpy(entry->pos, goal, 16);
    entry->routeEnd = 0;
    entry->lock = 0;
    std::memcpy(workObj->goalPos, goal, 16);
    workObj->routePointIdx = nearPointIdx;
    workObj->routeAreaIdx = nearAreaIdx;
    workObj->passageCount = 1;
    std::memcpy(workObj->attainPos, goal, 16);
    if (workObj->attainMode != 0) {
        return;
    }
    ::manager::CharacterClass* const cls = ::manager::GetCharacterClass(static_cast<std::uint8_t*>(owner));
    ::gamecore::SCRDataCtrlWork* const ctrl = getSCRDataCtrlWork(owner);
    const std::int32_t stopMode = _getStopCtrlModeBaseMoveWork(reinterpret_cast<const char*>(ctrl->moveCtrlWork));
    if (static_cast<std::int32_t>(cls->controlMode) == stopMode) {
        return;
    }
    if (workObj->passageCount == 0) {
        return;
    }
    ::gamecore::PassageWork* const passage0 = getPassageWork(work, 0u);
    passage0->lock = 1;
}

bool getWayFinish(int pathWork);

// Exact port of updateUserPathWorkEx (RETAIL GAMECORE 0x401FBCE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DC910 -- user path work offsets, retail pathDetectCollision2, pi/180 multiply
// UPGRADED: mods -- updateUserPathWorkEx is hookable
inline void updateUserPathWorkEx(void* ownerObj, void* pathWork, std::int32_t param3) {
    AOM_MOD_HOOK(updateUserPathWorkEx, ownerObj, pathWork, param3);
    using namespace ::vu0;
    std::uint8_t* const work = static_cast<std::uint8_t*>(pathWork);
    ::gamecore::UserPathWorkEx* const workPathEx = reinterpret_cast<::gamecore::UserPathWorkEx*>(work);
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    const std::intptr_t wh = reinterpret_cast<std::intptr_t>(work);
    const auto owner64 = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(ownerObj));
    const auto target64 = static_cast<std::uint64_t>(static_cast<std::uint32_t>(param3));
    float degToRad;  // pi/180 as the binary stores it (0x3C8EFA35)
    {
        const std::uint32_t bits = 0x3c8efa35u;
        std::memcpy(&degToRad, &bits, 4);
    }

    uint8_t* const s5 = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(static_cast<uint8_t*>(ownerObj)));
    uint8_t* const s6 = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param3))));
    std::uint8_t* const lc1 = s5;
    ::manager::LayoutClass* const lc1Obj = reinterpret_cast<::manager::LayoutClass*>(lc1);
    std::uint8_t* const lc2 = s6;

    workPathEx->goalPointFinish = 0u;
    workPathEx->subPointFinish = 0u;
    workPathEx->childSubPointFinish = 0u;
    bool rootChanged = false;
    if (reinterpret_cast<std::uint64_t&>(workPathEx->groupId[0]) !=
            reinterpret_cast<std::uint64_t&>(workPathEx->prevGroupId[0]) ||
        static_cast<std::uint32_t>(workPathEx->forceInit) != 0u) {
        workPathEx->rootPointIdx = static_cast<std::uint32_t>(
            getRootPointIdxForGroupID(work, static_cast<std::int32_t>(workPathEx->groupId[0]),
                                      static_cast<std::int32_t>(workPathEx->groupId[1]), &workPathEx->gpAreaType));
        rootChanged = true;
    }

    alignas(16) float hitPos[4];
    alignas(16) float standoffPos[4];
    alignas(16) float dirToSub[4];
    alignas(16) float dir[4];
    alignas(16) float attainPos[4];

    if (static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->exMode)) !=
            static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->prevExMode)) ||
        rootChanged) {
        resetAttackWork(owner64);
        bool toMode0 = false;
        switch (
            static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->exMode)) + 1)) {
        case kUserPathExNone + 1:
            ::resetTwoFields(work);
            setUserPathMode(static_cast<int>(wh), static_cast<std::uint32_t>(-1));
            break;
        case kUserPathExAttain + 1:
            ::resetTwoFields(work);
            toMode0 = true;
            break;
        case kUserPathExRoute + 1:
            ::resetTwoFields(work);
            setUserPathMode(static_cast<int>(wh), 1u);
            break;
        case kUserPathExSubPointAngle + 1:
        case kUserPathExSubPointDir + 1:
        case kUserPathExSubPointDirAngle + 1:
            ::findClosestPathPoint(work, lc1, lc2);
            ::attainClosestChildSubPoint(work, lc1);
            break;
        case kUserPathExGoalPos + 1:
        case kUserPathExGoalPosDir + 1: {
            ::findClosestPathPoint(work, lc1, lc2);
            void* const goal = getGoalPointDataByAreaIdx(
                work, static_cast<std::uint32_t>(workPathEx->gpIdx),
                static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->gpAreaType)));
            ::gamecore::UserPathSubPointData* sub =
                static_cast<::gamecore::UserPathSubPointData*>(getSubPointDataByAreaIdx(
                    workObj, static_cast<std::uint32_t>(workPathEx->subPointIdx),
                    static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->gpAreaType))));
            if (goal == nullptr)
                break;
            if (sub == nullptr &&
                static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->exMode)) == kUserPathExGoalPosDir) {
                ::attainClosestChildSubPoint(work, lc1);
                sub = static_cast<::gamecore::UserPathSubPointData*>(getSubPointDataByAreaIdx(
                    workObj, static_cast<std::uint32_t>(workPathEx->subPointIdx),
                    static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->gpAreaType))));
            }
            if (sub == nullptr ||
                static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->gpIdx)) != sub->parentPointIdx) {
                setAttainmentPos(wh, goal);
                toMode0 = true;
                break;
            }
            store(dir, vsub(load(goal), load(sub)));
            dir[1] = 0.0f;
            {
                const vec4f v = load(dir);
                const vec4f sq = vmul(v, v);
                const float q = vrsqrt(1.0f, sq.x + sq.y + sq.z);
                store(dir, vec4f{v.x * q, v.y * q, v.z * q, v.w});
            }
            const bool hit =
                pathDetectCollision2(work, hitPos, sub->pos, static_cast<const float*>(goal),
                                     static_cast<std::uint32_t>(getPathColiGroup(static_cast<std::uint32_t>(wh))));
            std::memcpy(attainPos, hit ? static_cast<const void*>(hitPos) : static_cast<const void*>(goal), 16);
            if (static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->exMode)) == kUserPathExGoalPos)
                setAttainmentPos(wh, attainPos);
            else
                setAttainmentPosAndDir(wh, attainPos, dir);
            toMode0 = true;
            break;
        }
        case kUserPathExGoalOwnerSide + 1: {
            ::findClosestPathPoint(work, lc1, lc2);
            void* const goal = getGoalPointDataByAreaIdx(
                work, static_cast<std::uint32_t>(workPathEx->gpIdx),
                static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->gpAreaType)));
            if (goal == nullptr)
                break;
            ::manager::LayoutClass* const lcNow = ::manager::GetLayoutClass(static_cast<uint8_t*>(ownerObj));
            const std::uint8_t* const pos = ::kernel::ps2mem::ps2ptr<const std::uint8_t>(lcNow->posPtr.addr);
            store(dir, vsub(load(pos), load(goal)));
            dir[1] = 0.0f;
            {
                const vec4f v = load(dir);
                const vec4f sq = vmul(v, v);
                const float q = vrsqrt(1.0f, sq.x + sq.y + sq.z);
                store(dir, vec4f{v.x * q, v.y * q, v.z * q, v.w});
            }
            const float scale = workPathEx->gpCalcDist;
            const vec4f d = load(dir);
            store(standoffPos, vadd(vec4f{d.x * scale, d.y * scale, d.z * scale, d.w}, load(goal)));
            standoffPos[3] = 1.0f;
            store(dir, vec4f{d.x * -1.0f, d.y * -1.0f, d.z * -1.0f, d.w});
            dir[3] = 1.0f;
            setAttainmentPosAndDirAndLock(wh, standoffPos, dir);
            toMode0 = true;
            break;
        }
        case kUserPathExGoalTargetSide + 1:
            ::findClosestPathPoint(work, lc1, lc2);
            ::computeScaledDirectionPos(work, lc2);
            break;
        case kUserPathExChildSubPoint + 1:
            reinterpret_cast<std::uint32_t&>(workPathEx->pPointPassageNum) = 0u;
            ::findClosestPathPoint(work, lc1, lc2);
            workPathEx->childSubPointIdx = static_cast<std::uint32_t>(selectRandomChildSubPoint(
                work, static_cast<std::uint32_t>(workPathEx->gpIdx), -1,
                static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->gpAreaType))));
            ::set_attainment_from_subpoint(work);
            break;
        case kUserPathExTargetObj + 1:
            ::resetTwoFields(work);
            setAttainmentObj(wh, static_cast<std::intptr_t>(param3));
            toMode0 = true;
            break;
        default:
            break;
        }
        if (toMode0)
            setUserPathMode(static_cast<int>(wh), 0u);
    } else {
        switch (
            static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->exMode)) + 1)) {
        case kUserPathExNone + 1:
        case kUserPathExAttain + 1:
        case kUserPathExRoute + 1:
            updateAttackWork2(owner64, target64);
            break;
        case kUserPathExSubPointAngle + 1:
        case kUserPathExSubPointDir + 1:
        case kUserPathExSubPointDirAngle + 1: {
            updateAttackWork2(owner64, target64);
            if (static_cast<std::uint32_t>(workPathEx->subPointIdx) == 0xFFFFFFFFu)
                break;
            ::gamecore::UserPathSubPointData* const sub =
                static_cast<::gamecore::UserPathSubPointData*>(getSubPointDataByAreaIdx(
                    workObj, static_cast<std::uint32_t>(workPathEx->subPointIdx),
                    static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->gpAreaType))));
            void* const goal = getGoalPointDataByAreaIdx(
                work, static_cast<std::uint32_t>(workPathEx->gpIdx),
                static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->gpAreaType)));
            if (getWayFinish(static_cast<int>(wh))) {
                workPathEx->subPointFinish = 1u;
                break;
            }
            const std::int32_t passages = getPassageNum(work);
            if (passages != 1)
                break;
            const std::uint8_t* const pos = ::kernel::ps2mem::ps2ptr<const std::uint8_t>(lc1Obj->posPtr.addr);
            store(dirToSub, vsub(load(sub), load(pos)));
            store(dir, vsub(load(goal), load(sub)));
            {
                const vec4f v = load(dirToSub);
                const vec4f sq = vmul(v, v);
                const float q = vrsqrt(1.0f, sq.x + sq.y + sq.z);
                store(dirToSub, vec4f{v.x * q, v.y * q, v.z * q, v.w});
            }
            {
                const vec4f v = load(dir);
                const vec4f sq = vmul(v, v);
                const float q = vrsqrt(1.0f, sq.x + sq.y + sq.z);
                store(dir, vec4f{v.x * q, v.y * q, v.z * q, v.w});
            }
            if (static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->exMode)) == kUserPathExSubPointAngle) {
                const float cosLimit = ::kernel::iosGetCosf(sub->attainDirAngleDeg * degToRad);
                const vec4f p = vmul(load(dirToSub), load(dir));
                if (cosLimit < (p.x + p.y) + p.z) {
                    workPathEx->exAttainMode = static_cast<std::uint32_t>(passages);
                    setAttainmentPosAndDirPos(wh, sub, goal);
                } else {
                    workPathEx->exAttainMode = 0u;
                    setAttainmentPos(wh, sub);
                }
            } else if (static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->exMode)) ==
                       kUserPathExSubPointDir) {
                setAttainmentPosAndDirPos(wh, sub, goal);
            } else {
                setAttainmentPosAndDirPos(wh, sub, goal);
                const float cosLimit = ::kernel::iosGetCosf(sub->attainDirAngleDeg * degToRad);
                const vec4f p = vmul(load(dirToSub), load(dir));
                workPathEx->exAttainMode = (cosLimit < (p.x + p.y) + p.z) ? static_cast<std::uint32_t>(passages) : 0u;
            }
            break;
        }
        case kUserPathExGoalPos + 1:
        case kUserPathExGoalOwnerSide + 1:
        case kUserPathExGoalPosDir + 1:
            updateAttackWork2(owner64, target64);
            if (static_cast<std::uint32_t>(workPathEx->gpIdx) == 0xFFFFFFFFu)
                break;
            if (getWayFinish(static_cast<int>(wh)))
                reinterpret_cast<std::uint32_t&>(workPathEx->goalPointFinish) = 1u;
            break;
        case kUserPathExGoalTargetSide + 1:
            updateAttackWork2(owner64, target64);
            if (static_cast<std::uint32_t>(workPathEx->gpIdx) == 0xFFFFFFFFu)
                break;
            if (getWayFinish(static_cast<int>(wh)))
                reinterpret_cast<std::uint32_t&>(workPathEx->goalPointFinish) = 1u;
            ::computeScaledDirectionPos(work, lc2);
            break;
        case kUserPathExChildSubPoint + 1:
            updateAttackWork2(owner64, target64);
            if (static_cast<std::uint32_t>(workPathEx->childSubPointIdx) == 0xFFFFFFFFu)
                break;
            if (!getWayFinish(static_cast<int>(wh)))
                break;
            workPathEx->childSubPointIdx = static_cast<std::uint32_t>(selectRandomChildSubPoint(
                work, static_cast<std::uint32_t>(workPathEx->gpIdx),
                static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->childSubPointIdx)),
                static_cast<std::int32_t>(static_cast<std::uint32_t>(workPathEx->gpAreaType))));
            ::set_attainment_from_subpoint(work);
            workPathEx->childSubPointFinish = 1u;
            workPathEx->pPointPassageNum = static_cast<std::uint32_t>(workPathEx->pPointPassageNum) + 1u;
            break;
        case kUserPathExTargetObj + 1:
            updateAttackWork(owner64, static_cast<std::uint32_t>(param3));
            break;
        default:
            break;
        }
    }

    workPathEx->prevExMode = static_cast<std::uint32_t>(workPathEx->exMode);
    workPathEx->prevGroupId[0] = workPathEx->groupId[0];
    workPathEx->prevGroupId[1] = workPathEx->groupId[1];
    workPathEx->forceInit = 0u;
    updateUserPathWork(reinterpret_cast<std::uintptr_t>(ownerObj), reinterpret_cast<std::uintptr_t>(work));
}

}  // namespace gamecore
