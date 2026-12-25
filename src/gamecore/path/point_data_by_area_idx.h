#pragma once

#include <cstdint>

#include "../../manager/ai/point_data.h"  // manager::getPointData (0x402E3C80)
#include "user_path_work_struct.h"
#include "path_info_struct.h"
#include "coop_path_backend.h"

namespace kernel {
float iosGetRandom();
}

int* getPathDataAddr(int pathWork, int areaType);

// MANAGER dispatch functions for child/goal array access (tail-call targets)
// Defined inline in manager headers
namespace manager {
uint8_t* getConnectLineArray(uint8_t* array, int32_t index);
void* getChildGoalPointIdxArray(void* param1, int32_t index);
uint8_t* getChildSubPointIdxArray(uint8_t* data, int index);
}

namespace manager {
uint8_t* getLineData(uint8_t* array, int32_t index);
}

namespace gamecore {

// Exact port of getLineDataByAreaIdx (RETAIL GAMECORE 0x401FA0C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DAFF0 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getLineDataByAreaIdx is hookable
inline void* getLineDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx) {
    AOM_MOD_HOOK(getLineDataByAreaIdx, obj, idx, areaIdx);
    ::gamecore::UserPathWork* base = obj;
    int32_t workAreaIdx = base->areaIdx;
    ::gamecore::PathInfo* area = &::gamecore::coopPathTableOf(base)[workAreaIdx];
    int32_t count = area->entryCount;
    if (count <= 0)
        return nullptr;
    ::gamecore::PathAreaInfo* entry = area->rec00;
    for (int32_t i = 0; i < count; i++) {
        int32_t val = entry->pathData->areaType;
        if (val == areaIdx) {
            uint32_t array = entry->lineDataHeader.addr;
            return ::manager::getLineData(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(array)),
                                          static_cast<int32_t>(idx));
        }
        ++entry;
    }
    return nullptr;
}

// Exact port of getPointDataByAreaIdx (RETAIL GAMECORE 0x401FA160)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DB090 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getPointDataByAreaIdx is hookable
// The path work holds the area index. Multiplies by 152 to find the area struct,
// which contains 36-byte entries. Each entry has a pointer at offset 0 whose
// field at 0x1c is compared against areaIdx. On match, tail-calls KERNEL.
inline void* getPointDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx) {
    AOM_MOD_HOOK(getPointDataByAreaIdx, obj, idx, areaIdx);
    ::gamecore::UserPathWork* base = obj;
    int32_t workAreaIdx = base->areaIdx;
    ::gamecore::PathInfo* area = &::gamecore::coopPathTableOf(base)[workAreaIdx];
    int32_t count = area->entryCount;
    if (count <= 0)
        return nullptr;
    ::gamecore::PathAreaInfo* entry = area->rec00;
    for (int32_t i = 0; i < count; i++) {
        int32_t val = entry->pathData->areaType;
        if (val == areaIdx) {
            void* list = reinterpret_cast<void*>(static_cast<uintptr_t>(entry->pointDataHeader.addr));
            return ::manager::getPointData(reinterpret_cast<uint8_t*>(list), static_cast<int32_t>(idx));
        }
        ++entry;
    }
    return nullptr;
}

}  // namespace gamecore  -- closes the two-body block opened above

// Exact port of getGoalPointDataByAreaIdx (RETAIL GAMECORE 0x401FA9F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DBA10 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getGoalPointDataByAreaIdx is hookable
inline void* getGoalPointDataByAreaIdx(void* objRaw, uint32_t idx, int32_t areaIdx) {
    AOM_MOD_HOOK(getGoalPointDataByAreaIdx, objRaw, idx, areaIdx);
    ::gamecore::UserPathWork* const obj = reinterpret_cast<::gamecore::UserPathWork*>(objRaw);
    ::gamecore::UserPathWork* base = obj;
    int32_t workAreaIdx = base->areaIdx;
    ::gamecore::PathInfo* area = &::gamecore::coopPathTableOf(base)[workAreaIdx];
    int32_t count = area->entryCount;
    if (count <= 0)
        return nullptr;
    ::gamecore::PathAreaInfo* entry = area->rec00;
    for (int32_t i = 0; i < count; i++) {
        int32_t val = entry->pathData->areaType;
        if (val == areaIdx) {
            void* arg = reinterpret_cast<void*>(static_cast<uintptr_t>(entry->goalDataHeader.addr));
            return ::manager::getGoalPointData(reinterpret_cast<uint8_t*>(arg), static_cast<int32_t>(idx));
        }
        ++entry;
    }
    return nullptr;
}

