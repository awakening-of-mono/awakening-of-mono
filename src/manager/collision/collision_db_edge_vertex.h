#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"
inline void CompletePlaneD(float* plane, const float* point);                    // 0x402AE130
inline float GetPointDistanceFromPlane(const float* plane, const float* point);  // 0x402AE0A0

inline float GetPlaneSlopeDegree(const float* plane);
// Exact port of charrootdyn_getParentedEdgeInfo (RETAIL MANAGER 0x40259B58)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40254F68 -- the flat test reads the caller's plane when a1 is non-null
// UPGRADED: mods -- charrootdyn_getParentedEdgeInfo is hookable
inline void charrootdyn_getParentedEdgeInfo(::manager::CharacterClass* obj, const float* plane) {
    AOM_MOD_HOOK(charrootdyn_getParentedEdgeInfo, obj, plane);
    using namespace vu0;

    obj->parentEdgeSearch.found = 0;
    if (static_cast<uint32_t>(obj->layout.hasGeometryPointer) == 0)
        return;
    if (obj->layout.geometryPointer.state != ::manager::kGeoPtrCollisionEdge)
        return;

    uint32_t* const edge = reinterpret_cast<uint32_t*>(&obj->layout.geometryPointer);
    alignas(16) uint32_t vtx[4] = {};
    GetCollisionEdgePointerVertexPoint3(vtx, edge);

    const uint8_t* const p0 = ::kernel::ps2mem::ps2ptr<uint8_t>(vtx[0]);
    const uint8_t* const p1 = ::kernel::ps2mem::ps2ptr<uint8_t>(vtx[1]);
    const uint8_t* const p2 = ::kernel::ps2mem::ps2ptr<uint8_t>(vtx[2]);

    alignas(16) float dir[4];
    vec4f d = load(p1);
    d = vmove_xyz(d, vsub(d, load(p0)));
    d = vmove_xyz(d, vmulq(d, vrsqrt(1.0f, dot3(d, d))));
    store(dir, d);

    const float slope = GetPlaneSlopeDegree(dir);
    float angle;
    if (90.0f < slope)
        angle = 90.0f - (180.0f - slope);
    else
        angle = 90.0f - slope;
    obj->parentEdgeSearch.edgeSlope = angle;
    obj->parentEdgeSearch.found = 1;

    if (plane == nullptr)
        plane = reinterpret_cast<const float*>(GetCollisionDBPlane(reinterpret_cast<uint8_t*>(edge)));
    const float py = plane[1];
    const bool flat = (py < 0.0f) ? (py < -0.95f) : (0.95f < py);
    if (flat) {
        obj->parentEdgeSearch.edgeSide = 0;
        return;
    }
    if (85.0f < obj->parentEdgeSearch.edgeSlope) {
        obj->parentEdgeSearch.edgeSide = 0;
        return;
    }

    const vec4f y = load(::YUnitVector);
    const vec4f dv = load(dir);
    vec4f c1 = vopmsub(vopmula(dv, y), y, dv);
    c1.w = 0.0f;
    alignas(16) float side[4];
    vec4f c2 = vopmsub(vopmula(c1, dv), dv, c1);
    c2.w = 0.0f;
    store(side, c2);

    CompletePlaneD(side, reinterpret_cast<const float*>(p0));
    const float dist = GetPointDistanceFromPlane(side, reinterpret_cast<const float*>(p2));
    obj->parentEdgeSearch.edgeSide = (0.0f <= dist) ? -1 : 1;
}

void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);  // 0x40290300

