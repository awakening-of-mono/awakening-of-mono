#pragma once

#include <cstddef>
#include <cstdint>

// The IK work of the long-body kinds (narga, snakeC, unagi): getWormIKWork = (work + 0x41B3) & ~0xF (RETAIL).
namespace gamecore {

// ReflectIK_initWormDynamics fills +0x00..+0x40; initWormIKWork steps 0x50 per node.
struct WormIKNode {
    float unused_00[4];  // written, never read
    float pos[4];  // guess
    float unused_20[4];  // only zeroed
    float unused_30[4];  // written, never read
    float limit;  // setWormIKNodeLimit
    std::uint8_t pad44[0x0C];
};
static_assert(offsetof(WormIKNode, unused_00) == 0x00);
static_assert(offsetof(WormIKNode, pos) == 0x10);
static_assert(offsetof(WormIKNode, unused_20) == 0x20);
static_assert(offsetof(WormIKNode, unused_30) == 0x30);
static_assert(offsetof(WormIKNode, limit) == 0x40);
static_assert(sizeof(WormIKNode) == 0x50);

struct WormIKFallState {  // guess
    float settleY;        // guess
    float bounceAccel;    // guess
    float unused_08;      // written, never read
    float yStep;               // guess
    float yVelocity;           // guess
    float bounceDamp;          // guess
    std::int32_t bouncesLeft;  // guess
};
static_assert(offsetof(WormIKFallState, settleY) == 0x00);
static_assert(offsetof(WormIKFallState, bounceAccel) == 0x04);
static_assert(offsetof(WormIKFallState, unused_08) == 0x08);
static_assert(offsetof(WormIKFallState, yStep) == 0x0C);
static_assert(offsetof(WormIKFallState, yVelocity) == 0x10);
static_assert(offsetof(WormIKFallState, bounceDamp) == 0x14);
static_assert(offsetof(WormIKFallState, bouncesLeft) == 0x18);
static_assert(sizeof(WormIKFallState) == 0x1C);

struct WormIKRingEntry {
    float pos[4];      // guess
    float axis[4];     // guess
    float tangent[4];  // guess
};
static_assert(offsetof(WormIKRingEntry, pos) == 0x00);
static_assert(offsetof(WormIKRingEntry, axis) == 0x10);
static_assert(offsetof(WormIKRingEntry, tangent) == 0x20);
static_assert(sizeof(WormIKRingEntry) == 0x30);

struct WormIKRing {
    WormIKRingEntry entry[32];
    float segLength;    // guess
    std::int32_t head;  // guess
    std::int32_t tail;  // guess
    std::int8_t refill;     // guess
    std::int8_t valid[32];  // guess
    std::uint8_t pad62D[0x03];
};
static_assert(offsetof(WormIKRing, entry) == 0x000);
static_assert(offsetof(WormIKRing, segLength) == 0x600);
static_assert(offsetof(WormIKRing, head) == 0x604);
static_assert(offsetof(WormIKRing, tail) == 0x608);
static_assert(offsetof(WormIKRing, refill) == 0x60C);
static_assert(offsetof(WormIKRing, valid) == 0x60D);

struct WormIKWork {
    WormIKNode node[32];
    std::int32_t attainXVectorFlag;  // setWormIKAttainXVector stores 1
    std::uint8_t padA04[0x0C];
    float attainXVector[4];  // also read as node[32].pos: the code walks node + 0x10 past the last node
    float nodeQuat[32][4];   // guess
    float prevNodePos[32][4];  // guess
    float unused_E20[32];      // set 0.95, decayed x0.75 in place on a slide; no other reader
    std::int8_t nodeHit[32];        // guess
    std::int8_t nodeSlid[32];       // guess
    std::int8_t nodeSettled[32];    // guess
    WormIKFallState fallState[32];  // guess
    float boundDynamics[3];  // setWormIKBoundDynamics
    float bankInterpSec;     // setWormIKBankInterpSec
    float collisionDbRange;  // guess
    std::int32_t segmentCount;  // guess
    std::int8_t nodesSeeded;    // guess
    std::int8_t anyNodeHit;     // guess
    std::int8_t allSettled;     // guess
    std::int8_t reseedNodes;    // guess
    std::uint8_t pad129C[0x04];
    WormIKRing ring;
};
static_assert(offsetof(WormIKWork, node) == 0x000);
static_assert(offsetof(WormIKWork, attainXVectorFlag) == 0xA00);
static_assert(offsetof(WormIKWork, attainXVector) == 0xA10);
static_assert(offsetof(WormIKWork, nodeQuat) == 0xA20);
static_assert(offsetof(WormIKWork, prevNodePos) == 0xC20);
static_assert(offsetof(WormIKWork, unused_E20) == 0xE20);
static_assert(offsetof(WormIKWork, nodeHit) == 0xEA0);
static_assert(offsetof(WormIKWork, nodeSlid) == 0xEC0);
static_assert(offsetof(WormIKWork, nodeSettled) == 0xEE0);
static_assert(offsetof(WormIKWork, fallState) == 0xF00);
static_assert(offsetof(WormIKWork, boundDynamics) == 0x1280);
static_assert(offsetof(WormIKWork, bankInterpSec) == 0x128C);
static_assert(offsetof(WormIKWork, collisionDbRange) == 0x1290);
static_assert(offsetof(WormIKWork, segmentCount) == 0x1294);
static_assert(offsetof(WormIKWork, nodesSeeded) == 0x1298);
static_assert(offsetof(WormIKWork, anyNodeHit) == 0x1299);
static_assert(offsetof(WormIKWork, allSettled) == 0x129A);
static_assert(offsetof(WormIKWork, reseedNodes) == 0x129B);
static_assert(offsetof(WormIKWork, ring) == 0x12A0);
static_assert(sizeof(WormIKWork) == 0x18D0);  // initWormIKWork clears 0x18D0

constexpr std::uint32_t kWormIKWorkOffset = 0x41B0;  // the 0x41B3 of getWormIKWork, before its rounding

}  // namespace gamecore
