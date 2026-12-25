#pragma once
#include "../manager_cells_scalar.h"
#include "../lighting/world_layout_struct.h"

#include <cstdint>

namespace manager {

// Exact port of SeemlessInitFogTargetParamWorldLayout (RETAIL MANAGER 0x4020E880)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020DE68 -- the world-layout chip record fields sit 4 later
// UPGRADED: mods -- SeemlessInitFogTargetParamWorldLayout is hookable
// The destination block is NOT a parameter: 4005de6c/70 `lui a1,0x0000` / `addiu a1,a1,200`
// is an HI16/LO16 pair against sect=13 (MANAGER NOBITS, base 0x4031B200), so a1 = 0x4031B2C8 —
// the same fog block debug_menu_impl.h's fogModePtr() and lighting/get_fog_params.h's getFogMode name.
inline void SeemlessInitFogTargetParamWorldLayout(int32_t worldLayout) {
    AOM_MOD_HOOK(SeemlessInitFogTargetParamWorldLayout, worldLayout);
    ::manager::FogCellParams* fog = fogTargetParams();
    const ::manager::WorldLayout* wl =
        ::kernel::ps2mem::ps2ptr<const ::manager::WorldLayout>(static_cast<std::uint32_t>(worldLayout));

    fog->nearDist = wl->fogNearDist;
    fog->farDist = wl->fogFarDist;
    fog->nearRate = wl->fogNearRate;
    fog->farRate = wl->fogFarRate;
    fog->rate = 1.0f;
    fog->offset = wl->fogOffset;
    fog->colorR = wl->fogColorR;
    fog->colorG = wl->fogColorG;
    fog->colorB = wl->fogColorB;

    fogInterpTimer() = 120;
}

// Exact port of fogSetFogColorMulRatio (PREVIEW MANAGER 0x4020DF90)
// UPGRADED: mods -- fogSetFogColorMulRatio is hookable
inline void fogSetFogColorMulRatio(float ratio) {
    AOM_MOD_HOOK(fogSetFogColorMulRatio, ratio);
    fogColorMulRatio() = ratio;
}

}  // namespace manager

#include "../root_dynamics/charrootdyn_chainhang_freefall.h"
#include "../root_dynamics/root_dynamics_motion.h"

#include "../collision/collision_db.h"
