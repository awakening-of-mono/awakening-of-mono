#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

enum SndSepPlayerState : std::int32_t {  // guess
    kSndSepFree = 0,                     // guess
    kSndSepStarting = 1,                 // guess
    kSndSepPlaying = 2,                  // guess
    kSndSepPaused = 3,                   // guess
};

// One of the 32 records at sndSepRecBase (stride 112; sndSepSema follows the last one).
// +0x08 is read as a doubleword (bit 32 stop, bit 33 pause, bits 34..36 type) and as its low word.
struct SndSepPlayer {
    std::int32_t state;  // guess
    std::int32_t sepId;  // guess
    union {
        std::uint64_t control;  // guess
        struct {
            std::uint32_t dirtyParams;  // guess
            std::uint8_t pad0C[0x4];
        };
    };
    std::uint32_t link;      // guess
    std::int16_t seqIdx;     // guess
    std::int16_t seqSubIdx;  // guess
    float baseVolScale;      // guess
    float volScale;          // guess
    float curPan;            // guess
    float pan;
    std::int16_t vol;
    std::int16_t curVol;     // guess
    std::int16_t masTune;    // guess
    std::int16_t volPhaseL;  // guess
    std::int16_t volPhaseR;  // guess
    std::uint8_t pad32[0x2];
    std::uint32_t handler;   // guess
    std::uint32_t tickFn;    // guess
    std::int32_t envHook;    // guess
    std::uint32_t deleteFn;  // guess
    std::int32_t node;       // guess
    std::uint32_t tickParam;
    std::uint8_t pad4C[0x4];
    float emitterPos[4];     // guess
    std::int32_t startTick;  // guess
    std::uint8_t pad64[0xC];
};
static_assert(offsetof(SndSepPlayer, state) == 0x0);
static_assert(offsetof(SndSepPlayer, sepId) == 0x4);
static_assert(offsetof(SndSepPlayer, control) == 0x8);
static_assert(offsetof(SndSepPlayer, dirtyParams) == 0x8);
static_assert(offsetof(SndSepPlayer, pad0C) == 0xC);
static_assert(offsetof(SndSepPlayer, link) == 0x10);
static_assert(offsetof(SndSepPlayer, seqIdx) == 0x14);
static_assert(offsetof(SndSepPlayer, seqSubIdx) == 0x16);
static_assert(offsetof(SndSepPlayer, baseVolScale) == 0x18);
static_assert(offsetof(SndSepPlayer, volScale) == 0x1C);
static_assert(offsetof(SndSepPlayer, curPan) == 0x20);
static_assert(offsetof(SndSepPlayer, pan) == 0x24);
static_assert(offsetof(SndSepPlayer, vol) == 0x28);
static_assert(offsetof(SndSepPlayer, curVol) == 0x2A);
static_assert(offsetof(SndSepPlayer, masTune) == 0x2C);
static_assert(offsetof(SndSepPlayer, volPhaseL) == 0x2E);
static_assert(offsetof(SndSepPlayer, volPhaseR) == 0x30);
static_assert(offsetof(SndSepPlayer, pad32) == 0x32);
static_assert(offsetof(SndSepPlayer, handler) == 0x34);
static_assert(offsetof(SndSepPlayer, tickFn) == 0x38);
static_assert(offsetof(SndSepPlayer, envHook) == 0x3C);
static_assert(offsetof(SndSepPlayer, deleteFn) == 0x40);
static_assert(offsetof(SndSepPlayer, node) == 0x44);
static_assert(offsetof(SndSepPlayer, tickParam) == 0x48);
static_assert(offsetof(SndSepPlayer, pad4C) == 0x4C);
static_assert(offsetof(SndSepPlayer, emitterPos) == 0x50);
static_assert(offsetof(SndSepPlayer, startTick) == 0x60);
static_assert(offsetof(SndSepPlayer, pad64) == 0x64);
static_assert(sizeof(SndSepPlayer) == 0x70);

// SndSepPlayer::control bit 37: set when the record is claimed; while it is set the 3D ticks copy the emitter
// position from the geometry pointer. One tick clears it after its first pass; seStopLoopType clears it in place of
// a stop.
inline constexpr std::uint64_t kSndSepControlFollowGeometry = 1ull << 37;  // guess

}  // namespace kernel
