#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "gaze_ik_work_struct.h"
#include "../motion/motion_ik_struct.h"

namespace manager {

constexpr int GAZE_IK_WORK_SIZE = 192;      // 12 * 16 bytes
constexpr float GAZE_IK_MAX_ANGLE = 90.0f;  // 0x42b40000

static_assert(sizeof(GazeIKWork) == GAZE_IK_WORK_SIZE, "GazeIKWork must be 192 bytes");

// Exact port of initGazeIKWork (RETAIL MANAGER 0x4023F9E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023B9F0 -- identical code; sqc2 vf0 stores (0,0,0,1), the port stored w = 0
// UPGRADED: mods -- initGazeIKWork is hookable
// a0/a1 are the chara work-module init arguments (object, params); only a2 is read.
inline void initGazeIKWork(std::int32_t obj, std::int32_t params, GazeIKWork* work) {
    AOM_MOD_HOOK(initGazeIKWork, obj, params, work);
    work->targetPos[0] = work->targetPos[1] = work->targetPos[2] = 0.0f;  // +0x00
    work->targetPos[3] = 1.0f;
    work->gazeQuat[0] = work->gazeQuat[1] = work->gazeQuat[2] = 0.0f;  // +0x10
    work->gazeQuat[3] = 1.0f;
    work->moveQuat[0] = work->moveQuat[1] = work->moveQuat[2] = 0.0f;  // +0x20
    work->moveQuat[3] = 1.0f;
    work->gazeDir[0] = work->gazeDir[1] = work->gazeDir[2] = 0.0f;  // +0x50
    work->gazeDir[3] = 1.0f;
    work->localGazeQuat[0] = work->localGazeQuat[1] = work->localGazeQuat[2] = 0.0f;  // +0x80
    work->localGazeQuat[3] = 1.0f;
    work->rootQuat[0] = work->rootQuat[1] = work->rootQuat[2] = 0.0f;  // +0xa0
    work->rootQuat[3] = 1.0f;

    // sw zero — thirteen words (integer 0 bit-pattern == 0.0f for the floats)
    work->exec = 0;               // +0x30
    work->gazeMode = 0;           // +0x60
    work->lastActive = 0;         // +0x64
    work->gazeExecuted = 0;       // +0x68
    work->moveLimited = 0;        // +0x6c
    work->returnWeight = 0.0f;    // +0x70
    work->outOfRangeTime = 0.0f;  // +0x90
    work->lastExecRootQuat = 0;   // +0x94
    work->rootQuatWeight = 0.0f;  // +0x98  (+0x9c intentionally left untouched)
    work->execRootQuat = 0;       // +0xb0
    work->turnAngle = 0.0f;       // +0xb4
    work->pitchAngle = 0.0f;      // +0xb8
    work->subParam = 0;           // +0xbc

    // swc1 — five float constants
    work->goingAngle = GAZE_IK_MAX_ANGLE;  // +0x40  (f1 = 90.0 = 0x42b40000)
    work->limitRatioXNeg = 1.0f;           // +0x38  (f0 = 1.0)
    work->limitRatioXPos = 1.0f;           // +0x3c
    work->limitRatioY = 1.0f;              // +0x34
    work->returnSteps = 1.0f;              // +0x74
}

// Exact port of update_node_by_quater_motion_ik_base (PREVIEW MANAGER 0x4023a530):
// UPGRADED: mods -- update_node_by_quater_motion_ik_base is hookable
inline void update_node_by_quater_motion_ik_base(::manager::MotionIkBase* nodeRef, const float* correction) {
    AOM_MOD_HOOK(update_node_by_quater_motion_ik_base, nodeRef, correction);
    using ::kernel::ps2mem::ps2ptr;
    extern int32_t DldSysUndefSymbol;
    const uint32_t animClass = nodeRef->rec;
    const ::manager::MotIkCtrlWork* const ikWork = ps2ptr<::manager::MotIkCtrlWork>(animClass);
    const int32_t nodeIndex = ikWork->nodeIndex;

    const uint32_t ref = ikWork->typeParameterRef;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    const uint32_t entry = (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                               ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                     tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                               : 0u;

    // 0x4023A59C reads entry+0x10 with no null test. Either way the product goes to the quaternion
    // array slot (0x4023A5F8 / 0x4023A640); only the SOURCE differs.
    float* const dst = ps2ptr<float>(ikWork->localQuats + static_cast<uint32_t>(nodeIndex) * 16u);
    const float* src = dst;
    if (ps2ptr<::manager::MotionIkTypeParameterSegment>(entry)->directQuat == 0) {
        src = ps2ptr<::manager::SkeletonNode>(ps2ptr<::manager::SkeletonRec>(ikWork->skeleton)->nodes)[nodeIndex]
                  .baseQuat;
    }

    // 0x4023A5E8/EC: vopmula ACC,vf12,vf11 + vopmsub vf16,vf11,vf12 is correction x src.
    ::vu0::store(dst, ::vu0::quat_mul(::vu0::load(correction), ::vu0::load(src)));
}

}  // namespace manager