// Exact port of getRootPointDataByAreaIdx (RETAIL GAMECORE 0x401FA950)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DB970 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getRootPointDataByAreaIdx is hookable
// Same pattern but loads entry+12 and tail-calls getRootPointData.
inline void* getRootPointDataByAreaIdx(void* objRaw, uint32_t idx, int32_t areaIdx) {
    AOM_MOD_HOOK(getRootPointDataByAreaIdx, objRaw, idx, areaIdx);
    ::gamecore::UserPathWork* const obj = reinterpret_cast<::gamecore::UserPathWork*>(objRaw);
    ::gamecore::UserPathWork* base = obj;
    int32_t workAreaIdx = base->areaIdx;
    ::gamecore::PathInfo* area = &::gamecore::coopPathTableOf(base)[workAreaIdx];
    int32_t count = area->entryCount;
    if (count <= 0)
        return nullptr;
    ::gamecore::PathAreaInfo* entry = area->rec00;
    for (int32_t i = 0; i < count; i++) {
        int32_t val = entry->pathData->areaType;
        if (val == areaIdx) {
            void* list = reinterpret_cast<void*>(static_cast<uintptr_t>(entry->rootDataHeader.addr));
            return ::manager::getRootPointData(reinterpret_cast<uint8_t*>(list), static_cast<int32_t>(idx));
        }
        ++entry;
    }
    return nullptr;
}

// Exact port of getSubPointDataByAreaIdx (RETAIL GAMECORE 0x401FAA90)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DBAB0 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getSubPointDataByAreaIdx is hookable
// Same pattern but loads entry+20 and tail-calls getSubPointData.
inline void* getSubPointDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx) {
    AOM_MOD_HOOK(getSubPointDataByAreaIdx, obj, idx, areaIdx);
    ::gamecore::UserPathWork* base = obj;
    int32_t workAreaIdx = base->areaIdx;
    ::gamecore::PathInfo* area = &::gamecore::coopPathTableOf(base)[workAreaIdx];
    int32_t count = area->entryCount;
    if (count <= 0)
        return nullptr;
    ::gamecore::PathAreaInfo* entry = area->rec00;
    for (int32_t i = 0; i < count; i++) {
        int32_t val = entry->pathData->areaType;
        if (val == areaIdx) {
            void* arg = reinterpret_cast<void*>(static_cast<uintptr_t>(entry->subDataHeader.addr));
            return ::manager::getSubPointData(reinterpret_cast<uint8_t*>(arg), static_cast<int32_t>(idx));
        }
        ++entry;
    }
    return nullptr;
}

// Exact port of getConnectLineArrayByAreaIdx (RETAIL GAMECORE 0x401FA200)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DB130 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getConnectLineArrayByAreaIdx is hookable
//   Same pattern as getPointDataByAreaIdx but tail-calls MANAGER's getConnectLineArray
//   instead of KERNEL's getPointData. Loads connect line array base from entry+4.
//   Entry layout (36 bytes): +0x00=areaNodePtr, +0x04=connectLineBase, +0x0C=childGoalBase, +0x10=childSubBase
inline void* getConnectLineArrayByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx) {
    AOM_MOD_HOOK(getConnectLineArrayByAreaIdx, obj, idx, areaIdx);
    ::gamecore::UserPathWork* base = obj;
    int32_t workAreaIdx = base->areaIdx;
    ::gamecore::PathInfo* area = &::gamecore::coopPathTableOf(base)[workAreaIdx];
    int32_t count = area->entryCount;
    if (count <= 0)
        return nullptr;
    ::gamecore::PathAreaInfo* entry = area->rec00;
    for (int32_t i = 0; i < count; i++) {
        int32_t val = entry->pathData->areaType;
        if (val == areaIdx) {
            void* list = reinterpret_cast<void*>(static_cast<uintptr_t>(entry->pointDataHeader.addr));
            return manager::getConnectLineArray(static_cast<uint8_t*>(list), static_cast<int32_t>(idx));
        }
        ++entry;
    }
    return nullptr;
}

