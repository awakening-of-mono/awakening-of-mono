#pragma once
#include "stage_manager_array_decls.h"

namespace gamecore {

// Forward declarations for external GAMECORE functions
extern void* get_main_cameraman();
extern void* get_main_cameraman_camera_obj();
extern void DebugControl(int32_t obj, int32_t camObj, int32_t modeGlobal, int32_t targetAIControlMode, float f12,
                         float f13, float f14);
}  // namespace gamecore
