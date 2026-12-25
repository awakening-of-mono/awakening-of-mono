#pragma once

#include <cstdint>

namespace gamecore {

enum GameflowState : std::int32_t {  // guess
    kGameflowPlay = 0,               // guess
    kGameflowGameOver = 1,           // guess
    kGameflowStageReload = 3,        // guess
    kGameflowEnding = 4,             // guess
    kGameflowShrineJump = 5,         // guess
    kGameflowSeamlessRetry = 6,      // guess
    kGameflowActiveDemo = 7,         // guess
    kGameflowCheckpointRestart = 8,  // guess
};

}  // namespace gamecore
