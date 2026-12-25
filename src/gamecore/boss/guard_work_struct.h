#pragma once

#include <cstddef>
#include <cstdint>
#include "../path/user_path_work_struct.h"

namespace gamecore {

// Guards B and D: nico_guardBStart / nico_guardDStart allocate 0x3CC0 and hang it on ScriptCharacterClass::aiWork.
struct GuardBDWork {  // guess
    std::uint8_t pad00[0x10];
    UserPathWork path;
    std::uint8_t humanCtrl[0x40];   // the HumanCtrlWork createHumanCtrlWork fills
    float turnAngle;                // +/-60 degrees in radians, B positive, D negative  // guess
    std::uint32_t damageFrontCtrl;  // ScriptCtrlDef_SCRGuard?DamageFront  // guess
    std::uint32_t damageBackCtrl;   // ScriptCtrlDef_SCRGuard?DamageBack  // guess
    std::uint8_t pad3CBC[0x4];
};
static_assert(offsetof(GuardBDWork, path) == 0x10);
static_assert(offsetof(GuardBDWork, humanCtrl) == 0x3C70);
static_assert(offsetof(GuardBDWork, turnAngle) == 0x3CB0);
static_assert(offsetof(GuardBDWork, damageFrontCtrl) == 0x3CB4);
static_assert(offsetof(GuardBDWork, damageBackCtrl) == 0x3CB8);
static_assert(sizeof(GuardBDWork) == 0x3CC0);

// Guards C and E: nico_guardCStart / nico_guardEStart allocate 0x3CC0; guardCEMain drives it.
struct GuardCEWork {  // guess
    std::uint8_t pad00[0x10];
    UserPathWork path;
    std::uint8_t humanCtrl[0x40];   // the HumanCtrlWork createHumanCtrlWork fills
    std::uint32_t damageFrontCtrl;  // ScriptCtrlDef_SCRGuard?DamageFront  // guess
    std::uint32_t damageBackCtrl;   // ScriptCtrlDef_SCRGuard?DamageBack  // guess
    std::uint32_t swordPickupSent;  // set once ScriptCtrlDef_SCRGuardSwordPickup is raised  // guess
    std::uint8_t pad3CBC[0x4];
};
static_assert(offsetof(GuardCEWork, path) == 0x10);
static_assert(offsetof(GuardCEWork, humanCtrl) == 0x3C70);
static_assert(offsetof(GuardCEWork, damageFrontCtrl) == 0x3CB0);
static_assert(offsetof(GuardCEWork, damageBackCtrl) == 0x3CB4);
static_assert(offsetof(GuardCEWork, swordPickupSent) == 0x3CB8);
static_assert(sizeof(GuardCEWork) == 0x3CC0);

}  // namespace gamecore
