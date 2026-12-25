#include "../../manager/geometry/geometry_pointer_struct.h"
#include "../../debug/debug_hooks_backend.h"
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>

#include "../../manager/character/charactrl_proc.h"
#include "../../manager/character/character_class_struct.h"

// Defined once, in main.cpp's TU (manager/character/chara_ctrl_control.h).
namespace manager {
void CharaCtrlPlayableControl(int32_t obj, int32_t camObj, int32_t mode, float dt);
void CharaCtrlAIControl(uint32_t controlId, int32_t viewArg, float controlValue, float controlScale);
}  // namespace manager

namespace gamecore {

// Exact port of DebugControl (RETAIL GAMECORE 0x40107028)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40106968 -- the playable arm forwards only f14 as the time step
// UPGRADED: mods -- DebugControl is hookable
void DebugControl(int32_t obj, int32_t camObj, int32_t modeGlobal, int32_t targetAIControlMode,
                  float systemDelta /* never read */, float animeTime, float animeDelta) {
    AOM_MOD_HOOK(DebugControl, obj, camObj, modeGlobal, targetAIControlMode, systemDelta, animeTime, animeDelta);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (cc == 0)
        return;
    if (static_cast<const int8_t>(cc->layout.debugMoveMode) != 0)
        return;

    if (targetAIControlMode != 0) {
        ::manager::CharaCtrlAIControl(static_cast<uint32_t>(obj), camObj, animeTime, animeDelta);
    } else {
        ::manager::CharaCtrlPlayableControl(obj, camObj, modeGlobal, animeDelta);
    }
}

}  // namespace gamecore
