#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// A texture object: buildTextureClutRecord allocates from its partition and reads its NtoHeader.
struct TexObject {
    std::uint32_t partition;  // guess
    std::uint8_t pad04[0x1C];
    std::uint32_t ntoHeader;  // guess
    std::uint8_t pad24[0x4];
    std::uint32_t word28;  // modelDisplayListInit stores it in NmoGroup::texture
};
static_assert(offsetof(TexObject, partition) == 0x0);
static_assert(offsetof(TexObject, ntoHeader) == 0x20);
static_assert(offsetof(TexObject, word28) == 0x28);

enum GsPsm : std::uint32_t {
    kGsPsmCt32 = 0x00,
    kGsPsmCt24 = 0x01,
    kGsPsmCt16 = 0x02,
    kGsPsmCt16S = 0x0A,
    kGsPsmT8 = 0x13,
    kGsPsmT4 = 0x14,
    kGsPsmT8H = 0x1B,
    kGsPsmT4HL = 0x24,
    kGsPsmT4HH = 0x2C,
};

// texClutScrollOne's scroll parameters, NtoHeader +0x20; the film burn effect passes that address.
// updateTexturePaletteAnimation drives the STROW waves from the first 0x40 bytes. +0x10, +0x14, +0x48 and +0x4C
// are also read as halfwords.
struct TexClutScrollParam {
    float phaseOffset;         // guess
    float phaseScale;          // guess
    std::int32_t scrollStepX;  // guess
    std::int32_t scrollStepY;  // guess
    union {
        std::int32_t waveBaseX;            // guess
        std::uint16_t waveBaseXHalves[2];  // guess
    };
    union {
        std::int32_t waveBaseY;            // guess
        std::uint16_t waveBaseYHalves[2];  // guess
    };
    std::int32_t baseSwingX;   // guess
    std::int32_t baseSwingY;   // guess
    float baseSwingPeriodX;    // guess
    float baseSwingPeriodY;    // guess
    float wavePeriodX;         // guess
    float wavePeriodY;         // guess
    float periodSwingX;        // guess
    float periodSwingY;        // guess
    float periodSwingPeriodX;  // guess
    float periodSwingPeriodY;  // guess
    std::uint32_t windowEndA;  // guess
    std::uint32_t windowEndB;  // guess
    union {
        std::int32_t period;            // guess
        std::uint16_t periodHalves[2];  // guess
    };
    union {
        std::int32_t indexStep;            // guess
        std::uint16_t indexStepHalves[2];  // guess
    };
    std::int32_t blend;  // guess
};
static_assert(offsetof(TexClutScrollParam, phaseOffset) == 0x0);
static_assert(offsetof(TexClutScrollParam, phaseScale) == 0x4);
static_assert(offsetof(TexClutScrollParam, scrollStepX) == 0x8);
static_assert(offsetof(TexClutScrollParam, scrollStepY) == 0xC);
static_assert(offsetof(TexClutScrollParam, waveBaseX) == 0x10);
static_assert(offsetof(TexClutScrollParam, waveBaseXHalves) == 0x10);
static_assert(offsetof(TexClutScrollParam, waveBaseY) == 0x14);
static_assert(offsetof(TexClutScrollParam, waveBaseYHalves) == 0x14);
static_assert(offsetof(TexClutScrollParam, baseSwingX) == 0x18);
static_assert(offsetof(TexClutScrollParam, baseSwingY) == 0x1C);
static_assert(offsetof(TexClutScrollParam, baseSwingPeriodX) == 0x20);
static_assert(offsetof(TexClutScrollParam, baseSwingPeriodY) == 0x24);
static_assert(offsetof(TexClutScrollParam, wavePeriodX) == 0x28);
static_assert(offsetof(TexClutScrollParam, wavePeriodY) == 0x2C);
static_assert(offsetof(TexClutScrollParam, periodSwingX) == 0x30);
static_assert(offsetof(TexClutScrollParam, periodSwingY) == 0x34);
static_assert(offsetof(TexClutScrollParam, periodSwingPeriodX) == 0x38);
static_assert(offsetof(TexClutScrollParam, periodSwingPeriodY) == 0x3C);
static_assert(offsetof(TexClutScrollParam, windowEndA) == 0x40);
static_assert(offsetof(TexClutScrollParam, windowEndB) == 0x44);
static_assert(offsetof(TexClutScrollParam, period) == 0x48);
static_assert(offsetof(TexClutScrollParam, periodHalves) == 0x48);
static_assert(offsetof(TexClutScrollParam, indexStep) == 0x4C);
static_assert(offsetof(TexClutScrollParam, indexStepHalves) == 0x4C);
static_assert(offsetof(TexClutScrollParam, blend) == 0x50);
static_assert(sizeof(TexClutScrollParam) == 0x54);

