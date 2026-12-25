#pragma once

#include "../scr_functions_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../scr_condition/exec_condition.h"
#include "../character_work_struct.h"

namespace gamecore {
inline void execSCRBaseFunc(void* param1, void* funcIdPtr);
// Exact port of SCRFuncConditionStillnessTimerSet (RETAIL GAMECORE 0x4015BD40)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154E68 -- character work offsets
// UPGRADED: mods -- SCRFuncConditionStillnessTimerSet is hookable
// UNRECOVERABLE: the host order of the two slot-0 arguments.  a0 (GPR pool) and f12 (FP pool)
//   are drawn from independent PS2 pools, so `(float, void*)` and `(void*, float)` compile to
//   byte-identical PS2 code.  CHOICE (a choice, not a derivation): float first.  Tie-breaker --
//   no call site exists in the tree to keep consistent, so the existing spelling's order is
//   kept.
// REMOVED 2026-09-11 -- `extern long execCondition(void* param, uint64_t conditionId);` was a
//   block-scope overload no definition matched; the call now names ::gamecore::execCondition
//   (script/scr_condition/exec_condition.h:75), whose a0 is this frame's a0, not a second GPR.
inline void SCRFuncConditionStillnessTimerSet(float timerValue, void* obj, uint64_t condRef, uint64_t funcRef) {
    AOM_MOD_HOOK(SCRFuncConditionStillnessTimerSet, timerValue, obj, condRef, funcRef);
    ::gamecore::HorseWork* horse =
        static_cast<::gamecore::HorseWork*>(::gamecore::GetSCRCharaAIWorkPtr(obj));       // 4015bd68
    if (::gamecore::execCondition(reinterpret_cast<std::uint64_t>(obj), condRef) != 0) {  // 4015bd78
        execSCRBaseFunc(obj, reinterpret_cast<void*>(static_cast<std::uintptr_t>(funcRef)));
        return;
    }
    horse->stillnessTimer = timerValue;  // 4015bdb0
}

}  // namespace gamecore
