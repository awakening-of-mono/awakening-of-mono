#pragma once

#include <cstdint>

namespace gamecore {

inline void SetCamFinalizerReady(int32_t ready) {
    camFinalizerReady() = ready;
}

}  // namespace gamecore
