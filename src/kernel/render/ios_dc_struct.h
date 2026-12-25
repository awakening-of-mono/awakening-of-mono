#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

// One display context of the array iosCreateDC allocates (count * 400 bytes; iosGsInitDC steps 400).
// +0x00..+0xCF is the DMA/GIF packet that sets FRAME/ZBUF/XYOFFSET/SCISSOR, +0xD0..+0x15F the clear packet
// (iosSetDC chains dc + 0xD0); +0x170 is read as a doubleword and as its low word.
struct IosDC {
    std::uint64_t dmaTag;          // guess
    std::uint32_t vifFlush;        // guess
    std::uint32_t vifDirect;       // guess
    std::uint64_t gifTag;          // guess
    std::uint64_t gifTagRegs;      // guess
    std::uint64_t frame1;          // guess
    std::uint64_t frame1Addr;      // guess
    std::uint64_t frame2;          // guess
    std::uint64_t frame2Addr;      // guess
    std::uint64_t zbuf1;           // guess
    std::uint64_t zbuf1Addr;       // guess
    std::uint64_t zbuf2;           // guess
    std::uint64_t zbuf2Addr;       // guess
    std::uint64_t xyOffset1;       // guess
    std::uint64_t xyOffset1Addr;   // guess
    std::uint64_t xyOffset2;       // guess
    std::uint64_t xyOffset2Addr;   // guess
    std::uint64_t scissor1;        // guess
    std::uint64_t scissor1Addr;    // guess
    std::uint64_t scissor2;        // guess
    std::uint64_t scissor2Addr;    // guess
    std::uint64_t dthe;            // guess
    std::uint64_t dtheAddr;        // guess
    std::uint64_t prmodecont;      // guess
    std::uint64_t prmodecontAddr;  // guess
    std::uint32_t endDmaTagLo;     // guess
    std::uint32_t endDmaTagHi;     // guess
    std::uint32_t endVifNop;       // guess
    std::uint32_t endVifFlush;     // guess
    std::uint64_t clearDmaTag;  // guess
    std::uint32_t clearVifNop;  // guess
    std::uint32_t clearVifDirect;        // guess
    std::uint64_t clearGifTag;           // guess
    std::uint64_t clearGifTagRegs;       // guess
    std::uint64_t clearTest;             // guess
    std::uint64_t clearTestAddr;         // guess
    std::uint64_t clearPrim;             // guess
    std::uint64_t clearPrimAddr;         // guess
    std::uint64_t clearRgbaq;            // guess
    std::uint64_t clearRgbaqAddr;        // guess
    std::uint64_t clearXyz2Lo;           // guess
    std::uint64_t clearXyz2LoAddr;       // guess
    std::uint64_t clearXyz2Hi;           // guess
    std::uint64_t clearXyz2HiAddr;       // guess
    std::uint64_t clearTestRestore;      // guess
    std::uint64_t clearTestRestoreAddr;  // guess
    std::uint32_t clearEndDmaTagLo;      // guess
    std::uint32_t clearEndDmaTagHi;      // guess
    std::uint32_t clearEndVifNop;        // guess
    std::uint32_t clearVifFlush;  // guess
    std::int32_t frameWord;       // guess
    std::int32_t zbufWord;        // guess
    std::uint16_t width;          // guess
    std::uint16_t height;         // guess
    std::uint8_t clearR;          // guess
    std::uint8_t clearG;          // guess
    std::uint8_t clearB;          // guess
    std::uint8_t clearA;          // guess
    union {
        std::int64_t flags;  // guess
        struct {
            std::int32_t flagsLo;  // guess
            std::int32_t viewX;    // guess
        };
    };
    std::int32_t viewY;     // guess
    std::int32_t viewW;     // guess
    std::int32_t viewH;     // guess
    std::int32_t ownerObj;  // guess
    std::uint8_t pad188[0x8];
};
static_assert(offsetof(IosDC, dmaTag) == 0x0);
static_assert(offsetof(IosDC, vifFlush) == 0x8);
static_assert(offsetof(IosDC, vifDirect) == 0xC);
static_assert(offsetof(IosDC, gifTag) == 0x10);
static_assert(offsetof(IosDC, gifTagRegs) == 0x18);
static_assert(offsetof(IosDC, frame1) == 0x20);
static_assert(offsetof(IosDC, frame1Addr) == 0x28);
static_assert(offsetof(IosDC, frame2) == 0x30);
static_assert(offsetof(IosDC, frame2Addr) == 0x38);
static_assert(offsetof(IosDC, zbuf1) == 0x40);
static_assert(offsetof(IosDC, zbuf1Addr) == 0x48);
static_assert(offsetof(IosDC, zbuf2) == 0x50);
static_assert(offsetof(IosDC, zbuf2Addr) == 0x58);
static_assert(offsetof(IosDC, xyOffset1) == 0x60);
static_assert(offsetof(IosDC, xyOffset1Addr) == 0x68);
static_assert(offsetof(IosDC, xyOffset2) == 0x70);
static_assert(offsetof(IosDC, xyOffset2Addr) == 0x78);
static_assert(offsetof(IosDC, scissor1) == 0x80);
static_assert(offsetof(IosDC, scissor1Addr) == 0x88);
static_assert(offsetof(IosDC, scissor2) == 0x90);
static_assert(offsetof(IosDC, scissor2Addr) == 0x98);
static_assert(offsetof(IosDC, dthe) == 0xA0);
static_assert(offsetof(IosDC, dtheAddr) == 0xA8);
static_assert(offsetof(IosDC, prmodecont) == 0xB0);
static_assert(offsetof(IosDC, prmodecontAddr) == 0xB8);
static_assert(offsetof(IosDC, endDmaTagLo) == 0xC0);
static_assert(offsetof(IosDC, endDmaTagHi) == 0xC4);
static_assert(offsetof(IosDC, endVifNop) == 0xC8);
static_assert(offsetof(IosDC, endVifFlush) == 0xCC);
static_assert(offsetof(IosDC, clearDmaTag) == 0xD0);
static_assert(offsetof(IosDC, clearVifNop) == 0xD8);
static_assert(offsetof(IosDC, clearVifDirect) == 0xDC);
static_assert(offsetof(IosDC, clearGifTag) == 0xE0);
static_assert(offsetof(IosDC, clearGifTagRegs) == 0xE8);
static_assert(offsetof(IosDC, clearTest) == 0xF0);
static_assert(offsetof(IosDC, clearTestAddr) == 0xF8);
static_assert(offsetof(IosDC, clearPrim) == 0x100);
static_assert(offsetof(IosDC, clearPrimAddr) == 0x108);
static_assert(offsetof(IosDC, clearRgbaq) == 0x110);
static_assert(offsetof(IosDC, clearRgbaqAddr) == 0x118);
static_assert(offsetof(IosDC, clearXyz2Lo) == 0x120);
static_assert(offsetof(IosDC, clearXyz2LoAddr) == 0x128);
static_assert(offsetof(IosDC, clearXyz2Hi) == 0x130);
static_assert(offsetof(IosDC, clearXyz2HiAddr) == 0x138);
static_assert(offsetof(IosDC, clearTestRestore) == 0x140);
static_assert(offsetof(IosDC, clearTestRestoreAddr) == 0x148);
static_assert(offsetof(IosDC, clearEndDmaTagLo) == 0x150);
static_assert(offsetof(IosDC, clearEndDmaTagHi) == 0x154);
static_assert(offsetof(IosDC, clearEndVifNop) == 0x158);
static_assert(offsetof(IosDC, clearVifFlush) == 0x15C);
static_assert(offsetof(IosDC, frameWord) == 0x160);
static_assert(offsetof(IosDC, zbufWord) == 0x164);
static_assert(offsetof(IosDC, width) == 0x168);
static_assert(offsetof(IosDC, height) == 0x16A);
static_assert(offsetof(IosDC, clearR) == 0x16C);
static_assert(offsetof(IosDC, clearG) == 0x16D);
static_assert(offsetof(IosDC, clearB) == 0x16E);
static_assert(offsetof(IosDC, clearA) == 0x16F);
static_assert(offsetof(IosDC, flags) == 0x170);
static_assert(offsetof(IosDC, flagsLo) == 0x170);
static_assert(offsetof(IosDC, viewX) == 0x174);
static_assert(offsetof(IosDC, viewY) == 0x178);
static_assert(offsetof(IosDC, viewW) == 0x17C);
static_assert(offsetof(IosDC, viewH) == 0x180);
static_assert(offsetof(IosDC, ownerObj) == 0x184);
static_assert(offsetof(IosDC, pad188) == 0x188);
static_assert(sizeof(IosDC) == 0x190);

// The object iosCreateDC creates (type 31, base size 36): the header, then the IosDC array and its count.
struct IosDCObj {
    std::uint8_t pad00[0x1C];
    std::uint32_t dcArray;  // guess
    std::int32_t dcCount;   // guess
};
static_assert(offsetof(IosDCObj, pad00) == 0x00);
static_assert(offsetof(IosDCObj, dcArray) == 0x1C);
static_assert(offsetof(IosDCObj, dcCount) == 0x20);
static_assert(sizeof(IosDCObj) == 0x24);

}  // namespace kernel
