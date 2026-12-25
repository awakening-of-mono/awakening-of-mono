#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

enum Sg2ExStAdpcmState : std::int32_t {  // guess
    kExStAdpcmClosed = 0,                // guess
    kExStAdpcmOpen = 1,                  // guess
    kExStAdpcmPreloading = 2,            // guess
    kExStAdpcmReady = 8,                 // guess
    kExStAdpcmPlaying = 16,              // guess
    kExStAdpcmLoopWrap = 32,             // guess
    kExStAdpcmEnded = 64,                // guess
    kExStAdpcmPaused = 128,              // guess
};

enum Sg2ExStAdpcmCommand : std::int32_t {  // guess
    kExStCmdTransfer = 1,                  // guess
    kExStCmdSeek = 2,                      // guess
    kExStCmdEnd = 4,                       // guess
    kExStCmdTransferMark = 8,              // pushed after each transfer while kExStTransferMark is set; guess
    kExStCmdPreloadTail = 16,              // pushed by Sg2ExStAdpcmPreLoad while kExStPreloadTail is set; guess
};

enum Sg2ExStAdpcmFlags : std::int32_t {  // guess
    kExStNoSeek = 0x1,                   // guess
    kExStEndSignalled = 0x2,             // guess
    kExStPlayPending = 0x4,              // guess
    kExStTransferMark = 0x8,             // guess
    kExStPreloadTail = 0x10,             // guess
    kExStUpperVoices = 0x40,             // guess
};

// The 120-byte 'EXST' header at the head of a stream file (AdpcmFile::header); Sg2ExStAdpcmOpen copies it to
// Sg2ExStAdpcmWork +0x28.
struct Sg2ExStHeader {
    std::int32_t magic;  // 'EXST'
    union {
        std::int32_t format;  // 0x00020000 is two channels
        struct {
            std::int16_t formatLow;
            std::int16_t channelCount;
        };
    };
    std::int32_t pitch;
    std::int32_t loop;            // guess
    std::int32_t loopStart;       // guess
    std::int32_t sectorCount;     // guess
    std::int32_t trkBaseVolL[8];  // guess
    std::int32_t trkBaseVolR[8];  // guess
    std::int32_t trkDspSw[8];
};
static_assert(offsetof(Sg2ExStHeader, magic) == 0x0);
static_assert(offsetof(Sg2ExStHeader, format) == 0x4);
static_assert(offsetof(Sg2ExStHeader, channelCount) == 0x6);
static_assert(offsetof(Sg2ExStHeader, pitch) == 0x8);
static_assert(offsetof(Sg2ExStHeader, loop) == 0xC);
static_assert(offsetof(Sg2ExStHeader, loopStart) == 0x10);
static_assert(offsetof(Sg2ExStHeader, sectorCount) == 0x14);
static_assert(offsetof(Sg2ExStHeader, trkBaseVolL) == 0x18);
static_assert(offsetof(Sg2ExStHeader, trkBaseVolR) == 0x38);
static_assert(offsetof(Sg2ExStHeader, trkDspSw) == 0x58);
static_assert(sizeof(Sg2ExStHeader) == 120);

// The six words Sg2StAdpcmOpen packs into command 24 (sg2iopCmdStAdpcmOpen unpacks them); Sg2ExStAdpcmWork +0x10.
struct Sg2StAdpcmOpenArgs {
    std::int32_t voice;    // guess
    std::int32_t format;   // guess
    std::int32_t bufAddr;  // guess
    std::int32_t bufSize;  // guess
    std::int32_t chAddr;   // guess
    std::int32_t chSize;   // guess
};
static_assert(offsetof(Sg2StAdpcmOpenArgs, voice) == 0x0);
static_assert(offsetof(Sg2StAdpcmOpenArgs, format) == 0x4);
static_assert(offsetof(Sg2StAdpcmOpenArgs, bufAddr) == 0x8);
static_assert(offsetof(Sg2StAdpcmOpenArgs, bufSize) == 0xC);
static_assert(offsetof(Sg2StAdpcmOpenArgs, chAddr) == 0x10);
static_assert(offsetof(Sg2StAdpcmOpenArgs, chSize) == 0x14);
static_assert(sizeof(Sg2StAdpcmOpenArgs) == 0x18);

// Sg2ExStAdpcmWorkClear memsets 736 bytes.
struct Sg2ExStAdpcmWork {
    std::int32_t state;        // guess
    std::int32_t pausedState;  // guess
    std::int32_t flags;        // guess
    std::int32_t initFlags;    // guess
    Sg2StAdpcmOpenArgs open;
    Sg2ExStHeader header;
    std::uint64_t voiceMask;          // guess
    std::int32_t commandRing[32][3];  // guess
    std::int32_t commandRead;         // guess
    std::int32_t commandWrite;        // guess
    std::int32_t buffer[4];
    std::int32_t loopStartPos;  // guess
    std::int32_t endPos;        // guess
    std::int32_t transferPos;   // guess
    std::int32_t trkVolume[16];
    std::int32_t volPerBackup[16];
    std::int32_t pitchPercent;
    std::int32_t savedPitchPercent;  // guess
    std::int32_t iopReadPos;         // guess
    std::int32_t lsn;                // guess
    std::int32_t userParam;
};
static_assert(offsetof(Sg2ExStAdpcmWork, state) == 0x0);
static_assert(offsetof(Sg2ExStAdpcmWork, pausedState) == 0x4);
static_assert(offsetof(Sg2ExStAdpcmWork, flags) == 0x8);
static_assert(offsetof(Sg2ExStAdpcmWork, initFlags) == 0xC);
static_assert(offsetof(Sg2ExStAdpcmWork, open) == 0x10);
static_assert(offsetof(Sg2ExStAdpcmWork, header) == 0x28);
static_assert(offsetof(Sg2ExStAdpcmWork, voiceMask) == 0xA0);
static_assert(offsetof(Sg2ExStAdpcmWork, commandRing) == 0xA8);
static_assert(offsetof(Sg2ExStAdpcmWork, commandRead) == 0x228);
static_assert(offsetof(Sg2ExStAdpcmWork, commandWrite) == 0x22C);
static_assert(offsetof(Sg2ExStAdpcmWork, buffer) == 0x230);
static_assert(offsetof(Sg2ExStAdpcmWork, loopStartPos) == 0x240);
static_assert(offsetof(Sg2ExStAdpcmWork, endPos) == 0x244);
static_assert(offsetof(Sg2ExStAdpcmWork, transferPos) == 0x248);
static_assert(offsetof(Sg2ExStAdpcmWork, trkVolume) == 0x24C);
static_assert(offsetof(Sg2ExStAdpcmWork, volPerBackup) == 0x28C);
static_assert(offsetof(Sg2ExStAdpcmWork, pitchPercent) == 0x2CC);
static_assert(offsetof(Sg2ExStAdpcmWork, savedPitchPercent) == 0x2D0);
static_assert(offsetof(Sg2ExStAdpcmWork, iopReadPos) == 0x2D4);
static_assert(offsetof(Sg2ExStAdpcmWork, lsn) == 0x2D8);
static_assert(offsetof(Sg2ExStAdpcmWork, userParam) == 0x2DC);
static_assert(sizeof(Sg2ExStAdpcmWork) == 0x2E0);

}  // namespace kernel
