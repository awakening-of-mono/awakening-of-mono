#pragma once

#include <cstdint>
#include "../motion/move_ctrl_work_struct.h"
#include "../script/scr_angry_status_struct.h"

namespace gamecore {

// Exact port of setDashSlowLegCtrlWork (PREVIEW GAMECORE 0x401F0E98):
// UPGRADED: mods -- setDashSlowLegCtrlWork is hookable
inline void setDashSlowLegCtrlWork(int slowLegWorkAddr, uint32_t dash) {
    AOM_MOD_HOOK(setDashSlowLegCtrlWork, slowLegWorkAddr, dash);
    ::gamecore::SlowLegCtrlWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::SlowLegCtrlWork>(static_cast<std::uint32_t>(slowLegWorkAddr));
    work->dash = dash;
}

// Exact port of setStabilizeYSlowLegCtrlWork (PREVIEW GAMECORE 0x401F0EA0):
// UPGRADED: mods -- setStabilizeYSlowLegCtrlWork is hookable
inline void setStabilizeYSlowLegCtrlWork(int legCtrlWork, uint32_t stabilizeY) {
    AOM_MOD_HOOK(setStabilizeYSlowLegCtrlWork, legCtrlWork, stabilizeY);
    ::gamecore::SlowLegCtrlWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::SlowLegCtrlWork>(static_cast<std::uint32_t>(legCtrlWork));
    work->stabilizeY = stabilizeY;
}

// Exact port of setMoveModeSlowLegCtrlWork (PREVIEW GAMECORE 0x401F0EA8):
// UPGRADED: mods -- setMoveModeSlowLegCtrlWork is hookable
inline void setMoveModeSlowLegCtrlWork(int slowLegWorkAddr, uint32_t moveMode) {
    AOM_MOD_HOOK(setMoveModeSlowLegCtrlWork, slowLegWorkAddr, moveMode);
    ::gamecore::SlowLegCtrlWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::SlowLegCtrlWork>(static_cast<std::uint32_t>(slowLegWorkAddr));
    work->moveMode = moveMode;
}

// Exact port of setMotScaleMaxSlowLegCtrlWork (PREVIEW GAMECORE 0x401F0EB0):
// UPGRADED: mods -- setMotScaleMaxSlowLegCtrlWork is hookable
inline void setMotScaleMaxSlowLegCtrlWork(uint32_t motScaleMaxBits, int slowLegWorkAddr) {
    AOM_MOD_HOOK(setMotScaleMaxSlowLegCtrlWork, motScaleMaxBits, slowLegWorkAddr);
    ::gamecore::SlowLegCtrlWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::SlowLegCtrlWork>(static_cast<std::uint32_t>(slowLegWorkAddr));
    reinterpret_cast<std::uint32_t&>(work->motScaleMax) = motScaleMaxBits;
}

// Exact port of updateAngryWork (RETAIL GAMECORE 0x40213E38)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F3330 -- script control work offsets; retail sub-state cases (0/5, 1/2/4, 3 by flag)
// UPGRADED: mods -- updateAngryWork is hookable
inline void updateAngryWork(void* charaObj) {
    AOM_MOD_HOOK(updateAngryWork, charaObj);
    SCRDataCtrlWork* const ctrlWork = getSCRDataCtrlWork(charaObj);
    const uint32_t cfg = ctrlWork->angryDef.addr;
    float* const angry = &ctrlWork->angryValue;

    if (cfg != 0) {
        const ::manager::DamageClass* const damage = ::manager::GetDamageClass(static_cast<uint8_t*>(charaObj));
        const int32_t state = static_cast<int32_t>(damage->damageType);
        const int32_t subState = damage->weaponType;

        if (state == 3) {
            if (subState == ::manager::kDamageWeaponSword || subState == ::manager::kDamageWeaponDive) {
                *angry = *angry + ::kernel::ps2mem::ps2ptr<SCRAngryStatus>(cfg)->strongHitGain;
            } else if (subState == ::manager::kDamageWeaponBow || subState == ::manager::kDamageWeaponExplosiveBow ||
                       subState == ::manager::kDamageWeaponHarpoon) {
                *angry = *angry + ::kernel::ps2mem::ps2ptr<SCRAngryStatus>(cfg)->hitGain;
            } else if (::kernel::ps2mem::ps2ptr<SCRAngryStatus>(cfg)->sameTypeGains != 0 && subState == state) {
                *angry = *angry + ::kernel::ps2mem::ps2ptr<SCRAngryStatus>(cfg)->hitGain;
            }
        } else {
            *angry = *angry - ::kernel::ps2mem::ps2ptr<SCRAngryStatus>(cfg)->decayRate * (gcGlobal()->animeDelta);
        }
    }

    const float v = (100.0f <= *angry) ? 100.0f : *angry;
    *angry = (v <= 0.0f) ? 0.0f : v;
}

// Exact port of setGuardModeSlowLegCtrlWork (PREVIEW GAMECORE 0x401F0EC0):
// UPGRADED: mods -- setGuardModeSlowLegCtrlWork is hookable
inline void setGuardModeSlowLegCtrlWork(uint8_t* work, int value) {
    AOM_MOD_HOOK(setGuardModeSlowLegCtrlWork, work, value);
    ::gamecore::SlowLegCtrlWork* const slow = reinterpret_cast<::gamecore::SlowLegCtrlWork*>(work);
    slow->guardMode = value;
}

}  // namespace gamecore

#include "../nico/nico_script_funcs.h"

#include "../boss/worm.h"
// === end transitional wrapper ===
