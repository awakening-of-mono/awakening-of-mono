#pragma once

#include <cstddef>
#include <cstdint>

// The finders write hitPos, plane and the finder entry's two words (ClipCollisionFinderFarPlaneWithKeep);
// getBossDBInfo copies six doublewords of it and sets the word after.
namespace manager {

struct CollisionFinderHit {      // guess
    float hitPos[4];             // guess
    float plane[4];              // guess
    std::int32_t collResult[2];  // guess
    std::uint8_t pad28[0x8];
};
static_assert(offsetof(CollisionFinderHit, hitPos) == 0x0);
static_assert(offsetof(CollisionFinderHit, plane) == 0x10);
static_assert(offsetof(CollisionFinderHit, collResult) == 0x20);
static_assert(offsetof(CollisionFinderHit, pad28) == 0x28);
static_assert(sizeof(CollisionFinderHit) == 0x30);

struct BossDBInfo {          // guess
    CollisionFinderHit hit;  // guess
    std::int32_t found;      // guess
};
static_assert(offsetof(BossDBInfo, hit) == 0x0);
static_assert(offsetof(BossDBInfo, found) == 0x30);

// The 0x88-byte result of charrootdyn_HslidecollisionCB and charrootdyn_slidecollisionCB.
struct HslideCollisionResult {   // guess
    float pos[4];                // guess
    float prevPos[4];            // guess
    std::int32_t collResult[2];  // guess
    std::uint8_t pad28[0x8];
    float plane[4];       // guess
    BossDBInfo bossInfo;  // guess
    std::uint8_t pad74[0xC];
    std::int32_t maxCollisionDepth;  // guess
    std::int32_t minCollisionDepth;  // guess
};
static_assert(offsetof(HslideCollisionResult, pos) == 0x0);
static_assert(offsetof(HslideCollisionResult, prevPos) == 0x10);
static_assert(offsetof(HslideCollisionResult, collResult) == 0x20);
static_assert(offsetof(HslideCollisionResult, pad28) == 0x28);
static_assert(offsetof(HslideCollisionResult, plane) == 0x30);
static_assert(offsetof(HslideCollisionResult, bossInfo) == 0x40);
static_assert(offsetof(HslideCollisionResult, pad74) == 0x74);
static_assert(offsetof(HslideCollisionResult, maxCollisionDepth) == 0x80);
static_assert(offsetof(HslideCollisionResult, minCollisionDepth) == 0x84);
static_assert(sizeof(HslideCollisionResult) == 0x88);

// SlideCollisionFinder4D's work record, filled by collisionSegmentBspTraverse.
struct SlideCollisionResult {    // guess
    float pos[4];                // guess
    float plane[4];              // guess
    std::int32_t collResult[2];  // guess
    std::uint8_t pad28[0x8];
    BossDBInfo bossInfo;  // guess
    std::uint8_t pad64[0xC];
    std::int32_t minCollisionDepth;  // guess
    std::int32_t maxCollisionDepth;  // guess
};
static_assert(offsetof(SlideCollisionResult, pos) == 0x0);
static_assert(offsetof(SlideCollisionResult, plane) == 0x10);
static_assert(offsetof(SlideCollisionResult, collResult) == 0x20);
static_assert(offsetof(SlideCollisionResult, pad28) == 0x28);
static_assert(offsetof(SlideCollisionResult, bossInfo) == 0x30);
static_assert(offsetof(SlideCollisionResult, pad64) == 0x64);
static_assert(offsetof(SlideCollisionResult, minCollisionDepth) == 0x70);
static_assert(offsetof(SlideCollisionResult, maxCollisionDepth) == 0x74);

}  // namespace manager
