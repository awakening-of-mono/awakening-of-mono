#pragma once

#include <cstdint>
#include <cstring>                           // std::memset (end_nico_yaw_pitch_cntrl's inner memset)
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr -- page-0 shadow

#include "player_gauge.h"
#include "sword_effect.h"  // extern "C" CancelSwordEffect() + cleanupSpriteObjectArray
#include "../script/character_work_struct.h"
#include "../../manager/character/script_class_struct.h"

namespace gamecore {
namespace swordfx_teardown_re {

// Exact port of nico_playerEndHoistSword (RETAIL GAMECORE 0x40179718), with its callees inlined
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170C00 -- container tail and character work offsets
// UPGRADED: mods -- nico_playerEndHoistSword is hookable
inline void nico_playerEndHoistSword(std::uint64_t objArg) {
    AOM_MOD_HOOK(nico_playerEndHoistSword, objArg);
    const std::uintptr_t obj = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(objArg));
    ::manager::ScriptCharacterClass* const scc =
        (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type == ::kernel::kScriptCharObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(obj)->scriptCharacter20
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(0u);
    // Through ps2ptr because aiWork can be 0 (non-type-9): the sight-on work then lies in the page-0
    // shadow, where the PS2 reads 0.
    ::gamecore::PlayerWork* const aiWork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(scc->aiWork.addr);
    ::gamecore::SightOnWork* const sight = &aiWork->sightOn190;

    if (sight->doing == 0)
        return;  // is_doing_nico_sight_on: bne v0,1 -> return when not doing

    // end_nico_sight_on: clear 3 head words, then end_nico_yaw_pitch_cntrl(+0xC)
    sight->doing = 0;
    sight->charaObj = 0;
    sight->buttonCtx = 0;

    ::gamecore::YawPitchCntrl& ypc = sight->yawPitchCntrl;
    std::memset(&ypc.inputHistoryCount, 0,
                sizeof(ypc.inputHistoryCount) + sizeof(ypc.inputHistory));  // word +0 and the 40 bytes at +4
    ypc.doing = 0;
    ypc.tempStopBaseRotFlag = 0;
    ypc.yawAtMax = 0;
    ypc.yawAtMin = 0;
    ypc.yawMergeDir = 0;
    ypc.offsetYaw = 0.0f;
    ypc.pitchAtMax = 0;
    ypc.pitchAtMin = 0;
    ypc.pitchMergeDir = 0;
    ypc.offsetPitch = 0.0f;
    ypc.baseYawVel = 0.0f;
    ypc.baseYawMove = 0.0f;
    ypc.baseYaw = 0.0f;
    ypc.basePitchVel = 0.0f;
    ypc.basePitchMove = 0.0f;
    ypc.basePitch = 0.0f;
}

}  // namespace swordfx_teardown_re

}  // namespace gamecore
