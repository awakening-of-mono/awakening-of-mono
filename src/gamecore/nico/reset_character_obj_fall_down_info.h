#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include "nico_script_funcs_decls.h"

namespace gamecore {

// Exact port of nico_ResetCharacterObjFallDownInfo (PREVIEW GAMECORE 0x401113D8) --
// UPGRADED: mods -- nico_ResetCharacterObjFallDownInfo is hookable
inline void nico_ResetCharacterObjFallDownInfo(std::int32_t param1) {
    AOM_MOD_HOOK(nico_ResetCharacterObjFallDownInfo, param1);
    // 401113e0/e4: GetCharacterClass(caller's a0)
    uint8_t* charClass = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param1))));

    // 401113ec/f0: ResetCharacterClassFallDownInfo(charClass)  [MANAGER 0x402420A8]
    ::manager::ResetCharacterClassFallDownInfo(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(reinterpret_cast<uintptr_t>(charClass)));
}

}  // namespace gamecore
