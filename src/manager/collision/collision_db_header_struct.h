#pragma once

#include <cstddef>
#include <cstdint>
#include "layout_collision_work_struct.h"
#include "collision_edge_link_db_struct.h"
#include "collision_point_struct.h"
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

// What CollisionDbGroup::compressInfo addresses for a compressed group: the offset and scale of the 16-bit vertices.
struct CollisionDbCompressInfo {  // guess
    float vertexOffset[4];        // guess
    float vertexScale[4];         // guess
};
static_assert(offsetof(CollisionDbCompressInfo, vertexOffset) == 0x0);
static_assert(offsetof(CollisionDbCompressInfo, vertexScale) == 0x10);

struct CollisionDbGroup {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    std::int32_t vertexCount;    // guess
    Ptr32<void> vertices;        // guess
    std::uint8_t compact;        // guess
    std::uint8_t shortVertices;  // guess
    std::uint8_t pad0A[0x2];
    Ptr32<CollisionDbCompressInfo> compressInfo;  // guess
    std::int32_t surfaceCount;                    // guess
    Ptr32<void> surfaces;                         // guess
    Ptr32<void> surfaceBounds;                    // guess
    float boundRadius;                            // guess
    float boundCenter[4];                         // guess
    std::uint8_t pad30[0x4];
    Ptr32<std::uint16_t> cameraAttributes;  // guess
    std::uint8_t pad38[0x18];
    std::int32_t multiDepSurfaceCount;         // guess
    Ptr32<std::int32_t> multiDepSurfaceSlots;  // guess
    Ptr32<void> multiDepSurfaceSpheres;        // guess
    float multiDepBoundRadius;                 // guess
    float multiDepBoundCenter[4];              // guess
    std::uint8_t pad70[0x20];
};
static_assert(offsetof(CollisionDbGroup, vertexCount) == 0x0);
static_assert(offsetof(CollisionDbGroup, vertices) == 0x4);
static_assert(offsetof(CollisionDbGroup, compact) == 0x8);
static_assert(offsetof(CollisionDbGroup, shortVertices) == 0x9);
static_assert(offsetof(CollisionDbGroup, compressInfo) == 0xC);
static_assert(offsetof(CollisionDbGroup, surfaceCount) == 0x10);
static_assert(offsetof(CollisionDbGroup, surfaces) == 0x14);
static_assert(offsetof(CollisionDbGroup, surfaceBounds) == 0x18);
static_assert(offsetof(CollisionDbGroup, boundRadius) == 0x1C);
static_assert(offsetof(CollisionDbGroup, boundCenter) == 0x20);
static_assert(offsetof(CollisionDbGroup, cameraAttributes) == 0x34);
static_assert(offsetof(CollisionDbGroup, multiDepSurfaceCount) == 0x50);
static_assert(offsetof(CollisionDbGroup, multiDepSurfaceSlots) == 0x54);
static_assert(offsetof(CollisionDbGroup, multiDepSurfaceSpheres) == 0x58);
static_assert(offsetof(CollisionDbGroup, multiDepBoundRadius) == 0x5C);
static_assert(offsetof(CollisionDbGroup, multiDepBoundCenter) == 0x60);
static_assert(sizeof(CollisionDbGroup) == 0x90);

// What CollisionDbHeader::tree addresses. wideNodes != 0 selects the 16-byte node form.
struct CollisionDbTree {
    std::int32_t leafData;   // guess
    std::int32_t leaves;     // guess
    std::int32_t nodes;      // guess
    std::int32_t rootNode;   // guess
    std::int32_t wideNodes;  // guess
};
static_assert(offsetof(CollisionDbTree, leafData) == 0x00);
static_assert(offsetof(CollisionDbTree, leaves) == 0x04);
static_assert(offsetof(CollisionDbTree, nodes) == 0x08);
static_assert(offsetof(CollisionDbTree, rootNode) == 0x0C);
static_assert(offsetof(CollisionDbTree, wideNodes) == 0x10);