// Exact port of getChildGoalPointIdxArrayByAreaIdx (RETAIL GAMECORE 0x401FAB30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DBB50 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getChildGoalPointIdxArrayByAreaIdx is hookable
//   Same search pattern, loads entry+12 and tail-calls MANAGER's getChildGoalPointIdxArray.
inline void* getChildGoalPointIdxArrayByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx) {
    AOM_MOD_HOOK(getChildGoalPointIdxArrayByAreaIdx, obj, idx, areaIdx);
    ::gamecore::UserPathWork* base = obj;
    int32_t workAreaIdx = base->areaIdx;
    ::gamecore::PathInfo* area = &::gamecore::coopPathTableOf(base)[workAreaIdx];
    int32_t count = area->entryCount;
    if (count <= 0)
        return nullptr;
    ::gamecore::PathAreaInfo* entry = area->rec00;
    for (int32_t i = 0; i < count; i++) {
        int32_t val = entry->pathData->areaType;
        if (val == areaIdx) {
            void* list = reinterpret_cast<void*>(static_cast<uintptr_t>(entry->rootDataHeader.addr));
            return manager::getChildGoalPointIdxArray(list, static_cast<int32_t>(idx));
        }
        ++entry;
    }
    return nullptr;
}

// Exact port of getChildSubPointIdxArrayByAreaIdx (RETAIL GAMECORE 0x401FABD0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DBBF0 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getChildSubPointIdxArrayByAreaIdx is hookable
//   Same search pattern, loads entry+16 and tail-calls MANAGER's getChildSubPointIdxArray.
inline void* getChildSubPointIdxArrayByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx) {
    AOM_MOD_HOOK(getChildSubPointIdxArrayByAreaIdx, obj, idx, areaIdx);
    ::gamecore::UserPathWork* base = obj;
    int32_t workAreaIdx = base->areaIdx;
    ::gamecore::PathInfo* area = &::gamecore::coopPathTableOf(base)[workAreaIdx];
    int32_t count = area->entryCount;
    if (count <= 0)
        return nullptr;
    ::gamecore::PathAreaInfo* entry = area->rec00;
    for (int32_t i = 0; i < count; i++) {
        int32_t val = entry->pathData->areaType;
        if (val == areaIdx) {
            void* arg = reinterpret_cast<void*>(static_cast<uintptr_t>(entry->goalDataHeader.addr));
            return manager::getChildSubPointIdxArray(static_cast<uint8_t*>(arg), static_cast<int>(idx));
        }
        ++entry;
    }
    return nullptr;
}

