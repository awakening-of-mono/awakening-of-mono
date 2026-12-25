#pragma once

#include "../game_util/game_util_decls.h"
#include "time_float_speed.h"

namespace gamecore {

// --- Init_TimeFVECTORInter ---

// Exact port of Init_TimeFVECTORInter (PREVIEW GAMECORE 0x40157A60).
// UPGRADED: mods -- Init_TimeFVECTORInter is hookable
// UNRECOVERABLE: the INTERLEAVING of the GPR and FP parameters is not decidable from the
//   disassembly.  PS2 EABI draws GPR and FP argument registers from independent pools, so
//   (work, endVec, startVec, totalTime, remainingTime) and, say,
//   (totalTime, work, endVec, remainingTime, startVec) compile to byte-identical PS2 code.  The
//   ORDER WITHIN each pool is fixed by the register numbers above and is not a choice; only the
//   interleaving is.  CHOICE: all three pointers first, then the two floats.  Tie-breaker: there
//   is no call site anywhere in the tree to keep consistent (grepped 2026-09-06), and
//   pointers-then-floats is what the sibling initialisers in this file already use.
inline void Init_TimeFVECTORInter(TimeFVECTORInter& w, const float* endVec, const float* startVec, float totalTime,
                                  float remainingTime) {
    AOM_MOD_HOOK(Init_TimeFVECTORInter, w, endVec, startVec, totalTime, remainingTime);
    // 40157a60/64 and 40157a70/78: both quadword copies read *a2, so start and current alias.
    for (int i = 0; i < 4; i++) {
        w.startVec[i] = startVec[i];    // sq v0,0(a0)
        w.endVec[i] = endVec[i];        // sq v1,16(a0)
        w.currentVec[i] = startVec[i];  // sq v0,32(a0)
    }
    w.remainingTime = remainingTime;  // swc1 f13,52(a0)
    w.totalTime = totalTime;          // swc1 f12,48(a0)  (delay slot -- executes)
}

}  // namespace gamecore
