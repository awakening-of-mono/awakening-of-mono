#pragma once
#include <cstdint>
#include "../../motion/move_ctrl_work_struct.h"
#include "../../../manager/character/character_class_struct.h"

namespace gamecore {

// Exact port of birdCtrlIsFlapMotionPlaying (RETAIL GAMECORE 0x40204408)
// Name invented: not in the binary
// UPGRADED: mods -- birdCtrlIsFlapMotionPlaying is hookable
inline uint32_t birdCtrlIsFlapMotionPlaying(uint8_t* obj) {
    AOM_MOD_HOOK(birdCtrlIsFlapMotionPlaying, obj);
    uint8_t* animClass;
    uint32_t a1_val;
    uint32_t a2_val;
    uint32_t xor_result;

    BirdTmpWork* const tmp = reinterpret_cast<BirdTmpWork*>(obj);
    animClass = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(tmp->base.animationClass.addr));
    BirdCtrlWork* const bw = tmp->birdCtrlWork.get();
    a1_val = reinterpret_cast<const ::manager::AnimationClass*>(animClass)->curAnimation.addr;
    a2_val = bw->flapMotion;
    xor_result = a1_val ^ a2_val;
    return (xor_result < 1) ? 1u : 0u;
}

}  // namespace gamecore
