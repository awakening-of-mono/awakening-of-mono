#pragma once

#include <cstdint>
#include "collision_and_character_includes.h"
#include "../debug/loaded_models.h"          // manager::loadedModels() — host collision-viz producer source
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::isMapped — guard chased collision pointers
#include "collision_segment_bsp_traverse.h"

namespace manager {

// Forward declaration of ClipCollisionFinder4D defined later in this file.
inline int32_t ClipCollisionFinder4D(uint8_t* rayCtx, const float* prepParam, const float* initialPoint,
                                     const int32_t* finder);

// transformCollisionPoint (0x40293B68): float-first overload for FRESH finders.
// Note: takes 4 args (a0-a3), returns int32_t (not void).
int32_t transformCollisionPoint(float* outPoint, const int32_t* entry, const float* refParam, int32_t useCurrent);

inline void DebugDispCollisionDBEdge(const int32_t* collResult, int edgeIdx);

// DebugDispCollisionDB: host equivalent (rule-4(a)) for PS2 GS line list output.
// Draws one collision-result triangle via bgfx debug-line backend (three edges).
// NOT a port of PS2 function at 0x4029EE18 — the binary tail-calls to a different function.
inline void DebugDispCollisionDB(const int32_t* collResult, int32_t /*param*/) {
    if (!collResult || !collResult[0])
        return;
    for (int edgeIdx = 0; edgeIdx < 3; ++edgeIdx)
        DebugDispCollisionDBEdge(collResult, edgeIdx);
}

// TU restructure: bodies split into 3 files (included in original order).
#include "clip_finder/slide_collision_finder.h"
#include "clip_finder/clip_collision_finder_with_keep.h"
#include "clip_finder/collision_object_judge_callbacks.h"
