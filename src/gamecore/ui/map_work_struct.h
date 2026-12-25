#pragma once

#include <cstddef>
#include <cstdint>

// The map menu's work block: pauseMapRun's and loadMapRun's frame, sp+0..0x7F below the saved s0.
namespace gamecore {

struct MapWork {
    std::int32_t state;       // guess
    std::int32_t unused_04;   // only zeroed
    std::int32_t gameCancel;  // guess
    std::int32_t menuDone;    // guess
    std::int32_t postFlags;   // guess
    float fade;               // guess
    float zoom;               // guess
    std::int32_t zoomMode;    // guess
    float zoomSpeed;          // guess
    float zoomSpeedDecay;     // guess
    float posX;               // guess
    float posY;               // guess
    float posZ;               // guess
    float originX;            // guess
    float originY;            // guess
    float originZ;            // guess
    float scaleX;             // guess
    float scaleZ;             // guess
    float originScreenX;      // guess
    float originScreenY;      // guess
    float panX;               // guess
    float panY;               // guess
    std::int32_t drawLayer;   // guess
    float texAnimTime;        // guess
    std::uint32_t mops[6];    // guess
    std::uint8_t pad78[0x8];
};
static_assert(offsetof(MapWork, state) == 0x00);
static_assert(offsetof(MapWork, unused_04) == 0x04);
static_assert(offsetof(MapWork, gameCancel) == 0x08);
static_assert(offsetof(MapWork, menuDone) == 0x0C);
static_assert(offsetof(MapWork, postFlags) == 0x10);
static_assert(offsetof(MapWork, fade) == 0x14);
static_assert(offsetof(MapWork, zoom) == 0x18);
static_assert(offsetof(MapWork, zoomMode) == 0x1C);
static_assert(offsetof(MapWork, zoomSpeed) == 0x20);
static_assert(offsetof(MapWork, zoomSpeedDecay) == 0x24);
static_assert(offsetof(MapWork, posX) == 0x28);
static_assert(offsetof(MapWork, posY) == 0x2C);
static_assert(offsetof(MapWork, posZ) == 0x30);
static_assert(offsetof(MapWork, originX) == 0x34);
static_assert(offsetof(MapWork, originY) == 0x38);
static_assert(offsetof(MapWork, originZ) == 0x3C);
static_assert(offsetof(MapWork, scaleX) == 0x40);
static_assert(offsetof(MapWork, scaleZ) == 0x44);
static_assert(offsetof(MapWork, originScreenX) == 0x48);
static_assert(offsetof(MapWork, originScreenY) == 0x4C);
static_assert(offsetof(MapWork, panX) == 0x50);
static_assert(offsetof(MapWork, panY) == 0x54);
static_assert(offsetof(MapWork, drawLayer) == 0x58);
static_assert(offsetof(MapWork, texAnimTime) == 0x5C);
static_assert(offsetof(MapWork, mops) == 0x60);
static_assert(sizeof(MapWork) == 0x80);

// One record of the sprite-log ring the trail is drawn from (cell::gamecore::sprLogWork), 8 apart.
struct SprLogWorkEntry {  // guess
    std::int16_t posX;    // guess
    std::int16_t posY;    // guess
    std::int16_t posZ;    // guess
    std::uint16_t flags;  // guess
};
static_assert(offsetof(SprLogWorkEntry, posX) == 0x0);
static_assert(offsetof(SprLogWorkEntry, posY) == 0x2);
static_assert(offsetof(SprLogWorkEntry, posZ) == 0x4);
// SprLogWorkEntry::flags bit 0: animateSplinePath ends the trail line strip after this point and starts a new one.
inline constexpr std::uint16_t kSprLogTrailBreak = 0x1u;
static_assert(offsetof(SprLogWorkEntry, flags) == 0x6);
static_assert(sizeof(SprLogWorkEntry) == 0x8);

}  // namespace gamecore
