#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../path/user_path_work_struct.h"
#include "../path/coop_path_backend.h"

// Exact port of selectNearestTarget (RETAIL GAMECORE 0x401F61F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D7E10 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- selectNearestTarget is hookable
inline int selectNearestTarget(void* pathWorkRaw, int startPointIdx, int startAreaIdx, int goalPointIdx,
                               int goalAreaIdx) {
    AOM_MOD_HOOK(selectNearestTarget, pathWorkRaw, startPointIdx, startAreaIdx, goalPointIdx, goalAreaIdx);
    using namespace vu0;

    std::uint8_t* const nodeTable =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::gamecore::pathNodeTable));

    std::uint8_t* const pathWorkBytes = static_cast<std::uint8_t*>(pathWorkRaw);
    ::gamecore::UserPathWork* const pathWork = reinterpret_cast<::gamecore::UserPathWork*>(pathWorkBytes);
    std::uint32_t mainListHead;
    std::int32_t expandCount;
    alignas(16) uint8_t candList[0x8];
    std::int32_t connectPoint;
    std::int32_t goalPointX2;

    // 0x401D7E48-0x401D7E6C
    const std::int32_t areaIdx = pathWork->areaIdx;
    ::gamecore::PathInfo* const pathInfo = &::gamecore::coopPathTableOf(pathWork)[areaIdx];

    // 0x401D7E68-0x401D7E84
    if (startPointIdx < 0)
        return 0;
    if (startAreaIdx < 0)
        return 0;
    if (goalPointIdx < 0)
        return 0;
    if (goalAreaIdx < 0)
        return 0;

    // 0x401D7E88-0x401D7E94
    if (pathInfo->pointTotal >= 897)
        return 0;

    // 0x401D7E98-0x401D7EB4
    std::int32_t areaCount = pathInfo->entryCount;
    std::int32_t nodeCounter = 0;
    std::int32_t areaIter = 0;
    mainListHead = 0;
    expandCount = 0;
    *reinterpret_cast<std::uint32_t*>(candList) = 0;
    *reinterpret_cast<std::int32_t*>(candList + 0x4) = 0;

    // 0x401D7EB8-0x401D7F48: seed one node record per point of every sub-area.
    if (areaCount > 0) {
        const float* const initDistCell = &nearestTargetInitDist();
        ::gamecore::PathAreaInfo* a3p = pathInfo->rec00;
        std::int32_t nodeOffset = 0;

        for (;;) {
            std::uint32_t* const entry =
                reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(a3p->pointDataHeader.addr));
            if (entry != nullptr && *entry != 0) {
                const float initDist = *initDistCell;
                std::uint8_t* a0p = nodeTable + nodeOffset;
                std::int32_t pointCounter = 0;
                std::uint32_t limit;
                do {
                    reinterpret_cast<::gamecore::PathNode*>(a0p)->nodeIdx = static_cast<std::int16_t>(nodeCounter);
                    ++nodeCounter;
                    reinterpret_cast<::gamecore::PathNode*>(a0p)->pointIdx = static_cast<std::int16_t>(pointCounter);
                    ++pointCounter;
                    nodeOffset += 24;
                    const ::gamecore::PathDataHead* const rec =
                        ::kernel::ps2mem::ps2ptr<const ::gamecore::PathDataHead>(
                            static_cast<std::uint32_t>(a3p->pathData.addr));
                    const std::uint16_t id = static_cast<std::uint16_t>(rec->areaType);  // lhu: low half of the word
                    reinterpret_cast<::gamecore::PathNode*>(a0p)->parentNode = -1;
                    reinterpret_cast<::gamecore::PathNode*>(a0p)->areaIdx = static_cast<std::int16_t>(id);
                    reinterpret_cast<::gamecore::PathNode*>(a0p)->weight = initDist;
                    reinterpret_cast<::gamecore::PathNode*>(a0p)->unsettled = 1;
                    limit = *::kernel::ps2mem::ps2ptr<const std::uint32_t>(
                        static_cast<std::uint32_t>(a3p->pointDataHeader.addr));
                    a0p += 24;
                } while (static_cast<std::uint32_t>(pointCounter) < limit);
                areaCount = pathInfo->entryCount;  // 0x401D7F38
            }
            ++areaIter;
            const bool more = (areaIter < areaCount);
            ++a3p;
            if (!more)
                break;
        }
    }

    // 0x401D7F4C and 0x401D7F60 are both `jal 0x401DC3E8` (reloc sect=1).  The first
    // one is reached with a1/a2 still holding this function's own second and third
    // parameters -- nothing writes $5/$6 between the entry and that call.
    const std::int32_t startPoint = gamecore::lookupPathPointByAreaIdx(pathWork, startPointIdx, startAreaIdx);
    const std::int32_t goalPoint = gamecore::lookupPathPointByAreaIdx(pathWork, goalPointIdx, goalAreaIdx);

    // 0x401D7F68-0x401D7FB0: push the first call's node onto the main list.
    {
        std::uint8_t* const node = nodeTable + static_cast<std::intptr_t>(startPoint) * 24;
        std::uint8_t* const head = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(mainListHead));
        reinterpret_cast<::gamecore::PathNode*>(node)->parentNode = static_cast<std::int16_t>(startPoint);
        reinterpret_cast<std::int32_t&>(reinterpret_cast<::gamecore::PathNode*>(node)->weight) = 0;
        if (head != nullptr) {
            reinterpret_cast<::gamecore::PathNode*>(head)->next =
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(node));
            reinterpret_cast<::gamecore::PathNode*>(node)->prev =
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(head));
        } else {
            reinterpret_cast<::gamecore::PathNode*>(node)->prev = 0;
        }
        mainListHead = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(node));
        reinterpret_cast<::gamecore::PathNode*>(node)->next = 0;
    }

    // 0x401D7FB4-0x401D7FF0
    goalPointX2 = goalPoint * 2;
    std::uint8_t* const goalNode = nodeTable + static_cast<std::intptr_t>(goalPoint * 2 + goalPoint) * 8;
    expandCount += 1;
    if (reinterpret_cast<::gamecore::PathNode*>(goalNode)->parentNode != -1)
        return 1;

    std::uint8_t* const nodeBase = nodeTable;  // 0x401D7FF4/F8

    for (;;) {  // 0x401D8000
        std::uint8_t* const cur = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(mainListHead));
        const std::int16_t areaType = reinterpret_cast<::gamecore::PathNode*>(cur)->areaIdx;
        const std::int16_t curPoint = reinterpret_cast<::gamecore::PathNode*>(cur)->pointIdx;
        const std::int16_t curNode = reinterpret_cast<::gamecore::PathNode*>(cur)->nodeIdx;

        const ::gamecore::UserPathPointData* const pointData = static_cast<const ::gamecore::UserPathPointData*>(
            gamecore::getPointDataByAreaIdx(pathWork, static_cast<std::uint32_t>(curPoint), areaType));
        std::uint8_t* s0i = static_cast<std::uint8_t*>(
            ::getConnectLineArrayByAreaIdx(pathWork, static_cast<std::uint32_t>(curPoint), areaType));

        // 0x401D8038-0x401D80E8
        if (static_cast<std::int32_t>(pointData->connectLineCount) != 0) {
            std::int32_t lineIter = 0;
            do {
                const ::gamecore::UserPathLineData* const v1p =
                    static_cast<const ::gamecore::UserPathLineData*>(gamecore::getLineDataByAreaIdx(
                        pathWork, static_cast<std::uint32_t>(*reinterpret_cast<std::int16_t*>(s0i)), areaType));

                // 0x401D806C/78/7C: the `& 5` test is on the 64-bit `ld`; the 0x40 and
                // 0x20 tests below are on the 32-bit `lw` of the same cell.
                if ((*reinterpret_cast<const std::int64_t*>(&v1p->attrFlags) & 5) == 1) {
                    const std::uint16_t t1h = static_cast<std::uint16_t>(v1p->pointA);
                    std::int32_t a3v = -1;
                    bool settled = false;
                    if (curPoint == v1p->pointA) {
                        if ((static_cast<std::int32_t>(v1p->attrFlags) & ::gamecore::kPathLineDirBToA) == 0) {
                            a3v = v1p->pointB;
                            settled = true;
                        }
                    }
                    if (!settled && curPoint == v1p->pointB &&
                        (static_cast<std::int32_t>(v1p->attrFlags) & ::gamecore::kPathLineDirAToB) == 0) {
                        a3v = static_cast<std::int16_t>(t1h);
                    }
                    ::updatePathNodeWeights(pathWork, candList, curNode, a3v, areaType,
                                            *reinterpret_cast<std::int16_t*>(s0i), v1p->cost);
                }
                ++lineIter;
                s0i += 2;
            } while (static_cast<std::uint32_t>(lineIter) <
                     static_cast<std::uint32_t>(static_cast<std::int32_t>(pointData->connectLineCount)));
        }

        // 0x401D80F0-0x401D8154
        {
            const std::int64_t hit =
                gamecore::getConnectPointData(static_cast<int>(reinterpret_cast<std::uintptr_t>(pathWorkBytes)),
                                              pointData->connectAreaType, pointData->connectPointIdx, &connectPoint);
            if (hit != 0) {
                const vec4f vf5 = load(pointData->pos);
                const vec4f vf6 = load(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(hit)));
                vec4f vf7 = vsub(vf5, vf6);
                vf7.x = vf7.x * vf7.x;
                vf7.y = vf7.y * vf7.y;
                vf7.z = vf7.z * vf7.z;
                vec4f ACC = vmulabc_x(VF00, vf7);
                ACC = vmaddabc_y(ACC, VF00, vf7);
                const vec4f dot = vmaddbc_z(ACC, VF00, vf7);
                vf7.w = dot.w;
                const float Q = vsqrt(vf7.w);

                ::updatePathNodeWeights(pathWork, candList, curNode, connectPoint, pointData->connectAreaType, -1, Q);
            }
        }

        // 0x401D8158-0x401D81A0: pick the candidate with the smallest weight.
        const std::int32_t candCount = *reinterpret_cast<std::int32_t*>(candList + 0x4);
        if (candCount <= 0)
            return 0;

        std::uint8_t* walk = reinterpret_cast<std::uint8_t*>(
            static_cast<std::uintptr_t>(*reinterpret_cast<const std::uint32_t*>(candList)));
        std::uint8_t* best = walk;
        float bestW = reinterpret_cast<::gamecore::PathNode*>(walk)->weight;
        std::int32_t i = 1;
        if (static_cast<std::uint32_t>(i) < static_cast<std::uint32_t>(candCount)) {
            walk = reinterpret_cast<std::uint8_t*>(
                static_cast<std::uintptr_t>(reinterpret_cast<const ::gamecore::PathNode*>(walk)->prev));
            for (;;) {
                const float w = reinterpret_cast<::gamecore::PathNode*>(walk)->weight;
                ++i;
                if (w < bestW) {
                    bestW = w;
                    best = walk;
                }
                if (!(static_cast<std::uint32_t>(i) < static_cast<std::uint32_t>(candCount))) {
                    break;
                }
                walk = reinterpret_cast<std::uint8_t*>(
                    static_cast<std::uintptr_t>(reinterpret_cast<const ::gamecore::PathNode*>(walk)->prev));
            }
        }

        // 0x401D81A4-0x401D8228: unlink `best` from the candidate list.  The two
        // neighbour cells hold NODE INDICES, not pointers -- each is re-based on the
        // node table before the relink.
        {
            std::uint8_t* const nx = reinterpret_cast<std::uint8_t*>(
                static_cast<std::uintptr_t>(reinterpret_cast<const ::gamecore::PathNode*>(best)->next));
            std::uint8_t* const pv = reinterpret_cast<std::uint8_t*>(
                static_cast<std::uintptr_t>(reinterpret_cast<const ::gamecore::PathNode*>(best)->prev));
            if (nx != nullptr) {
                if (pv != nullptr) {
                    std::uint8_t* const pn =
                        nodeBase +
                        static_cast<std::intptr_t>(reinterpret_cast<::gamecore::PathNode*>(pv)->nodeIdx) * 24;
                    std::uint8_t* const nn =
                        nodeBase +
                        static_cast<std::intptr_t>(reinterpret_cast<::gamecore::PathNode*>(nx)->nodeIdx) * 24;
                    reinterpret_cast<::gamecore::PathNode*>(pn)->next =
                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(nn));
                    reinterpret_cast<::gamecore::PathNode*>(nn)->prev =
                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(pn));
                } else {
                    std::uint8_t* const nn =
                        nodeBase +
                        static_cast<std::intptr_t>(reinterpret_cast<::gamecore::PathNode*>(nx)->nodeIdx) * 24;
                    reinterpret_cast<::gamecore::PathNode*>(nn)->prev = 0;
                }
            } else if (pv != nullptr) {
                std::uint8_t* const pn =
                    nodeBase + static_cast<std::intptr_t>(reinterpret_cast<::gamecore::PathNode*>(pv)->nodeIdx) * 24;
                reinterpret_cast<::gamecore::PathNode*>(pn)->next = 0;
                *reinterpret_cast<std::uint32_t*>(candList) =
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(pn));
            } else {
                *reinterpret_cast<std::uint32_t*>(candList) = 0;
            }
        }

        // 0x401D822C-0x401D8284: move it to the head of the main list.
        reinterpret_cast<::gamecore::PathNode*>(best)->next = 0;
        reinterpret_cast<::gamecore::PathNode*>(best)->prev = 0;
        *reinterpret_cast<std::int32_t*>(candList + 0x4) = *reinterpret_cast<std::int32_t*>(candList + 0x4) - 1;
        {
            std::uint8_t* const mainHead = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(mainListHead));
            if (mainHead != nullptr) {
                reinterpret_cast<::gamecore::PathNode*>(mainHead)->next =
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(best));
                mainListHead = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(best));
                reinterpret_cast<::gamecore::PathNode*>(best)->next = 0;
                reinterpret_cast<::gamecore::PathNode*>(static_cast<std::uintptr_t>(mainListHead))->prev =
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(mainHead));
            } else {
                mainListHead = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(best));
                reinterpret_cast<::gamecore::PathNode*>(best)->next = 0;
                reinterpret_cast<::gamecore::PathNode*>(static_cast<std::uintptr_t>(mainListHead))->prev = 0;
            }
        }
        expandCount += 1;
        reinterpret_cast<::gamecore::PathNode*>(best)->unsettled = 0;

        // 0x401D8288-0x401D82A4
        if (reinterpret_cast<::gamecore::PathNode*>(best)->pointIdx != goalPointIdx) {
            continue;
        }
        if (reinterpret_cast<::gamecore::PathNode*>(best)->areaIdx != goalAreaIdx) {
            continue;
        }
        break;
    }

    // 0x401D82A8-0x401D82D8: `nor` + `sltu zero` is "parent != -1".
    std::uint8_t* const reached = nodeTable + static_cast<std::intptr_t>(goalPointX2 + goalPoint) * 8;
    return (reinterpret_cast<::gamecore::PathNode*>(reached)->parentNode != -1) ? 1 : 0;
}