// A node of the tree's nodes table, 16-byte form (`idx * 16`).
struct CollisionDbWideNode {  // guess
    std::int32_t axis;        // guess
    float split;              // guess
    std::int32_t lowChild;    // guess
    std::int32_t highChild;   // guess
};
static_assert(offsetof(CollisionDbWideNode, axis) == 0x0);
static_assert(offsetof(CollisionDbWideNode, split) == 0x4);
static_assert(offsetof(CollisionDbWideNode, lowChild) == 0x8);
static_assert(offsetof(CollisionDbWideNode, highChild) == 0xC);
static_assert(sizeof(CollisionDbWideNode) == 0x10);

// A node of the tree's nodes table, 8-byte form (`idx * 8`); packed holds the axis and the two children.
struct CollisionDbPackedNode {  // guess
    float split;                // guess
    std::uint32_t packed;       // guess
};
static_assert(offsetof(CollisionDbPackedNode, split) == 0x0);
static_assert(offsetof(CollisionDbPackedNode, packed) == 0x4);
static_assert(sizeof(CollisionDbPackedNode) == 0x8);

// CollisionDbPackedNode::packed: bits 0..1 the split axis, 2..15 the low child, bit 16 set when the low child is a
// leaf, 17..30 the high child, bit 31 set when the high child is a leaf.
inline constexpr std::uint32_t kCollisionNodeAxisMask = 3u;
inline constexpr int kCollisionNodeLoShift = 2;
inline constexpr int kCollisionNodeLoLeafShift = 16;
inline constexpr int kCollisionNodeHiShift = 17;
inline constexpr std::uint32_t kCollisionNodeChildMask = 0x3FFFu;

// One entry of the tree's leaves table for the 16-byte form (`grp * 8`).
struct CollisionDbWideLeaf {    // guess
    std::int32_t surfaceCount;  // guess
    std::int32_t firstSurface;  // guess
};
static_assert(offsetof(CollisionDbWideLeaf, surfaceCount) == 0x0);
static_assert(offsetof(CollisionDbWideLeaf, firstSurface) == 0x4);
static_assert(sizeof(CollisionDbWideLeaf) == 0x8);

// One entry of the tree's leaves table for the 8-byte form (`grp * 4`), read as a byte count plus a 24-bit offset or
// as two halfwords, by variant.
struct CollisionDbPackedLeaf {  // guess
    union {
        std::uint32_t packedSurfaces;  // byte form: count in the low byte, first surface in the upper 24 bits  // guess
        std::uint8_t surfaceCount8;    // guess
        struct {
            std::uint16_t surfaceCount16;  // guess
            std::uint16_t firstSurface16;  // guess
        };
    };
};
static_assert(offsetof(CollisionDbPackedLeaf, packedSurfaces) == 0x0);
static_assert(offsetof(CollisionDbPackedLeaf, surfaceCount8) == 0x0);
static_assert(offsetof(CollisionDbPackedLeaf, surfaceCount16) == 0x0);
static_assert(offsetof(CollisionDbPackedLeaf, firstSurface16) == 0x2);
static_assert(sizeof(CollisionDbPackedLeaf) == 0x4);

// The surface word of a collision hit (GetCollisionDBAttributeAdr's collResult[1]): bits 0..23 the surface index,
// 24..30 the CollisionDbGroup, bit 31 set for a surface of the group's own table, clear for a multi-dependent slot.
inline constexpr std::uint32_t kCollisionSurfIndexMask = 0x00FFFFFFu;
inline constexpr int kCollisionSurfGroupShift = 24;
inline constexpr std::uint32_t kCollisionSurfGroupMask = 0x7Fu;
inline constexpr std::uint32_t kCollisionSurfInGroup = 0x80000000u;

