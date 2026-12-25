#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The camera-region resource record (_SCameraManageObjectParam, 0x28 bytes, refs at 0x1C/0x20/0x24):
// get_camera_region_resource_id_by_name walks them at stride 0x28 (retail).
struct CameraRegionResource {
    std::uint32_t name;  // guess
    std::int32_t manageObjectId;  // get_manage_object_id_camera_region
    std::int32_t resourceKind;    // doit_camera_region's boss tail needs 2  // guess
    std::int32_t conditionKind;   // is_clear_camera_region_condition: 10000 / 10001  // guess
    std::int32_t priority;  // get_priority_camera_region
    float hitRegionOffset;  // get_hit_region_ofst_camera_region
    float changeGraceTime;  // get_change_grace_time_camera_region
    std::uint32_t cutoutModeManagerSegment;  // get_cutout_mode_manager_segment_camera_place_status  // guess
    std::uint32_t statusList;  // a camera_manage_object_status_def sheet (gamecore SCameraManageObjectParam)  // guess
    std::uint32_t modeConditionSegment;  // get_mode_condition_segment_camera_place_status  // guess
};
static_assert(offsetof(CameraRegionResource, name) == 0x00);
static_assert(offsetof(CameraRegionResource, manageObjectId) == 0x04);
static_assert(offsetof(CameraRegionResource, resourceKind) == 0x08);
static_assert(offsetof(CameraRegionResource, conditionKind) == 0x0C);
static_assert(offsetof(CameraRegionResource, priority) == 0x10);
static_assert(offsetof(CameraRegionResource, hitRegionOffset) == 0x14);
static_assert(offsetof(CameraRegionResource, changeGraceTime) == 0x18);
static_assert(offsetof(CameraRegionResource, cutoutModeManagerSegment) == 0x1C);
static_assert(offsetof(CameraRegionResource, statusList) == 0x20);
static_assert(offsetof(CameraRegionResource, modeConditionSegment) == 0x24);
static_assert(sizeof(CameraRegionResource) == 0x28);

// create_and_init_camera_region: iosMallocAlign of 0x30, filled by cameraRegionInitFields.
struct CameraRegion {
    std::int32_t status;      // is_have_region_camera_region needs 0  // guess
    std::int32_t regionType;  // guess
    std::int64_t unused_08;   // the region def's first doubleword; written, never read
    std::int32_t layoutObj;   // GetLayoutClass's object  // guess
    std::uint32_t resource;   // a CameraRegionResource  // guess
    std::uint8_t pad18[0x8];
    float rotation[4];  // disp_camera_region's quaternion  // guess
};
static_assert(offsetof(CameraRegion, status) == 0x00);
static_assert(offsetof(CameraRegion, regionType) == 0x04);
static_assert(offsetof(CameraRegion, unused_08) == 0x08);
static_assert(offsetof(CameraRegion, layoutObj) == 0x10);
static_assert(offsetof(CameraRegion, resource) == 0x14);
static_assert(offsetof(CameraRegion, rotation) == 0x20);
static_assert(sizeof(CameraRegion) == 0x30);

// The _SColAttrTableParam sheet record (collision_attribute_table_def, 0x10, one ref at +8): init_col_attr_table_segment
// makes one CameraRegion per record from regionParam and the CameraRegionResource row the ref resolves to.
struct SColAttrTableParam {
    std::int64_t regionParam;            // CameraRegion::param08  // guess
    std::uint32_t cameraRegionResource;  // packed back-reference  // guess
    std::uint8_t pad0C[0x4];
};
static_assert(offsetof(SColAttrTableParam, regionParam) == 0x0);
static_assert(offsetof(SColAttrTableParam, cameraRegionResource) == 0x8);
static_assert(sizeof(SColAttrTableParam) == 0x10);

}  // namespace manager
