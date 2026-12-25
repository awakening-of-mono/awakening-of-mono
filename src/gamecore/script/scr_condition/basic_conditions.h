#pragma once
#include "scr_condition_decls.h"

namespace gamecore {

// Exact port of SCRConditionTrue (RETAIL GAMECORE 0x4021D208)
// UPGRADED: mods -- SCRConditionTrue is hookable
// UNRECOVERABLE: the ARITY is undecidable -- the body reads no argument register, so every
//   arity from 0 up compiles to these same two instructions.  CHOICE: keep the 0-argument
//   shape, tie-breaker = it is the only declaration of the name in the tree and the condition
//   dispatcher invokes it through a uniform pointer, so nothing contradicts it.
inline int SCRConditionTrue() {
    AOM_MOD_HOOK(SCRConditionTrue);
    return 1;
}

// Exact port of SCRConditionSubFunc (RETAIL GAMECORE 0x4021D210)
// UPGRADED: mods -- SCRConditionSubFunc is hookable
inline void SCRConditionSubFunc(void* selfObj, uint32_t conditionArg) {
    AOM_MOD_HOOK(SCRConditionSubFunc, selfObj, conditionArg);
    execCondition(reinterpret_cast<uint64_t>(selfObj), static_cast<uint64_t>(conditionArg));
}

}  // namespace gamecore
