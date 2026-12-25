#pragma once

#include <cstdint>
#include <cstring>
#include <malloc.h>  // alloca: the host form of `subu sp,sp,v0`
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../camera/camera_collision/path_direction_compare.h"
#include "../path/user_path_work_struct.h"

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

namespace gamecore {

inline int32_t (*getDeadPointFilter(std::uintptr_t work))(void*, void*);
inline int64_t clipDeadPointRay(int32_t* out, float* pos, float* ray, int32_t group, int32_t (*filterCb)(void*, void*),
                                int32_t (*recCb)(void*, void*));
inline uint32_t pathJudgeFunc(int32_t collResult);  // game_util/collision_judge_funcs.h
inline void pathWorkEntryValidate(void* pathWork);

// The sect8 word read with lw is 10; the same bytes (0A 00 00 00) also serve as the string "\n".
inline constexpr std::uint32_t animSlotEntryCount = cell::gamecore::animSlotEntryCount;

// Exact port of updateAnimationSlots (RETAIL GAMECORE 0x401F4C88)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D68D0 -- user path work offsets; an empty passage
// list returns (no seeding), the route-collision probe runs first through the dead-pos filter, and the
// connect-line candidates keep a best-dot so a better off-angle candidate replaces the held one
// UPGRADED: mods -- updateAnimationSlots is hookable
inline void updateAnimationSlots(void* pathWorkRaw) {
    AOM_MOD_HOOK(updateAnimationSlots, pathWorkRaw);
    using namespace vu0;

    std::uint8_t* const pathWorkBytes = static_cast<std::uint8_t*>(pathWorkRaw);
    ::gamecore::UserPathWork* const pathWork = reinterpret_cast<::gamecore::UserPathWork*>(pathWorkBytes);

    const std::int32_t entryCount = *reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(animSlotEntryCount));
    const std::size_t allocSize = static_cast<std::size_t>(((entryCount * 4 + 15) >> 4) << 4);
    std::uint32_t* const bufA = static_cast<std::uint32_t*>(alloca(allocSize));
    std::uint32_t* const bufB = static_cast<std::uint32_t*>(alloca(allocSize));
    std::uint32_t* const bufC = static_cast<std::uint32_t*>(alloca(allocSize));

    // UNRECOVERABLE: with two or more slots and a negative previous line the binary leaves this
    // frame quad unwritten and compares against stale stack.  CHOICE: zero; tie-breaker: deterministic.
    alignas(16) std::uint8_t target[16] = {};  // s8+0x20
    alignas(16) std::uint8_t outHit[80];       // s8+0x30
    std::int32_t held = 0;                     // s8+0x80
    float bestDot = 0.0f;                      // s8+0x84
    std::int32_t candidates = 0;               // s8+0x88
    std::int32_t connectPoint = 0;             // s8+0x8C
    std::int32_t prevLine = -1;                // s8+0x90

