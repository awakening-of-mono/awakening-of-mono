#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// PlayerWork::slipEffect: player_initSlipEffect clears it, player_updateSlipEffect keeps the slip effect object
// and the ground attribute it was created for.
struct SlipEffectWork {       // guess
    std::uint32_t effectObj;  // guess
    std::uint8_t pad04[0x4];
    std::uint64_t groundAttr;  // the attribute word the object was created on; a change recreates it  // guess
};
static_assert(offsetof(SlipEffectWork, effectObj) == 0x0);
static_assert(offsetof(SlipEffectWork, groundAttr) == 0x8);
static_assert(sizeof(SlipEffectWork) == 0x10);

}  // namespace gamecore
