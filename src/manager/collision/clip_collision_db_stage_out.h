#pragma once

#include <cstdint>

#include "clip_collision_direct_dispatch.h"    // manager::ClipCollisionDirect
#include "collision_edge.h"                    // manager::getLayoutClassCollisionIndepSurfBoundary
#include "collision_and_character_includes.h"  // manager::CopyCollisionDBData / EntryModifiedManager
#include "clip_collision_db.h"                 // manager::ClipCollisionDB (4-arg)
#include "../../kernel/kernel.h"               // kernel::isysGroupFor{First,Next,Exit}
#include "../../kernel/math/ios_vector.h"      // kernel::iosAbsVector
#include "../../kernel/memory/ps2_memory.h"
#include <cstring>

// ---- _CalcCollisionMultiDepSurfBoundary (0x4029F1E8) link name ----
//   a1 is written at 0x400EF1EC before any read, so it is not a parameter; a2..t3 pass
//   through untouched to 0x40291798.  Body: manager/collision/clip_finder/clip_collision_finder_with_keep.h.
namespace manager {
inline void _CalcCollisionMultiDepSurfBoundary(float* outBoundary, int32_t skeletonBase, int32_t boneArray,
                                               int32_t matrixArray, int32_t localPosArray, int32_t parentInfoArray,
                                               int32_t vertList);
}  // namespace manager

extern "C" void aom_force_emit_clipcolldirect_anchors() {
    static volatile int never = 0;
    if (never) {
        int32_t outBuf[0x40] = {0};
        float segBuf[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        uint8_t descBuf[8] = {0};
        uint8_t paramBuf[0x40] = {0};
        (void)::manager::ClipCollisionDirect(outBuf, segBuf, segBuf, 0);
        (void)::clipCollDirectTestLeafI32(outBuf, segBuf, segBuf, descBuf, 0, paramBuf);
        (void)::clipCollDirectTestLeafU16(outBuf, segBuf, segBuf, descBuf, 0, paramBuf);
        (void)::clipCollDirectTestLeafU8U24(outBuf, segBuf, segBuf, descBuf, 0, paramBuf);
    }
}
typedef int32_t (*aom_ccd_leaf_fn)(int32_t*, float*, float*, uint8_t*, int32_t, uint8_t*);
namespace {
typedef void (*aom_ccd_anchor_fn)();
static aom_ccd_anchor_fn volatile s_force_emit_clipcolldirect = &aom_force_emit_clipcolldirect_anchors;
static aom_ccd_leaf_fn volatile s_leaf_a = &::clipCollDirectTestLeafI32;
static aom_ccd_leaf_fn volatile s_leaf_b = &::clipCollDirectTestLeafU16;
static aom_ccd_leaf_fn volatile s_leaf_c = &::clipCollDirectTestLeafU8U24;
static int64_t (*volatile s_dispatch)(int32_t*, float*, float*, int32_t) = &::manager::ClipCollisionDirect;
}
