#pragma once

#include <cstdint>
#include "character_work_struct.h"

void* get_game_camera(void* cameraman);  // 0x401C5388

namespace gamecore {

extern void* GetSCRCharaAIWorkPtr(void* obj);               // 0x401872F0
extern void* get_main_cameraman();                          // 0x401C5898
extern void end_object_interest_game_camera(void* camera);  // 0x401CDC70

// Exact port of SCRPlayerCallHorseEnd (RETAIL GAMECORE 0x4017A910)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401718F0 -- character work offsets
// UPGRADED: mods -- SCRPlayerCallHorseEnd is hookable
inline void SCRPlayerCallHorseEnd(void* selfObj) {
    AOM_MOD_HOOK(SCRPlayerCallHorseEnd, selfObj);
    ::gamecore::PlayerWork* const aiWork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(selfObj))));
    void* cameraman = get_main_cameraman();
    void* camera = get_game_camera(cameraman);
    end_object_interest_game_camera(camera);

    // no null test in the binary.
    aiWork->callHorse = 0;
}

}  // namespace gamecore
