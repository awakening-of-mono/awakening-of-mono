#pragma once

// Exact port of CopyCollisionEdgePointer (PREVIEW MANAGER 0x402A2A50):
// UPGRADED: mods -- CopyCollisionEdgePointer is hookable
inline void CopyCollisionEdgePointer(uint32_t* dst, const uint32_t* src) {
    AOM_MOD_HOOK(CopyCollisionEdgePointer, dst, src);
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}
