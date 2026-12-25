#pragma once

#include <cstddef>
#include <cstdint>
#include "../memory/ps2_memory.h"

namespace kernel {

// Sg2SepSetParam's param codes, named from the Sg2ModParam each arm forwards.
enum Sg2SepParam : std::int32_t {
    kSg2SepParamMasterVol = 0x2,
    kSg2SepParamMasterPan = 0x4,
    kSg2SepParamMuteOn = 0x8,
    kSg2SepParamMuteOff = 0x10,
    kSg2SepParamVolFade = 0x20,
    kSg2SepParamMasterTune = 0x40,
    kSg2SepParamVolPhase = 0x80,
    kSg2SepParamCore = 0x100,
    kSg2SepParamReverb = 0x200,
    kSg2SepParamMasterVolLR = 0x400,
};

// Sg2SepInit memsets 32 records of 80 bytes.
// Sg2Sep::status: Sg2SepInit frees (0), Sg2SepPlaySelectCore plays (1), Sg2SepStop and end of track stop (2).
enum : std::int32_t { kSg2SepFree = 0, kSg2SepPlaying = 1, kSg2SepStopped = 2 };

struct Sg2Sep {
    std::int32_t status;
    std::int32_t pausedStatus;  // guess
    std::uint32_t openStamp;    // guess
    std::int32_t vab;
    std::int32_t mod;
    std::int32_t seqIdx;    // guess
    std::int32_t seqFlags;  // guess
    std::uint8_t pad1C[0x4];
    double tickStep;  // guess
    double seqPosition;
    double nextEventTicks;    // guess
    std::int32_t loopPasses;  // guess
    std::uint32_t seqBase;    // guess
    std::uint32_t seqCursor;  // guess
    std::uint8_t jumped;      // guess
    std::uint8_t pad45[0x3];
    std::int32_t runningStatus;  // guess
    std::uint8_t pad4C[0x4];
};
static_assert(offsetof(Sg2Sep, status) == 0x0);
static_assert(offsetof(Sg2Sep, pausedStatus) == 0x4);
static_assert(offsetof(Sg2Sep, openStamp) == 0x8);
static_assert(offsetof(Sg2Sep, vab) == 0xC);
static_assert(offsetof(Sg2Sep, mod) == 0x10);
static_assert(offsetof(Sg2Sep, seqIdx) == 0x14);
static_assert(offsetof(Sg2Sep, seqFlags) == 0x18);
static_assert(offsetof(Sg2Sep, pad1C) == 0x1C);
static_assert(offsetof(Sg2Sep, tickStep) == 0x20);
static_assert(offsetof(Sg2Sep, seqPosition) == 0x28);
static_assert(offsetof(Sg2Sep, nextEventTicks) == 0x30);
static_assert(offsetof(Sg2Sep, loopPasses) == 0x38);
static_assert(offsetof(Sg2Sep, seqBase) == 0x3C);
static_assert(offsetof(Sg2Sep, seqCursor) == 0x40);
static_assert(offsetof(Sg2Sep, jumped) == 0x44);
static_assert(offsetof(Sg2Sep, pad45) == 0x45);
static_assert(offsetof(Sg2Sep, runningStatus) == 0x48);
static_assert(offsetof(Sg2Sep, pad4C) == 0x4C);
static_assert(sizeof(Sg2Sep) == 0x50);

}  // namespace kernel

inline ::kernel::Sg2Sep* sg2SepRecBase() {
    return ::kernel::ps2mem::ps2ptr<::kernel::Sg2Sep>(cell::kernel::sg2SepRecBase);
}
