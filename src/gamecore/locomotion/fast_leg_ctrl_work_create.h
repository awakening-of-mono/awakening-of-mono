#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../ios/isys_accessors.h"
#include "../motion/reset_base_move_fields.h"
#include "../boss/worm/worm_base_move_tuning.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../motion/move_ctrl_work_struct.h"
#include "leg_move_data_struct.h"
#include "../motion/mot_spd_ctrl_def_struct.h"

namespace gamecore {

// External dependencies for createFastLegCtrlWork
extern int DldSysUndefSymbol;
extern void analyzeMotionProperty(uint8_t* obj, uint8_t* motionData, float* out_magnitude, float* out_ratio,
                                  float* out_angle, float playbackRate, float startFrame);
inline void setAttainRadPathWork(uint32_t radiusBits, int pathWork);
inline void _setStopCtrlModeBaseMoveWork(char* moveWork, int32_t value);

// Exact port of createFastLegCtrlWork (RETAIL GAMECORE 0x40204458)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E5140 -- degrees scaled by 0x3C8EFA35 instead of pi/180 divides
// UPGRADED: mods -- createFastLegCtrlWork is hookable
//   Initializes FastLeg control work structure. Resolves motion references,
//   sets speed/angle parameters, analyzes motion properties.
inline void createFastLegCtrlWork(void* charaObj, uint8_t* fastLegWorkBytes, uint32_t* defRef, uint8_t* pathWorkBytes) {
    AOM_MOD_HOOK(createFastLegCtrlWork, charaObj, fastLegWorkBytes, defRef, pathWorkBytes);
    ::gamecore::FastLegCtrlWork* const work = reinterpret_cast<::gamecore::FastLegCtrlWork*>(fastLegWorkBytes);
    // 401e5168..51a8: the def ref's container +0x10 (no index term, no null test after).
    uint32_t moveData = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(defRef));  // 401e5168
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            moveData = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    }
    const FastLegMoveData* const def = ::kernel::ps2mem::ps2ptr<FastLegMoveData>(moveData);

    uint32_t motionRef1 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, speedParamRef));  // 401e51ac
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            motionRef1 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    uint32_t motionRef2 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, runSpeedParamRef));  // 401e520c
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            motionRef2 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    // 401e526c/70/74 `lui at,0x3db2 / ori at,at,0xb8c1 / mtc1 at,f12` (0x3DB2B8C1 ~ 0.087f);
    // a0 = pathWorkBytes at 401e527c, the jal's delay slot.
    setAttainRadPathWork(0x3db2b8c1u, static_cast<int>(reinterpret_cast<std::uintptr_t>(pathWorkBytes)));

    ::init_base_move_work(reinterpret_cast<std::uintptr_t>(charaObj),
                          reinterpret_cast<std::uint8_t*>(fastLegWorkBytes));

    // 401e528c..52c0: no null test on either motion record.
    reinterpret_cast<std::uint32_t&>(work->minAllowMaxSpeed) =
        reinterpret_cast<const std::uint32_t&>(::kernel::ps2mem::ps2ptr<MotSpdCtrlDef>(motionRef1)->minAllowMaxSpeed);
    reinterpret_cast<std::uint32_t&>(work->runMaxSpeed) =
        reinterpret_cast<const std::uint32_t&>(::kernel::ps2mem::ps2ptr<MotSpdCtrlDef>(motionRef2)->runMaxSpeed);
    reinterpret_cast<std::uint32_t&>(work->speedAtMaxThreshold) = reinterpret_cast<const std::uint32_t&>(
        ::kernel::ps2mem::ps2ptr<MotSpdCtrlDef>(motionRef1)->speedAtMaxThreshold);

    // Convert angles from degrees to radians and store
    work->turnRate = def->turnRate * 0x1.1df46ap-6f;
    work->fastTurnRate = def->fastTurnRate * 0x1.1df46ap-6f;
    work->pathReachRadius = def->pathReachRadius;
    work->fastTurnAngle = def->fastTurnAngle * 0x1.1df46ap-6f;

    // Resolve and store motion references at various offsets
    uint32_t ref0B = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, fastTurnMotionRRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref0B = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->fastTurnMotionR = ref0B;
    uint32_t ref0C = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, fastTurnMotionLRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref0C = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->fastTurnMotionL = ref0C;
    uint32_t ref0D = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, stopTurnMotionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref0D = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->stopTurnMotion = ref0D;
    uint32_t ref0E = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, stopTurnMotionLRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref0E = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->stopTurnMotionL = ref0E;
    uint32_t ref0F = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, runStopTurnMotion0Ref));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref0F = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->runStopTurnMotion0 = ref0F;
    uint32_t ref10 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, runStopTurnMotion1Ref));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref10 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->runStopTurnMotion1 = ref10;
    uint32_t ref19 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, wallNormalMotionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref19 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->wallNormalMotion = ref19;
    work->wallCheckDist = def->wallCheckDist;

    // Analyze motion property at +0xac if motion exists
    int acMotion = static_cast<int>(work->stopTurnMotion);
    if (acMotion != 0) {
        analyzeMotionProperty(reinterpret_cast<uint8_t*>(charaObj),
                              reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(acMotion))),
                              nullptr, nullptr, &work->stopTurnAngle, 1.0f,
                              0.0f);  // 401e5608 f12=1.0, f13=0.0
    } else {
        reinterpret_cast<std::uint32_t&>(work->stopTurnAngle) = 0;
    }

    // Set stop mode and store more motion references
    uint32_t ref05 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, stopCtrlModeRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref05 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int stopMotion = static_cast<int>(ref05);
    _setStopCtrlModeBaseMoveWork(reinterpret_cast<char*>(fastLegWorkBytes), stopMotion);

    uint32_t ref06 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, estimateMode0Ref));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref06 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->estimateMode0 = ref06;
    uint32_t ref07 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, estimateMode1Ref));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref07 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->estimateMode1 = ref07;
    uint32_t ref09 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, backCtrlModeRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref09 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->backCtrlMode = ref09;
    uint32_t ref08 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, turnCtrlModeRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref08 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    work->turnCtrlMode = ref08;

    // Analyze motion properties at indices 0x11 and 0x12
    uint32_t ref11 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, runMotionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref11 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int motion17 = static_cast<int>(ref11);
    if (motion17 != 0) {
        float speed, duration;
        analyzeMotionProperty(reinterpret_cast<uint8_t*>(charaObj),
                              ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(motion17)), &speed, &duration,
                              nullptr, 1.0f, 0.0f);
        work->runMotionSpeed = ::vu0::ps2_div(speed, duration);
    }

    uint32_t ref12 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, walkMotionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref12 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int motion18 = static_cast<int>(ref12);
    if (motion18 != 0) {
        float speed, duration;
        analyzeMotionProperty(reinterpret_cast<uint8_t*>(charaObj),
                              ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(motion18)), &speed, &duration,
                              nullptr, 1.0f, 0.0f);
        work->walkMotionSpeed = ::vu0::ps2_div(speed, duration);
    }

    // Store final parameter values
    work->estimateScale = def->estimateScale;
    work->stopEstimateAngle = def->stopEstimateAngle * 0x1.1df46ap-6f;
    work->moveEstimateTime = def->moveEstimateTime;
    work->moveEstimateAngle = def->moveEstimateAngle * 0x1.1df46ap-6f;

    // Analyze final two motion properties
    uint32_t ref17 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, stopFarMotionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref17 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int motion23 = static_cast<int>(ref17);
    if (motion23 != 0) {
        analyzeMotionProperty(reinterpret_cast<uint8_t*>(charaObj),
                              reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(motion23))),
                              &work->stopDistFar, nullptr, nullptr, 1.0f, 0.0f);
    } else {
        reinterpret_cast<std::uint32_t&>(work->stopDistFar) = 0;
    }

    uint32_t ref18 = 0;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(FastLegMoveData, stopNearMotionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref18 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int motion24 = static_cast<int>(ref18);
    if (motion24 != 0) {
        analyzeMotionProperty(reinterpret_cast<uint8_t*>(charaObj),
                              reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(motion24))),
                              &work->stopDistNear, nullptr, nullptr, 1.0f, 0.0f);
    } else {
        reinterpret_cast<std::uint32_t&>(work->stopDistNear) = 0;
    }
}

}  // namespace gamecore
