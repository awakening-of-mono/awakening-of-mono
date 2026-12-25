#pragma once
#include "../script/walk_table_dispatch_state.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {
inline void aom_coopMapLogClear();                     // link/bridges/coop_map.h
inline void aom_coopMapLogRecord(std::uint16_t flag);  // link/bridges/coop_map.h
}  // namespace gamecore

// Exact port of initPauseMenuMap (PREVIEW GAMECORE 0x4016C068)
// UPGRADED: coop -- player 2's trail ring is cleared with player 1's
// UPGRADED: mods -- initPauseMenuMap is hookable
extern "C" inline void initPauseMenuMap(void) {
    AOM_MOD_HOOK(initPauseMenuMap);
    std::int32_t* const map =
        ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(cell::gamecore::sprLogTail));
    map[2] = 0;  // 4016c070 sw zero,8(v0)
    map[0] = 0;  // 4016c074 sw zero,0(v0)
    map[1] = 0;  // 4016c07c sw zero,4(v0)   (delay slot, always runs)
    ::gamecore::aom_coopMapLogClear();
}

namespace gamecore {}

// Exact port of PauseMenuStart (RETAIL GAMECORE 0x40173BA0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BAC0 -- the SPRITE_PAUSE def, a0 -> p4 and a1 -> p6, no cell clear
// UPGRADED: mods -- PauseMenuStart is hookable
inline void PauseMenuStart(uintptr_t menuAnim, uintptr_t work2) {
    AOM_MOD_HOOK(PauseMenuStart, menuAnim, work2);
    ::gamecore::_SCRStartSpriteMenuAnim(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_PAUSE")), 0,
        nullptr, reinterpret_cast<void*>(menuAnim), nullptr, reinterpret_cast<void*>(work2));
}

void recordSplinePathPoint(const float* coords, uint16_t flag);  // 0x40169AC0, body in
                                                                 // animation/spline_path.h:376
// Exact port of mapLogReset (PREVIEW GAMECORE 0x4016BFA8)
// UPGRADED: coop -- player 2's trail takes the same break
// UPGRADED: mods -- mapLogReset is hookable
inline void mapLogReset() {
    AOM_MOD_HOOK(mapLogReset);
    uintptr_t obj =
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));
    if (obj == 0) {
        return;
    }
    // jal 0x4016bfc4 -> GetLayoutClass (MANAGER 0x4026F1A0, reloc-named), int32_t(int32_t).
    ::manager::LayoutClass* parentObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (parentObj == 0) {
        return;
    }
    recordSplinePathPoint(reinterpret_cast<const float*>(static_cast<uintptr_t>(parentObj->posPtr.addr)), 1);
    ::gamecore::aom_coopMapLogRecord(1);
}