// Resident in loaded data, read from `LayoutClass::collisionData + 0x20`; never allocated, so the binary gives no size.
struct CollisionDbHeader {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    std::int32_t version;               // guess
    std::int32_t groupCount;            // guess
    Ptr32<CollisionDbGroup> groups;     // guess
    std::int32_t multiDepVertexCount;   // guess
    std::int32_t multiDepSurfaceCount;  // guess
    Ptr32<void> vertexGroupLists;       // guess
    Ptr32<void> cornerSurfaces;         // guess
    Ptr32<void> tree;                   // guess
    std::uint8_t pad20[0xC];
    float boundRadius;            // guess
    std::int32_t attributeCount;  // guess
    Ptr32<void> attributes;
    std::uint32_t polygonCount;  // guess
    Ptr32<void> polygons;        // guess
    Ptr32<void> polygonIdTable;  // guess
    std::int32_t cameraAttributeShareArrayNumber;
    std::uint8_t pad48[0xC];
    Ptr32<void> cameraAttributeShareArray;
};
static_assert(offsetof(CollisionDbHeader, version) == 0x0);
static_assert(offsetof(CollisionDbHeader, groupCount) == 0x4);
static_assert(offsetof(CollisionDbHeader, groups) == 0x8);
static_assert(offsetof(CollisionDbHeader, multiDepVertexCount) == 0xC);
static_assert(offsetof(CollisionDbHeader, multiDepSurfaceCount) == 0x10);
static_assert(offsetof(CollisionDbHeader, vertexGroupLists) == 0x14);
static_assert(offsetof(CollisionDbHeader, cornerSurfaces) == 0x18);
static_assert(offsetof(CollisionDbHeader, tree) == 0x1C);
static_assert(offsetof(CollisionDbHeader, boundRadius) == 0x2C);
static_assert(offsetof(CollisionDbHeader, attributeCount) == 0x30);
static_assert(offsetof(CollisionDbHeader, attributes) == 0x34);
static_assert(offsetof(CollisionDbHeader, polygonCount) == 0x38);
static_assert(offsetof(CollisionDbHeader, polygons) == 0x3C);
static_assert(offsetof(CollisionDbHeader, polygonIdTable) == 0x40);
static_assert(offsetof(CollisionDbHeader, cameraAttributeShareArrayNumber) == 0x44);
static_assert(offsetof(CollisionDbHeader, cameraAttributeShareArray) == 0x54);

// One entry of CollisionDbHeader::polygons (`+= 0x20`): a horizontal triangle at planeY, xz corners. Below version 4
// the hit triangle is matched against triangleId, from version 4 polygonIdTable[triangle] against mappedId.
struct CollisionDbPolygon {    // guess
    std::uint16_t triangleId;  // guess
    std::uint16_t mappedId;    // guess
    float planeY;              // guess
    float cornerXZ[3][2];      // guess
};
static_assert(offsetof(CollisionDbPolygon, triangleId) == 0x0);
static_assert(offsetof(CollisionDbPolygon, mappedId) == 0x2);
static_assert(offsetof(CollisionDbPolygon, planeY) == 0x4);
static_assert(offsetof(CollisionDbPolygon, cornerXZ) == 0x8);
static_assert(sizeof(CollisionDbPolygon) == 0x20);

// What LayoutClass::collisionData addresses; +0x20 is the CollisionDbHeader. Loaded data, no size.
struct LayoutCollisionData {
    std::uint8_t pad00[0x20];
    ::kernel::ps2mem::Ptr32<CollisionDbHeader> header20;
};
static_assert(offsetof(LayoutCollisionData, header20) == 0x20);

// One edge of a surface (`edge * 12`): +0 the edge value, +4 the next surface index (-1: none), +8 its group.
struct CollisionDbEdge {        // guess
    std::int32_t edgeId;        // guess
    std::uint32_t nextSurface;  // guess
    std::int32_t nextGroup;     // guess
};
static_assert(offsetof(CollisionDbEdge, edgeId) == 0x0);
static_assert(offsetof(CollisionDbEdge, nextSurface) == 0x4);
static_assert(offsetof(CollisionDbEdge, nextGroup) == 0x8);
static_assert(sizeof(CollisionDbEdge) == 0xC);