// The loaded NTO image: clutRecord is the TexClutRecord, pixelOffset and clutOffset offsets from this header
// (pixels, CLUT then the name), format the packed format; two readers load its top half / top byte alone. +0x74..+0x94 are the GS
// TEX0 / TEX1 / TEST fields texTransResolve packs into the register packet.
struct NtoHeader {
    std::uint8_t pad00[0xC];
    std::uint32_t clutRecord;  // guess
    std::uint8_t pad10[0x4];
    std::uint32_t pixelOffset;  // guess
    std::int32_t clutOffset;    // guess
    union {
        std::uint32_t format;  // guess
        struct {
            std::uint16_t pad1C;
            std::uint16_t log2WidthBits;  // low nibble: log2 of the width (format bits 16..19)  // guess
        };
        struct {
            std::uint8_t pad1C_1E[0x3];
            std::uint8_t swizzledLevels;  // one bit per mip level (format bits 24..31)  // guess
        };
    };
    TexClutScrollParam scroll;  // guess
    std::int32_t mmag;          // guess
    std::int32_t mmin;          // guess
    std::uint32_t tfx;          // guess
    std::uint32_t alphaTest;    // guess
    std::uint32_t alphaRef;     // guess
    std::uint32_t alphaFail;    // guess
    std::int32_t zTestAlways;   // guess
    std::int32_t lodK;          // guess
    std::int32_t lodL;          // guess
    std::uint8_t pad98[0x4];
    float animTime;  // updateTexturePaletteAnimation's frame clock  // guess
};
static_assert(offsetof(NtoHeader, clutRecord) == 0xC);
static_assert(offsetof(NtoHeader, pixelOffset) == 0x14);
static_assert(offsetof(NtoHeader, clutOffset) == 0x18);
static_assert(offsetof(NtoHeader, format) == 0x1C);
static_assert(offsetof(NtoHeader, log2WidthBits) == 0x1E);
static_assert(offsetof(NtoHeader, swizzledLevels) == 0x1F);
static_assert(offsetof(NtoHeader, scroll) == 0x20);
static_assert(offsetof(NtoHeader, mmag) == 0x74);
static_assert(offsetof(NtoHeader, mmin) == 0x78);
static_assert(offsetof(NtoHeader, tfx) == 0x7C);
static_assert(offsetof(NtoHeader, alphaTest) == 0x80);
static_assert(offsetof(NtoHeader, alphaRef) == 0x84);
static_assert(offsetof(NtoHeader, alphaFail) == 0x88);
static_assert(offsetof(NtoHeader, zTestAlways) == 0x8C);
static_assert(offsetof(NtoHeader, lodK) == 0x90);
static_assert(offsetof(NtoHeader, lodL) == 0x94);
static_assert(offsetof(NtoHeader, animTime) == 0x9C);

