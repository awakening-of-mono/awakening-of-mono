#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// sceMpegCreate lays nine of these out inside the work block, at +0x1F8 stepping 0x68.
struct MpegFrameRec68 {
    std::uint8_t pad00[0x04];
    std::int32_t word04;
    std::int32_t word08;
    std::int32_t word0C;
    std::int32_t word10;
    std::uint8_t pad14[0x18 - 0x14];
    std::int64_t dword18;
    std::uint64_t dword20;
    std::int32_t word28;
    std::int32_t word2C;
    std::int32_t word30;
    std::int32_t word34;
    std::int32_t word38;
    std::int32_t word3C;
    std::int32_t word40;
    std::uint32_t word44;
    std::uint32_t word48;
    std::uint32_t word4C;
    std::uint32_t word50;
    std::uint32_t word54;
    std::uint32_t word58;
    std::uint32_t word5C;
    std::uint32_t word60;
    std::uint8_t pad64[0x68 - 0x64];
};

static_assert(sizeof(MpegFrameRec68) == 0x68, "sceMpegCreate frame stride");
static_assert(offsetof(MpegFrameRec68, word04) == 0x04);
static_assert(offsetof(MpegFrameRec68, word08) == 0x08);
static_assert(offsetof(MpegFrameRec68, word0C) == 0x0C);
static_assert(offsetof(MpegFrameRec68, word10) == 0x10);
static_assert(offsetof(MpegFrameRec68, dword18) == 0x18);
static_assert(offsetof(MpegFrameRec68, dword20) == 0x20);
static_assert(offsetof(MpegFrameRec68, word28) == 0x28);
static_assert(offsetof(MpegFrameRec68, word2C) == 0x2C);
static_assert(offsetof(MpegFrameRec68, word30) == 0x30);
static_assert(offsetof(MpegFrameRec68, word34) == 0x34);
static_assert(offsetof(MpegFrameRec68, word38) == 0x38);
static_assert(offsetof(MpegFrameRec68, word3C) == 0x3C);
static_assert(offsetof(MpegFrameRec68, word40) == 0x40);
static_assert(offsetof(MpegFrameRec68, word44) == 0x44);
static_assert(offsetof(MpegFrameRec68, word48) == 0x48);
static_assert(offsetof(MpegFrameRec68, word4C) == 0x4C);
static_assert(offsetof(MpegFrameRec68, word50) == 0x50);
static_assert(offsetof(MpegFrameRec68, word54) == 0x54);
static_assert(offsetof(MpegFrameRec68, word58) == 0x58);
static_assert(offsetof(MpegFrameRec68, word5C) == 0x5C);
static_assert(offsetof(MpegFrameRec68, word60) == 0x60);

// The work block sceMpegCreate stores at sceMpeg+0x40; its heap starts at +0x19A0.
struct MpegWorkRec19A0 {
    std::uint8_t pad00[0x08];
    std::int32_t word08;
    std::uint8_t pad0c[0x8C - 0x0C];
    std::int32_t word8C;
    std::uint64_t dword90;
    std::int32_t word98;
    std::int32_t word9C;
    std::uint64_t dwordA0;
    std::uint8_t padA8[0xC0 - 0xA8];
    std::uint32_t wordC0;
    std::int32_t wordC4;
    std::uint32_t wordC8;
    std::uint32_t wordCC;
    std::uint32_t wordD0;
    std::uint32_t wordD4;
    std::uint32_t wordD8;
    std::uint32_t wordDC;
    std::uint32_t wordE0;
    std::uint32_t wordE4;
    std::uint8_t padE8[0xF0 - 0xE8];
    std::int32_t wordF0;
    std::int32_t wordF4;
    std::int32_t wordF8;
    std::uint8_t padFC[0x100 - 0xFC];
    std::int64_t dword100;
    std::int32_t word108;
    std::uint8_t pad10c[0x128 - 0x10C];
    std::uint32_t word128;
    std::uint8_t pad12c[0x184 - 0x12C];
    std::int32_t word184;
    std::uint8_t pad188[0x834 - 0x188];
    std::uint32_t word834;
    std::uint8_t pad838[0x868 - 0x838];
    std::int32_t word868;
    std::uint8_t pad86c[0x19A0 - 0x86C];
};

static_assert(sizeof(MpegWorkRec19A0) == 0x19A0, "sceMpegCreate minimum work size, heap start");
static_assert(offsetof(MpegWorkRec19A0, word08) == 0x08);
static_assert(offsetof(MpegWorkRec19A0, word8C) == 0x8C);
static_assert(offsetof(MpegWorkRec19A0, dword90) == 0x90);
static_assert(offsetof(MpegWorkRec19A0, word98) == 0x98);
static_assert(offsetof(MpegWorkRec19A0, word9C) == 0x9C);
static_assert(offsetof(MpegWorkRec19A0, dwordA0) == 0xA0);
static_assert(offsetof(MpegWorkRec19A0, wordC0) == 0xC0);
static_assert(offsetof(MpegWorkRec19A0, wordC4) == 0xC4);
static_assert(offsetof(MpegWorkRec19A0, wordC8) == 0xC8);
static_assert(offsetof(MpegWorkRec19A0, wordCC) == 0xCC);
static_assert(offsetof(MpegWorkRec19A0, wordD0) == 0xD0);
static_assert(offsetof(MpegWorkRec19A0, wordD4) == 0xD4);
static_assert(offsetof(MpegWorkRec19A0, wordD8) == 0xD8);
static_assert(offsetof(MpegWorkRec19A0, wordDC) == 0xDC);
static_assert(offsetof(MpegWorkRec19A0, wordE0) == 0xE0);
static_assert(offsetof(MpegWorkRec19A0, wordE4) == 0xE4);
static_assert(offsetof(MpegWorkRec19A0, wordF0) == 0xF0);
static_assert(offsetof(MpegWorkRec19A0, wordF4) == 0xF4);
static_assert(offsetof(MpegWorkRec19A0, wordF8) == 0xF8);
static_assert(offsetof(MpegWorkRec19A0, dword100) == 0x100);
static_assert(offsetof(MpegWorkRec19A0, word108) == 0x108);
static_assert(offsetof(MpegWorkRec19A0, word128) == 0x128);
static_assert(offsetof(MpegWorkRec19A0, word184) == 0x184);
static_assert(offsetof(MpegWorkRec19A0, word834) == 0x834);
static_assert(offsetof(MpegWorkRec19A0, word868) == 0x868);

}  // namespace manager
