#pragma once

#include <cstddef>
#include <cstdint>

// A record of the savepoint sheet (_SavePoint, SH_SavePointDEFAULT), stride 0x44. The positions are in the
// area frame YattsukeGetSeamlessAreaCenter returns for areaId, x and z negated.
namespace gamecore {

struct SavePoint {
    std::int8_t areaId;   // guess
    std::int8_t placeId;  // guess
    std::uint8_t pad02[0x1];
    std::int8_t showMarker;  // guess
    std::uint32_t gameFlag;  // guess
    float markerPos[3];      // guess
    float playerPos[3];      // guess
    float playerRotY;        // guess
    float secondPos[3];      // guess
    float secondRotY;        // guess
    float horsePos[3];       // guess
    float horseRotY;         // guess
};
static_assert(offsetof(SavePoint, areaId) == 0x0);
static_assert(offsetof(SavePoint, placeId) == 0x1);
static_assert(offsetof(SavePoint, showMarker) == 0x3);
static_assert(offsetof(SavePoint, gameFlag) == 0x4);
static_assert(offsetof(SavePoint, markerPos) == 0x8);
static_assert(offsetof(SavePoint, playerPos) == 0x14);
static_assert(offsetof(SavePoint, playerRotY) == 0x20);
static_assert(offsetof(SavePoint, secondPos) == 0x24);
static_assert(offsetof(SavePoint, secondRotY) == 0x30);
static_assert(offsetof(SavePoint, horsePos) == 0x34);
static_assert(offsetof(SavePoint, horseRotY) == 0x40);
static_assert(sizeof(SavePoint) == 0x44);

}  // namespace gamecore