// Exact port of GetCollisionEdgePointerVertexPoint3 (RETAIL MANAGER 0x402AEDE0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A25C0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionEdgePointerVertexPoint3 is hookable
inline void GetCollisionEdgePointerVertexPoint3(uint32_t* outTri, uint32_t* edgePtr) {
    AOM_MOD_HOOK(GetCollisionEdgePointerVertexPoint3, outTri, edgePtr);
    extern uint32_t triEdgeNextVertex[4];  // Index mapping table 1
    extern uint32_t triEdgePrevVertex[4];  // Index mapping table 2

    alignas(16) uint32_t tempStack[4] = {};

    uint32_t packed = edgePtr[1];
    uint32_t vertexIndex = packed & ::manager::kCollisionSurfIndexMask;  // Low 24 bits
    uint32_t groupIndex =
        (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;  // Next 7 bits
    int edgeComp = edgePtr[2];  // Component index selector

    ::manager::LayoutClass* base =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(edgePtr[0])));

    if ((int)packed < 0) {
        // High bit set: simple indexed lookup
        collGetVertexPoints3Comp(tempStack, nullptr, base, groupIndex, vertexIndex);
    } else {
        // Complex nested structure navigation
        uint8_t* ptr174 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(base->collisionWork));
        uint8_t* ptr17c = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(base->collisionData.addr));
        ::manager::CollisionDbHeader* ptr20 = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
            static_cast<std::uint32_t>(reinterpret_cast<::manager::LayoutCollisionData*>(ptr17c)->header20.addr));
        uint32_t val24 = static_cast<uint32_t>(reinterpret_cast<::manager::LayoutCollisionWork*>(ptr174)->groups);
        uint32_t val15c = base->nodeMatrices4.addr;
        uint8_t* ptr8 = ::kernel::ps2mem::ps2ptr<uint8_t>(ptr20->groups.addr);
        uint32_t val14 = ptr20->vertexGroupLists.addr;

        // Compute bone offset via nested indexing
        uint8_t* ptr54 = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(ptr20->groups.get()[groupIndex].multiDepSurfaceSlots.addr));
        uint32_t boneIndex = *reinterpret_cast<uint32_t*>(ptr54 + vertexIndex * 4);
        uint32_t val18 = ptr20->cornerSurfaces.addr;
        uint32_t boneOffset = val18 + boneIndex * 0x40;

        collGetVertexPoints3Full(
            tempStack, nullptr,
            static_cast<int>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                &reinterpret_cast<::manager::LayoutCollisionWork*>(ptr174)->multiDepVertexPoints))),
            static_cast<int>(val24), static_cast<int>(val15c),
            static_cast<int>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ptr8))), static_cast<int>(val14),
            static_cast<int>(boneOffset));
    }

    // Map edgeComp index to 3 components using lookup tables
    outTri[0] = tempStack[edgeComp];
    outTri[1] = tempStack[triEdgeNextVertex[edgeComp]];
    outTri[2] = tempStack[triEdgePrevVertex[edgeComp]];
}

// Exact port of GetCollisionDBEdgeVertexPoint (RETAIL MANAGER 0x402AF000)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A27E0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBEdgeVertexPoint is hookable
//   Retrieves pair of values from animation/bone data based on vertexIdx index.
//   If edgePtr[1] has high bit set: calls collGetVertexPoints3Comp with unpacked indices.
//   Else: navigates nested structures to compute bone transform offset.
inline void GetCollisionDBEdgeVertexPoint(uint32_t* outPair, uint32_t* edgePtr, int vertexIdx) {
    AOM_MOD_HOOK(GetCollisionDBEdgeVertexPoint, outPair, edgePtr, vertexIdx);
    // TRUE address is 0x403191C0 (sect10 symBase 0x40314740 + reloc addend 0x4A80);
    // the DAT_ name keeps the 0x10000-low decoded address, project-wide.
    extern uint32_t triEdgeNextVertex[4];  // Lookup table {1,2,0,0}

    uint32_t packed = edgePtr[1];
    uint32_t idx2 = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t idx1 = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    bool highBitSet = (static_cast<int32_t>(packed) < 0);

    ::manager::LayoutClass* baseObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(edgePtr[0])));

    alignas(16) uint32_t tempStack[4] = {};

    if (highBitSet) {
        collGetVertexPoints3Comp(tempStack, nullptr, baseObj, idx1, idx2);
    } else {
        // Navigate nested structures
        uint8_t* ptr17c = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(baseObj->collisionData.addr));
        uint8_t* ptr174 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(baseObj->collisionWork));
        uint32_t val15c = baseObj->nodeMatrices4.addr;

        ::manager::CollisionDbHeader* ptr20 = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
            static_cast<std::uint32_t>(reinterpret_cast<::manager::LayoutCollisionData*>(ptr17c)->header20.addr));
        uint8_t* ptr8 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ptr20->groups.addr));
        uint32_t val14 = ptr20->vertexGroupLists.addr;
        uint32_t val24 = static_cast<uint32_t>(reinterpret_cast<::manager::LayoutCollisionWork*>(ptr174)->groups);

        // Faithful (disasm-confirmed `lw v0,0x54(t3)`): surfTable @group+0x54 is a POINTER — it
        // must be DEREFERENCED before indexing by surfIdx (prior port used group+0x54 directly).
        const ::manager::CollisionDbGroup* const group = &ptr20->groups.get()[idx1];
        uint8_t* surfTable =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(group->multiDepSurfaceSlots.addr));
        uint32_t vertSurfIdx = *reinterpret_cast<uint32_t*>(surfTable + idx2 * 4);
        uint32_t val18 = ptr20->cornerSurfaces.addr;
        uint32_t boneOffset = val18 + vertSurfIdx * 0x40;

        collGetVertexPoints3Full(
            tempStack, nullptr,
            static_cast<int>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                &reinterpret_cast<::manager::LayoutCollisionWork*>(ptr174)->multiDepVertexPoints))),
            static_cast<int>(val24), static_cast<int>(val15c),
            static_cast<int>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ptr8))), static_cast<int>(val14),
            static_cast<int>(boneOffset));
    }

    // Extract pair using vertexIdx as index
    outPair[0] = tempStack[vertexIdx];
    outPair[1] = tempStack[triEdgeNextVertex[vertexIdx]];
}
