#pragma once

#include "../gamecore_cells_scalar.h"

namespace gamecore {
// fadeStatBits as the fades write it: a fade-out start sets 0x1 and fadeTickProc adds 0x2 when it is out; a fade-in
// start sets 0x7 (the screen is already out) and fadeTickProc adds 0x8 when it is in. fadeChkStat tests them.
inline constexpr std::uint32_t kFadeStatStarted = 0x1u;
inline constexpr std::uint32_t kFadeStatOutDone = 0x2u;
inline constexpr std::uint32_t kFadeStatInStarted = 0x4u;
inline constexpr std::uint32_t kFadeStatInDone = 0x8u;
inline constexpr std::uint32_t kFadeStatInStart = kFadeStatStarted | kFadeStatOutDone | kFadeStatInStarted;
static_assert(kFadeStatInStart == 7u);
}  // namespace gamecore