// Exact port of getRootPointIdxForGroupID (RETAIL GAMECORE 0x401FA7D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DB7F8 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getRootPointIdxForGroupID is hookable
inline int32_t getRootPointIdxForGroupID(void* obj, int32_t groupID, int32_t param3, int32_t* outVal) {
    AOM_MOD_HOOK(getRootPointIdxForGroupID, obj, groupID, param3, outVal);
    ::gamecore::UserPathWork* const objObj = reinterpret_cast<::gamecore::UserPathWork*>(obj);
    ::gamecore::UserPathWork* base = objObj;
    int32_t areaIdx = base->areaIdx;
    ::gamecore::PathInfo* area = &::gamecore::coopPathTableOf(base)[areaIdx];
    if (param3 >= 0) {
        void* pathAreaInfo =
            reinterpret_cast<void*>(::getPathDataAddr(static_cast<int>(reinterpret_cast<intptr_t>(obj)), param3));
        if (!pathAreaInfo) {
            *outVal = -1;
            return -1;
        }
        void* rootList = reinterpret_cast<void*>(
            static_cast<uintptr_t>(static_cast<const ::gamecore::PathAreaInfo*>(pathAreaInfo)->rootDataHeader.addr));
        if (!rootList) {
            *outVal = -1;
            return -1;
        }
        int32_t listCount = *reinterpret_cast<int32_t*>(rootList);
        if (listCount == 0) {
            *outVal = -1;
            return -1;
        }
        for (int32_t rootIdx = 0; rootIdx < listCount; rootIdx++) {
            void* result =
                ::manager::getRootPointData(reinterpret_cast<uint8_t*>(rootList), static_cast<int32_t>(rootIdx));
            int32_t rootGroupId = static_cast<::gamecore::UserPathRootPointData*>(result)->groupId;
            if (rootGroupId == groupID) {
                void* found = reinterpret_cast<void*>(
                    static_cast<uintptr_t>(static_cast<const ::gamecore::PathAreaInfo*>(pathAreaInfo)->pathData.addr));
                *outVal = static_cast<::gamecore::PathDataHead*>(found)->areaType;
                return rootIdx;
            }
        }
        *outVal = -1;
        return -1;
    }
    int32_t count = area->entryCount;
    if (count <= 0) {
        *outVal = -1;
        return -1;
    }
    ::gamecore::PathAreaInfo* entry = area->rec00;
    for (int32_t entryIdx = 0; entryIdx < count; entryIdx++) {
        void* rootList = reinterpret_cast<void*>(static_cast<uintptr_t>(entry->rootDataHeader.addr));
        if (!rootList) {
            ++entry;
            continue;
        }
        int32_t listCount = *reinterpret_cast<int32_t*>(rootList);
        if (listCount == 0) {
            ++entry;
            continue;
        }
        for (int32_t rootIdx = 0; rootIdx < listCount; rootIdx++) {
            void* result =
                ::manager::getRootPointData(reinterpret_cast<uint8_t*>(rootList), static_cast<int32_t>(rootIdx));
            int32_t rootGroupId = static_cast<::gamecore::UserPathRootPointData*>(result)->groupId;
            if (rootGroupId == groupID) {
                void* found = reinterpret_cast<void*>(static_cast<uintptr_t>(entry->pathData.addr));
                *outVal = static_cast<::gamecore::PathDataHead*>(found)->areaType;
                return rootIdx;
            }
        }
        ++entry;
    }
    *outVal = -1;
    return -1;
}

inline int32_t evaluatePathEvent(uint8_t* obj, int32_t pointIdx, uint32_t areaIdx, void* refPos, uint32_t mode,
                                 int32_t probe, uint32_t swapPos, int32_t* probeCount);
inline bool pathPointWithinDirAngle(::gamecore::UserPathWork* obj, int32_t pointIdx, uint32_t areaIdx, float minCos,
                                    float* bestDot, int32_t* bestPointIdx, int32_t* bestAreaIdx);

namespace gamecore {
inline int64_t pathWorkSelfColProbe(::gamecore::UserPathWork* work, const void* startPos, void* endPos);

// Exact port of getNearPoint (RETAIL GAMECORE 0x401F49B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DB2E0 -- each candidate is probed and counted
// (stopping at the search point max), mode 0 also keeps the nearest probe-blocked point within the
// near-min distance, mode 1 keeps the best facing point; self-col and facing tests are retail-only
// UPGRADED: mods -- getNearPoint is hookable
// The R5900 0xFFFFFFFF seed (most negative finite) is spelled -FLT_MAX so every comparison keeps.
inline std::int32_t getNearPoint(void* pathWork, std::int32_t mode, std::int32_t* outPointIdx, std::int32_t* outAreaIdx,
                                 void* list, void* refPos, std::int32_t searchMode, std::int32_t pass) {
    AOM_MOD_HOOK(getNearPoint, pathWork, mode, outPointIdx, outAreaIdx, list, refPos, searchMode, pass);
    using namespace vu0;

    std::uint8_t* const work = static_cast<std::uint8_t*>(pathWork);
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);
    constexpr float kUnset = -3.4028235e38f;
    float nearDist = kUnset;         // f20
    float bestDot = kUnset;          // sp+4
    std::int32_t bestPointIdx = -1;  // sp+8
    std::int32_t bestAreaIdx = -1;   // sp+12
    std::int32_t probeCount = 0;     // sp+0

