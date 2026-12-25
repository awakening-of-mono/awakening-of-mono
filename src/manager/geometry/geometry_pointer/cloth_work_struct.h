#pragma once

#include <cstddef>
#include <cstdint>
#include "../../../kernel/memory/ps2_field_backend.h"
#include "../../collision/collision_finder_struct.h"
#include "../geometry_pointer_struct.h"

// InitClothWork allocates the work at 0x18 and the chains at 0x90 each, and stores the work at layout class +0x178.
namespace manager {

struct LayoutClass;

struct ClothChain {
    std::int32_t clothDef;  // guess
    std::uint8_t pad04[0x4];
    std::int32_t childGroup;  // isysInitGroup list head (InitClothChains)  // guess
    std::int32_t strands;  // guess
    CollisionFinder collisionFinder;
    std::int32_t meshObject;
    ::kernel::ps2mem::Ptr32<LayoutClass> layoutClass;
    std::uint8_t pad2C[0x4];
    GeometryPointer leafFixGeometryPointer;
    std::uint8_t leafFixed;  // guess
    std::uint8_t leafFixNodeOffset;
    std::uint8_t pad72[0xE];
    std::uint8_t bufFlip;  // guess
    std::uint8_t skipDrawOnce;  // InitClothChains sets it; DispCloth skips one draw and clears it  // guess
    std::uint8_t dispFlag;
    std::uint8_t pad83[0xD];
};
static_assert(offsetof(ClothChain, clothDef) == 0x0);
static_assert(offsetof(ClothChain, childGroup) == 0x8);
static_assert(offsetof(ClothChain, strands) == 0xC);
static_assert(offsetof(ClothChain, collisionFinder) == 0x10);
static_assert(offsetof(ClothChain, meshObject) == 0x24);
static_assert(offsetof(ClothChain, layoutClass) == 0x28);
static_assert(offsetof(ClothChain, leafFixGeometryPointer) == 0x30);
static_assert(offsetof(ClothChain, leafFixed) == 0x70);
static_assert(offsetof(ClothChain, leafFixNodeOffset) == 0x71);
static_assert(offsetof(ClothChain, bufFlip) == 0x80);
static_assert(offsetof(ClothChain, skipDrawOnce) == 0x81);
static_assert(offsetof(ClothChain, dispFlag) == 0x82);
static_assert(sizeof(ClothChain) == 0x90);

struct ClothWork {
    ::kernel::ps2mem::Ptr32<ClothChain> chains;  // guess
    std::int16_t chainCount;                     // guess
    std::uint8_t chainExist;
    std::uint8_t systemAccessSwitch;
    std::int8_t accessSwitch;
    std::uint8_t pad09[0x3];
    std::uint32_t overSurfDetectFunc;  // guess
    std::uint32_t chainDetectFunc;     // guess
    std::uint32_t customExecFunc;      // guess
};
static_assert(offsetof(ClothWork, chains) == 0x0);
static_assert(offsetof(ClothWork, chainCount) == 0x4);
static_assert(offsetof(ClothWork, chainExist) == 0x6);
static_assert(offsetof(ClothWork, systemAccessSwitch) == 0x7);
static_assert(offsetof(ClothWork, accessSwitch) == 0x8);
static_assert(offsetof(ClothWork, overSurfDetectFunc) == 0xC);
static_assert(offsetof(ClothWork, chainDetectFunc) == 0x10);
static_assert(offsetof(ClothWork, customExecFunc) == 0x14);
static_assert(sizeof(ClothWork) == 0x18);

// The cloth definition entry: GetClothWorkSize steps a table of these by 0x34, ended by a negative +0x00.
struct ClothChainDef {          // guess
    std::int16_t chainType;     // guess
    std::int16_t chainSubType;  // guess
    std::int32_t strandCount;  // guess
    std::int32_t nodeCount;    // guess
    float pullScale;           // guess
    std::uint8_t pad10[0x4];
    float gravityScale;  // guess
    float damping;       // guess
    float pullDecay;     // guess
    float windScale;     // guess
    std::uint8_t pad24[0x4];
    std::int32_t strandAnchorTable;  // guess
    std::int32_t surface;            // displayClothSegmentMesh's modelSetSurface argument  // guess
    std::int32_t childName;  // CreateClothChildLayoutObj's SearchLayoutObjDefByName / initLayoutObj name  // guess
};
static_assert(offsetof(ClothChainDef, chainType) == 0x0);
static_assert(offsetof(ClothChainDef, chainSubType) == 0x2);
static_assert(offsetof(ClothChainDef, strandCount) == 0x4);
static_assert(offsetof(ClothChainDef, nodeCount) == 0x8);
static_assert(offsetof(ClothChainDef, pullScale) == 0xC);
static_assert(offsetof(ClothChainDef, gravityScale) == 0x14);
static_assert(offsetof(ClothChainDef, damping) == 0x18);
static_assert(offsetof(ClothChainDef, pullDecay) == 0x1C);
static_assert(offsetof(ClothChainDef, windScale) == 0x20);
static_assert(offsetof(ClothChainDef, strandAnchorTable) == 0x28);
static_assert(offsetof(ClothChainDef, surface) == 0x2C);
static_assert(offsetof(ClothChainDef, childName) == 0x30);
static_assert(sizeof(ClothChainDef) == 0x34);

// One strand of a chain: InitClothChains allocates width * 0x18, the steppers advance by 0x18.
struct ClothStrand {             // guess
    std::int32_t posBufA;        // guess
    std::int32_t posBufB;        // guess
    std::int32_t velocities;     // guess
    std::int32_t normals;        // guess
    std::int32_t curPositions;   // guess
    std::int32_t prevPositions;  // guess
};
static_assert(offsetof(ClothStrand, posBufA) == 0x0);
static_assert(offsetof(ClothStrand, posBufB) == 0x4);
static_assert(offsetof(ClothStrand, velocities) == 0x8);
static_assert(offsetof(ClothStrand, normals) == 0xC);
static_assert(offsetof(ClothStrand, curPositions) == 0x10);
static_assert(offsetof(ClothStrand, prevPositions) == 0x14);
static_assert(sizeof(ClothStrand) == 0x18);

// One element of ClothStrandAnchorDef::nextStrandLimits, one per node: the rest distance from the node to the same
// node of the next strand (cloth_player_A_mantle.cls: 0.0725 / 13.787); the last strand points at a zero pair.
struct ClothSegmentLimit {  // guess
    float length;           // guess
    float invLength;        // guess
};
static_assert(offsetof(ClothSegmentLimit, length) == 0x0);
static_assert(offsetof(ClothSegmentLimit, invLength) == 0x4);
static_assert(sizeof(ClothSegmentLimit) == 0x8);

// One strand's entry of ClothChainDef::strandAnchorTable: the steppers advance by 0x24, one per strand.
struct ClothStrandAnchorDef {  // guess
    ::kernel::ps2mem::Ptr32<ClothSegmentLimit> nextStrandLimits;  // guess
    float segmentLength;           // guess
    float invSegmentLength;        // guess
    std::int32_t rootAnchorCount;  // guess
    std::int32_t rootAnchors;      // guess
    std::int32_t pullAnchorCount;  // guess
    std::int32_t pullAnchors;      // guess
    std::int32_t uvs;              // guess
    std::int32_t colors;           // guess
};
static_assert(offsetof(ClothStrandAnchorDef, nextStrandLimits) == 0x0);
static_assert(offsetof(ClothStrandAnchorDef, segmentLength) == 0x4);
static_assert(offsetof(ClothStrandAnchorDef, invSegmentLength) == 0x8);
static_assert(offsetof(ClothStrandAnchorDef, rootAnchorCount) == 0xC);
static_assert(offsetof(ClothStrandAnchorDef, rootAnchors) == 0x10);
static_assert(offsetof(ClothStrandAnchorDef, pullAnchorCount) == 0x14);
static_assert(offsetof(ClothStrandAnchorDef, pullAnchors) == 0x18);
static_assert(offsetof(ClothStrandAnchorDef, uvs) == 0x1C);
static_assert(offsetof(ClothStrandAnchorDef, colors) == 0x20);
static_assert(sizeof(ClothStrandAnchorDef) == 0x24);

// InitClothWork's configuration record, LayoutObjCreateParam::clothModel: +0 the path, then four callback words. No size.
struct ClothCfgRec {
    std::uint32_t path;  // guess
    std::uint8_t pad04[0xC];
    std::uint32_t callbacks[4];  // guess
};
static_assert(offsetof(ClothCfgRec, path) == 0x0);
static_assert(offsetof(ClothCfgRec, callbacks) == 0x10);

// One weighted anchor of a row: ClothForceDrive steps a list of these by 0x20.
struct ClothAnchor {    // guess
    std::int32_t node;  // guess
    std::uint8_t pad04[0xC];
    float weightedLocalPos[4];  // guess
};
static_assert(offsetof(ClothAnchor, node) == 0x0);
static_assert(offsetof(ClothAnchor, weightedLocalPos) == 0x10);
static_assert(sizeof(ClothAnchor) == 0x20);

}  // namespace manager
