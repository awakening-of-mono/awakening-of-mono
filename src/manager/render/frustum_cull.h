#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include "frustum_cull_node_struct.h"

namespace manager {

// Exact port of frustumCullBoundingBox (PREVIEW MANAGER 0x4021D398)
// Name invented: not in the binary
// UPGRADED: mods -- frustumCullBoundingBox is hookable
inline int32_t frustumCullBoundingBox(const vu0::vec4f& projRow0, const vu0::vec4f& projRow1,
                                      const vu0::vec4f& projRow2, const vu0::vec4f& projRow3,
                                      FrustumCullNode* matrixArray, FrustumCullNode* nodePtr, int32_t overrideResult,
                                      int32_t depth) {
    AOM_MOD_HOOK(frustumCullBoundingBox, projRow0, projRow1, projRow2, projRow3, matrixArray, nodePtr, overrideResult,
                 depth);
    using namespace vu0;

    // 0x4021eb34: both paths join here; children are visited unless depth == 0 and the node is outside.
    const auto visitChildren = [&]() -> int32_t {
        const int32_t result = nodePtr->cullResult;
        if (depth == 0 && result == 1)
            return 1;
        const int32_t childIndex1 = nodePtr->childIndexA;
        if (childIndex1 != -1) {
            frustumCullBoundingBox(projRow0, projRow1, projRow2, projRow3, matrixArray, matrixArray + childIndex1,
                                   nodePtr->cullResult, depth + 1);
        }
        const int32_t childIndex2 = nodePtr->childIndexB;
        if (childIndex2 != -1) {
            frustumCullBoundingBox(projRow0, projRow1, projRow2, projRow3, matrixArray, matrixArray + childIndex2,
                                   nodePtr->cullResult, depth + 1);
        }
        return 0;
    };

    if (overrideResult != 0) {
        nodePtr->cullResult = overrideResult;
        return visitChildren();
    }

    // Load bounding box vertices (lines 4021d3c4-4021d3c8)
    vec4f vf1 = load(nodePtr->bboxMin);  // bbox min
    vec4f vf2 = load(nodePtr->bboxMax);  // bbox max

    // Build 8 corner vertices by combining min/max components
    // (lines 4021d3d4-4021d4d0: vmove operations construct all 8 corners)
    vec4f vertices[8];
    vertices[0] = {vf1.x, vf1.y, vf1.z, vf1.w};  // vf10
    vertices[1] = {vf1.x, vf1.y, vf2.z, vf1.w};  // vf11
    vertices[2] = {vf1.x, vf2.y, vf1.z, vf1.w};  // vf12
    vertices[3] = {vf1.x, vf2.y, vf2.z, vf1.w};  // vf13
    vertices[4] = {vf2.x, vf1.y, vf1.z, vf1.w};  // vf14
    vertices[5] = {vf2.x, vf1.y, vf2.z, vf1.w};  // vf15
    vertices[6] = {vf2.x, vf2.y, vf1.z, vf1.w};  // vf16
    vertices[7] = {vf2.x, vf2.y, vf2.z, vf1.w};  // vf17

    // Accumulate clip flags (a0 = AND, a1 = OR)
    // Initialized at 4021d3cc-4021d3d0
    uint32_t clipAnd = 0x3f;  // all 6 planes initially (bits 0-5)
    uint32_t clipOr = 0x00;

    // Test each vertex against frustum planes
    // Loop unrolled in original: 8 identical mat4×vec4 + vclipw + cfc2 + AND/OR sequences
    for (int i = 0; i < 8; i++) {
        vec4f vertex = vertices[i];

        // Mat4×Vec4 transform (projection)
        // Pattern: vmulabc.x + vmaddabc.y + vmaddabc.z + vmaddbc.w
        vec4f transformed = mat4_mul_vec4(projRow0, projRow1, projRow2, projRow3, vertex);

        // vclipw: test if -w <= x,y,z <= w (lines 4021d404, 4021d428, etc.)
        // Returns 6-bit flags: x+, x-, y+, y-, z+, z-
        uint32_t clipFlags = vclipw(transformed);

        // cfc2: read clip flags from CF register (lines 4021d41c, 4021d440, etc.)
        // Accumulate with AND/OR (lines 4021d420/4021d424, etc.)
        clipAnd &= clipFlags;
        clipOr |= clipFlags;
    }

    // 1 = outside, 0 = partial, 2 = inside (0x4021eb00..0x4021eb28)
    int32_t result;
    if (clipAnd != 0) {
        result = 1;
    } else if (clipOr != 0) {
        result = 0;
    } else {
        result = 2;
    }
    nodePtr->cullResult = result;
    return visitChildren();
}

}  // namespace manager
