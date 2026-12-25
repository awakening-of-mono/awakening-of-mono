#pragma once
#include <cstdint>

// Unknown GAMECORE functions in 0x4013bxxx range

// Forward declarations for external dependencies
// The one definition is manager::, root_dynamics/charrootdyn_collision_db.h; MANAGER 0x4025DFC0 takes a0.
namespace manager {
inline uint64_t charrootdyn_getCollisionAttribute(const uint8_t* geomPtr);
}
extern "C" void SCRExecBossPreProcess(uint32_t boss_id);
extern "C" void SCRExecBossPostProcess(uint32_t boss_id);
extern "C" void updateScriptDataSystem(uint64_t work);
namespace gamecore {
extern void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);
// gamecore:: scope, matching src/link/link_globals.cpp's definition -- the global-scope
// `extern uint32_t uRam00000000;` this replaced could never bind gamecore::uRam00000000.
extern unsigned int ScriptSpriteMenuObjDef_SPRITE_CHOOSE_LANGUAGE_LAYOUT;
}

// Exact port of isBit1Clear (PREVIEW GAMECORE 0x4013B630)
// Name invented: not in the binary
// UPGRADED: mods -- isBit1Clear is hookable
inline bool isBit1Clear(const ::manager::GeometryPointer* geomPtr) {
    AOM_MOD_HOOK(isBit1Clear, geomPtr);
    uint64_t result = ::manager::charrootdyn_getCollisionAttribute(reinterpret_cast<const uint8_t*>(geomPtr));
    uint32_t masked = result & ::manager::kCollisionAttrSlip;
    return masked == 0;
}

#include "../boss/boss_common.h"
// === end transitional wrapper ===
