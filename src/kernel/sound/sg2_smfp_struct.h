#pragma once

#include <cstddef>
#include <cstdint>
#include "../memory/ps2_memory.h"

namespace kernel {

// Sg2SmfpSetParam / Sg2SmfpGetParam param codes, named from what each Sg2SmfpSetParam arm sets
// or the Sg2ModParam it forwards.
enum Sg2SmfpParam : std::int32_t {
    kSg2SmfpParamMasterVol = 0x2,
    kSg2SmfpParamMasterPan = 0x4,
    kSg2SmfpParamNoteShift = 0x8,
    kSg2SmfpParamVolFade = 0x10,
    kSg2SmfpParamSoundOffSet = 0x20,
    kSg2SmfpParamSoundOffClear = 0x40,
    kSg2SmfpParamMasterTune = 0x80,
    kSg2SmfpParamVolPhase = 0x100,
    kSg2SmfpParamTempo = 0x200,
    kSg2SmfpParamCore = 0x400,
    kSg2SmfpParamReverb = 0x800,
    kSg2SmfpParamChVol = 0x1000,
    kSg2SmfpParamChPan = 0x2000,
    kSg2SmfpParamChMute = 0x4000,
    kSg2SmfpParamMasterVolLR = 0x8000,
};

// Sg2SmfpInit memsets 8 records of 128 bytes with -1.
// Sg2Smfp::status: Sg2SmfpClose (0), Sg2SmfpOpen and Sg2SmfpStop (1), Sg2SmfpPlay (2).
enum : std::int32_t { kSg2SmfpClosed = 0, kSg2SmfpStopped = 1, kSg2SmfpPlaying = 2 };

struct Sg2Smfp {
    std::int32_t status;
    std::int32_t openStamp;  // guess
    std::int32_t mod;
    std::int32_t vab;
    std::int32_t masVolL;    // guess
    std::int32_t masVolR;    // guess
    std::int32_t masPan;     // guess
    std::int32_t noteShift;  // guess
    std::int32_t timeSigDenom;
    std::int32_t beatsPerBar;
    std::int32_t beatInBar;
    std::int32_t barCount;
    double bpm;
    double division;        // guess
    double tickStep;        // guess
    double tickAccum;       // guess
    double nextEventTicks;  // guess
    double nowTime;
    std::uint32_t cursor;        // guess
    std::uint32_t trackStart;    // guess
    std::uint8_t runningStatus;  // guess
    std::uint8_t loopStatus;     // guess
    std::uint8_t pad6A[0x2];
    std::uint32_t loopCursor;  // guess
    std::int32_t loopCount;    // guess
    std::uint8_t pad74[0x4];
    double playerSpeed;
};
static_assert(offsetof(Sg2Smfp, status) == 0x0);
static_assert(offsetof(Sg2Smfp, openStamp) == 0x4);
static_assert(offsetof(Sg2Smfp, mod) == 0x8);
static_assert(offsetof(Sg2Smfp, vab) == 0xC);
static_assert(offsetof(Sg2Smfp, masVolL) == 0x10);
static_assert(offsetof(Sg2Smfp, masVolR) == 0x14);
static_assert(offsetof(Sg2Smfp, masPan) == 0x18);
static_assert(offsetof(Sg2Smfp, noteShift) == 0x1C);
static_assert(offsetof(Sg2Smfp, timeSigDenom) == 0x20);
static_assert(offsetof(Sg2Smfp, beatsPerBar) == 0x24);
static_assert(offsetof(Sg2Smfp, beatInBar) == 0x28);
static_assert(offsetof(Sg2Smfp, barCount) == 0x2C);
static_assert(offsetof(Sg2Smfp, bpm) == 0x30);
static_assert(offsetof(Sg2Smfp, division) == 0x38);
static_assert(offsetof(Sg2Smfp, tickStep) == 0x40);
static_assert(offsetof(Sg2Smfp, tickAccum) == 0x48);
static_assert(offsetof(Sg2Smfp, nextEventTicks) == 0x50);
static_assert(offsetof(Sg2Smfp, nowTime) == 0x58);
static_assert(offsetof(Sg2Smfp, cursor) == 0x60);
static_assert(offsetof(Sg2Smfp, trackStart) == 0x64);
static_assert(offsetof(Sg2Smfp, runningStatus) == 0x68);
static_assert(offsetof(Sg2Smfp, loopStatus) == 0x69);
static_assert(offsetof(Sg2Smfp, pad6A) == 0x6A);
static_assert(offsetof(Sg2Smfp, loopCursor) == 0x6C);
static_assert(offsetof(Sg2Smfp, loopCount) == 0x70);
static_assert(offsetof(Sg2Smfp, pad74) == 0x74);
static_assert(offsetof(Sg2Smfp, playerSpeed) == 0x78);
static_assert(sizeof(Sg2Smfp) == 0x80);

}  // namespace kernel

inline ::kernel::Sg2Smfp* sg2SmfpRecBase() {
    return ::kernel::ps2mem::ps2ptr<::kernel::Sg2Smfp>(cell::kernel::sg2SmfpRecBase);
}