    *outPointIdx = -1;
    *outAreaIdx = -1;
    std::uint8_t* const entries = static_cast<std::uint8_t*>(list) + 4;
    if (entries != nullptr) {
        if (*static_cast<std::uint32_t*>(list) != 0) {
            std::uint8_t* cursor = entries;  // s1
            for (std::uint32_t i = 0;;) {
                const std::int32_t pointIdx = reinterpret_cast<::gamecore::UserPathPointEntry*>(cursor)->pointIdx;
                const std::int32_t areaIdx = reinterpret_cast<::gamecore::UserPathPointEntry*>(cursor)->areaType;
                if (::evaluatePathEvent(work, pointIdx, static_cast<std::uint32_t>(areaIdx), refPos,
                                        static_cast<std::uint32_t>(mode), searchMode, static_cast<std::uint32_t>(pass),
                                        &probeCount) != 0) {
                    std::uint8_t* const pointData = static_cast<std::uint8_t*>(
                        getPointDataByAreaIdx(workObj, static_cast<std::uint32_t>(pointIdx), areaIdx));
                    if (pass != 0) {
                        *outPointIdx = pointIdx;
                        *outAreaIdx = areaIdx;
                        return 1;
                    }
                    if (pathWorkSelfColProbe(workObj, refPos, pointData) == 0) {
                        if (mode == 1 && ::pathPointWithinDirAngle(
                                             workObj, pointIdx, static_cast<std::uint32_t>(areaIdx),
                                             workObj->searchRouteMaxCos, &bestDot, &bestPointIdx, &bestAreaIdx) != 0) {
                            *outPointIdx = pointIdx;
                            *outAreaIdx = areaIdx;
                            return 1;
                        }
                        if (mode == 0) {
                            *outPointIdx = pointIdx;
                            *outAreaIdx = areaIdx;
                            return 1;
                        }
                        if (bestPointIdx == -1 || bestAreaIdx == -1) {
                            bestPointIdx = pointIdx;
                            bestAreaIdx = areaIdx;
                        }
                    } else if (mode != 0) {
                        if (bestPointIdx == -1 || bestAreaIdx == -1) {
                            bestPointIdx = pointIdx;
                            bestAreaIdx = areaIdx;
                        }
                    } else if (pointData != nullptr) {
                        const vec4f d = vsub(load(pointData), load(refPos));
                        const float dist = vsqrt(dot3(d, d));
                        if (nearDist == kUnset) {
                            bestPointIdx = pointIdx;
                            bestAreaIdx = areaIdx;
                            nearDist = dist;
                        } else if (nearDist + workObj->nearMinDist < dist) {
                            *outPointIdx = bestPointIdx;
                            *outAreaIdx = bestAreaIdx;
                            return 1;
                        }
                    }
                }
                if (!(probeCount < workObj->searchPointMax)) {
                    break;
                }
                ++i;
                cursor += 8;
                if (!(i < *static_cast<std::uint32_t*>(list))) {
                    break;
                }
            }
        }
        if (nearDist != kUnset) {
            *outPointIdx = bestPointIdx;
            *outAreaIdx = bestAreaIdx;
            return 1;
        }
    }
    if (mode != 1) {
        return 0;
    }
    if (bestPointIdx == -1 || bestAreaIdx == -1) {
        return 0;
    }
    *outPointIdx = bestPointIdx;
    *outAreaIdx = bestAreaIdx;
    return 1;
}
// Exact port of lookupPathPointByAreaIdx (RETAIL GAMECORE 0x401FB320)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DC3E8 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- lookupPathPointByAreaIdx is hookable
inline std::int32_t lookupPathPointByAreaIdx(::gamecore::UserPathWork* pathWork, std::int32_t pointIdx,
                                             std::int32_t areaIdx) {
    AOM_MOD_HOOK(lookupPathPointByAreaIdx, pathWork, pointIdx, areaIdx);
    ::gamecore::UserPathWork* const work = pathWork;

    const std::int32_t workAreaIdx = work->areaIdx;
    ::gamecore::PathInfo* const area = &::gamecore::coopPathTableOf(work)[workAreaIdx];

    // 401dc40c: if pointIdx < 0, return -1
    if (pointIdx < 0) {
        return -1;
    }

    // 401dc414-401dc418: if areaIdx < 0, return -1 (bltzl is branch-likely)
    if (areaIdx < 0) {
        return -1;
    }

    // 401dc41c-401dc420: count = area[0x90]; if count <= 0, return -1
    const std::int32_t count = area->entryCount;
    if (count <= 0) {
        return -1;
    }

    // 401dc424-401dc42c: loop setup
    std::int32_t accum = 0;                         // t1 - accumulated offset
    ::gamecore::PathAreaInfo* entry = area->rec00;  // a3 - 36-byte entry cursor

    // 401dc430-401dc464: search loop
    for (std::int32_t i = 0; i < count; ++i) {
        // 401dc430: node = entry[0] (32-bit PS2 pointer)
        // 401dc438-401dc440: compare node[0x1c] with areaIdx
        const std::int32_t entryAreaIdx = entry->pathData->areaType;
        if (areaIdx == entryAreaIdx) {
            // Match found: return accumulated offset + pointIdx
            return accum + pointIdx;
        }

        // 401dc444-401dc454: accumulate count from entry[4] if not null
        const std::uint32_t countPtrAddr = entry->pointDataHeader.addr;
        if (countPtrAddr != 0) {
            std::int32_t* const countPtr =
                ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(countPtrAddr));
            accum += *countPtr;
        }

        // 401dc44c: advance to next 36-byte entry
        ++entry;
    }

    // 401dc468: no match found
    return -1;
}

