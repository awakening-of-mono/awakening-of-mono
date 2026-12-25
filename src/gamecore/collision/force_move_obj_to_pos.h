#pragma once

#include <cstdint>
#include "../../manager/geometry/layout_class_struct.h"

// gcGameDelta/394 are declared at global scope in
// stage/stage_layout_geometry_pointer.h — use ::gcGameDelta below.
extern uint32_t gcGameDelta;  // canonical: src/gamecore/stage/stage_layout_geometry_pointer.h:27 (global scope)
inline void reset_game_camera(char* gameCam);  // camera/game_camera.h, 0x401CDA48

void* get_game_camera(void* cameraman);  // 0x401C5388

namespace gamecore {

extern "C" void DebugSetObjectGeometry(uint64_t obj, void* matrix, float* position);
extern void* get_main_cameraman();  // canonical: void* (camera.h:5453)
extern void scrRun();

// Exact port of forceMoveObjToPos (PREVIEW GAMECORE 0x40119980)
// UPGRADED: mods -- forceMoveObjToPos is hookable
inline void forceMoveObjToPos(uint64_t obj, uint64_t geometry, uint64_t pos) {
    AOM_MOD_HOOK(forceMoveObjToPos, obj, geometry, pos);
    ::manager::ForceUnparentLayoutObj(static_cast<int32_t>(obj));
    DebugSetObjectGeometry(obj, reinterpret_cast<void*>(geometry), reinterpret_cast<float*>(pos));
    void* cameraman = get_main_cameraman();
    void* gameCam = get_game_camera(cameraman);
    ::reset_game_camera(reinterpret_cast<char*>(gameCam));
}

// Exact port of st_collisionalias (PREVIEW GAMECORE 0x401197D8):
// UPGRADED: mods -- st_collisionalias is hookable
inline void st_collisionalias(void) {
    AOM_MOD_HOOK(st_collisionalias);
    uint64_t thisThread = static_cast<uint64_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    while (true) {
        ::manager::FlushCollisionWork(thisThread);
        ::manager::LayoutClass* aliasLayout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisThread)));
        if (aliasLayout->hasGeometryPointer != 0) {
            ::manager::UpdateAliasLayoutObjClothGeometry(static_cast<int32_t>(thisThread));
            // 0x40119828-38: a0 = thread, a1 = *(layout+0x194), f12 = game dt
            // (gcGlobalVar+0x180), f13 = 1/game-dt (+0x184).  The old call passed the
            // bare-decode phantoms gcGameDelta/394 in the wrong lanes.
            ::manager::getClothGeometry(static_cast<int32_t>(thisThread),
                                        static_cast<int32_t>(aliasLayout->aliasTarget.addr), gcGlobal()->gameDelta,
                                        gcGlobal()->gameDeltaInv);
        }
        ::gamecore::scrRun();
    }
}

}  // namespace gamecore

#include "../stage/seamless_stage.h"
// === end transitional wrapper ===