    std::int32_t count = pathWork->passageCount;
    if (count == 0) {
        return;
    }
    std::int32_t areaType = pathWork->areaIdx;
    if (!(static_cast<std::uint32_t>(areaType - 2) < 2u) && pathWork->routeColCheck != 0) {
        ::gamecore::PassageWork* const firstSlot = pathWork->passages;
        const std::uint32_t coliGroup = getPathColiGroupByType(areaType);
        if (clipDeadPointRay(reinterpret_cast<std::int32_t*>(outHit), reinterpret_cast<float*>(pathWorkBytes),
                             firstSlot->pos, static_cast<std::int32_t>(coliGroup),
                             getDeadPointFilter(reinterpret_cast<std::uintptr_t>(pathWorkBytes)),
                             reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::pathJudgeFunc)) != 0) {
            pathWorkEntryValidate(pathWorkBytes);
            return;
        }
        count = pathWork->passageCount;
        areaType = pathWork->areaIdx;
    }

    if (areaType == 1 || areaType == 3) {
        if (!(static_cast<std::uint32_t>(count) < 2u)) {
            return;
        }
        if (count == 1) {
            vec4f d = vsub(load(pathWork->passages[0].pos), load(pathWork->pos));
            if (45.0f <= vsqrt(d.x * d.x + d.z * d.z)) {
                return;
            }
        }
    } else if (!(static_cast<std::uint32_t>(count) < 3u)) {
        return;
    }

    std::int32_t idx = count - 1;
    if (static_cast<std::uint32_t>(count) < 2u) {
        std::memcpy(target, pathWork->pos, 16);
    } else {
        const std::int32_t back = count - 2;
        std::int32_t backPoint = -1;
        if (static_cast<std::uint32_t>(back) < static_cast<std::uint32_t>(count)) {
            prevLine = pathWork->passages[back].pointIdx;
            backPoint = pathWork->passages[back].areaIdx;
        }
        if (prevLine >= 0) {
            const std::uint8_t* const pd = static_cast<std::uint8_t*>(
                getPointDataByAreaIdx(pathWork, static_cast<std::uint32_t>(prevLine), backPoint));
            count = pathWork->passageCount;
            std::memcpy(target, pd, 16);
            idx = count - 1;
        }
    }

    std::int32_t line = -1;   // s4
    std::int32_t point = -1;  // s5
    if (static_cast<std::uint32_t>(idx) < static_cast<std::uint32_t>(count)) {
        line = pathWork->passages[idx].pointIdx;
        point = pathWork->passages[idx].areaIdx;
    }
    if (line < 0 || point < 0) {
        return;
    }

    ::gamecore::UserPathPointData* const pointData = static_cast<::gamecore::UserPathPointData*>(
        getPointDataByAreaIdx(pathWork, static_cast<std::uint32_t>(line), point));  // s0
    std::uint8_t* const lines =
        static_cast<std::uint8_t*>(getConnectLineArrayByAreaIdx(pathWork, static_cast<std::uint32_t>(line), point));
    std::uint32_t topPrio = 0;  // s7
    bestDot = 3.4028235e38f;    // 0x7FFFFFFF: the R5900's largest finite float
    held = 0;
    for (std::uint32_t i = 0; i < pointData->connectLineCount; ++i) {
        const std::uint16_t lineNo = *reinterpret_cast<std::uint16_t*>(lines + i * 2);
        const ::gamecore::UserPathLineData* const lineData =
            static_cast<const ::gamecore::UserPathLineData*>(getLineDataByAreaIdx(pathWork, lineNo, point));
        const std::uint32_t flags = lineData->attrFlags;
        if (pathWork->forceRouteAttr == 0 && (flags & ::gamecore::kPathLineRoute) == 0) {
            continue;
        }
        if ((flags & ::gamecore::kPathLineClosed) != 0) {
            continue;
        }
        const std::uint32_t prio = lineData->priority;
        if (prio < topPrio) {
            continue;
        }
        const std::int32_t endA = lineData->pointA;
        const std::int32_t endB = lineData->pointB;
        if (prevLine == endA || prevLine == endB) {
            continue;
        }
        if (!(line == endB && (flags & ::gamecore::kPathLineDirAToB) == 0)) {
            if (line != endA || (flags & ::gamecore::kPathLineDirBToA) != 0) {
                continue;
            }
        }
        const std::int32_t other = (line == endB) ? endA : endB;
        if (topPrio < prio) {
            topPrio = prio;
            candidates = 0;
            held = 0;
        }
        cameraPathDirectionCompare(pathWork, static_cast<std::uint32_t>(other), static_cast<std::uint32_t>(point),
                                   lineNo, bufA, bufB, bufC, &candidates, &held,
                                   reinterpret_cast<const float*>(pointData), reinterpret_cast<const float*>(target),
                                   &bestDot);
    }

    if (getConnectPointData(static_cast<int>(reinterpret_cast<std::uintptr_t>(pathWorkBytes)),
                            pointData->connectAreaType, pointData->connectPointIdx, &connectPoint) != 0) {
        cameraPathDirectionCompare(pathWork, static_cast<std::uint32_t>(connectPoint),
                                   static_cast<std::uint32_t>(static_cast<std::int32_t>(pointData->connectAreaType)),
                                   0xFFFFFFFFu, bufA, bufB, bufC, &candidates, &held,
                                   reinterpret_cast<const float*>(pointData), reinterpret_cast<const float*>(target),
                                   &bestDot);
    }

    if (candidates == 0) {
        if (pathWork->passageCount != 0) {
            return;
        }
        pathWorkEntryValidate(pathWorkBytes);
        return;
    }

    const float r = ::kernel::iosGetRandom();
    const std::int32_t n = candidates;
    float scale;
    if (n >= 0) {
        scale = static_cast<float>(n);
    } else {
        scale = static_cast<float>(
            static_cast<std::int32_t>((static_cast<std::uint32_t>(n) & 1u) | (static_cast<std::uint32_t>(n) >> 1)));
        scale = scale + scale;
    }
    std::int32_t pick = static_cast<std::int32_t>(r * scale);
    if (!(static_cast<std::uint32_t>(pick) < static_cast<std::uint32_t>(n))) {
        pick = n - 1;
    }
    const std::int32_t pickLine = static_cast<std::int32_t>(bufA[pick]);
    const std::int32_t pickPoint = static_cast<std::int32_t>(bufC[pick]);
    const std::int32_t pickVia = static_cast<std::int32_t>(bufB[pick]);
    std::uint8_t* const pickData =
        static_cast<std::uint8_t*>(getPointDataByAreaIdx(pathWork, static_cast<std::uint32_t>(pickLine), pickPoint));
    if (pickData == nullptr) {
        return;
    }

    std::int32_t slots = pathWork->passageCount;
    if (!(static_cast<std::uint32_t>(slots) < 19u)) {
        return;
    }
    ::gamecore::PassageWork* slot = nullptr;
    if (slots < 20) {
        slot = &pathWork->passages[slots];
    }
    std::memcpy(slot->pos, pickData, 16);
    slot->rayCut = 1;
    slot->pointIdx = static_cast<std::int16_t>(pickLine);
    slot->areaIdx = pickPoint;
    slot->lineIdx = static_cast<std::int16_t>(pickVia);
    slot->routeEnd = 0;
    slot->lock = 0;
    pathWork->passageCount = pathWork->passageCount + 1;

    slots = pathWork->passageCount;
    const std::int32_t last = slots - 1;
    ::gamecore::PassageWork* prev = nullptr;
    if (last < 20 && static_cast<std::uint32_t>(last) < static_cast<std::uint32_t>(slots)) {
        prev = &pathWork->passages[last];
    }
    prev->routeEnd = 1;
}

}  // namespace gamecore
