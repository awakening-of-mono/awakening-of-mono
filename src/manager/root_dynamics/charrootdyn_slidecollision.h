#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"

// charrootdyn_slideExceptionJudgeCB: global-scope extern "C" decl (must NOT be namespaced —
// a namespaced extern-C decl aliases ::charrootdyn_slideExceptionJudgeCB and makes &it ambiguous).
extern "C" std::int64_t charrootdyn_slideExceptionJudgeCB(std::int32_t* entry, std::int32_t param);

namespace manager {

// Forward-declare the already-ported bodies by their EXACT in-TU signatures
// (avoid toxic includes; keep this header self-sufficient).

std::int32_t charrootdyn_slidecollisionCB(std::uint8_t* outBuf, const std::uint8_t* startPos,
                                          const std::uint8_t* endPos, const float* offset, std::uint8_t* collParams,
                                          std::uint8_t* collFinder, void* callback, std::int32_t callbackParam,
                                          float radius, float slideThreshold);

// Exact port of charrootdyn_slidecollision (RETAIL MANAGER 0x40261500)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025BDF8 -- a parent layout always gets the judge, with its
// bit-11/bit-15 flag pair as the judge's argument
// UPGRADED: mods -- charrootdyn_slidecollision is hookable
inline std::int32_t charrootdyn_slidecollision(std::uint8_t* outBuf, const std::uint8_t* startPos,
                                               const std::uint8_t* endPos, const float* offset,
                                               std::uint8_t* collParams, std::uint8_t* collFinder,
                                               std::int32_t parentLayout, std::int32_t t3, float radius,
                                               float slideThreshold) {
    AOM_MOD_HOOK(charrootdyn_slidecollision, outBuf, startPos, endPos, offset, collParams, collFinder, parentLayout, t3,
                 radius, slideThreshold);
    if (parentLayout == 0)
        return charrootdyn_slidecollisionCB(outBuf, startPos, endPos, offset, collParams, collFinder, nullptr, 0,
                                            radius, slideThreshold);

    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x10, 0x10);
    std::int32_t* const judgeArg = reinterpret_cast<std::int32_t*>(s_frame);
    const std::uint32_t flags =
        ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(parentLayout))->motionFlags;
    judgeArg[0] = static_cast<std::int32_t>((flags >> 11) & 1U);
    judgeArg[1] = static_cast<std::int32_t>((flags >> 15) & 1U);
    return charrootdyn_slidecollisionCB(
        outBuf, startPos, endPos, offset, collParams, collFinder,
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::charrootdyn_slideExceptionJudgeCB))),
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(judgeArg)), radius, slideThreshold);
}

}  // namespace manager
