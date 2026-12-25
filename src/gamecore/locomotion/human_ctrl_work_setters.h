#pragma once

#include <cstdint>
#include <cmath>
#include "../motion/move_ctrl_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {

// Exact port of setDashHumanCtrlWork (PREVIEW GAMECORE 0x401ECB58):
// UPGRADED: mods -- setDashHumanCtrlWork is hookable
inline void setDashHumanCtrlWork(int humanCtrlWork, uint32_t dash) {
    AOM_MOD_HOOK(setDashHumanCtrlWork, humanCtrlWork, dash);
    ::kernel::ps2mem::ps2ptr<HumanCtrlWork>(static_cast<std::uint32_t>(humanCtrlWork))->dash = dash;
}

// Exact port of setHumanCtrlScriptFlags (PREVIEW GAMECORE 0x401ECB98), unnamed FUN_401ecb98 -- no prior body in the tree.
// Name invented: not in the binary
// UPGRADED: mods -- setHumanCtrlScriptFlags is hookable
inline void setHumanCtrlScriptFlags(void* tmpWork) {
    AOM_MOD_HOOK(setHumanCtrlScriptFlags, tmpWork);
    ::gamecore::HumanTmpWork* const tmp = static_cast<::gamecore::HumanTmpWork*>(tmpWork);
    const uint32_t obj = tmp->base.object.addr;  // 401ecbb8
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(obj),
        player_start_re::importedRecordField("ScriptCtrlDef_SCRAccel",
                                             offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // 401ecbb4

    const uint32_t ctrl = tmp->humanCtrlWork.addr;  // 401ecbbc
    if (::kernel::ps2mem::ps2ptr<const HumanCtrlWork>(ctrl)->dash == 0)
        return;  // 401ecbc4 beq

    const uint32_t obj2 = tmp->base.object.addr;  // 401ecbcc reload
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(obj2),
        player_start_re::importedRecordField("ScriptCtrlDef_SCRDash",
                                             offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // 401ecbe0
}

extern float calcMoveAngle(float targetRate, float rate, float interpTime, float angleDelta, std::intptr_t outTimeAddr);

// Exact port of calcAngleTime (RETAIL GAMECORE 0x4020CB10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ED440 -- the epsilon is 0x3C8EFA35 (preview 0x3C8EFA34)
// UPGRADED: mods -- calcAngleTime is hookable
inline float calcAngleTime(float angleDelta, float startRate, float targetRate, float interpTime) {
    AOM_MOD_HOOK(calcAngleTime, angleDelta, startRate, targetRate, interpTime);
    float timeStep = 0.0f;  // 0(sp): calcMoveAngle's out-slot (a0)

    float moved;
    if (0.0f <= angleDelta) {                                                 // 401ed450 c.ole.s f0,f20 / 401ed460 bc1f
        moved = calcMoveAngle(targetRate, startRate, interpTime, angleDelta,  // 401ed468..474
                              reinterpret_cast<std::intptr_t>(&timeStep));
    } else {
        moved = calcMoveAngle(-targetRate, startRate, interpTime, angleDelta,  // 401ed480..48c
                              reinterpret_cast<std::intptr_t>(&timeStep));
    }

    const float sum = ::vu0::ps2_fadd(moved, angleDelta);
    const float eps = 0x1.1df46ap-6f;  // 4020cb68 0x3C8EFA35

    bool converged = true;                                                  // 401ed4b0 addiu v0,zero,1 (delay slot)
    if (!(std::fabs(sum) <= eps)) {                                         // 401ed4a4/4a8/4ac
        const bool sameSign = (0.0f <= angleDelta && 0.0f <= moved)         // 401ed4b8..4c8
                              || (angleDelta <= 0.0f && moved <= 0.0f);     // 401ed4d0..4e0
        converged = sameSign && std::fabs(angleDelta) <= std::fabs(moved);  // 401ed4ec..4fc
    }

    float result = timeStep;  // 401ed504 lwc1 f0,0(sp) (delay slot, always)
    if (!converged) {         // 401ed500 bne v0,zero
        result = ::vu0::ps2_fadd(result, ::vu0::ps2_div(std::fabs(sum), targetRate));
        timeStep = result;  // 401ed51c swc1 f0,0(sp)
    }
    return result;  // f0
}

}  // namespace gamecore
