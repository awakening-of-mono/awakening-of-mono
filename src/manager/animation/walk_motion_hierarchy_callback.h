#pragma once
// Exact port of walkMotionHierarchyCallback (PREVIEW MANAGER 0x4023A090)
// Name invented: not in the binary

#include <cstdint>
#include "../../kernel/kernel_decls.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../motion/motion_ik_struct.h"

namespace manager {

// UNRECOVERABLE: PS2 EABI argument register pools.
//   GPR and FP pools are independent on PS2, so func(int,float,float,int,int,int,float,float)
//   and func(int,int,int,int,float,float,float,float) compile identically.
//   Host pools are NOT independent. Choosing int,ptr,ptr,fptr,int,ptr,float,float
//   based on observed usage: a4 used as nodeID, a5 as counter pointer.
inline std::uint32_t walkMotionHierarchyCallback(
    std::uint32_t nodeIndex,                // a0: node ID (shifted << 6 = 64-byte stride)
    const SkeletonRec* nodeArrayContainer,  // a1: the node table at +8
    std::uint8_t* matrixArray,              // a2: matrix array base
    std::uint32_t (*callback)(std::uint32_t, float, float, std::uint32_t),  // a3: user callback returning uint32_t
    std::uint32_t rootNodeID,                                               // t0 (a4): original root node ID
    std::uint32_t* visitCounter,  // t1 (a5): counter incremented per visited node
    float param1,                 // f12: first float param
    float param2                  // f13: second float param
) {
    std::uint32_t v0_reg, v1_reg;
    std::uint32_t s2_reg, s3_reg, s5_reg;
    float f13_reg;

    // Get node array from container at offset +8
    const SkeletonNode* nodeArray =
        ::kernel::ps2mem::ps2ptr<const SkeletonNode>(nodeArrayContainer->nodes);  // 4008a0e0 lw v0,8(s8)

    // Loop through sibling chain
    do {
        s2_reg = nodeIndex << 6;  // 64 bytes per node
        const SkeletonNode* const node = nodeArray + nodeIndex;

        ::kernel::iosPushCurrentMatrix();

        // Load node fields (delay slot and immediate loads)
        s5_reg = static_cast<std::uint32_t>(node->nextSibling);  // next sibling
        v1_reg = static_cast<std::uint32_t>(node->parent);       // flag
        v0_reg = static_cast<std::uint32_t>(-1);
        s3_reg = static_cast<std::uint32_t>(node->firstChild);  // child (delay slot load)

        // First callback or counter increment
        if (v1_reg != v0_reg) {
            // Load float and call callback
            f13_reg = node->localOffset[2];
            v0_reg = callback(rootNodeID, param1, f13_reg * param2, 0);

            // If callback returned non-zero, increment counter
            if (v0_reg != 0) {
                (*visitCounter)++;
            }
        } else {
            // Flag was -1, just increment counter
            (*visitCounter)++;
        }

        // Set matrix
        ::kernel::iosSetCurrentMatrix(*reinterpret_cast<const ::kernel::Mat4*>(matrixArray + s2_reg));

        // Recurse on child or call second callback
        if (s3_reg != static_cast<std::uint32_t>(-1)) {
            walkMotionHierarchyCallback(s3_reg, nodeArrayContainer, matrixArray, callback, rootNodeID, visitCounter,
                                        param1, param2);
        } else {
            // No child: call callback with a1=1
            f13_reg = node->localOffset[2];
            callback(rootNodeID, param1, f13_reg * param2, 1);
        }

        ::kernel::iosPopCurrentMatrix();

        // Move to next sibling
        nodeIndex = s5_reg;
    } while (s5_reg != static_cast<std::uint32_t>(-1));

    return v0_reg;  // Return value not used by callers but present in epilogue
}

}  // namespace manager
