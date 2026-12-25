#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The gaze control work, SCRDataCtrlWork + 0x3CC0 (initGazeCtrlWork, RETAIL GAMECORE 0x40208520). Field names
// are the retail setters' (set<Field>GazeCtrlWork). +0x34 is the two-way link initGazeCtrlWork and
// setObjGazeCtrlWork hand InitTwoWayLink / AddTwoWayLinkNext; +0x40 is set to 1 while it is linked.
struct GazeCtrlWork {
    std::uint32_t exec;
    std::uint32_t viewJudge;
    float nextDist;
    std::uint32_t birdMode;
    float gazeCoff;
    std::uint32_t validPos;
    std::uint8_t pad18[0x8];
    float pos[4];
    std::uint32_t obj;
    std::uint8_t link34[0xC];
    std::uint32_t linked;  // guess
};
static_assert(offsetof(GazeCtrlWork, exec) == 0x00);
static_assert(offsetof(GazeCtrlWork, viewJudge) == 0x04);
static_assert(offsetof(GazeCtrlWork, nextDist) == 0x08);
static_assert(offsetof(GazeCtrlWork, birdMode) == 0x0C);
static_assert(offsetof(GazeCtrlWork, gazeCoff) == 0x10);
static_assert(offsetof(GazeCtrlWork, validPos) == 0x14);
static_assert(offsetof(GazeCtrlWork, pad18) == 0x18);
static_assert(offsetof(GazeCtrlWork, pos) == 0x20);
static_assert(offsetof(GazeCtrlWork, obj) == 0x30);
static_assert(offsetof(GazeCtrlWork, link34) == 0x34);
static_assert(offsetof(GazeCtrlWork, linked) == 0x40);

}  // namespace gamecore