// Exact port of pathWorkFinalResolve (PREVIEW GAMECORE 0x401DC328)
// Name invented: not in the binary
// UPGRADED: mods -- pathWorkFinalResolve is hookable
inline std::int32_t pathWorkFinalResolve(::gamecore::UserPathWork* pathWork, std::int32_t nearPointIdx /* dead */,
                                         std::int32_t nearAreaIdx /* dead */, std::int32_t pointIdx,
                                         std::int32_t areaIdx) {
    AOM_MOD_HOOK(pathWorkFinalResolve, pathWork, nearPointIdx, nearAreaIdx, pointIdx, areaIdx);
    // 0x401dc32c/0x401dc344: GAMECORE anon .bss (sect 11) + 0x1BDF8.
    std::uint8_t* const nodeTable =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::gamecore::pathNodeTable));

    // 0x401dc350: the node index this walk starts from.
    std::int32_t cur = lookupPathPointByAreaIdx(pathWork, pointIdx, areaIdx);

    for (;;) {
        std::uint8_t* const node = nodeTable + static_cast<std::intptr_t>(cur) * 24;

        // 0x401dc3bc/0x401dc3c0: a node whose field_6 points at itself terminates the walk.
        const std::int32_t next = reinterpret_cast<::gamecore::PathNode*>(node)->parentNode;
        if (cur == next) {
            return 0;  // 0x401dc3c8
        }

        // 0x401dc374/0x401dc37c/0x401dc378: lineIdx = field_8, lineAreaIdx = field_4, both sign
        // extended by `lh` before the call.
        const std::int32_t lineIdx = reinterpret_cast<::gamecore::PathNode*>(node)->lineIdx;
        const std::int32_t lineAreaIdx = reinterpret_cast<::gamecore::PathNode*>(node)->areaIdx;
        void* const lineRec = getLineDataByAreaIdx(pathWork, static_cast<std::uint32_t>(lineIdx), lineAreaIdx);

        // 0x401dc388..0x401dc39c: a line record whose UNSIGNED field_E is >= 129 stops the walk
        // with 1.
        if (lineRec != nullptr) {
            const std::uint32_t width = static_cast<::gamecore::UserPathLineData*>(lineRec)->priority;
            if (!(width < 129u)) {
                return 1;  // 0x401dc39c
            }
        }

        cur = next;  // 0x401dc3a4/0x401dc3ac
    }
}

