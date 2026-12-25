#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

// The record sePlay3D takes as its handle and SndSepPlayer::node points at. emitterRef is a packed back-reference.
// No sizeof assert: volume is the last member read.
struct SeNodeRec {
    std::uint8_t pad00[0x4];
    ::kernel::ps2mem::BackRef<void> emitterRef;  // guess
    union {
        std::uint32_t flags;          // guess
        std::uint16_t flagHalves[2];  // guess
    };
    float volume;  // guess
};
static_assert(offsetof(SeNodeRec, emitterRef) == 0x4);
static_assert(offsetof(SeNodeRec, flags) == 0x8);
static_assert(offsetof(SeNodeRec, flagHalves) == 0x8);
static_assert(offsetof(SeNodeRec, volume) == 0xC);

// SeNodeRec::flags bits 0..4 and 5..11: the sequence index and sub index sePlay3D's record plays (SndSepPlayer::seqIdx
// and seqSubIdx).
inline constexpr std::uint32_t kSeNodeSeqIdxMask = 0x1Fu;
inline constexpr int kSeNodeSeqSubIdxShift = 5;
inline constexpr std::uint32_t kSeNodeSeqSubIdxMask = 0x7Fu;

// The sheet element SeNodeRec::emitterRef resolves to; voiceLink is its SeEmitterLink.
struct SeEmitterEntry {
    std::uint8_t pad00[0x1C];
    std::uint32_t voiceLink;  // guess
};
static_assert(offsetof(SeEmitterEntry, voiceLink) == 0x1C);

struct SeEmitterLink {
    std::uint8_t pad00[0x4];
    std::int32_t voiceId;  // guess
};
static_assert(offsetof(SeEmitterLink, voiceId) == 0x4);

// The _SeFile sheet record (32 bytes, one ref at +0x18): seLoadBDFile resolves spuLayout, seLoadHDFile stores
// the VAB slot it opens at +0x1C.
struct SeFile {
    std::uint8_t pad00[0x18];
    std::int32_t spuLayout;  // packed ref to a _SpuLayout record  // guess
    std::int32_t vabSlot;    // guess
};
static_assert(offsetof(SeFile, pad00) == 0x00);
static_assert(offsetof(SeFile, spuLayout) == 0x18);
static_assert(offsetof(SeFile, vabSlot) == 0x1C);
static_assert(sizeof(SeFile) == 0x20);

// The _SpuLayout sheet record: an SPU RAM region, size in KB.
struct SpuLayout {
    std::int32_t spuAddr;  // guess
    std::int32_t sizeKB;   // guess
};
static_assert(offsetof(SpuLayout, spuAddr) == 0x0);
static_assert(offsetof(SpuLayout, sizeKB) == 0x4);
static_assert(sizeof(SpuLayout) == 0x8);

// One element of seRegionTable: initSoundManager allocates count << 3 bytes.
struct SeRegionEntry {        // guess
    std::int32_t claimed;     // guess
    std::int32_t regionDesc;  // guess
};
static_assert(offsetof(SeRegionEntry, claimed) == 0x0);
static_assert(offsetof(SeRegionEntry, regionDesc) == 0x4);
static_assert(sizeof(SeRegionEntry) == 0x8);

// What SndSepPlayer::tickParam points at for sePlay3D: se3DInitBuffer copies 64 bytes, then the two words after them.
struct Se3DTickParam {
    std::uint8_t bytes00[0x40];
    std::uint32_t deleteHook;     // guess
    std::uint32_t deleteHookArg;  // guess
};
static_assert(offsetof(Se3DTickParam, bytes00) == 0x00);
static_assert(offsetof(Se3DTickParam, deleteHook) == 0x40);
static_assert(offsetof(Se3DTickParam, deleteHookArg) == 0x44);

}  // namespace manager
