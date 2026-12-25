#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

// The option-node parameter block rootFitSiblingEdgeHandler takes as a3; no size in the binary. +0x0C..+0x18 go to GetCharSuspension1D.
struct RootFitNodeParam {
    ::kernel::ps2mem::BackRef<void> fitNodes;  // guess
    float rootOffset;                          // guess
    float probeLength;                         // guess
    float suspensionTravel;                    // guess
    float suspensionRiseGain;                  // guess
    float suspensionDropGain;                  // guess
    float suspensionDamping;                   // guess
    float maxSlopeDeg;                         // guess
    std::uint8_t probeEnable;                  // guess
    std::uint8_t applyNodeFit;                 // guess
    std::uint8_t pad22[0x2];
    std::uint32_t bodyExpressionFunc;  // PS2 code word: nico_*BodyExpression on the *_HEIGHT_ADJ_FOOT rows  // guess
};
static_assert(offsetof(RootFitNodeParam, fitNodes) == 0x00);
static_assert(offsetof(RootFitNodeParam, rootOffset) == 0x04);
static_assert(offsetof(RootFitNodeParam, probeLength) == 0x08);
static_assert(offsetof(RootFitNodeParam, suspensionTravel) == 0x0C);
static_assert(offsetof(RootFitNodeParam, suspensionRiseGain) == 0x10);
static_assert(offsetof(RootFitNodeParam, suspensionDropGain) == 0x14);
static_assert(offsetof(RootFitNodeParam, suspensionDamping) == 0x18);
static_assert(offsetof(RootFitNodeParam, maxSlopeDeg) == 0x1C);
static_assert(offsetof(RootFitNodeParam, probeEnable) == 0x20);
static_assert(offsetof(RootFitNodeParam, applyNodeFit) == 0x21);
static_assert(offsetof(RootFitNodeParam, bodyExpressionFunc) == 0x24);
static_assert(sizeof(RootFitNodeParam) == 0x28);

// A row of mot2_root_height_adjust_nodedef (_MotRootHeightAdjustNodeDef, 0x8, refs 0 and 4): the rows
// RootFitNodeParam::fitNodes resolves to. probeFocus is a packed SkelFocusDef reference, outputFocus a packed
// PoseExpressionFKLimitNodeDef reference (NICO.DAT SH_MotRootHeightAdjustNodeDefLEO import types).
struct MotRootHeightAdjustNodeDef {
    ::kernel::ps2mem::BackRef<void> probeFocus;   // GetSkeletonFocusNode's per-bone probe node  // guess
    ::kernel::ps2mem::BackRef<void> outputFocus;  // its index * 16 addresses the fitted output slot  // guess
};
static_assert(offsetof(MotRootHeightAdjustNodeDef, probeFocus) == 0x0);
static_assert(offsetof(MotRootHeightAdjustNodeDef, outputFocus) == 0x4);
static_assert(sizeof(MotRootHeightAdjustNodeDef) == 0x8);

// _PoseExpressionFKLimitNodeDef (0x8, refs 0 and 4): the record MotRootHeightAdjustNodeDef::outputFocus resolves to.
// Both words are packed references GetSkeletonFocusNode takes.
struct PoseExpressionFKLimitNodeDef {
    ::kernel::ps2mem::BackRef<void> baseFocus;    // rootFitSiblingEdgeHandler's base-pose node  // guess
    ::kernel::ps2mem::BackRef<void> optionFocus;  // the option node fitted (bit 16 cleared)  // guess
};
static_assert(offsetof(PoseExpressionFKLimitNodeDef, baseFocus) == 0x0);
static_assert(offsetof(PoseExpressionFKLimitNodeDef, optionFocus) == 0x4);
static_assert(sizeof(PoseExpressionFKLimitNodeDef) == 0x8);

}  // namespace manager
