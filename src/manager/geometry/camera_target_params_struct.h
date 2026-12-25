#pragma once

#include <cstddef>
#include <cstdint>

// The 0x10-byte block LayoutClass::cameraTargetParams points at; initLayoutObj fills it from the create param.
namespace manager {

struct CameraTargetParams {           // guess
    std::int32_t cameraPlaceSegment;  // guess
    std::int32_t obstacleAvoidParam;  // guess
    std::int32_t focusSkeleton;       // guess
    float cameraEyeDistance;          // guess
};
static_assert(offsetof(CameraTargetParams, cameraPlaceSegment) == 0x0);
static_assert(offsetof(CameraTargetParams, obstacleAvoidParam) == 0x4);
static_assert(offsetof(CameraTargetParams, focusSkeleton) == 0x8);
static_assert(offsetof(CameraTargetParams, cameraEyeDistance) == 0xC);
static_assert(sizeof(CameraTargetParams) == 0x10);

}  // namespace manager