// An entry of CollisionDbGroup::surfaces for a compressed group (compact != 0), `surf * 0x14`: +0 the attribute, +8 three
// edges of two halfwords each, flat.
struct CollisionDbCompactSurface {   // guess
    std::uint16_t attribute;         // guess
    std::uint16_t vertexIndices[3];  // guess
    std::uint16_t edges[6];          // guess
};
static_assert(offsetof(CollisionDbCompactSurface, attribute) == 0x0);
static_assert(offsetof(CollisionDbCompactSurface, vertexIndices) == 0x2);
static_assert(offsetof(CollisionDbCompactSurface, edges) == 0x8);
static_assert(sizeof(CollisionDbCompactSurface) == 0x14);

// An entry of CollisionDbGroup::surfaces for a full group, `surf * 0x34`: +0xC the three edges, +0x30 the attribute.
struct CollisionDbSurface {          // guess
    std::uint32_t vertexIndices[3];  // guess
    CollisionDbEdge edges[3];        // guess
    std::int32_t attribute;          // guess
};
static_assert(offsetof(CollisionDbSurface, vertexIndices) == 0x0);
static_assert(offsetof(CollisionDbSurface, edges) == 0xC);
static_assert(offsetof(CollisionDbSurface, attribute) == 0x30);
static_assert(sizeof(CollisionDbSurface) == 0x34);

// One vertex reference: +0 the group (-1: multi-parent), +4 the vertex index.
struct CollisionDbVertexRef {  // guess
    std::int32_t group;        // guess
    std::uint32_t vertex;      // guess
};
static_assert(offsetof(CollisionDbVertexRef, group) == 0x0);
static_assert(offsetof(CollisionDbVertexRef, vertex) == 0x4);
static_assert(sizeof(CollisionDbVertexRef) == 0x8);

// A multi-parent vertex (group -1): a parent count, then that many references, summed by collVertexPoints3.
struct CollisionDbWeightedVertex {    // guess
    std::int32_t parentCount;         // guess
    CollisionDbVertexRef parents[1];  // parentCount entries  // guess
};
static_assert(offsetof(CollisionDbWeightedVertex, parents) == 0x4);

// An entry of CollisionDbHeader::cornerSurfaces, `vert * 0x40`: +0 the three vertex references, +0x18 the three edges, +0x3C
// the attribute.
struct CollisionDbCornerSurface {        // guess
    CollisionDbVertexRef vertexRefs[3];  // guess
    CollisionDbEdge edges[3];            // guess
    std::int32_t attribute;              // guess
};
static_assert(offsetof(CollisionDbCornerSurface, vertexRefs) == 0x0);
static_assert(offsetof(CollisionDbCornerSurface, edges) == 0x18);
static_assert(offsetof(CollisionDbCornerSurface, attribute) == 0x3C);
static_assert(sizeof(CollisionDbCornerSurface) == 0x40);

// An entry of a compressed group's bounds table (`surf << 3`): three signed fixed-point coordinates and the radius.
struct CollisionDbSurfaceBound {  // guess
    std::int16_t x;               // guess
    std::int16_t y;               // guess
    std::int16_t z;               // guess
    std::uint16_t radius;         // guess
};
static_assert(offsetof(CollisionDbSurfaceBound, x) == 0x0);
static_assert(offsetof(CollisionDbSurfaceBound, y) == 0x2);
static_assert(offsetof(CollisionDbSurfaceBound, z) == 0x4);
static_assert(offsetof(CollisionDbSurfaceBound, radius) == 0x6);
static_assert(sizeof(CollisionDbSurfaceBound) == 0x8);

}  // namespace manager
