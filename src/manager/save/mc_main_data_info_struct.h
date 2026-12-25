#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// One of mcManager's two request slots (mcCommand, 0x30 apart: mcGetInfo steps 12 words); +0 is the
// command type, +0x2C the result.
struct McReq {
    std::int32_t command;     // guess
    std::int32_t port;        // guess
    std::int32_t slot;        // guess
    std::uint32_t fileName;   // guess
    std::uint32_t omakeData;  // guess
    std::int32_t dataSlot;    // guess
    std::uint32_t fileSize;   // guess
    std::uint8_t pad1C[0xC];
    std::uint32_t mainDataInfo;  // guess
    std::int32_t result;         // guess
};
static_assert(offsetof(McReq, command) == 0x00);
static_assert(offsetof(McReq, port) == 0x04);
static_assert(offsetof(McReq, slot) == 0x08);
static_assert(offsetof(McReq, fileName) == 0x0C);
static_assert(offsetof(McReq, omakeData) == 0x10);
static_assert(offsetof(McReq, dataSlot) == 0x14);
static_assert(offsetof(McReq, fileSize) == 0x18);
static_assert(offsetof(McReq, pad1C) == 0x1C);
static_assert(offsetof(McReq, mainDataInfo) == 0x28);
static_assert(offsetof(McReq, result) == 0x2C);
static_assert(sizeof(McReq) == 0x30);

// The block at the cell mcWorkBuffer handed to the save and load handlers: the file name, then what mcWrite and
// mcRead use (port, slot, reserved size, file offset, bytes used).
struct McWork {           // guess
    char fileName[0x20];  // guess
    std::int32_t port;    // guess
    std::int32_t slot;    // guess
    std::int32_t reserveSize;
    std::int32_t fileOffset;  // guess
    std::int32_t usedSize;    // guess
};
static_assert(offsetof(McWork, fileName) == 0x00);
static_assert(offsetof(McWork, port) == 0x20);
static_assert(offsetof(McWork, slot) == 0x24);
static_assert(offsetof(McWork, reserveSize) == 0x28);
static_assert(offsetof(McWork, fileOffset) == 0x2C);
static_assert(offsetof(McWork, usedSize) == 0x30);

// One entry of the table iosMcGetDir fills, 56 apart (mc_backend.h writes the host copy).
struct McDirEntry {  // guess
    std::uint8_t pad00[0x10];
    std::int32_t fileSize;  // guess
    std::uint8_t pad14[0x4];
    char name[0x20];  // guess
};
static_assert(offsetof(McDirEntry, pad00) == 0x00);
static_assert(offsetof(McDirEntry, fileSize) == 0x10);
static_assert(offsetof(McDirEntry, pad14) == 0x14);
static_assert(offsetof(McDirEntry, name) == 0x18);
static_assert(sizeof(McDirEntry) == 0x38);

// One 0x98-byte save record: the card header (file offset 0) and the slot records (0x800 + slot * 0x5800). The
// magic string is written in two moves (8 + 2 bytes), at +0x00 and again at +0x88.
struct McGameData {   // guess
    char magic[0xA];  // guess
    std::uint8_t pad0A[0x2];
    std::int32_t valid;     // guess
    std::int32_t lastSlot;  // guess
    std::uint8_t pad14[0x4];
    union {
        std::uint64_t omakeFlags;      // guess
        std::uint8_t omakeData[0x70];  // guess
    };
    char magicTail[0xA];  // guess
    std::uint8_t pad92[0x6];
};
static_assert(offsetof(McGameData, magic) == 0x00);
static_assert(offsetof(McGameData, pad0A) == 0x0A);
static_assert(offsetof(McGameData, valid) == 0x0C);
static_assert(offsetof(McGameData, lastSlot) == 0x10);
static_assert(offsetof(McGameData, pad14) == 0x14);
static_assert(offsetof(McGameData, omakeFlags) == 0x18);
static_assert(offsetof(McGameData, omakeData) == 0x18);
static_assert(offsetof(McGameData, magicTail) == 0x88);
static_assert(offsetof(McGameData, pad92) == 0x92);
static_assert(sizeof(McGameData) == 0x98);
// McGameData::omakeFlags as the header writer sets it and mcGetMainDataInfo / mcBootGetDisplayMode read it: bit 9 a
// game cleared, bits 10 and 11 the two time-attack completions, bit 12 displaymode() == 1, bits 13..15 the language.
inline constexpr std::uint64_t kMcOmakeGameClear = 0x200;
inline constexpr std::uint64_t kMcOmakeTimeAttack1 = 0x400;
inline constexpr std::uint64_t kMcOmakeTimeAttack2 = 0x800;
inline constexpr int kMcOmakeDisplayModeShift = 12;
inline constexpr int kMcOmakeLanguageShift = 13;
inline constexpr std::uint32_t kMcOmakeLanguageMask = 7u;

// What mcGetMainDataInfo fills through the request's +0x28 pointer: card state, the main file's directory entry, the
// header record and the ten slot records. No sizeof assert: nothing in the binary allocates it by its size.
struct McMainDataInfo {
    std::int32_t cardState;  // 1 usable, 2 too little free space for a new main file  // guess
    McDirEntry mcGetDir04;
    std::uint8_t pad3C[0x4];
    McGameData mcGameData40;
    McGameData mcGameDataD8[10];
};
static_assert(offsetof(McMainDataInfo, cardState) == 0x00);
static_assert(offsetof(McMainDataInfo, mcGetDir04) == 0x04);
static_assert(offsetof(McMainDataInfo, pad3C) == 0x3C);
static_assert(offsetof(McMainDataInfo, mcGameData40) == 0x40);
static_assert(offsetof(McMainDataInfo, mcGameDataD8) == 0xD8);
// McMainDataInfo::cardState as the mcGetMainDataInfo workers write it: 2 when the card's free clusters are fewer than a
// new main file needs, else 1.
enum McCardState : std::int32_t {
    kMcCardUsable = 1,
    kMcCardNoSpace = 2,
};

}  // namespace manager
