#pragma once

#include <cstddef>
#include <cstdint>
#include "../geometry/layout_class_struct.h"

// RETAIL camera object: create_camera_obj makes it with _isysCreateObj kind 0x11, size 0x260; dynamic_cast_to_camera_obj
// tests the kind byte at +0x8. Field names come from its getters.
namespace manager {

struct CameraObj {
    std::uint8_t pad00[0x08];
    std::uint8_t isysKind;  // guess
    std::uint8_t pad09[0x17];
    LayoutClass layoutClass;
    float position[4];
    float direction[4];
    float upDirection[4];
    float viewMatrix[16];
    std::uint32_t clipScreen;
    std::uint32_t transformMatrixSet;
    std::uint8_t pad258[0x08];
};
static_assert(offsetof(CameraObj, pad00) == 0x0);
static_assert(offsetof(CameraObj, isysKind) == 0x8);
static_assert(offsetof(CameraObj, pad09) == 0x9);
static_assert(offsetof(CameraObj, layoutClass) == 0x20);
static_assert(offsetof(CameraObj, position) == 0x1E0);
static_assert(offsetof(CameraObj, direction) == 0x1F0);
static_assert(offsetof(CameraObj, upDirection) == 0x200);
static_assert(offsetof(CameraObj, viewMatrix) == 0x210);
static_assert(offsetof(CameraObj, clipScreen) == 0x250);
static_assert(offsetof(CameraObj, transformMatrixSet) == 0x254);
static_assert(offsetof(CameraObj, pad258) == 0x258);
static_assert(sizeof(CameraObj) == 0x260);

}  // namespace manager
