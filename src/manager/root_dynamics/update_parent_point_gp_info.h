#pragma once

#include <cstdint>

namespace manager {

// charrootdyn_checkIYplane4D (0x4025D078): 4-arg version —
//   a0=outBuf, a1=charObj, f12=0.0f, f13=0.0f. Returns non-zero if collision found.
int32_t charrootdyn_checkIYplane4D(uint8_t* outBuf, ::manager::CharacterClass* charObj, float offsetZ, float offsetX);

// GetGeometryPointerPosition (0x402ABC88): fills float[4] out from geo pointer.
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);

// charrootdyn_getGPPlaneInfo (0x4025C150): updates ground-plane info in charClass.
void charrootdyn_getGPPlaneInfo(::manager::CharacterClass* charClass, ::manager::GeometryPointer* planeOut);

int32_t charrootdyn_detectCharClimbableWall(uint32_t edgeDistance, uint32_t edgeHeight, uint32_t minNormalYBits,
                                            uint32_t minPlaneDistBits, uint8_t* outResult, const void* surface,
                                            int pointCount, const void* posStart, const void* posEnd,
                                            int32_t* collisionDB);

}  // namespace manager

#include "../motion/motion_includes.h"
// === end transitional wrapper ===
