#pragma once
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

// Debug functions from PS2 build - replaced with no-ops or ImGui equivalents
// Original debug UI was E3 demo only; preview build has debug compiled but disabled
// PC port will use ImGui for debug visualization instead

// Debug global variables
extern float g_debugUtilityThreshold;  // at 0x40319a88 - enables debug display when > 0.0f

// Forward declarations for collision debug rendering
extern "C" {
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
}

// PS2 CD file unload functions - replaced by platform_backend file I/O
// These were used for runtime loading/unloading of assets from CD-ROM
// PC port uses memory-mapped files and SheetBackend instead

// Debug data tables (originally at 0x4031fa94 and 0x4031fa98 in .bss)

#include "../asset/sheet_fs.h"
#include "debug_camera_and_ray.h"
#include "mot_debug_print.h"
#include "../render/kprintf_context.h"
#include "../render/zfog.h"
#include "edit_work_tool.h"
#include "../render/obj_resource_includes.h"
#include "../camera/update_geo_cam_vib_light_trigger.h"

#include "../collision/collision_db.h"
#include "../motion/motion_includes.h"
#include "../window/window.h"
// === end transitional wrapper ===