// NtoHeader::format: PSM 0..5, CLUT PSM 6..11, mip levels 12..15, log2 width 16..19 (log2WidthBits' low nibble),
// log2 height 20..23.
inline constexpr int kNtoFormatPsmMask = 0x3F;
inline constexpr int kNtoFormatClutPsmShift = 6;
inline constexpr int kNtoFormatClutPsmMask = 0x3F;
inline constexpr int kNtoFormatMipLevelsShift = 12;
inline constexpr int kNtoFormatMipLevelsMask = 0xF;
inline constexpr int kNtoFormatLog2WidthShift = 16;
inline constexpr int kNtoFormatLog2HeightShift = 20;
inline constexpr int kNtoFormatLog2SizeMask = 0xF;

// The node at TexClutRecord +0x30, linked from texObjListHead through prev / next.
struct TexListNode {
    std::uint32_t unused_linked;  // 1 from texInitialize, 0 after texDelete; never read
    std::uint32_t clutRecord;     // guess
    std::uint32_t prev;           // guess
    std::uint32_t next;           // guess
};
static_assert(offsetof(TexListNode, unused_linked) == 0x0);
static_assert(offsetof(TexListNode, clutRecord) == 0x4);
static_assert(offsetof(TexListNode, prev) == 0x8);
static_assert(offsetof(TexListNode, next) == 0xC);
static_assert(sizeof(TexListNode) == 0x10);

// buildTextureClutRecord: iosMallocAlign of 0x4C. regPacket is one register-packet word per context; strowX/Y go to
// the packet's VIF STROW, scrollIndex/scrollPhase are texClutScrollOne's palette index and phase accumulator.
struct TexClutRecord {
    std::uint16_t strowX;          // guess
    std::uint16_t unused_02;       // written, never read
    std::uint16_t strowY;          // guess
    std::uint16_t unused_06;       // written, never read
    std::uint16_t scrollIndex;     // guess
    std::uint16_t scrollPhase;     // guess
    std::uint32_t clutPixels;      // guess
    std::uint32_t regPacket[2];    // guess
    std::uint32_t texVram;         // guess
    std::uint32_t clutVram;        // guess
    std::int32_t scaleLod;         // guess
    std::int32_t pendingRequests;  // guess
    std::uint32_t texObject;       // guess
    std::uint8_t pad2C[0x4];
    TexListNode node30;
    std::uint32_t clutBuffers[3];  // guess
};
static_assert(offsetof(TexClutRecord, strowX) == 0x0);
static_assert(offsetof(TexClutRecord, unused_02) == 0x2);
static_assert(offsetof(TexClutRecord, strowY) == 0x4);
static_assert(offsetof(TexClutRecord, unused_06) == 0x6);
static_assert(offsetof(TexClutRecord, scrollIndex) == 0x8);
static_assert(offsetof(TexClutRecord, scrollPhase) == 0xA);
static_assert(offsetof(TexClutRecord, clutPixels) == 0xC);
static_assert(offsetof(TexClutRecord, regPacket) == 0x10);
static_assert(offsetof(TexClutRecord, texVram) == 0x18);
static_assert(offsetof(TexClutRecord, clutVram) == 0x1C);
static_assert(offsetof(TexClutRecord, scaleLod) == 0x20);
static_assert(offsetof(TexClutRecord, pendingRequests) == 0x24);
static_assert(offsetof(TexClutRecord, texObject) == 0x28);
static_assert(offsetof(TexClutRecord, node30) == 0x30);
static_assert(offsetof(TexClutRecord, clutBuffers) == 0x40);
static_assert(sizeof(TexClutRecord) == 0x4C);

// TexClutRecord::strowX/strowY: the scroll offset in 1/4096 of the texture; every writer wraps it to 12 bits.
inline constexpr std::uint32_t kTexClutScrollWrapMask = 0xfffu;

// The sheet data loadCdNtoFile hands texInitialize as a1; only these two words are touched.
struct NtoSheetData {
    std::uint8_t pad00[0xC];
    std::uint32_t texObj;     // guess
    std::uint32_t loadCount;  // guess
};
static_assert(offsetof(NtoSheetData, texObj) == 0xC);
static_assert(offsetof(NtoSheetData, loadCount) == 0x10);

}  // namespace manager
