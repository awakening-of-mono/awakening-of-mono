#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"
#include "s_camera_lws_animation_param_struct.h"

namespace manager {

// One of the ten cameraLwsSlots records: end_camera_lws_animation scales by 3 << 6 and bounds the index with sltiu 10.
struct CameraLwsSlot {
    std::int32_t paramID;
    AnimationClass animationClass;
    std::int32_t motionData;
    std::int32_t geometryPointerReference;
    std::uint8_t pad4C[0x4];
    GeometryPointer geometryPointer;
    float pos[4];  // guess
    std::int32_t callback;
    std::int32_t finishCallback;     // guess
    std::int32_t finishCallbackArg;  // guess
    std::int32_t bootObj;
    std::int32_t animationEnded;   // guess
    std::int32_t effectTriggered;  // guess
    std::uint8_t padB8[0x8];
};
static_assert(offsetof(CameraLwsSlot, paramID) == 0x0);
static_assert(offsetof(CameraLwsSlot, animationClass) == 0x4);
static_assert(offsetof(CameraLwsSlot, motionData) == 0x44);
static_assert(offsetof(CameraLwsSlot, geometryPointerReference) == 0x48);
static_assert(offsetof(CameraLwsSlot, pad4C) == 0x4C);
static_assert(offsetof(CameraLwsSlot, geometryPointer) == 0x50);
static_assert(offsetof(CameraLwsSlot, pos) == 0x90);
static_assert(offsetof(CameraLwsSlot, callback) == 0xA0);
static_assert(offsetof(CameraLwsSlot, finishCallback) == 0xA4);
static_assert(offsetof(CameraLwsSlot, finishCallbackArg) == 0xA8);
static_assert(offsetof(CameraLwsSlot, bootObj) == 0xAC);
static_assert(offsetof(CameraLwsSlot, animationEnded) == 0xB0);
static_assert(offsetof(CameraLwsSlot, effectTriggered) == 0xB4);
static_assert(offsetof(CameraLwsSlot, padB8) == 0xB8);
static_assert(sizeof(CameraLwsSlot) == 0xC0);

}  // namespace manager

inline ::manager::CameraLwsSlot* cameraLwsSlots() {
    return ::kernel::ps2mem::ps2ptr<::manager::CameraLwsSlot>(cell::manager::cameraLwsSlots);
}
