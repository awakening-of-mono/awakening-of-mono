#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// Omake stat block, 0x70 bytes: gstatBootMcSetLastSaveOmakeStat copies 3 x 32 B plus a 16-byte ld/sd tail. The live
// block is the cell omakeStat, whose other bytes are cells of their own; the checkpoint image holds a copy.
struct OmakeStat {
    std::int8_t savedPlaceId;
    std::uint8_t pad01[0x13];
    std::int32_t savedGameTime;
    std::int32_t bossClearCnt;
    std::int32_t gameClearCnt;
    std::int32_t gameDataExistIcoData;
    std::int32_t gameHardMode;
    std::uint64_t savedClock;
    std::uint8_t pad30[0x40];
};

static_assert(offsetof(OmakeStat, savedPlaceId) == 0x00);
static_assert(offsetof(OmakeStat, savedGameTime) == 0x14);
static_assert(offsetof(OmakeStat, bossClearCnt) == 0x18);
static_assert(offsetof(OmakeStat, gameClearCnt) == 0x1C);
static_assert(offsetof(OmakeStat, gameDataExistIcoData) == 0x20);
static_assert(offsetof(OmakeStat, gameHardMode) == 0x24);
static_assert(offsetof(OmakeStat, savedClock) == 0x28);
static_assert(offsetof(OmakeStat, pad30) == 0x30);
static_assert(sizeof(OmakeStat) == 0x70);

// Bit 8 of OmakeStat's first doubleword: setClearGameHotStartFlag / getClearGameHotStartFlag.
inline constexpr int kOmakeStatHotStartShift = 8;

}  // namespace gamecore
