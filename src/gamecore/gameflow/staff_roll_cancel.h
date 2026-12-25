#pragma once
#include "gameflow_scr_decls.h"
#include "../stage/seamless_stage_decls.h"

namespace gamecore {

// Exact port of StaffRollCancel (RETAIL GAMECORE 0x40126440)
// UPGRADED: mods -- StaffRollCancel is hookable
//   Clears the staff roll active flag and triggers a 3-second fade out.
//   RETAIL-ONLY: not present in preview build. 0x4022D234 is RETAIL .data (sect 5); in a preview
//   image that address is .bss.
inline void StaffRollCancel() {
    AOM_MOD_HOOK(StaffRollCancel);
    staffRollActive() = 0;  // 40126460
    fadeOut(3.0f, 0, 0);
}

}  // namespace gamecore
