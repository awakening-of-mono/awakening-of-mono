#pragma once

#include "../../kernel/memory/ps2_memory.h"
#include <cstdint>
#include "player_decls.h"
#include <cstddef>
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion (0x40032FF0) / ::ZeroPoint
#include "../script/character_work_struct.h"

namespace gamecore {
void unloadObj(int objHandle);
inline void nico_ResetCharacterObjFallDownInfo(std::int32_t param1);

// Exact port of nico_deletePlayerParachute (RETAIL GAMECORE 0x4017A570)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171568 -- character work offsets
// UPGRADED: mods -- nico_deletePlayerParachute is hookable
inline void nico_deletePlayerParachute(uint64_t playerObj) {
    AOM_MOD_HOOK(nico_deletePlayerParachute, playerObj);
    ::gamecore::PlayerWork* const aiWork = reinterpret_cast<::gamecore::PlayerWork*>(reinterpret_cast<std::uintptr_t>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(playerObj)))));
    int parachuteObj = static_cast<int>(aiWork->parachuteObj.addr);

    if (parachuteObj != 0) {
        unloadObj(parachuteObj);
        aiWork->parachuteObj.addr = 0;
    }

    nico_ResetCharacterObjFallDownInfo(static_cast<std::int32_t>(playerObj));
}

}  // namespace gamecore
