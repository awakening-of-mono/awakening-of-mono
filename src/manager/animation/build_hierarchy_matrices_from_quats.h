#pragma once

// Exact port of buildHierarchyMatricesFromQuats (PREVIEW MANAGER 0x40239BF8)
// Name invented: not in the binary

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/kernel_decls.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../asset/sheet_backend.h"
#include <cstdint>
#include <vector>

namespace manager {

inline void buildHierarchyMatricesFromQuats(int32_t index, uint8_t* out_matrices, uint8_t* node_array,
                                            uint8_t* in_quats) {
    using namespace vu0;

    // Get node for this index (node is 0x40 bytes)
    uint8_t* node = node_array + 8;  // Load pointer from +8
    uint32_t node_ptr = *(uint32_t*)node;
    node = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(node_ptr + (index * 0x40)));

    // Load children indices
    const ::manager::SkeletonNode* const skNode = reinterpret_cast<const ::manager::SkeletonNode*>(node);
    int32_t child1_idx = skNode->nextSibling;

    ::kernel::iosPushCurrentMatrix();

    int32_t child0_idx = skNode->firstChild;

    ::kernel::iosTransCurrentMatrix(*reinterpret_cast<const ::kernel::Mat4*>(skNode->localOffset));

    // Load quaternion from input array
    uint8_t* quat_ptr = in_quats + (index * 0x10);

    // VU0 quaternion normalization and cross product to build rotation matrix
    // Stack space for intermediate and output matrix
    alignas(16)::kernel::Mat4 matrix_out;

    vec4f vf11 = load(quat_ptr);
    vec4f vf12 = vaddbc_xyz_w(VF00, VF00);  // vaddbc.xyz.w vf12,vf0,vf0 → {0+1, 0+1, 0+1, w}

    // vmr32.w vf14/vf15/vf16,vf0 — ONLY lane .w is written (= vf0.x = 0).
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    vec4f acc = vopmula(vf11, vf12);  // 40239c6c 4bcc5afe vopmula.xyz ACC,vf11,vf12

    vf11 = {acc.x, acc.y, acc.z, vf11.w};

    vec4f vf10 = vmadd_xyz(acc, vf11, vf12);
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};

    acc = vopmula(vf11, vf10);  // 40239c7c 4bca5afe vopmula.xyz ACC,vf11,vf10

    // 40239c80 4bcb53cb vmaddbc.xyz.w vf15,vf10,vf11 -- broadcasts vf11.w (the quat w);
    //   vf15.w unwritten, so it keeps the 0 the vmr32.w wrote.  vf15 is stored whole at
    //   40239cbc, so this lane IS live.
    vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w, vf15.w};
    vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w, vf16.w};

    acc = vopmula(vf13, vf12);  // 40239c88 4bcc6afe vopmula.xyz ACC,vf13,vf12
    vec4f vf17 = vmadd_xyz(acc, vf13, vf12);

    acc = vopmula(vf15, vf12);  // 40239c90 4bcc7afe vopmula.xyz ACC,vf15,vf12
    vf15 = {acc.x, acc.y, acc.z, vf15.w};

    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};  // vsub.xyz vf14,vf12,vf17

    // Swizzle and build matrix rows
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // Store 3x4 matrix (rows 0-2)
    store(matrix_out.m[0], vf14);
    store(matrix_out.m[1], vf15);
    store(matrix_out.m[2], vf16);
    store(matrix_out.m[3], VF00);  // Row 3 is {0,0,0,1}

    ::kernel::iosMulCurrentMatrixR(matrix_out);

    // Calculate output pointer
    ::vu0::vec4i* out_ptr = reinterpret_cast<::vu0::vec4i*>(out_matrices + (index * 0x10));

    ::kernel::iosGetCurrentMatrix(matrix_out);

    // Copy row 3 (position) from temp matrix to output
    out_ptr->x = reinterpret_cast<const int32_t&>(matrix_out.m[3][0]);
    out_ptr->y = reinterpret_cast<const int32_t&>(matrix_out.m[3][1]);
    out_ptr->z = reinterpret_cast<const int32_t&>(matrix_out.m[3][2]);
    out_ptr->w = reinterpret_cast<const int32_t&>(matrix_out.m[3][3]);

    // Recursively process child0 if valid
    if (child0_idx != -1) {
        buildHierarchyMatricesFromQuats(child0_idx, out_matrices, node_array, in_quats);
    }

    ::kernel::iosPopCurrentMatrix();

    // Recursively process child1 if valid
    if (child1_idx != -1) {
        buildHierarchyMatricesFromQuats(child1_idx, out_matrices, node_array, in_quats);
    }
}

}  // namespace manager
