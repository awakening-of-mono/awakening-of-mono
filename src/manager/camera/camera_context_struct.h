#pragma once

#include <cstddef>
#include <cstdint>

// RETAIL camera context: create_camera_context allocates 0x6A0. Names come from the callees update_camera_context
// copies from.
namespace manager {

struct CameraContext {
    std::int32_t screenWidth;
    std::int32_t screenHeight;
    float aspectRatio;  // guess
    float distFromEyeToScreen;
    float projectionDistance;  // guess
    float screenScaleX;        // guess
    float screenScaleY;        // guess
    float screenOffsetX;       // guess
    float screenOffsetY;       // guess
    float zBufMin;
    float zBufMax;
    float nearClipZ;
    float farClipZ;
    std::uint8_t pad34[0x0C];
    float matrix40[16];
    float matrix80[16];
    float matrixC0[16];
    float matrix100[16];
    float position[4];
    float direction[4];
    float upDirection[4];
    float prevPosition[4];     // guess
    float prevDirection[4];    // guess
    float prevUpDirection[4];  // guess
    float viewMatrix[16];
    float clipMatrix[16];
    float scissorClipMatrix[2][16];
    float clipMatrix128[16];
    std::uint8_t pad2E0[0x80];
    float clipMatrix256[16];
    std::uint8_t pad3A0[0x80];
    float clipMatrixFovIgnore[16];
    float screenMatrix[16];
    float matrix4A0[16];
    float matrix4E0[16];
    float matrix520[16];
    float matrix560[16];
    float matrix5A0[16];
    float matrix5E0[16];
    std::uint8_t pad620[0x40];
    float matrix660[16];
};
static_assert(offsetof(CameraContext, screenWidth) == 0x00);
static_assert(offsetof(CameraContext, screenHeight) == 0x04);
static_assert(offsetof(CameraContext, aspectRatio) == 0x08);
static_assert(offsetof(CameraContext, distFromEyeToScreen) == 0x0C);
static_assert(offsetof(CameraContext, projectionDistance) == 0x10);
static_assert(offsetof(CameraContext, screenScaleX) == 0x14);
static_assert(offsetof(CameraContext, screenScaleY) == 0x18);
static_assert(offsetof(CameraContext, screenOffsetX) == 0x1C);
static_assert(offsetof(CameraContext, screenOffsetY) == 0x20);
static_assert(offsetof(CameraContext, zBufMin) == 0x24);
static_assert(offsetof(CameraContext, zBufMax) == 0x28);
static_assert(offsetof(CameraContext, nearClipZ) == 0x2C);
static_assert(offsetof(CameraContext, farClipZ) == 0x30);
static_assert(offsetof(CameraContext, matrix40) == 0x40);
static_assert(offsetof(CameraContext, matrix80) == 0x80);
static_assert(offsetof(CameraContext, matrixC0) == 0xC0);
static_assert(offsetof(CameraContext, matrix100) == 0x100);
static_assert(offsetof(CameraContext, position) == 0x140);
static_assert(offsetof(CameraContext, direction) == 0x150);
static_assert(offsetof(CameraContext, upDirection) == 0x160);
static_assert(offsetof(CameraContext, prevPosition) == 0x170);
static_assert(offsetof(CameraContext, prevDirection) == 0x180);
static_assert(offsetof(CameraContext, prevUpDirection) == 0x190);
static_assert(offsetof(CameraContext, viewMatrix) == 0x1A0);
static_assert(offsetof(CameraContext, clipMatrix) == 0x1E0);
static_assert(offsetof(CameraContext, scissorClipMatrix) == 0x220);
static_assert(offsetof(CameraContext, clipMatrix128) == 0x2A0);
static_assert(offsetof(CameraContext, clipMatrix256) == 0x360);
static_assert(offsetof(CameraContext, clipMatrixFovIgnore) == 0x420);
static_assert(offsetof(CameraContext, screenMatrix) == 0x460);
static_assert(offsetof(CameraContext, matrix4A0) == 0x4A0);
static_assert(offsetof(CameraContext, matrix4E0) == 0x4E0);
static_assert(offsetof(CameraContext, matrix520) == 0x520);
static_assert(offsetof(CameraContext, matrix560) == 0x560);
static_assert(offsetof(CameraContext, matrix5A0) == 0x5A0);
static_assert(offsetof(CameraContext, matrix5E0) == 0x5E0);
static_assert(offsetof(CameraContext, matrix660) == 0x660);
static_assert(sizeof(CameraContext) == 0x6A0);  // create_camera_context: iosMallocAlign(.., 0x6A0, 0x10)

}  // namespace manager
