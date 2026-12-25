#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of SCRSetDispFlag (RETAIL GAMECORE 0x401946D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40187270 -- object types 9..11 take the layout switch (type 10 joins 9 and 11)
// UPGRADED: mods -- SCRSetDispFlag is hookable
inline void SCRSetDispFlag(int obj, int accessSwitch) {
    AOM_MOD_HOOK(SCRSetDispFlag, obj, accessSwitch);
    uint8_t objType = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type;  // a0 may be 0

    if (objType >= 9 && objType < 12) {
        ::manager::SetLayoutObjAccessSwitch(obj, accessSwitch);
    } else if (objType == 13) {
        ::manager::SetScriptAnimationObjAccessSwitch(obj, accessSwitch);
    }
}

}  // namespace gamecore
