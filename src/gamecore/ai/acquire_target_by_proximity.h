#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cmath>
#include <cstring>
#include "../camera/cameraman_struct.h"
#include "../../manager/collision/collision_point_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../camera/camera_control_block_struct.h"

// Unknown GAMECORE functions in 0x401bfxxx range

namespace gamecore {
std::int64_t camera_collision_check_direct(void* resultOut, void* rayStart, void* rayEnd, void* cameraman,
                                           bool useMoveGroup, bool useDescendExcept, std::uint32_t exceptionObj,
                                           bool addTarget);
}

// Exact port of acquireTargetByProximity (RETAIL GAMECORE 0x401DE368)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BFEF0 -- retail record/control-block/CAM-target offsets; fixed 0x3E999999 approach step
// UPGRADED: mods -- acquireTargetByProximity is hookable
inline void acquireTargetByProximity(::gamecore::CameraTargetOffset* output, ::gamecore::CameraControlBlock* source,
                                     uint8_t* collision_params) {
    AOM_MOD_HOOK(acquireTargetByProximity, output, source, collision_params);
    using namespace vu0;

    alignas(16) float sp0[4];
    alignas(16) float approach_buf[4];  // sp+16
    alignas(16)::manager::CollisionPoint sp20;

    ::gamecore::SCameraModeCommonParam* const record = source->commonParam.get();
    if (!(0.0f <= record->offsetLimitX) && !(0.0f <= record->offsetLimitY)) {
        output->nearObstacle = 0;
        return;
    }

    uint8_t* target_slot = reinterpret_cast<std::uint8_t*>(&source->camTarget);
    uint32_t handle = *reinterpret_cast<uint32_t*>(target_slot);
    ::manager::LayoutClass* target_obj = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(handle));

    if (output->nearObstacle == 1) {
        float noise = ::gamecore::GAMEUTIL_get_object_move_noise(
            reinterpret_cast<const void*>(static_cast<std::uintptr_t>(*reinterpret_cast<uint32_t*>(target_slot))));
        uint8_t* target_pos = ::kernel::ps2mem::ps2ptr<uint8_t>(target_obj->posPtr.addr);
        vec4f diff = vsub(load(target_pos), load(output->nearObstacleTargetPos));
        vec4f diff_sq = vmul(diff, diff);
        float dist_sq = diff_sq.x + diff_sq.y + diff_sq.z;
        if (noise * noise <= dist_sq) {
            output->nearObstacle = 0;
        }
    }

    if (source->collisionClear != 0) {
        return;
    }

    uint8_t* src_pos = reinterpret_cast<uint8_t*>(&source->camData[0].lookAt[0]);
    {
        uint8_t* tgt_pos = ::kernel::ps2mem::ps2ptr<uint8_t>(target_obj->posPtr.addr);
        vec4f approach = load(src_pos);
        vec4f t = load(tgt_pos);
        approach.x -= t.x;
        approach.y -= t.y;
        approach.z -= t.z;
        store(approach_buf, approach);
    }

    int norm_result = ::manager::GAMEUTIL_check_and_get_normalize_vector(approach_buf, nullptr, approach_buf);
    if (norm_result != 1) {
        return;
    }

    uint32_t step_bits = 0x3E999999u;
    float step;
    std::memcpy(&step, &step_bits, sizeof(step));
    vec4f scaled = load(approach_buf);
    scaled.x *= step;
    scaled.y *= step;
    scaled.z *= step;
    store(approach_buf, scaled);
    store(sp0, vadd_xyz(load(src_pos), load(approach_buf)));

    int coll_result = static_cast<int>(::gamecore::camera_collision_check_direct(
        &sp20, ::kernel::ps2mem::ps2ptr<uint8_t>(target_obj->posPtr.addr), sp0, collision_params, true, false,
        reinterpret_cast<::gamecore::CameraTarget*>(target_slot)->ridingObj, true));

    if (coll_result != 0) {
        output->nearObstacle = norm_result;
        uint8_t* final_tgt_pos = ::kernel::ps2mem::ps2ptr<uint8_t>(target_obj->posPtr.addr);
        store(output->nearObstacleTargetPos, load(final_tgt_pos));
    }
}
