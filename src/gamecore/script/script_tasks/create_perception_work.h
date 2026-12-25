#pragma once

#include "script_tasks_point_decls.h"
#include <cstring>
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of createPerceptionWork (RETAIL GAMECORE 0x40223780)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402009A0 -- script control work offsets
// UPGRADED: mods -- createPerceptionWork is hookable
inline void createPerceptionWork(uint64_t selfObj, uint32_t eyeNode) {
    AOM_MOD_HOOK(createPerceptionWork, selfObj, eyeNode);
    ::gamecore::SCRDataCtrlWork* ctrl =
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj)));

    int64_t firstPlayer;
    while (true) {
        firstPlayer = ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            &gcGlobal()->playerGroup)));  // reloc @0x402009d4 -> gcGlobalVar+0x2B0 (player group)
        ctrl->playerObj.addr = static_cast<int>(firstPlayer);
        if (firstPlayer != 0)
            break;
        ::gamecore::scrRun();
    }

    uint8_t* layoutAddr = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<intptr_t>(firstPlayer)))));
    ctrl->playerLayout.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(layoutAddr));  // 402009e8 sw

    memset(ctrl->lastPlayerPos, 0, 16);
    memset(ctrl->lastSeenPlayerPos, 0, 16);

    ctrl->eyeNode = eyeNode;
    ctrl->perceptionParam.addr = 0;
}
}  // namespace gamecore
