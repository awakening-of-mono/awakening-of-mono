#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the camera_manage_object_def sheet (_SCameraManageObjectParam, 0x28, refs at 0x1C/0x20/0x24): what
// CameraTargetParams::cameraPlaceSegment addresses; manager::CameraRegionResource describes the same record.
struct SCameraManageObjectParam {
    std::uint8_t pad00[0x1C];
    ::kernel::ps2mem::BackRef<void>
        cutoutModeManagerSegment;                // get_cutout_mode_manager_segment_camera_place_status  // guess
    ::kernel::ps2mem::BackRef<void> statusList;  // a camera_manage_object_status_def sheet  // guess
    ::kernel::ps2mem::BackRef<void> modeConditionSegment;  // get_mode_condition_segment_camera_place_status  // guess
};
static_assert(offsetof(SCameraManageObjectParam, cutoutModeManagerSegment) == 0x1C);
static_assert(offsetof(SCameraManageObjectParam, statusList) == 0x20);
static_assert(offsetof(SCameraManageObjectParam, modeConditionSegment) == 0x24);
static_assert(sizeof(SCameraManageObjectParam) == 0x28);

// A row of the camera_manage_object_status_def sheet (_SCameraManageObjectStatusParam, 0x18, refs at 0/4/0x10):
// getManageObjStatusCameraPlaceStatus picks the first row whose two refs match and whose frame window holds.
struct SCameraManageObjectStatusParam {
    ::kernel::ps2mem::BackRef<void> controlMode;   // matched against CharacterClass::controlMode  // guess
    ::kernel::ps2mem::BackRef<void> latestMotion;  // matched against CharacterClass::latestMotion  // guess
    float startFrame;                              // guess
    float endFrame;                                // guess
    ::kernel::ps2mem::BackRef<void> ref10;
    std::int32_t placeStatus;  // the returned word  // guess
};
static_assert(offsetof(SCameraManageObjectStatusParam, controlMode) == 0x00);
static_assert(offsetof(SCameraManageObjectStatusParam, latestMotion) == 0x04);
static_assert(offsetof(SCameraManageObjectStatusParam, startFrame) == 0x08);
static_assert(offsetof(SCameraManageObjectStatusParam, endFrame) == 0x0C);
static_assert(offsetof(SCameraManageObjectStatusParam, ref10) == 0x10);
static_assert(offsetof(SCameraManageObjectStatusParam, placeStatus) == 0x14);
static_assert(sizeof(SCameraManageObjectStatusParam) == 0x18);

}  // namespace gamecore
