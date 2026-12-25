#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// A record of the adpcm-orient sheet (_AdpcmOrient, 0x50, refs 0, 4, 8, 0x14, 0x28, 0x2C, 0x30). +0x40/+0x44
// are run-time words the BGM condition passes keep: the channel playing the record and its retry bits; the
// sheet's volume bytes at +0x45..+0x48 overlap the top of the retry word.
namespace gamecore {

// AdpcmOrient::endType: when processAnimControlEntities stops a playing channel (endFadeTime set);
// any other value never ends it.
enum AdpcmOrientEndType : std::int32_t {
    kAdpcmEndLoops = 2,      // after endFadeTime loops
    kAdpcmEndTime = 3,       // endFadeTime seconds after the start
    kAdpcmEndFirstLoop = 4,  // after the first loop; bgmPlayerDemoEndTypeAllClose closes these
};

struct AdpcmOrient {
    ::kernel::ps2mem::BackRef<void> ref00;
    ::kernel::ps2mem::BackRef<void> ref04;
    ::kernel::ps2mem::BackRef<void> startCondition;    // guess
    std::int32_t startHold;                            // guess
    float startStopDelay;                              // guess
    ::kernel::ps2mem::BackRef<void> currentCondition;  // guess
    std::int32_t currentHold;                          // guess
    float currentStopDelay;                            // guess
    float startDelay;                                  // guess
    float volRate;                                     // guess
    ::kernel::ps2mem::BackRef<void> ref28;
    ::kernel::ps2mem::BackRef<void> ref2C;
    ::kernel::ps2mem::BackRef<void> ref30;
    std::int32_t endType;   // guess
    float endFadeTime;      // guess
    float fadeTime;         // guess
    std::uint32_t channel;  // guess
    union {
        std::uint32_t retryFlags;  // guess
        struct {
            std::uint8_t retryFlagsLowByte;  // read only through the word
            std::uint8_t attrVolumes[4];     // lbu +0x45+idx, idx = attribute-status bits 59-60; guess
        };
    };
    std::uint8_t pad4C[0x4];
};
static_assert(offsetof(AdpcmOrient, ref00) == 0x0);
static_assert(offsetof(AdpcmOrient, ref04) == 0x4);
static_assert(offsetof(AdpcmOrient, startCondition) == 0x8);
static_assert(offsetof(AdpcmOrient, startHold) == 0xC);
static_assert(offsetof(AdpcmOrient, startStopDelay) == 0x10);
static_assert(offsetof(AdpcmOrient, currentCondition) == 0x14);
static_assert(offsetof(AdpcmOrient, currentHold) == 0x18);
static_assert(offsetof(AdpcmOrient, currentStopDelay) == 0x1C);
static_assert(offsetof(AdpcmOrient, startDelay) == 0x20);
static_assert(offsetof(AdpcmOrient, volRate) == 0x24);
static_assert(offsetof(AdpcmOrient, ref28) == 0x28);
static_assert(offsetof(AdpcmOrient, ref2C) == 0x2C);
static_assert(offsetof(AdpcmOrient, ref30) == 0x30);
static_assert(offsetof(AdpcmOrient, endType) == 0x34);
static_assert(offsetof(AdpcmOrient, endFadeTime) == 0x38);
static_assert(offsetof(AdpcmOrient, fadeTime) == 0x3C);
static_assert(offsetof(AdpcmOrient, channel) == 0x40);
static_assert(offsetof(AdpcmOrient, retryFlags) == 0x44);
static_assert(offsetof(AdpcmOrient, attrVolumes) == 0x45);
static_assert(offsetof(AdpcmOrient, pad4C) == 0x4C);
static_assert(sizeof(AdpcmOrient) == 0x50);
// (AdpcmOrient::retryFlags >> 1) & kAdpcmOrientAttrKeyOffset is 8 * bits 4..6: the byte offset of the record's key in
// envBgmAttributeKeys (bgmStandbyWithPriority, envBgmAttributeDispatch); bits 4..6 all set match any key.
inline constexpr std::uint32_t kAdpcmOrientAttrKeyOffset = 0x38u;

}  // namespace gamecore
