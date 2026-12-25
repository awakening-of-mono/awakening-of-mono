#pragma once

#include "../player_common_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"

namespace gamecore {

// Exact port of SCRMinotourCSetFallWeaponFlag (PREVIEW GAMECORE 0x40161958)
// UPGRADED: mods -- SCRMinotourCSetFallWeaponFlag is hookable
inline void SCRMinotourCSetFallWeaponFlag(void* selfObj) {
    AOM_MOD_HOOK(SCRMinotourCSetFallWeaponFlag, selfObj);
    ::manager::RequestCharacterMotionShiftFunc(
        selfObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setGameFlag78IfClear));
}

extern "C" inline std::int32_t selectWeaponBefore(std::int32_t curWeapon);
extern "C" inline std::int32_t selectWeaponNext(std::int32_t curWeapon);

}  // namespace gamecore
