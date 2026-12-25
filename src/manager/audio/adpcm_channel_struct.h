#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/memory/ps2_field_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/sound/sg2_ex_st_adpcm_work_struct.h"

namespace manager {

// One of the 20 nodes adpcmFileInit links through +0x14: +0x84 to +0x264 at 0x18 each.
struct AdpcmReadNode {
    std::int32_t fileEntry;    // guess
    std::int32_t sector;       // guess
    std::int32_t sectorCount;  // guess
    std::int32_t dest;         // guess
    std::int32_t status;       // guess
    std::uint32_t next;        // guess
};
static_assert(offsetof(AdpcmReadNode, fileEntry) == 0x0);
static_assert(offsetof(AdpcmReadNode, sector) == 0x4);
static_assert(offsetof(AdpcmReadNode, sectorCount) == 0x8);
static_assert(offsetof(AdpcmReadNode, dest) == 0xC);
static_assert(offsetof(AdpcmReadNode, status) == 0x10);
static_assert(offsetof(AdpcmReadNode, next) == 0x14);
static_assert(sizeof(AdpcmReadNode) == 0x18);

using AdpcmFileHeader = ::kernel::Sg2ExStHeader;

// One row of SH_AdpcmFileDEFAULT's data: adpcmGetNextReadChunk steps by index * 20.
struct AdpcmFile {
    std::uint8_t pad00[0x10];
    ::kernel::ps2mem::Ptr32<AdpcmFileHeader> header;  // guess
};
static_assert(offsetof(AdpcmFile, header) == 0x10);
static_assert(sizeof(AdpcmFile) == 0x14);

// One _AdpcmSeq row (descriptor size 0x38): _adpcmOpenReq copies all of it to AdpcmChannel::openRequest.
struct AdpcmSeq {
    std::uint32_t name;  // guess
    std::uint8_t pad04[0x4];
    std::int32_t fileIndices[11];  // rows of SH_AdpcmFileDEFAULT; _adpcmOpenReq opens [0]  // guess
    std::uint8_t pad34[0x4];
};
static_assert(offsetof(AdpcmSeq, name) == 0x0);
static_assert(offsetof(AdpcmSeq, fileIndices) == 0x8);
static_assert(sizeof(AdpcmSeq) == 0x38);

// One of the three adpcmChannels records: mult by 1376, and adpcmFileInit clears 4128 bytes.
// _adpcmOpenReq copies 0x38 bytes to +0x4, so the last copied word is the low half of flags.
struct AdpcmChannel {
    std::int32_t inUse;            // guess
    std::int32_t openRequest;      // start of the 0x38-byte open request; the read hook gets its address  // guess
    std::uint32_t setupFlags;      // guess
    std::int32_t fileIndices[11];  // guess
    std::uint64_t flags;           // guess
    std::int32_t pause;
    std::uint32_t closeDone;  // guess
    std::int32_t tickProcCnt;
    float volume;        // guess
    float volumeStep;    // guess
    float appliedScale;  // guess
    float volumeTarget;  // guess
    float pitchPercent;
    float pitchTarget;  // guess
    float pitchStep;    // guess
    float pan;
    float appliedPan;            // guess
    std::uint32_t iopBuffer;     // guess
    std::uint32_t iopBufferEnd;  // guess
    std::uint32_t spuBuffer;     // guess
    std::int32_t readHook;       // guess
    std::int32_t readHookArg;    // guess
    AdpcmReadNode readNodes[20];
    std::uint32_t freeNodes;    // guess
    std::uint32_t queuedNodes;  // guess
    std::uint32_t queuedTail;   // guess
    std::uint32_t issuedNodes;  // guess
    std::uint32_t adpcmFile;
    std::int32_t readSector;  // guess
    std::int32_t writePos;    // guess
    ::kernel::Sg2ExStAdpcmWork adpcmWork;
};
static_assert(offsetof(AdpcmChannel, inUse) == 0x0);
static_assert(offsetof(AdpcmChannel, openRequest) == 0x4);
static_assert(offsetof(AdpcmChannel, setupFlags) == 0x8);
static_assert(offsetof(AdpcmChannel, fileIndices) == 0xC);
static_assert(offsetof(AdpcmChannel, flags) == 0x38);
static_assert(offsetof(AdpcmChannel, pause) == 0x40);
static_assert(offsetof(AdpcmChannel, closeDone) == 0x44);
static_assert(offsetof(AdpcmChannel, tickProcCnt) == 0x48);
static_assert(offsetof(AdpcmChannel, volume) == 0x4C);
static_assert(offsetof(AdpcmChannel, volumeStep) == 0x50);
static_assert(offsetof(AdpcmChannel, appliedScale) == 0x54);
static_assert(offsetof(AdpcmChannel, volumeTarget) == 0x58);
static_assert(offsetof(AdpcmChannel, pitchPercent) == 0x5C);
static_assert(offsetof(AdpcmChannel, pitchTarget) == 0x60);
static_assert(offsetof(AdpcmChannel, pitchStep) == 0x64);
static_assert(offsetof(AdpcmChannel, pan) == 0x68);
static_assert(offsetof(AdpcmChannel, appliedPan) == 0x6C);
static_assert(offsetof(AdpcmChannel, iopBuffer) == 0x70);
static_assert(offsetof(AdpcmChannel, iopBufferEnd) == 0x74);
static_assert(offsetof(AdpcmChannel, spuBuffer) == 0x78);
static_assert(offsetof(AdpcmChannel, readHook) == 0x7C);
static_assert(offsetof(AdpcmChannel, readHookArg) == 0x80);
static_assert(offsetof(AdpcmChannel, readNodes) == 0x84);
static_assert(offsetof(AdpcmChannel, freeNodes) == 0x264);
static_assert(offsetof(AdpcmChannel, queuedNodes) == 0x268);
static_assert(offsetof(AdpcmChannel, queuedTail) == 0x26C);
static_assert(offsetof(AdpcmChannel, issuedNodes) == 0x270);
static_assert(offsetof(AdpcmChannel, adpcmFile) == 0x274);
static_assert(offsetof(AdpcmChannel, readSector) == 0x278);
static_assert(offsetof(AdpcmChannel, writePos) == 0x27C);
static_assert(offsetof(AdpcmChannel, adpcmWork) == 0x280);
static_assert(sizeof(AdpcmChannel) == 0x560);

// AdpcmChannel::flags bits 41..45: the fileIndices slot the stream plays; the read hook steps it to the next
// non-zero slot (wrapping at 12) and _adpcmOpenReq clears it.
inline constexpr int kAdpcmFileSelShift = 41;
inline constexpr std::uint64_t kAdpcmFileSelMask = 0x1Full;

}  // namespace manager

inline ::manager::AdpcmChannel* adpcmChannels() {
    return ::kernel::ps2mem::ps2ptr<::manager::AdpcmChannel>(cell::manager::adpcmChannels);
}
