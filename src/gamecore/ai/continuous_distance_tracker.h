#pragma once
#include <cstdint>
#include <cmath>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../nico/fiber_scheduler.h"
#include "../script/character_work_retail_layout.h"  // ::nico::scrRunM (GAMECORE 0x40187220)
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"

// At GLOBAL scope on purpose: everything below sits inside `namespace gamecore`, where a
// `namespace manager { }` block would spell gamecore::manager.
namespace manager {}

namespace gamecore {

void SCRExecBossPreProcess(std::uint32_t bossId);  // GAMECORE 0x40138098  boss/boss_pre_process.h:33
void updateScriptDataSystem(std::uint64_t work);   // GAMECORE 0x401F8C38  script/update_script_data_system.h:71
SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);    // GAMECORE 0x401FAD70  link/bridges/gamecore_to_manager.h
// SCRExecBossPostProcess's body is EMPTY on purpose: 0x401394F8 is two instructions, `jr ra`
// and `nop`, so the empty host port is the faithful one.  Do not "fill it in".
void SCRExecBossPostProcess(std::uint32_t bossObj);  // GAMECORE 0x401394F8  boss/scr_exec_boss_post_process.h:8

// Exact port of continuousDistanceTracker (RETAIL GAMECORE 0x40135070)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40130400 -- the distance pair moves to work+0x41D4 / +0x41D8 (preview +0x4194 / +0x4198)
// UPGRADED: mods -- continuousDistanceTracker is hookable
[[noreturn]] inline void continuousDistanceTracker(std::int32_t work) {
    AOM_MOD_HOOK(continuousDistanceTracker, work);
    using namespace vu0;

    // 0x40130414/1C -- captured ONCE, before the loop.
    const std::int32_t ownerThread = ::kernel::isysGetThisSubThread();  // s2
    ::gamecore::BirdWork* const bird = ::kernel::ps2mem::ps2ptr<::gamecore::BirdWork>(static_cast<std::uint32_t>(work));

    for (;;) {  // 0x40130420
        // 0x40130420 + 0x40130430 (the NEXT jal's delay slot, so it takes THIS call's result).
        const std::int32_t subThread = ::kernel::isysGetThisSubThread();  // s0

        ::gamecore::SCRExecBossPreProcess(static_cast<std::uint32_t>(bird->hdr.charaDef.addr));  // 0x40130428/2C
        ::manager::CharaCtrlResetAllScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(subThread)));  // 0x40130434/38
        ::gamecore::updateScriptDataSystem(
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(subThread)));  // 0x4013043C/40

        // 0x40130444 + 0x40130450: the previous frame's distance is shifted to +0x41D8 BEFORE
        // the new one is computed -- 0x40130450 is the GetLayoutClass jal's delay slot.
        bird->prevPlayerDistXZ = bird->playerDistXZ;

        // 0x40130448/4C: a0 = s2, the thread captured outside the loop.
        ::manager::LayoutClass* const selfClass =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ownerThread)));
        // 0x40130454/58: a0 = s2 again.  0x4013045C is this jal's DELAY SLOT and captures
        // GetLayoutClass's v0, so `selfClass` is that -- not this call's result.
        ::gamecore::SCRDataCtrlWork* const ctrlWork = ::gamecore::getSCRDataCtrlWork(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(ownerThread)));

        // 0x40130460..0x40130470: the target object hangs off the control work, and both
        // positions are POINTERS at +0x134.
        ::manager::LayoutClass* const targetObj = ctrlWork->playerLayout.get();
        const vec4f selfPos = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(
            static_cast<std::uint32_t>(static_cast<const std::int32_t>(selfClass->posPtr.addr))));
        const vec4f targetPos = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(targetObj->posPtr.addr));

        const vec4f d = vsub(selfPos, targetPos);
        const vec4f sq = vmul(d, d);  // vmul.xz, then vaddbc.x.z
        const float distXZ = vsqrt(vaddbc_z(sq, sq).x);

        // 0x40130494 -- itself a jal delay slot, so the store lands before the call.
        bird->playerDistXZ = distXZ;
        ::kernel::isysGetThisSubThread();  // 0x40130490, result unused

        ::gamecore::SCRExecBossPostProcess(static_cast<std::uint32_t>(bird->hdr.charaDef.addr));  // 0x4013049C/98
        ::nico::scrRunM(1);                                                                       // 0x401304A0/A4
        // 0x401304A8 `beq zero,zero,0x40130420` -- no exit edge.
    }
}

}  // namespace gamecore