// Exact port of selectRandomChildSubPoint (PREVIEW GAMECORE 0x401DD0C0)
// Name invented: not in the binary
// UPGRADED: mods -- selectRandomChildSubPoint is hookable
// UNRECOVERABLE: PS2 EABI argument pool ordering is not recoverable from disasm alone.
// Choice: match existing getGoalPointDataByAreaIdx(void*, uint32_t, int32_t) ordering.
inline std::int32_t selectRandomChildSubPoint(void* obj, std::uint32_t idx, std::int32_t currentPoint,
                                              std::int32_t areaIdx) {
    AOM_MOD_HOOK(selectRandomChildSubPoint, obj, idx, currentPoint, areaIdx);
    ::gamecore::UserPathWork* const objObj = reinterpret_cast<::gamecore::UserPathWork*>(obj);
    // Call helper functions to get goal point data and child sub-point index array
    void* goalData = getGoalPointDataByAreaIdx(obj, idx, areaIdx);
    std::int16_t* childArray = static_cast<std::int16_t*>(getChildSubPointIdxArrayByAreaIdx(objObj, idx, areaIdx));

    // 401dd148-401dd160: if either is null, return -1
    if (goalData == nullptr || childArray == nullptr) {
        return -1;
    }

    // 401dd168: check count at goalData+0x14
    std::uint32_t entryCount = static_cast<::gamecore::UserPathGoalPointData*>(goalData)->childSubPointCount;
    if (entryCount == 0) {
        return currentPoint;
    }

    // 401dd170-401dd1c8: loop through entries, filter valid candidates
    // Max 20 candidates stored in local array
    std::int32_t candidates[20];
    std::uint32_t candidateCount = 0;

    for (std::uint32_t i = 0; i < entryCount; i++) {
        std::int16_t subPointIdx = childArray[i];

        // 401dd180: call getSubPointDataByAreaIdx
        void* subPointData = getSubPointDataByAreaIdx(objObj, static_cast<uint32_t>(subPointIdx), areaIdx);

        // 401dd188-401dd190: check bit 2 in subPointData[0x10]
        std::uint32_t flags = static_cast<::gamecore::UserPathSubPointData*>(subPointData)->flags;
        if ((flags & ::gamecore::kPathSubPointRandomPick) == 0) {
            continue;
        }

        // 401dd198-401dd1a0: skip if same as currentPoint
        if (subPointIdx == currentPoint) {
            continue;
        }

        // 401dd1a4-401dd1b4: add to candidates if room
        if (candidateCount >= 20) {
            break;
        }
        candidates[candidateCount] = subPointIdx;
        candidateCount++;
    }

    // 401dd1cc-401dd218: if candidates found, return random one
    if (candidateCount <= 0) {
        return currentPoint;
    }

    // 401dd1d4-401dd210: call iosGetRandom, scale by count, clamp and return
    float rnd = ::kernel::iosGetRandom();
    std::int32_t randomIdx = static_cast<std::int32_t>(rnd * static_cast<float>(candidateCount));
    if (randomIdx >= static_cast<std::int32_t>(candidateCount)) {
        randomIdx = static_cast<std::int32_t>(candidateCount) - 1;
    }
    return candidates[randomIdx];
}

}  // namespace gamecore

#include "path_route_search.h"
#include "attack_line_path_check.h"
