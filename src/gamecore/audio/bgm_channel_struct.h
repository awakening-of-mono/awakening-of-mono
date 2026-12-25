#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// bgmChannels: 3 records (bgmScriptSetStatus walks s0 += 0x40 three times). +0x00 and +0x04 are also
// read together by `ld`; +0x24 to +0x2C are floats that take integer zero stores.
enum BgmChannelState : std::int32_t {
    kBgmChannelFree = 0,
    kBgmChannelStandby = 1,      // until bgmChkStandbyComplete
    kBgmChannelStandbyHold = 2,  // standby complete, held while standbyHold is set
    kBgmChannelStartDelay = 3,   // AdpcmOrient::startDelay, then bgmPlay
    kBgmChannelPlaying = 4,      // volume curve and end conditions
    kBgmChannelStop = 5,         // bgmStop requested
    kBgmChannelStopping = 6,     // until stopDone, then Free
};

struct BgmChannel {
    std::int32_t state;        // guess
    std::int32_t pri;          // guess
    std::int32_t standbyHold;  // guess
    std::int32_t stopDone;     // guess
    float stateTime;           // guess
    std::int32_t loopCount;    // guess
    std::uint32_t slot;        // guess
    std::uint32_t attr;        // guess
    std::uint32_t scriptCtx;   // guess
    float fadeTime;            // guess
    float cond1FalseTime;      // guess
    float cond2FalseTime;      // guess
    std::uint32_t callback;    // guess
    float vol;                 // guess
    std::uint64_t attrKey;     // guess
};

static_assert(offsetof(BgmChannel, state) == 0x00);
static_assert(offsetof(BgmChannel, pri) == 0x04);
static_assert(offsetof(BgmChannel, standbyHold) == 0x08);
static_assert(offsetof(BgmChannel, stopDone) == 0x0C);
static_assert(offsetof(BgmChannel, stateTime) == 0x10);
static_assert(offsetof(BgmChannel, loopCount) == 0x14);
static_assert(offsetof(BgmChannel, slot) == 0x18);
static_assert(offsetof(BgmChannel, attr) == 0x1C);
static_assert(offsetof(BgmChannel, scriptCtx) == 0x20);
static_assert(offsetof(BgmChannel, fadeTime) == 0x24);
static_assert(offsetof(BgmChannel, cond1FalseTime) == 0x28);
static_assert(offsetof(BgmChannel, cond2FalseTime) == 0x2C);
static_assert(offsetof(BgmChannel, callback) == 0x30);
static_assert(offsetof(BgmChannel, vol) == 0x34);
static_assert(offsetof(BgmChannel, attrKey) == 0x38);
static_assert(sizeof(BgmChannel) == 0x40);

}  // namespace gamecore
