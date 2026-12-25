#pragma once

// Exact port of GAMEUTIL_get_yaw_matrix (PREVIEW MANAGER 0x40206088)
// UPGRADED: mods -- GAMEUTIL_get_yaw_matrix is hookable
inline void GAMEUTIL_get_yaw_matrix(float yaw, float* outMat) {
    AOM_MOD_HOOK(GAMEUTIL_get_yaw_matrix, yaw, outMat);
    ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(outMat), yaw);
}
