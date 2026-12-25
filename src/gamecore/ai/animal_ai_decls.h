#pragma once

#include "../ios/isys_accessors.h"
#include <cstdint>

#include "../../kernel/math/vu0_intrinsics.h"
#include "ai_util.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

extern "C" {
std::int32_t* getSObjNode(std::int32_t obj);
}

namespace manager {
int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);
}

namespace gamecore {
inline void SCRCharaTurnDirectInput(uint8_t* obj, float value);
}
namespace gamecore {}

namespace gamecore {
extern std::int32_t DldSysUndefSymbol;

}

// Exact port of AIDebug_AdvertisePauseKey (RETAIL GAMECORE 0x4019A678)
// UPGRADED: mods -- AIDebug_AdvertisePauseKey is hookable
//   RETAIL-ONLY function — not present in preview symbol table.
//   Extent: 0x4019A678..0x4019A67F (8 bytes = 2 instructions = `jr ra; nop`)
inline void AIDebug_AdvertisePauseKey() {
    AOM_MOD_HOOK(AIDebug_AdvertisePauseKey);
}
