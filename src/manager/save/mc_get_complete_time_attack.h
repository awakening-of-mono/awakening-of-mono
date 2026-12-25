#pragma once

namespace MemoryCardState {
constexpr int TIME_ATTACK_VAL1 = 0x0bc4;  // time attack value 1
constexpr int TIME_ATTACK_VAL2 = 0x0bc8;  // time attack value 2
}
// Exact port of mcGetCompleteTimeAttack (RETAIL MANAGER 0x402D1510)
// UPGRADED: mods -- mcGetCompleteTimeAttack is hookable
//   Reads two int values from globals 0x40320bc4 and 0x40320bc8,
//   stores them to output pointers.
//   Likely: time attack completion flags or timestamps.
// RETAIL-ANCHORED: no preview MANAGER symbol carries this name, so this body cannot be exercised in a preview run.
inline void mcGetCompleteTimeAttack(int* out1, int* out2) {
    AOM_MOD_HOOK(mcGetCompleteTimeAttack, out1, out2);
    *out1 = mcCompleteTimeAttack1();
    *out2 = mcCompleteTimeAttack2();
}
