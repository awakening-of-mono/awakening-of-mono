#pragma once

#include <cstddef>

// The matrix set create_transform_matrix_set allocates (0x280) and update_transform_matrix_set fills; CameraObj
// holds it. The W/V/C/S names are the get_*_matrix accessors' (World, View, Clip, Screen).
namespace manager {

struct TransformMatrixSet {
    float wvMatrix[16];
    float vcMatrix[16];
    float csMatrix[16];
    float wvcMatrix[16];
    float vcsMatrix[16];
    float vcs128Matrix[16];  // get_screen_matrix128 times vcMatrix  // guess
    float vcs256Matrix[16];  // get_screen_matrix256 times vcMatrix  // guess
    float wvcsMatrix[16];
    float scissorClipMatrix[16];    // guess
    float wvScissorClipMatrix[16];  // guess
};
static_assert(offsetof(TransformMatrixSet, wvMatrix) == 0x0);
static_assert(offsetof(TransformMatrixSet, vcMatrix) == 0x40);
static_assert(offsetof(TransformMatrixSet, csMatrix) == 0x80);
static_assert(offsetof(TransformMatrixSet, wvcMatrix) == 0xC0);
static_assert(offsetof(TransformMatrixSet, vcsMatrix) == 0x100);
static_assert(offsetof(TransformMatrixSet, vcs128Matrix) == 0x140);
static_assert(offsetof(TransformMatrixSet, vcs256Matrix) == 0x180);
static_assert(offsetof(TransformMatrixSet, wvcsMatrix) == 0x1C0);
static_assert(offsetof(TransformMatrixSet, scissorClipMatrix) == 0x200);
static_assert(offsetof(TransformMatrixSet, wvScissorClipMatrix) == 0x240);
static_assert(sizeof(TransformMatrixSet) == 0x280);

}  // namespace manager
