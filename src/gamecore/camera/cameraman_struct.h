#pragma once

#include <cstddef>
#include <cstdint>
#include "game_camera_struct.h"

// create_cameraman allocates 0x3810; the game camera is at +0x20 and the next member at +0x37C0.
namespace gamecore {

struct Cameraman {
    std::int32_t cameraObj;
    std::int32_t cameraMode;
    std::int32_t targetGroup;
    std::int32_t moveCollisionGroup;
    std::int32_t visibleCollisionGroup;
    std::int32_t playerCollisionGroup;
    std::int32_t prevCameraTarget;  // guess
    std::int32_t curCameraTarget;
    GameCamera gameCamera;     // guess
    float timer;               // guess
    float targetNameDispTime;  // guess
    std::uint8_t pad37C8[0x8];
    float wvMatrix[16];
};
static_assert(offsetof(Cameraman, cameraObj) == 0x0);
static_assert(offsetof(Cameraman, cameraMode) == 0x4);
static_assert(offsetof(Cameraman, targetGroup) == 0x8);
static_assert(offsetof(Cameraman, moveCollisionGroup) == 0xC);
static_assert(offsetof(Cameraman, visibleCollisionGroup) == 0x10);
static_assert(offsetof(Cameraman, playerCollisionGroup) == 0x14);
static_assert(offsetof(Cameraman, prevCameraTarget) == 0x18);
static_assert(offsetof(Cameraman, curCameraTarget) == 0x1C);
static_assert(offsetof(Cameraman, gameCamera) == 0x20);
static_assert(offsetof(Cameraman, timer) == 0x37C0);
static_assert(offsetof(Cameraman, targetNameDispTime) == 0x37C4);
static_assert(offsetof(Cameraman, wvMatrix) == 0x37D0);
static_assert(sizeof(Cameraman) == 0x3810);

}  // namespace gamecore
