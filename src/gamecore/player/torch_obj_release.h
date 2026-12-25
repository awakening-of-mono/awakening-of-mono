#pragma once

#include "../../kernel/isys/xff_import_backend.h"
#include "player_decls.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../script/character_work_struct.h"

namespace gamecore {

// Exact port of torchObjRelease (RETAIL GAMECORE 0x40179D80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171108 -- character work offsets
// UPGRADED: mods -- torchObjRelease is hookable
inline void torchObjRelease(void* obj) {
    AOM_MOD_HOOK(torchObjRelease, obj);
    ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(obj));
    void* torchObj = reinterpret_cast<void*>(static_cast<uintptr_t>(aiWork->torchObj.addr));
    if (torchObj != nullptr) {
        ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(reinterpret_cast<std::intptr_t>(torchObj)));
    }
    aiWork->torchObj.addr = 0;
}

}  // namespace gamecore
