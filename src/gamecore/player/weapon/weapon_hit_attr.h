#pragma once
#include "../../../kernel/memory/ps2_memory.h"
#include "weapon_marker_decls.h"

namespace gamecore {

// Exact port of getPlayerWeaponHitAttr (RETAIL GAMECORE 0x40179DE0)
// UPGRADED: mods -- getPlayerWeaponHitAttr is hookable
inline uint64_t getPlayerWeaponHitAttr(uint32_t obj) {
    AOM_MOD_HOOK(getPlayerWeaponHitAttr, obj);
    void* work = ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj));
    uint64_t* workData = reinterpret_cast<uint64_t*>(work);
    return workData[0x178 / 8];  // Offset 376 bytes (64-bit value)
}
}  // namespace gamecore
