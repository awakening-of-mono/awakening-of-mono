#pragma once
// Exact port of charrootdyn_clipNoStopCollisionFinder (PREVIEW MANAGER 0x4025BDD8)
#include <cstdint>

#include "../../kernel/memory/ps2_memory.h"

extern "C" std::int64_t collisionSurfTypeExclude30CB(std::int32_t* entry,
                                                     std::int32_t unusedFilterArg);  // 0x4025f688

namespace manager {

std::int32_t* ClipCollisionFinderCallBack(std::uint8_t* rayCtx, const float* rayParams, const std::int32_t* raySegment,
                                          std::int32_t* collDB, void* filterCB, std::int32_t filterParam);

// Exact port of charrootdyn_clipNoStopCollisionFinder (PREVIEW MANAGER 0x4025bdd8): 8-insn
// UPGRADED: mods -- charrootdyn_clipNoStopCollisionFinder is hookable
inline std::int32_t charrootdyn_clipNoStopCollisionFinder(std::uint8_t* out, const float* start,
                                                          const std::int32_t* end, std::int32_t* collDB) {
    AOM_MOD_HOOK(charrootdyn_clipNoStopCollisionFinder, out, start, end, collDB);
    std::int32_t* hit =
        ClipCollisionFinderCallBack(out, start, end, collDB,
                                    reinterpret_cast<void*>(&collisionSurfTypeExclude30CB),  // 0x4025F688
                                    0);
    // Tail-call: v0 = the callee's return (PS2 32-bit pointer/handle).
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(hit)));
}

}  // namespace manager
