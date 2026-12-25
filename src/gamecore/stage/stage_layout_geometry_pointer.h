#pragma once
#include "../ios/isys_accessors.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls

// Unknown GAMECORE functions in 0x40119xxx range

// Forward declarations for external dependencies
extern "C" {}

extern uint32_t gcGameDelta;

// Globals
namespace gamecore {
extern float g_offset_x;    // was: bare-base stand-in for 0x40209770[0] (-1.0f)
extern float g_offset_y;    // was: bare-base stand-in for 0x40209770[1] (+1.0f)
extern float g_time_value;  // was: bare-base stand-in for gcGlobalVar+0x178 (0x40209178)
extern float g_bgm_param;   // was: one cell for TWO storages (see above)

extern std::uint8_t* const gcGlobalVar;
}

// Exact port of scriptFiberMainLoopEmpty (PREVIEW GAMECORE 0x40119850)
// Name invented: not in the binary
// UPGRADED: mods -- scriptFiberMainLoopEmpty is hookable
//   Infinite loop calling scrRun - likely a thread/fiber main loop
inline void scriptFiberMainLoopEmpty() {
    AOM_MOD_HOOK(scriptFiberMainLoopEmpty);
    while (true) {
        ::gamecore::scrRun();
    }
}

namespace gamecore {

// Exact port of unloadObj (PREVIEW GAMECORE 0x40119868)
// UPGRADED: mods -- unloadObj is hookable
void unloadObj(int objHandle) {
    AOM_MOD_HOOK(unloadObj, objHandle);
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(objHandle));
}

// Exact port of getStageLayoutGeometryPointer (PREVIEW GAMECORE 0x40119880)
// no VU0
// UPGRADED: mods -- getStageLayoutGeometryPointer is hookable
inline void getStageLayoutGeometryPointer(uint32_t outPs2, uint32_t geoId, uint32_t configPs2) {
    AOM_MOD_HOOK(getStageLayoutGeometryPointer, outPs2, geoId, configPs2);
    int32_t scratch = 0;  // sp scratch word
    uint32_t* config = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(configPs2));
    uint64_t targetObj = ::resolvePackedObjectReference(&scratch, static_cast<uint64_t>(geoId), config);
    ::manager::SetGeometryPointerNodePosState(
        reinterpret_cast<::manager::GeometryPointer*>(::kernel::ps2mem::ps2ptr<float>(outPs2)),
        static_cast<int32_t>(targetObj), static_cast<std::int32_t>(scratch), const_cast<float*>(::IdentityQuaternion),
        const_cast<float*>(::ZeroPoint));  // t0 = vec  (KERNEL 0x40033070)
}

}  // namespace gamecore

// Exact port of scriptFiberMainLoopEmpty2 (PREVIEW GAMECORE 0x40119B00)
// Name invented: not in the binary
// UPGRADED: mods -- scriptFiberMainLoopEmpty2 is hookable
//   Infinite loop calling scrRun - another thread/fiber main loop
inline void scriptFiberMainLoopEmpty2() {
    AOM_MOD_HOOK(scriptFiberMainLoopEmpty2);
    while (true) {
        ::gamecore::scrRun();
    }
}

#include "../collision/force_move_obj_to_pos.h"
// === end transitional wrapper ===
