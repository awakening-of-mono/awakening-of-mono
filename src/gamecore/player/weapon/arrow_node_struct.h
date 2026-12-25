#pragma once

#include <cstddef>
#include <cstdint>
#include "../../../kernel/memory/ps2_field_backend.h"
#include "../../../manager/geometry/geometry_pointer_struct.h"

namespace gamecore {

enum ArrowKind : std::int32_t {  // guess
    kArrowKindBow = 4,           // guess
    kArrowKindHarpoon = 5,       // guess
    kArrowKindSoundBow = 6,      // guess
    kArrowKindBombBow = 7,       // guess
};

enum ArrowNodeState : std::int16_t {  // guess
    kArrowStateFlight = 0,            // guess
    kArrowStateRebound = 1,           // guess
    kArrowStateStuck = 2,             // guess
    kArrowStateBombHit = 4,           // an explosive arrow that hit (arrowListStateMachine); freed after 30 s
    kArrowStateHarpoonStuck = 5,      // guess
    kArrowStateFloating = 6,          // guess
    kArrowStateFalling = 8,           // guess
    kArrowStateRelease = 9,           // guess
};

// arrowManagerInit: 25 nodes, stride 208, linked at +0xC0.
struct ArrowNode {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    float rotQuat[4];       // guess
    float hitLocalQuat[4];  // guess
    float hitGeoQuat[4];    // guess; falling turns it into the per-frame spin
    float velocity[4];      // guess
    float age;              // guess
    float straightTime;     // guess
    std::int32_t kind;      // guess
    std::int32_t hitKind;   // guess
    ::manager::GeometryPointer geometryPointer;
    std::uint32_t lws;
    std::uint32_t layoutObj;
    float stateTime;             // guess
    std::uint32_t lwsEnded;      // guess
    std::int16_t state;          // guess
    std::int16_t unused_A2;      // written, never read
    std::int16_t dropping;       // guess
    std::int16_t inWater;        // guess
    std::int16_t waterEffectOn;  // guess
    std::int16_t trailDisp;      // guess
    std::uint32_t fallSpinning;  // guess
    float powerRatio;            // guess
    float waterSurfaceY;         // guess
    float floatStartY;           // guess
    float floatTurnSpeed;        // guess
    Ptr32<ArrowNode> next;       // guess
    std::uint8_t padC4[0xC];
};
static_assert(offsetof(ArrowNode, rotQuat) == 0x00);
static_assert(offsetof(ArrowNode, hitLocalQuat) == 0x10);
static_assert(offsetof(ArrowNode, hitGeoQuat) == 0x20);
static_assert(offsetof(ArrowNode, velocity) == 0x30);
static_assert(offsetof(ArrowNode, age) == 0x40);
static_assert(offsetof(ArrowNode, straightTime) == 0x44);
static_assert(offsetof(ArrowNode, kind) == 0x48);
static_assert(offsetof(ArrowNode, hitKind) == 0x4C);
static_assert(offsetof(ArrowNode, geometryPointer) == 0x50);
static_assert(offsetof(ArrowNode, lws) == 0x90);
static_assert(offsetof(ArrowNode, layoutObj) == 0x94);
static_assert(offsetof(ArrowNode, stateTime) == 0x98);
static_assert(offsetof(ArrowNode, lwsEnded) == 0x9C);
static_assert(offsetof(ArrowNode, state) == 0xA0);
static_assert(offsetof(ArrowNode, unused_A2) == 0xA2);
static_assert(offsetof(ArrowNode, dropping) == 0xA4);
static_assert(offsetof(ArrowNode, inWater) == 0xA6);
static_assert(offsetof(ArrowNode, waterEffectOn) == 0xA8);
static_assert(offsetof(ArrowNode, trailDisp) == 0xAA);
static_assert(offsetof(ArrowNode, fallSpinning) == 0xAC);
static_assert(offsetof(ArrowNode, powerRatio) == 0xB0);
static_assert(offsetof(ArrowNode, waterSurfaceY) == 0xB4);
static_assert(offsetof(ArrowNode, floatStartY) == 0xB8);
static_assert(offsetof(ArrowNode, floatTurnSpeed) == 0xBC);
static_assert(offsetof(ArrowNode, next) == 0xC0);
static_assert(offsetof(ArrowNode, padC4) == 0xC4);
static_assert(sizeof(ArrowNode) == 0xD0);

// The active list sits right after the 25 nodes, the free list after it: count, head, tail.
struct ArrowNodeList {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    std::uint32_t count;    // guess
    Ptr32<ArrowNode> head;  // guess
    Ptr32<ArrowNode> tail;  // guess
};
static_assert(offsetof(ArrowNodeList, count) == 0x0);
static_assert(offsetof(ArrowNodeList, head) == 0x4);
static_assert(offsetof(ArrowNodeList, tail) == 0x8);
static_assert(sizeof(ArrowNodeList) == 0xC);

}  // namespace gamecore

inline ::gamecore::ArrowNodeList* arrowActiveList() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::ArrowNodeList>(cell::gamecore::arrowActiveList);
}

inline ::gamecore::ArrowNodeList* arrowFreeList() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::ArrowNodeList>(cell::gamecore::arrowFreeList);
}
