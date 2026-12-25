#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../ios/isys_accessors.h"
#include "../motion/reset_base_move_fields.h"
#include "../boss/worm/worm_base_move_tuning.h"
#include "../motion/move_ctrl_work_struct.h"
#include "leg_move_data_struct.h"
#include "../../kernel/math/vu0_intrinsics.h"

namespace gamecore {

// Exact port of createSlowLegCtrlWork (RETAIL GAMECORE 0x4020DF08)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EE838 -- the angle becomes radians by one multiply by pi/180
// UPGRADED: mods -- createSlowLegCtrlWork is hookable
// a3 is never read. s3 (the def's parameter block) is not null-tested by the binary, so its cells
// are read through the page-0 shadow.
inline void createSlowLegCtrlWork(void* ownerObj, uint8_t* slowLegCtrlWork, uint32_t* xffPtr, void* aiWork) {
    AOM_MOD_HOOK(createSlowLegCtrlWork, ownerObj, slowLegCtrlWork, xffPtr, aiWork);
    uint32_t moveData = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(xffPtr));  // 401ee860
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            moveData = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    }
    uint8_t* const obj = reinterpret_cast<uint8_t*>(ownerObj);
    ::gamecore::SlowLegCtrlWork* const work = reinterpret_cast<::gamecore::SlowLegCtrlWork*>(slowLegCtrlWork);

    reset_base_move_fields(ownerObj, slowLegCtrlWork);  // 401ee8a8

    uint32_t r8 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(SlowLegMoveData, walkMotionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            r8 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                 tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    analyzeMotionProperty(obj, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(r8)), &work->walkMotionMagnitude,
                          &work->walkMotionRatio, nullptr, 1.0f,
                          0.0f);  // 401ee92c

    uint32_t r16 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(SlowLegMoveData, dashMotionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            r16 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (r16 != 0) {
        analyzeMotionProperty(obj, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(r16)), &work->dashMotionMagnitude,
                              &work->dashMotionRatio, nullptr, 1.0f, 0.0f);  // 401eea0c
    } else {
        reinterpret_cast<std::uint32_t&>(work->dashMotionMagnitude) = 0;
        reinterpret_cast<std::uint32_t&>(work->dashMotionRatio) = 0;
    }

    work->rotationLimit = ::vu0::ps2_fmul(::kernel::ps2mem::ps2ptr<SlowLegMoveData>(moveData)->rotationLimit,
                                          0x1.1df46ap-6f);  // 0x3C8EFA35
    work->motScaleMax = 1.0f;                               // 401eea6c
    work->motScaleMin = ::kernel::ps2mem::ps2ptr<SlowLegMoveData>(moveData)->motScaleMin;
    work->motScaleRate = ::kernel::ps2mem::ps2ptr<SlowLegMoveData>(moveData)->motScaleRate;
    work->motScaleInterp = ::kernel::ps2mem::ps2ptr<SlowLegMoveData>(moveData)->motScaleInterp;

    uint32_t r4 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(SlowLegMoveData, turnMotionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            r4 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                 tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    analyzeMotionProperty(obj, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(r4)), nullptr, nullptr,
                          &work->turnMotionAngle, 1.0f,
                          0.0f);  // 401eeaf8
    work->turnMotionAngle = std::fabs(work->turnMotionAngle);

    uint32_t r36 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(SlowLegMoveData, stopCtrlModeRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            r36 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    _setStopCtrlModeBaseMoveWork(reinterpret_cast<char*>(slowLegCtrlWork), static_cast<int32_t>(r36));  // 401eeb6c

    uint32_t r44 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(SlowLegMoveData, backCtrlModeRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            r44 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->backCtrlMode = r44;
    uint32_t r40 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(SlowLegMoveData, turnCtrlModeRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            r40 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->turnCtrlMode = r40;
    uint32_t r52 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(SlowLegMoveData, slideCtrlModeRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            r52 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->slideCtrlMode = r52;

    uint32_t r12 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(SlowLegMoveData, walkMotion2Ref));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            r12 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (r12 != 0) {
        work->hasWalkMotion2 = 1;
        analyzeMotionProperty(obj, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(r12)), &work->walkMotion2Magnitude,
                              nullptr, &work->walkMotion2Angle, 1.0f, 0.0f);  // 401eed94
        work->walkMotion2Magnitude = std::fabs(work->walkMotion2Magnitude);
        work->walkMotion2Angle = std::fabs(work->walkMotion2Angle);
    } else {
        work->hasWalkMotion2 = 0;
        reinterpret_cast<std::uint32_t&>(work->walkMotion2Magnitude) = 0;
        reinterpret_cast<std::uint32_t&>(work->walkMotion2Angle) = 0;
    }

    uint32_t r20 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(SlowLegMoveData, dashMotion2Ref));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            r20 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (r20 != 0) {
        analyzeMotionProperty(obj, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(r20)), &work->dashMotion2Magnitude,
                              nullptr, &work->dashMotion2Angle, 1.0f, 0.0f);  // 401eeea0
        work->dashMotion2Angle = std::fabs(work->dashMotion2Angle);
    } else {
        reinterpret_cast<std::uint32_t&>(work->dashMotion2Magnitude) = 0;
        reinterpret_cast<std::uint32_t&>(work->dashMotion2Angle) = 0;
    }

    uint32_t r48 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(SlowLegMoveData, motion30Ref));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            r48 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (r48 != 0) {
        analyzeMotionProperty(obj, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(r48)), &work->unused_68, nullptr,
                              nullptr, 1.0f, 0.0f);  // 401eef9c
    } else {
        reinterpret_cast<std::uint32_t&>(work->unused_68) = 0;
    }

    work->nodeRayLength = ::kernel::ps2mem::ps2ptr<SlowLegMoveData>(moveData)->nodeRayLength;  // 401eefc0
    uint32_t r56 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(SlowLegMoveData, motionNodeRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            r56 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->motionNode = r56;
}

}  // namespace gamecore
