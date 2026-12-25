#pragma once

#include <cstddef>
#include <cstdint>

// The work and records playLwsFromWorkRecords walks.
namespace gamecore {

// One record, 52 bytes apart (`rec += 52`). ownerRef, nodeRef, spawnRef, lwsRef and cameraLwsRef are packed
// references or node specs whose field address the routine passes on.
struct PlayLwsEntry {            // guess
    std::uint32_t unused_00;     // loaded, never read
    std::uint32_t ownerRef;      // guess
    std::uint32_t nodeRef;       // guess
    float offsetX;               // guess
    float offsetY;               // guess
    float offsetZ;               // guess
    float spawnFrame;            // guess
    float deleteFrame;           // guess
    std::uint32_t spawnRef;      // guess
    float lwsFrame;              // guess
    std::uint32_t lwsRef;        // guess
    float cameraLwsFrame;        // guess
    std::uint32_t cameraLwsRef;  // guess
};
static_assert(offsetof(PlayLwsEntry, ownerRef) == 0x04);
static_assert(offsetof(PlayLwsEntry, nodeRef) == 0x08);
static_assert(offsetof(PlayLwsEntry, offsetX) == 0x0C);
static_assert(offsetof(PlayLwsEntry, offsetY) == 0x10);
static_assert(offsetof(PlayLwsEntry, offsetZ) == 0x14);
static_assert(offsetof(PlayLwsEntry, spawnFrame) == 0x18);
static_assert(offsetof(PlayLwsEntry, deleteFrame) == 0x1C);
static_assert(offsetof(PlayLwsEntry, lwsFrame) == 0x24);
static_assert(offsetof(PlayLwsEntry, lwsRef) == 0x28);
static_assert(offsetof(PlayLwsEntry, cameraLwsFrame) == 0x2C);
static_assert(offsetof(PlayLwsEntry, cameraLwsRef) == 0x30);
static_assert(sizeof(PlayLwsEntry) == 0x34);

struct PlayLwsWork {
    std::uint8_t pad00[0x8];
    std::int32_t recordCount;  // guess
    std::int32_t records;      // guess
    std::uint8_t pad10[0x4];
    std::int32_t owner;  // guess
    float curFrame;      // guess
    float prevFrame;     // guess
    std::uint8_t pad20[0x3C];
    std::int32_t spawnedObjs;  // guess
};
static_assert(offsetof(PlayLwsWork, recordCount) == 0x08);
static_assert(offsetof(PlayLwsWork, records) == 0x0C);
static_assert(offsetof(PlayLwsWork, owner) == 0x14);
static_assert(offsetof(PlayLwsWork, curFrame) == 0x18);
static_assert(offsetof(PlayLwsWork, prevFrame) == 0x1C);
static_assert(offsetof(PlayLwsWork, spawnedObjs) == 0x5C);

}  // namespace gamecore
