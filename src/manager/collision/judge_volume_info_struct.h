#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// JudgeVolumeInfo::type, named from the test CheckPositionInsideOfJudgeVolumeInfo runs for each value.
enum JudgeVolumeShape : std::int32_t {
    kJudgeVolumeEllipticalCylinder = 0,  // CheckEllipticalCylinderVolumeShape
    kJudgeVolumeEllipticalSphere = 1,    // CheckEllipticalSphereVolumeShape
    kJudgeVolumeCube = 2,                // CheckCubeVolume
};

// The volume SetJudgeVolumeInfo fills from a LayoutClass and CheckPositionInsideOfJudgeVolumeInfo,
// ClipJudgeVolumeInfo, clipPositionToEllipsoid and projectNormalizeClampVector read.
struct JudgeVolumeInfo {
    float pos[4];              // guess
    float quat[4];             // guess
    float parentLocalPos[4];   // guess
    float parentLocalQuat[4];  // guess
    float scale[4];            // guess
    std::int32_t type;         // guess
    float shapeParams[3];      // guess
};
static_assert(offsetof(JudgeVolumeInfo, pos) == 0x0);
static_assert(offsetof(JudgeVolumeInfo, quat) == 0x10);
static_assert(offsetof(JudgeVolumeInfo, parentLocalPos) == 0x20);
static_assert(offsetof(JudgeVolumeInfo, parentLocalQuat) == 0x30);
static_assert(offsetof(JudgeVolumeInfo, scale) == 0x40);
static_assert(offsetof(JudgeVolumeInfo, type) == 0x50);
static_assert(offsetof(JudgeVolumeInfo, shapeParams) == 0x54);
static_assert(sizeof(JudgeVolumeInfo) == 0x60);

}  // namespace manager
