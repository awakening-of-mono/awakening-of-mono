#pragma once

#include <cstdint>

namespace gamecore {

// Global parameter arrays (declared as void* since the actual types vary)
extern void* g_maxAmbient;            // Maximum ambient light level
extern void* g_maxAmbientLine;        // Maximum ambient light for line rendering
extern void* g_minAmbientLine;        // Minimum ambient light for line rendering
extern void* g_maxLineAngle;          // Maximum angle for line rendering
extern void* g_minAmbientLineWeak;    // Minimum ambient light for weak line rendering
extern void* g_maxAmbientLineWeak;    // Maximum ambient light for weak line rendering
extern void* g_minAmbientWeak;        // Minimum ambient light (weak mode)
extern void* g_maxAngle;              // Maximum angle parameter
extern void* g_maxAngleWeak;          // Maximum angle (weak mode)
extern void* g_maxFogMulVal;          // Maximum fog multiplier value
extern void* g_swordLineWidthMax;     // Maximum sword line width
extern void* g_fogChangeSpeed;        // Fog transition speed
extern void* g_swordLineChangeSpeed;  // Sword line animation speed
extern void* g_collisionGlowSpeed;    // Collision glow animation speed
extern void* g_collisionGlowTime;     // Collision glow duration

}  // namespace gamecore

#include "../player/sword_light_params.h"
// === end transitional wrapper ===
