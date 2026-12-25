#pragma once

#include "../nico/nico_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion / ::ZeroPoint -- the two KERNEL
#include "../script/character_work_struct.h"

namespace gamecore {
void player_setEdgeHangPointGeometry(uint8_t* playerObj, uint8_t* hangWork);

inline void player_setEdgeHangPointGeometry(uint8_t* playerObj, uint8_t* hangWork);
// Exact port of nico_setPlayerEdgePoint (RETAIL GAMECORE 0x4017B900)
// UPGRADED: mods -- nico_setPlayerEdgePoint is hookable
// ALL 11 instructions
inline void nico_setPlayerEdgePoint(uint8_t* playerObj) {
    AOM_MOD_HOOK(nico_setPlayerEdgePoint, playerObj);
    ::gamecore::PlayerWork* aiWork =
        reinterpret_cast<::gamecore::PlayerWork*>(GetSCRCharaAIWorkPtr(playerObj));                  // 4017b90c/910
    player_setEdgeHangPointGeometry(playerObj, reinterpret_cast<uint8_t*>(&aiWork->hangPointWork));  // 4017b920/924
}

}  // namespace gamecore
