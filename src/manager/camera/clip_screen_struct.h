#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The 0x270-byte block create_clip_screen allocates (CameraObj::clipScreen). Matrix names follow the
// accessors get_clip_matrix / get_clip_matrix128 / get_screen_matrix / get_scissor_clip_matrix.
struct ClipScreen {
    std::int32_t width;
    std::int32_t height;
    float aspectRatio;
    float viewAngle;
    float focalLength;  // guess
    std::uint8_t pad14[0xC];
    float clipMatrix[16];
    float clipMatrix128[16];
    float clipMatrix256[16];
    float clipMatrixWide[16];  // guess
    float screenMatrix[16];
    float screenMatrix128[16];
    float screenMatrix256[16];
    std::int32_t scissorWidth[2];
    std::int32_t scissorHeight[2];
    float scissorClipMatrix[2][16];
};
static_assert(offsetof(ClipScreen, width) == 0x0);
static_assert(offsetof(ClipScreen, height) == 0x4);
static_assert(offsetof(ClipScreen, aspectRatio) == 0x8);
static_assert(offsetof(ClipScreen, viewAngle) == 0xC);
static_assert(offsetof(ClipScreen, focalLength) == 0x10);
static_assert(offsetof(ClipScreen, pad14) == 0x14);
static_assert(offsetof(ClipScreen, clipMatrix) == 0x20);
static_assert(offsetof(ClipScreen, clipMatrix128) == 0x60);
static_assert(offsetof(ClipScreen, clipMatrix256) == 0xA0);
static_assert(offsetof(ClipScreen, clipMatrixWide) == 0xE0);
static_assert(offsetof(ClipScreen, screenMatrix) == 0x120);
static_assert(offsetof(ClipScreen, screenMatrix128) == 0x160);
static_assert(offsetof(ClipScreen, screenMatrix256) == 0x1A0);
static_assert(offsetof(ClipScreen, scissorWidth) == 0x1E0);
static_assert(offsetof(ClipScreen, scissorHeight) == 0x1E8);
static_assert(offsetof(ClipScreen, scissorClipMatrix) == 0x1F0);
static_assert(sizeof(ClipScreen) == 0x270);

}  // namespace manager
