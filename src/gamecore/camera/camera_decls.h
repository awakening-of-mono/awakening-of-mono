#pragma once

#include "../../kernel/math/vec.h"
#include "../../kernel/math/mat.h"
#include "../../kernel/math/ios_math.h"      // for kernel::iosGetRandom
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2lowp (sub-64KB low-RAM shadow)

#include <cmath>
#include <cstdint>

#include "debug_camera_accessor.h"

enum CameraEtcCondition : std::uint32_t {  // guess
    kCamEtcCondNever = 0,                  // guess
    kCamEtcCondAlways = 1,                 // guess
    kCamEtcCondNoGround = 2,               // guess
    kCamEtcCondLeavePlane = 3,             // guess
    kCamEtcCondBossBooting = 4,            // guess
    kCamEtcCondPostBossDeadPlayable = 5,   // CameraEtcCondition::postBossDeadPlayable
    kCamEtcCondHorseOnGround = 6,          // guess
    kCamEtcCondHorseOffGround = 7,         // guess
    kCamEtcCondAttractHorse = 8,           // opflowAdvertiseDemoStat 1, the title's horse ride
    kCamEtcCondAttractKite = 9,            // opflowAdvertiseDemoStat 2, the title's kite flight
    kCamEtcCondOnBoss = 10,                // guess
    kCamEtcCondNotOnBoss = 11,             // guess
};

namespace gamecore {}  // namespace gamecore
