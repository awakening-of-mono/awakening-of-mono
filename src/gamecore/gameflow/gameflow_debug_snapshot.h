#pragma once

#include "../../kernel/math/vec.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../../kernel/sound/ios_sound.h"
#include "../../kernel/isys/isys_backend.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../stage/stage.h"

#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace manager {
void UpdateLayoutClassPastSimpleGeometry(::manager::LayoutClass* layoutClass);
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
void SpriteMenuSetSelectMenuId(uint8_t* obj, uint32_t menuId);
}

extern "C" {
::manager::SpriteMenuClass* GetSpriteMenuClass(uintptr_t ctx);           // MANAGER retail 0x402972F8
void SpriteMenuSetDispFlag(uintptr_t mgr, uintptr_t layer, int enable);  // MANAGER retail 0x40297398
void SpriteMenuSetLayer(uintptr_t mgr, uintptr_t newLayer);              // MANAGER retail 0x40297780
}
void graphFrameBufferReInitializeRequest(int param);  // MANAGER retail 0x40214A48

namespace gamecore {

// UNRECOVERABLE: the CELL TYPE of all four. Each body only computes an address, and a jal-word
// scan of the entire retail GAMECORE image finds ZERO callers for any of them, so no consumer
// fixes the width or signedness. CHOICE: int32_t, the tie-breaker being the pre-existing
// getDebugSnapShotSizeX port -- the four are consecutive 4-byte slots of one structure and must
// agree with each other whatever the width turns out to be.
static int32_t g_snapShotNum = 0;         // 0x4022c2f0
static int32_t g_snapShotRotation = 0;    // 0x4022c2f4
static int32_t g_snapShotAspect = 0;      // 0x4022c2f8
static int32_t g_debugSnapShotSizeX = 0;  // 0x4022c2fc

// Exact port of getSnapShotNum (RETAIL GAMECORE 0x40107A70)
inline int32_t* getSnapShotNum() {
    return &g_snapShotNum;
}
// Exact port of getSnapShotRotation (RETAIL GAMECORE 0x40107A80)
inline int32_t* getSnapShotRotation() {
    return &g_snapShotRotation;
}
// Exact port of getSnapShotAspect (RETAIL GAMECORE 0x40107A90)
inline int32_t* getSnapShotAspect() {
    return &g_snapShotAspect;
}
// Exact port of getDebugSnapShotSizeX (RETAIL GAMECORE 0x40107AA0)
inline int32_t* getDebugSnapShotSizeX() {
    return &g_debugSnapShotSizeX;
}

// Exact port of getDebugAdvertiseLoopFlag (RETAIL GAMECORE 0x4019A658)
inline int32_t getDebugAdvertiseLoopFlag() {
    return 0;
}
}  // namespace gamecore

#include "../demo/demo.h"
#include "gameflow_accessors.h"
#include "../stage/stage_manager.h"
#include "../collision/force_move_obj_to_pos.h"
#include "st_wait_gp_finish.h"

#include "../demo/demo_common.h"
#include "../horse/horse_common.h"
#include "../stage/seamless_stage.h"
// === end transitional wrapper ===
