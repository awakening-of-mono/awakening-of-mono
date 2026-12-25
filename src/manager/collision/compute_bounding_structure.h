#pragma once
#include <cstdint>
#include <cstring>
#include "../window/window_class_struct.h"

namespace manager {

// Exact port of computeBoundingStructure (RETAIL MANAGER 0x402D9F90)
// Name invented: not in the binary
// UPGRADED: mods -- computeBoundingStructure is hookable
inline void computeBoundingStructure(uint8_t* objRaw) {
    AOM_MOD_HOOK(computeBoundingStructure, objRaw);
    ::manager::WindowClass* const obj = reinterpret_cast<::manager::WindowClass*>(objRaw);

    // Load input bounds from obj
    float rectW = obj->rect[2];  // +432
    float rectY = obj->rect[1];  // +428
    float rectX = obj->rect[0];  // +424
    float rectH = obj->rect[3];  // +436

    // Stack temps for bounds (simulate ldl/ldr unaligned load pattern)
    float bounds[4];
    bounds[0] = rectX;  // x_min
    bounds[1] = rectY;  // y_min

    float clampedW = (rectW < 16.0f) ? 16.0f : rectW;
    bounds[2] = clampedW;  // z_min (clamped)

    float clampedH = (rectH < 16.0f) ? 16.0f : rectH;
    bounds[3] = clampedH;  // w_bound (clamped)

    // Constants used throughout
    const float c_6_0f = 6.0f;    // 0x40c0
    const float c_8_0f = 8.0f;    // 0x4100
    const float c_16_0f = 16.0f;  // 0x4180
    const float c_18_0f = 18.0f;  // 0x4190
    const float c_36_0f = 36.0f;  // 0x4210
    const float c_54_0f = 54.0f;  // 0x4258
    const float c_4_0f = 4.0f;    // 0x4080
    const float c_1_0f = 1.0f;    // 0x3f80
    const float c_24_0f = 24.0f;  // 0x41c0

    // Core arithmetic
    float x_min = bounds[0];
    float y_min = bounds[1];
    float z_min = bounds[2];
    float w_bound = bounds[3];

    float leftBorder = c_8_0f;
    float topBorder = c_8_0f;
    float cornerH = c_8_0f;

    float frameX = x_min - c_6_0f;
    float frameY = y_min - c_6_0f;
    float clientW = z_min;

    float clientX = frameX + leftBorder;
    float titleY = frameY + topBorder;

    // Check flags
    uint32_t flag560 = obj->hasTitleBar;
    float titleH = (flag560 != 0) ? c_16_0f : 0.0f;

    float rightX = clientX + clientW;

    uint32_t flag448 = static_cast<uint32_t>(obj->collapsed);
    float clientH = 0.0f;
    if ((flag448 & 0x0001) == 0) {
        clientH = w_bound;
    }

    float clientY = titleY + titleH;
    float bottomY = clientY + clientH;

    float hScrollX = clientX + c_4_0f;
    float vScrollY = clientY + c_4_0f;

    float closeX = rightX - c_18_0f;
    float minimizeX = rightX - c_36_0f;

    uint32_t val564 = obj->hasCloseButton;
    uint32_t val568 = obj->hasMinimizeButton;
    uint32_t val572 = obj->unused_titleButtonFlag;

    float hTrackX = hScrollX + c_8_0f;
    float vTrackY = vScrollY + c_8_0f;

    float titleButtonX = rightX - c_54_0f;
    float frameRight = rightX + c_8_0f;

    float hRightEnd = hTrackX + clientW;
    float vBottomEnd = vTrackY + clientH;
    float frameBottom = bottomY + c_8_0f;

    // Integer conversions for indexed values
    int32_t idx2 = (static_cast<int32_t>(val564) << 4) - 3;
    int32_t idx3 = (static_cast<int32_t>(val568) << 4) - 3;
    int32_t idx4 = (static_cast<int32_t>(val572) << 4) - 3;

    float buttonY = titleY + c_1_0f;
    float hTrackW = clientW - c_24_0f;
    float hRightX = hRightEnd - c_24_0f;

    float hScrollY = bottomY - c_4_0f;
    float vScrollX = rightX - c_4_0f;

    float vDownY = vBottomEnd - c_24_0f;
    float frameW = frameRight - frameX;
    float frameH = frameBottom - frameY;

    float closeSize = static_cast<float>(idx2);
    float minimizeSize = static_cast<float>(idx3);
    float titleButtonSize = static_cast<float>(idx4);

    float vTrackH = clientH - c_24_0f;

    float closeBtnX = closeX + c_1_0f;
    float minimizeBtnX = minimizeX + c_1_0f;
    float titleBtnX = titleButtonX + c_1_0f;

    // Write output structure
    obj->resizeTopLeftRect[2] = leftBorder;
    obj->resizeTopRightRect[2] = topBorder;
    obj->resizeTopLeftRect[3] = cornerH;
    obj->resizeTopLeftRect[0] = frameX;
    obj->resizeTopLeftRect[1] = frameY;
    obj->titleRightRect[3] = titleH;
    obj->resizeTopRect[0] = clientX;
    obj->resizeTopRect[1] = frameY;
    obj->resizeTopRect[2] = clientW;
    obj->resizeTopRightRect[0] = rightX;
    obj->resizeTopRightRect[1] = frameY;
    obj->titleLeftRect[0] = frameX;
    obj->titleLeftRect[1] = titleY;
    obj->titleLeftRect[3] = titleH;
    obj->titleRect[0] = clientX;
    obj->titleRect[1] = titleY;
    obj->titleRect[2] = clientW;
    obj->titleRect[3] = titleH;
    obj->titleRightRect[0] = rightX;
    obj->titleRightRect[1] = titleY;
    obj->resizeLeftRect[0] = frameX;
    obj->resizeLeftRect[1] = clientY;
    obj->resizeLeftRect[3] = clientH;
    obj->clientRect[0] = clientX;
    obj->clientRect[1] = clientY;
    obj->resizeTopRect[3] = c_8_0f;
    obj->resizeTopRightRect[3] = c_8_0f;
    obj->titleLeftRect[2] = c_8_0f;
    obj->titleRightRect[2] = c_8_0f;
    obj->resizeLeftRect[2] = c_8_0f;
    obj->clientRect[2] = clientW;
    obj->clientRect[3] = clientH;
    obj->resizeRightRect[0] = rightX;
    obj->resizeRightRect[1] = clientY;
    obj->resizeRightRect[3] = clientH;
    obj->resizeBottomLeftRect[0] = frameX;
    obj->resizeBottomRect[0] = clientX;
    obj->resizeBottomRect[2] = clientW;
    obj->resizeBottomRightRect[0] = rightX;
    obj->hScrollTrackRect[2] = hTrackW;
    obj->hScrollRightRect[0] = hRightX;
    obj->unused_384[0] = hScrollX;
    obj->unused_384[1] = hScrollY;
    obj->resizeRightRect[2] = c_8_0f;
    obj->resizeBottomLeftRect[1] = bottomY;
    obj->resizeBottomLeftRect[2] = c_8_0f;
    obj->resizeBottomLeftRect[3] = c_8_0f;
    obj->resizeBottomRect[1] = bottomY;
    obj->resizeBottomRect[3] = c_8_0f;
    obj->resizeBottomRightRect[1] = bottomY;
    obj->resizeBottomRightRect[2] = c_8_0f;
    obj->resizeBottomRightRect[3] = c_8_0f;
    obj->hScrollLeftRect[0] = hScrollX;
    obj->hScrollLeftRect[1] = hScrollY;
    obj->hScrollLeftRect[2] = c_8_0f;
    obj->hScrollLeftRect[3] = c_8_0f;
    obj->hScrollTrackRect[0] = hTrackX;
    obj->hScrollTrackRect[1] = hScrollY;
    obj->hScrollTrackRect[3] = c_8_0f;
    obj->hScrollRightRect[1] = hScrollY;
    obj->hScrollRightRect[2] = c_8_0f;
    obj->hScrollRightRect[3] = c_8_0f;
    obj->unused_384[2] = c_8_0f;
    obj->unused_384[3] = c_8_0f;
    obj->vScrollUpRect[0] = vScrollX;
    obj->vScrollTrackRect[1] = vTrackY;
    obj->frameRect[0] = frameX;
    obj->frameRect[1] = frameY;
    obj->frameRect[3] = frameH;
    obj->vScrollTrackRect[3] = vTrackH;
    obj->vScrollDownRect[1] = vDownY;
    obj->unused_3C4[0] = vScrollX;
    obj->unused_3C4[1] = vScrollY;
    obj->closeButtonRect[0] = closeBtnX;
    obj->closeButtonRect[3] = closeSize;
    obj->minimizeButtonRect[0] = minimizeBtnX;
    obj->minimizeButtonRect[3] = minimizeSize;
    obj->unused_titleButtonRect[0] = titleBtnX;
    obj->unused_titleButtonRect[1] = buttonY;
    obj->unused_titleButtonRect[3] = titleButtonSize;
    obj->frameRect[2] = frameW;
    obj->vScrollUpRect[1] = vScrollY;
    obj->vScrollUpRect[2] = c_8_0f;
    obj->vScrollUpRect[3] = c_8_0f;
    obj->vScrollTrackRect[0] = vScrollX;
    obj->vScrollTrackRect[2] = c_8_0f;
    obj->vScrollDownRect[0] = vScrollX;
    obj->vScrollDownRect[2] = c_8_0f;
    obj->vScrollDownRect[3] = c_8_0f;
    obj->unused_3C4[2] = c_8_0f;
    obj->unused_3C4[3] = c_8_0f;
    obj->closeButtonRect[1] = buttonY;
    obj->closeButtonRect[2] = closeSize;
    obj->minimizeButtonRect[1] = buttonY;
    obj->minimizeButtonRect[2] = minimizeSize;
    obj->unused_titleButtonRect[2] = titleButtonSize;
}

}  // namespace manager
