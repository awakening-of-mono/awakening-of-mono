#pragma once

#include <cstdint>
#include <cstring>
#include <cstdio>   // AOM_DIAG_FRINGE probe
#include <cstdlib>  // std::getenv (AOM_DIAG_FRINGE)
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"  // ps2low shadow for sub-64KB main-RAM writes

// Cloth surface-detect host dispatch bridge (defined in link/bridges/cloth_dispatch.h) — maps a resolved
// GAMECORE surface-detect PS2 addr (nico_playerClothOverSurfDetectFunc 0x401728B0) to its native
// handler.  Returns 1 (and writes *out) if dispatched, 0 if the token is not ported.
extern "C" int aomcc_cloth_surfDetect(uint32_t fnAddr, int32_t a0, int32_t a1, int32_t* out);

namespace manager {

// 0-argument overload of GetLayoutClass — returns the current layout class global
// (PS2 uses a global register/pointer; this variant takes no argument)
// Defined in the binary as a global accessor; declared here for calls in this TU.

float* GetWindVector(float* outLength, int32_t windGeoPtr);

// mat4TransposeRigid: transposes the rotation part of a rigid 4x4 matrix.
// Copied from geometry_pointer.h (cannot include due to circular dependency).
inline void mat4TransposeRigid(float* dst, const float* src) {
    dst[0] = src[0];
    dst[1] = src[4];
    dst[2] = src[8];
    dst[3] = src[3];
    dst[4] = src[1];
    dst[5] = src[5];
    dst[6] = src[9];
    dst[7] = src[7];
    dst[8] = src[2];
    dst[9] = src[6];
    dst[10] = src[10];
    dst[11] = src[11];
    dst[12] = src[12];
    dst[13] = src[13];
    dst[14] = src[14];
    dst[15] = src[15];
}

// Forward declarations for symbols defined in geometry_pointer.h
// (cannot include geometry_pointer.h — circular dependency).
// ResetClothDynamics (0x402b14f0): clears cloth chain velocity data.
void ResetClothDynamics(int32_t objHandle);  // true 1-arg ABI (0x402B34A0 derives the class itself)
// GetGeometryPointerSurfaceAttribute (0x402AC9F8): fetches surface attributes by geometry type.
// Uses uint8_t* signature to match game_util.h's declaration (which is visible in this TU).
void GetGeometryPointerSurfaceAttribute(uint64_t* out, const ::manager::GeometryPointer* geo);
void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo);

// TU restructure: bodies split into 2 files (included in original order).
#include "update_layout_class_geometry.h"
#include "update_layout_class_parent_simple_geometry.h"
