#pragma once

#include <cstddef>
#include <cstdint>

#include "../kernel_decls.h"

namespace kernel {

// One record of Sg2ExPcmResetAutoFilter / Sg2ExPcmSetAutoFilterRamp (stride 196).
struct Sg2ExPcmAutoFilter {
    std::int32_t ctrl;
    std::int32_t rampFlags;   // guess
    std::int32_t filterMode;  // guess
    float targetFreq;         // guess
    float targetQ;            // guess
    float freqStep;           // guess
    float qStep;              // guess
    std::int32_t seq;         // guess
    std::int32_t seqIdx;      // guess
    std::int32_t untilNext;   // guess
    std::int32_t seqBlock;    // guess
    std::int32_t loopBlock;   // guess
    std::int32_t loopCount;   // guess
    IirState iir[2];
};
static_assert(offsetof(Sg2ExPcmAutoFilter, ctrl) == 0x0);
static_assert(offsetof(Sg2ExPcmAutoFilter, rampFlags) == 0x4);
static_assert(offsetof(Sg2ExPcmAutoFilter, filterMode) == 0x8);
static_assert(offsetof(Sg2ExPcmAutoFilter, targetFreq) == 0xC);
static_assert(offsetof(Sg2ExPcmAutoFilter, targetQ) == 0x10);
static_assert(offsetof(Sg2ExPcmAutoFilter, freqStep) == 0x14);
static_assert(offsetof(Sg2ExPcmAutoFilter, qStep) == 0x18);
static_assert(offsetof(Sg2ExPcmAutoFilter, seq) == 0x1C);
static_assert(offsetof(Sg2ExPcmAutoFilter, seqIdx) == 0x20);
static_assert(offsetof(Sg2ExPcmAutoFilter, untilNext) == 0x24);
static_assert(offsetof(Sg2ExPcmAutoFilter, seqBlock) == 0x28);
static_assert(offsetof(Sg2ExPcmAutoFilter, loopBlock) == 0x2C);
static_assert(offsetof(Sg2ExPcmAutoFilter, loopCount) == 0x30);
static_assert(offsetof(Sg2ExPcmAutoFilter, iir) == 0x34);
static_assert(sizeof(IirState) == 0x48);
static_assert(sizeof(Sg2ExPcmAutoFilter) == 0xC4);

// The block the mixer helpers take: an input record + 4, the output state + 8.
struct Sg2ExPcmBuffer {
    std::int32_t pcmBuf;        // guess
    std::int32_t scratchBuf;    // guess
    std::int32_t capacity;      // guess
    std::int32_t scratchCount;  // guess
    std::int32_t lipFrame;
    Sg2ExPcmAutoFilter autoFilter[2];
};
static_assert(offsetof(Sg2ExPcmBuffer, pcmBuf) == 0x0);
static_assert(offsetof(Sg2ExPcmBuffer, scratchBuf) == 0x4);
static_assert(offsetof(Sg2ExPcmBuffer, capacity) == 0x8);
static_assert(offsetof(Sg2ExPcmBuffer, scratchCount) == 0xC);
static_assert(offsetof(Sg2ExPcmBuffer, lipFrame) == 0x10);
static_assert(offsetof(Sg2ExPcmBuffer, autoFilter) == 0x14);
static_assert(sizeof(Sg2ExPcmBuffer) == 0x19C);

// Four of these end exactly at sg2ExPcmSignalFunc.
struct Sg2ExPcmInput {
    std::int32_t ctrl;
    Sg2ExPcmBuffer buffer;
    std::int32_t bufferMode;  // guess
    std::int32_t openMode;    // guess
    std::int32_t outputMode;
    std::int32_t vol;
    std::int32_t phase[2];
    std::int32_t gainL;  // guess
    std::int32_t gainR;  // guess
    std::int32_t pan;
    std::int32_t ringSpan;   // guess
    std::int32_t ringStart;  // guess
    std::int32_t ringLimit;  // guess
    std::int32_t realPlayFrameCount;
};
static_assert(offsetof(Sg2ExPcmInput, ctrl) == 0x0);
static_assert(offsetof(Sg2ExPcmInput, buffer) == 0x4);
static_assert(offsetof(Sg2ExPcmInput, bufferMode) == 0x1A0);
static_assert(offsetof(Sg2ExPcmInput, openMode) == 0x1A4);
static_assert(offsetof(Sg2ExPcmInput, outputMode) == 0x1A8);
static_assert(offsetof(Sg2ExPcmInput, vol) == 0x1AC);
static_assert(offsetof(Sg2ExPcmInput, phase) == 0x1B0);
static_assert(offsetof(Sg2ExPcmInput, gainL) == 0x1B8);
static_assert(offsetof(Sg2ExPcmInput, gainR) == 0x1BC);
static_assert(offsetof(Sg2ExPcmInput, pan) == 0x1C0);
static_assert(offsetof(Sg2ExPcmInput, ringSpan) == 0x1C4);
static_assert(offsetof(Sg2ExPcmInput, ringStart) == 0x1C8);
static_assert(offsetof(Sg2ExPcmInput, ringLimit) == 0x1CC);
static_assert(offsetof(Sg2ExPcmInput, realPlayFrameCount) == 0x1D0);
static_assert(sizeof(Sg2ExPcmInput) == 0x1D4);

// Sg2ExPcmInit memsets 436 bytes.
struct Sg2ExPcmOutput {
    std::int32_t outputMode;
    std::int32_t ctrl;
    Sg2ExPcmBuffer buffer;
    std::int32_t iopAddr;     // guess
    std::int32_t iopSize;     // guess
    std::int32_t iopPos;      // guess
    std::int32_t signalHalf;  // guess
};
static_assert(offsetof(Sg2ExPcmOutput, outputMode) == 0x0);
static_assert(offsetof(Sg2ExPcmOutput, ctrl) == 0x4);
static_assert(offsetof(Sg2ExPcmOutput, buffer) == 0x8);
static_assert(offsetof(Sg2ExPcmOutput, iopAddr) == 0x1A4);
static_assert(offsetof(Sg2ExPcmOutput, iopSize) == 0x1A8);
static_assert(offsetof(Sg2ExPcmOutput, iopPos) == 0x1AC);
static_assert(offsetof(Sg2ExPcmOutput, signalHalf) == 0x1B0);
static_assert(sizeof(Sg2ExPcmOutput) == 0x1B4);

}  // namespace kernel

inline ::kernel::Sg2ExPcmInput* sg2ExPcmInputs() {
    return ::kernel::ps2mem::ps2ptr<::kernel::Sg2ExPcmInput>(cell::kernel::sg2ExPcmInputs);
}

inline ::kernel::Sg2ExPcmOutput* sg2ExPcmState() {
    return ::kernel::ps2mem::ps2ptr<::kernel::Sg2ExPcmOutput>(cell::kernel::sg2ExPcmState);
}
