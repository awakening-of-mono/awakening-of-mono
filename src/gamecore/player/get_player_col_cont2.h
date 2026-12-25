#pragma once
#include "../../kernel/isys/xff_import_backend.h"
#include "player_decls.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../script/character_work_struct.h"

namespace gamecore {

// Exact port of getPlayerColCont2 (RETAIL GAMECORE 0x40179B18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170FE8 -- character work offsets
// UPGRADED: mods -- getPlayerColCont2 is hookable
inline int getPlayerColCont2(std::uint32_t obj) {
    AOM_MOD_HOOK(getPlayerColCont2, obj);
    int aiWorkAddr = static_cast<int>(
        reinterpret_cast<std::intptr_t>(::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj))));
    return aiWorkAddr + static_cast<int>(offsetof(::gamecore::PlayerWork, colCont2DD0));
}

}  // namespace gamecore

namespace gamecore {
extern int DldSysUndefSymbol;
extern std::uint32_t gPlayerHangPointTable[0x60 / 4];
}
