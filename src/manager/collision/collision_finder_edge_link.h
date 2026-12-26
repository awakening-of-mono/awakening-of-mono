#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"
#include "collision_finder_struct.h"
// Exact port of MakeCollisionPointCollisionInfo (PREVIEW MANAGER 0x402a3e58):
// UPGRADED: mods -- MakeCollisionPointCollisionInfo is hookable
inline void MakeCollisionPointCollisionInfo(uint32_t id1, uint32_t id2, ::manager::CollisionPoint* outInfo,
                                            const uint8_t* point, const uint8_t* sourceInfo) {
    AOM_MOD_HOOK(MakeCollisionPointCollisionInfo, id1, id2, outInfo, point, sourceInfo);
    using namespace vu0;
    const ::manager::CollisionFinderEntry* const source =
        reinterpret_cast<const ::manager::CollisionFinderEntry*>(sourceInfo);

    vec4f pointVec = load(point);
    store(outInfo->hitPoint, pointVec);

    *reinterpret_cast<uint32_t*>(&outInfo->geometryPointer00.s) = id1;
    *reinterpret_cast<uint32_t*>(&outInfo->geometryPointer00.t) = id2;

    outInfo->geometryPointer00.object = source->object;
    outInfo->geometryPointer00.parentNodeId = source->packedSurface;

    int32_t sourceId2 = source->packedSurface;

    if (sourceId2 < 0) {
        ::manager::LayoutClass* geoMgr =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(source->object)));

        outInfo->geometryPointer00.state = ::manager::kGeoPtrCollisionNodeLocal;

        uint8_t matrixIndex = sourceInfo[7] & ::manager::kCollisionSurfGroupMask;

        const ::kernel::Mat4* matrix = &geoMgr->nodeMatrices10.get()[matrixIndex];

        vec4f vf8 = load(point);

        // 402a3ed0-3edc: load matrix rows
        vec4f vf14 = load(matrix->m[0]);
        vec4f vf15 = load(matrix->m[1]);
        vec4f vf16 = load(matrix->m[2]);
        vec4f vf17 = load(matrix->m[3]);

        vec4f vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);

        store(outInfo->geometryPointer00.position, vf10);

        const uint8_t* scaleVec = reinterpret_cast<const uint8_t*>(&geoMgr->invScale[0]);

        vec4f vf5 = load(outInfo->geometryPointer00.position);
        vec4f vf6 = load(scaleVec);
        vf5 = vmul(vf5, vf6);

        store(outInfo->geometryPointer00.position, vf5);
    } else {
        outInfo->geometryPointer00.state = ::manager::kGeoPtrCollisionSt;
    }
}

inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of GetSTPositionOfCollisionDB (RETAIL MANAGER 0x402B07C8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A3F38 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetSTPositionOfCollisionDB is hookable
inline int32_t GetSTPositionOfCollisionDB(float* outS, float* outT, const int32_t* collResult,
                                          const float* targetPoint) {
    AOM_MOD_HOOK(GetSTPositionOfCollisionDB, outS, outT, collResult, targetPoint);
    uint32_t packed = static_cast<uint32_t>(collResult[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));

    alignas(16) int32_t vertPtrs[4] = {};
    if (static_cast<int32_t>(packed) < 0) {
        collGetVertexPoints3Comp(vertPtrs, nullptr, lc, groupIdx, surfIdx);
    } else {
        ::manager::CollisionDbHeader* collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
        int32_t surfTable = static_cast<int32_t>(collData->groups.get()[groupIdx].multiDepSurfaceSlots.addr);
        int32_t vertSurfIdx = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(surfIdx * 4 + surfTable));
        collGetVertexPoints3Full(
            vertPtrs, nullptr,
            static_cast<int>(static_cast<int32_t>(lc->collisionWork) +
                             static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints))),
            static_cast<int>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->groups),
            static_cast<int>(static_cast<int32_t>(lc->nodeMatrices4.addr)),
            static_cast<int>(static_cast<int32_t>(collData->groups.addr)),
            static_cast<int>(static_cast<int32_t>(collData->vertexGroupLists.addr)),
            static_cast<int>(static_cast<int32_t>(collData->cornerSurfaces.addr) +
                             static_cast<int32_t>(vertSurfIdx) * 0x40));
    }

    const float* v0 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[0]));
    const float* v1 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[1]));
    const float* v2 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[2]));

    // Edge vectors: e1 = v1-v0, e2 = v2-v0, p = target-v0
    float e1[3] = {v1[0] - v0[0], v1[1] - v0[1], v1[2] - v0[2]};
    float e2[3] = {v2[0] - v0[0], v2[1] - v0[1], v2[2] - v0[2]};
    float p[3] = {targetPoint[0] - v0[0], targetPoint[1] - v0[1], targetPoint[2] - v0[2]};

    // Surface normal: n = cross(e1, e2)
    float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
    // n_cross_e2 = cross(n, e2)
    float nce2[3] = {n[1] * e2[2] - n[2] * e2[1], n[2] * e2[0] - n[0] * e2[2], n[0] * e2[1] - n[1] * e2[0]};
    float s = ::vu0::ps2_div((nce2[0] * p[0] + nce2[1] * p[1] + nce2[2] * p[2]),
                             (nce2[0] * e1[0] + nce2[1] * e1[1] + nce2[2] * e1[2]));
    // n_cross_e1 = cross(n, e1)
    float nce1[3] = {n[1] * e1[2] - n[2] * e1[1], n[2] * e1[0] - n[0] * e1[2], n[0] * e1[1] - n[1] * e1[0]};
    float t = ::vu0::ps2_div((nce1[0] * p[0] + nce1[1] * p[1] + nce1[2] * p[2]),
                             (nce1[0] * e2[0] + nce1[1] * e2[1] + nce1[2] * e2[2]));

    *outS = s;
    *outT = t;

    // Inside triangle check with epsilon
    if (s < -2e-05f || t < -2e-05f || (s + t) - 1.0f > 2e-05f) {
        return 0;
    }
    return 1;
}

// Exact port of GetCollisionDynamicsProjectionFloatPosition (PREVIEW MANAGER 0x402a4340):
// Exact port of GetCollisionDynamicsProjectionFloatPosition (PREVIEW MANAGER 0x402a4340):
// UPGRADED: mods -- GetCollisionDynamicsProjectionFloatPosition is hookable
// UNRECOVERABLE: the POSITION of `distance` among the other three is undecidable.  PS2 EABI
//   draws GPR and FP arguments from independent pools, so f12 + (a0,a1,a2) compiles identically
//   whatever host order is chosen.  CHOICE: keep `distance` first, as this signature already
//   had it, and append `point` after the two GPRs that precede it in the binary.  Tie-breaker:
//   no call site exists in src/, so nothing else constrains it and the existing spelling wins.
inline void GetCollisionDynamicsProjectionFloatPosition(float distance, float* outPos, uint8_t* collisionDynamics,
                                                        const float* point) {
    AOM_MOD_HOOK(GetCollisionDynamicsProjectionFloatPosition, distance, outPos, collisionDynamics, point);
    using namespace vu0;

    // Call GetPlaneFittingPointForUnnormalizedPlane with the direction vector
    vec4f basePos;
    const float* directionPtr = reinterpret_cast<const float*>(collisionDynamics + 0x10);
    GetPlaneFittingPointForUnnormalizedPlane(reinterpret_cast<float*>(&basePos), directionPtr, point);

    // Load and normalize the direction vector
    vec4f direction = *reinterpret_cast<const vec4f*>(directionPtr);
    vec4f normalized = normalize3(direction);

    // Scale by distance (broadcast x component which contains distance)
    vec4f distVec;
    distVec.x = distance;
    vec4f scaled = vmulbc_x(normalized, distVec);

    // Add to base position
    vec4f result = vadd_xyz(basePos, scaled);

    // Store result
    *(vec4f*)outPos = result;
}

// Exact port of ReleaseCollisionEdgeLinkDB (PREVIEW MANAGER 0x402A44D0)
// UPGRADED: mods -- ReleaseCollisionEdgeLinkDB is hookable
inline void ReleaseCollisionEdgeLinkDB(int* dbPtr) {
    AOM_MOD_HOOK(ReleaseCollisionEdgeLinkDB, dbPtr);
    const int32_t db = *dbPtr;  // lw s0,0(s1)
    if (db != 0) {              // beql (taken-only delay)
        ::manager::CollisionEdgeLinkDB* const dbp =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionEdgeLinkDB>(static_cast<uint32_t>(db));
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dbp->entries.addr)));
        ::kernel::iosFree(dbp);
        *dbPtr = 0;  // sw zero,0(s1)
    }
}

// The finder+0x1C word is a PS2 code address installed by SetCollisionEdgeLinkDBFinderCollectStatus
// (nico_horseRStart: 0x40154018, nico_playerstart: 0x40171D30). Both installed bodies read a0 = finder
// and a1 = edgeInfo, the registers still live at the jalr, so it is called with those two.
extern "C" int32_t aomcc_edgeLinkFinder_collect(uint32_t fnAddr, int32_t finder, int32_t* edgeInfo);
// Exact port of GetCollisionEdgeLinkDBVWallFinder (PREVIEW MANAGER 0x402A4518):
// UPGRADED: mods -- GetCollisionEdgeLinkDBVWallFinder is hookable
inline int64_t GetCollisionEdgeLinkDBVWallFinder(int32_t finder, int32_t* edgeInfo) {
    AOM_MOD_HOOK(GetCollisionEdgeLinkDBVWallFinder, finder, edgeInfo);
    ::manager::CollisionEdgeLinkDB* const finderObj =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionEdgeLinkDB>(static_cast<uint32_t>(finder));
    int32_t countA = edgeInfo[0];
    int32_t countB = edgeInfo[1];
    int32_t minCount = (countB < countA) ? countB : countA;

    if (minCount == 0) {
        finderObj->entryCount = 0;
        return 0;
    }

    const uint32_t cb = finderObj->collectFunc;  // 400f4564 lw v0,28(s5)
    if (cb == 0) {
        finderObj->entryCount = 0;
        return 0;
    }

    int32_t entryCount = aomcc_edgeLinkFinder_collect(cb, finder, edgeInfo);  // 400f4570 jalr
    ::manager::CollisionEdgeLinkEntry* const entryBase = finderObj->entries.get();
    int32_t lastIdx = entryCount - 1;

    ::manager::CollisionEdgeLinkEntry* entry = entryBase;
    for (int32_t i = lastIdx; i >= 0; i--) {
        int32_t vertPtrs3[3];  // 3 vertex pointers from GetCollisionEdgePointerVertexPoint3
        GetCollisionEdgePointerVertexPoint3(reinterpret_cast<uint32_t*>(vertPtrs3), reinterpret_cast<uint32_t*>(entry));
        entry->vertex1LinkEntry = 0;
        entry->vertex0LinkEntry = 0;

        ::manager::CollisionEdgeLinkEntry* otherEntry = entryBase;
        for (int32_t j = lastIdx; j >= 0; j--) {
            if (entry != otherEntry) {
                int32_t otherVerts[2];
                GetCollisionEdgePointerVertexPoint(otherVerts, reinterpret_cast<int32_t*>(otherEntry));
                if (vertPtrs3[0] == otherVerts[0] || vertPtrs3[0] == otherVerts[1]) {
                    entry->vertex0LinkEntry = static_cast<int32_t>(reinterpret_cast<uintptr_t>(otherEntry));
                }
                if (vertPtrs3[1] == otherVerts[0] || vertPtrs3[1] == otherVerts[1]) {
                    entry->vertex1LinkEntry = static_cast<int32_t>(reinterpret_cast<uintptr_t>(otherEntry));
                }
            }
            ++otherEntry;
        }
        ++entry;
    }

    finderObj->entryCount = entryCount;
    return static_cast<int64_t>(entryCount);
}

// Exact port of ReconstructCollisionEdgeLinkDBVWallFinder (PREVIEW MANAGER 0x402A4658).
// UPGRADED: mods -- ReconstructCollisionEdgeLinkDBVWallFinder is hookable
inline int32_t ReconstructCollisionEdgeLinkDBVWallFinder(int32_t finder, int32_t* collisionDB) {
    AOM_MOD_HOOK(ReconstructCollisionEdgeLinkDBVWallFinder, finder, collisionDB);
    ::manager::CollisionEdgeLinkDB* const finderObj =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionEdgeLinkDB>(static_cast<uint32_t>(finder));
    if (finderObj->entryCount == 0)
        return 0;  // 400f468c -> 400f4778, no store

    const int32_t countA = collisionDB[0];
    const int32_t countB = collisionDB[1];
    const int32_t minCount = (countB < countA) ? countB : countA;  // 400f469c slt / 400f46a0 movn
    if (minCount == 0) {
        // 400f46a4 is a PLAIN beq, so its delay slot 400f46a8 `daddu s7,zero,zero` always runs and
        // control reaches 400f4768 `sw s7,32(s5)`: the field is cleared BEFORE the return.
        finderObj->entryCount = 0;
        return 0;
    }

    const uint32_t cb = finderObj->collectFunc;  // 400f46ac lw v0,28(s5)
    if (cb == 0) {
        finderObj->entryCount = 0;  // 400f46b4, the BEQL delay slot
        return 0;
    }

    const int32_t entryCount = aomcc_edgeLinkFinder_collect(cb, finder, collisionDB);  // 400f46b8 jalr ra,v0
    ::manager::CollisionEdgeLinkEntry* const entryBase = finderObj->entries.get();
    const int32_t lastIdx = entryCount - 1;

    ::manager::CollisionEdgeLinkEntry* entry = entryBase;
    for (int32_t i = lastIdx; i >= 0; i--) {
        int32_t vertPtrs3[3];
        GetCollisionEdgePointerVertexPoint3(reinterpret_cast<uint32_t*>(vertPtrs3),
                                            reinterpret_cast<uint32_t*>(entry));  // 400f46e4
        entry->vertex1LinkEntry = 0;
        entry->vertex0LinkEntry = 0;

        ::manager::CollisionEdgeLinkEntry* otherEntry = entryBase;
        for (int32_t j = lastIdx; j >= 0; j--) {
            if (entry != otherEntry) {
                int32_t otherVerts[2];
                GetCollisionEdgePointerVertexPoint(otherVerts,
                                                   reinterpret_cast<int32_t*>(otherEntry));  // 400f4710
                if (vertPtrs3[0] == otherVerts[0] || vertPtrs3[0] == otherVerts[1]) {
                    entry->vertex0LinkEntry = static_cast<int32_t>(reinterpret_cast<uintptr_t>(otherEntry));
                }
                if (vertPtrs3[1] == otherVerts[0] || vertPtrs3[1] == otherVerts[1]) {
                    entry->vertex1LinkEntry = static_cast<int32_t>(reinterpret_cast<uintptr_t>(otherEntry));
                }
            }
            ++otherEntry;  // 400f4758
        }
        ++entry;  // 400f4764
    }

    finderObj->entryCount = entryCount;  // 400f4768
    return entryCount;                   // 400f4770
}

// Exact port of SetCollisionEdgeLinkDBFinderVWallDirectionStatus (PREVIEW MANAGER 0x402a47b0):
// UPGRADED: mods -- SetCollisionEdgeLinkDBFinderVWallDirectionStatus is hookable
inline void SetCollisionEdgeLinkDBFinderVWallDirectionStatus(float* dst, const float* src) {
    AOM_MOD_HOOK(SetCollisionEdgeLinkDBFinderVWallDirectionStatus, dst, src);
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
}

// Exact port of InitCollisionFinder (RETAIL MANAGER 0x402B11E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A4940 -- collision finder 0x14 bytes: rely number -1 at +0x8, entries +0xC, links +0x10
// UPGRADED: mods -- InitCollisionFinder is hookable
inline uint32_t InitCollisionFinder(uint32_t* finder, uint32_t partition, int32_t capacity) {
    AOM_MOD_HOOK(InitCollisionFinder, finder, partition, capacity);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    void* entries =
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), static_cast<size_t>(capacity * 8), 4);
    void* dataBlocks =
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), static_cast<size_t>(capacity * 0xc), 4);

    finderObj->capacity = capacity;
    finderObj->relyNumber = 0xFFFFFFFFu;
    finderObj->entryArray.addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(entries));
    finderObj->twoWayLinkArray.addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(dataBlocks));

    if (entries == nullptr || dataBlocks == nullptr) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errCollisionFinderAlloc)));
        return 0;
    }

    finderObj->entryCount = 0;
    int32_t cap = static_cast<int32_t>(finderObj->capacity);
    int32_t i = (cap < 0) ? cap : 0;  // s1 = min(0, capacity)
    uint8_t* dataPtr = reinterpret_cast<uint8_t*>(dataBlocks);
    int32_t* entryPtr = reinterpret_cast<int32_t*>(entries);
    for (i = i - 1; i != -1; i--) {
        int32_t entryVal = entryPtr[0];
        entryPtr += 2;  // 8-byte stride (advanced before the delete, per the delay slot)
        if (entryVal != 0) {
            DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(dataPtr)));
        }
        dataPtr += 0xc;  // 12-byte stride
    }

    finderObj->entryCount = 0;
    return 1;
}

// Exact port of GetCollisionFinderWorkSize (PREVIEW MANAGER 0x402a4ae0):
// UPGRADED: mods -- GetCollisionFinderWorkSize is hookable
inline int GetCollisionFinderWorkSize(int numEntries) {
    AOM_MOD_HOOK(GetCollisionFinderWorkSize, numEntries);
    return numEntries * 0x14 + 0x66;
}

// Exact port of InitCollisionWideAreaSearchInfo (PREVIEW MANAGER 0x402A4C98)
// UPGRADED: mods -- InitCollisionWideAreaSearchInfo is hookable
inline void InitCollisionWideAreaSearchInfo(::manager::CollisionWideAreaSearchInfo* out) {
    AOM_MOD_HOOK(InitCollisionWideAreaSearchInfo, out);
    // Fixed source in MANAGER's own data window (1:1 PS2 address space).
    const uint8_t* src = ::kernel::ps2mem::ps2ptr<const uint8_t>(
        static_cast<std::uint32_t>(cell::manager::collisionWideAreaSearchInfoDefault));
    std::memcpy(out, src, sizeof(::manager::CollisionWideAreaSearchInfo));
}

// Exact port of DebugTestWideAreaSearch (PREVIEW MANAGER 0x402A4DD8):
// UPGRADED: mods -- DebugTestWideAreaSearch is hookable
inline int64_t DebugTestWideAreaSearch(::manager::CollisionWideAreaSearchInfo* searchRecord) {
    AOM_MOD_HOOK(DebugTestWideAreaSearch, searchRecord);
    float point1[4];  // sp+0
    float point2[4];  // sp+16
    GetGeometryPointerPosition(point1, &searchRecord->geometryPointer20);
    GetGeometryPointerPosition(point2, &searchRecord->geometryPointer60);
    return ClipCollisionDirect(reinterpret_cast<int32_t*>(&searchRecord->collisionPointA0),  // a0 = s0+0xA0
                               point1,                                                       // a1 = sp+0
                               point2,                                                       // a2 = sp+16
                               collisionWideAreaSearchGroup());                              // a3, sect6 0x40310A00
}

// Exact port of GetCollisionWideAreaSearch (PREVIEW MANAGER 0x402a4cf0):
// UPGRADED: mods -- GetCollisionWideAreaSearch is hookable
inline int32_t GetCollisionWideAreaSearch(::manager::CollisionWideAreaSearchInfo* searchState) {
    AOM_MOD_HOOK(GetCollisionWideAreaSearch, searchState);
    int32_t state = searchState->result;
    int32_t* counter = &searchState->waitFrames;

    if (state == 0) {
        // Increment and check counter
        int32_t count = *counter;
        *counter = count + 1;

        if (count > 0) {
            // Transform two search points
            float point1[4];
            float point2[4];
            GetGeometryPointerPosition(point1, &searchState->geometryPointer20);
            GetGeometryPointerPosition(point2, &searchState->geometryPointer60);

            int64_t result = ClipCollisionDirect(reinterpret_cast<int32_t*>(&searchState->collisionPointA0), point1,
                                                 point2, collisionWideAreaSearchGroup());

            // Reset counter
            *counter = 0;

            // Set state based on result
            state = (result == 0) ? 1 : 2;
            searchState->result = state;
        } else {
            state = searchState->result;
        }
    }

    return state;
}

// Exact port of RequestCollisionWideAreaSearch (PREVIEW MANAGER 0x402A4D80):
// UPGRADED: mods -- RequestCollisionWideAreaSearch is hookable
inline int32_t RequestCollisionWideAreaSearch(::manager::CollisionWideAreaSearchInfo* searchReq, int32_t param2,
                                              void* geomPtr) {
    AOM_MOD_HOOK(RequestCollisionWideAreaSearch, searchReq, param2, geomPtr);
    searchReq->waitFrames = 0;
    searchReq->result = 0;
    CopyGeometryPointer(&searchReq->geometryPointer20,
                        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(param2)));
    CopyGeometryPointer(&searchReq->geometryPointer60, reinterpret_cast<::manager::GeometryPointer*>(geomPtr));
    return 0;
}

// Exact port of GetGeometryPointerCollisionDB (PREVIEW MANAGER 0x402ACBD0):
// UPGRADED: mods -- GetGeometryPointerCollisionDB is hookable
inline uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo) {
    AOM_MOD_HOOK(GetGeometryPointerCollisionDB, geo);
    int32_t type = geo->state;
    // 400fcbd4/d8: sltiu v0,v1,9 / beq -> 0x400fcc00 (return 0). Unsigned, so type<0 lands here too.
    if (static_cast<uint32_t>(type) >= 9u)
        return nullptr;
    // Table: types 2,3,4,5 -> 0x402acbf8 (return geo); types 0,1,6,7,8 -> 0x402acc00 (return 0).
    return (type >= 2 && type <= 5) ? reinterpret_cast<uint8_t*>(geo) : nullptr;
}

void MakeGeometryPointerCollisionInfo(float p1, float p2, ::manager::GeometryPointer* out, const float* localPos,
                                      const int32_t* collResult);

inline void MakeGeometryPointerCollisionInfo(float p1, float p2, ::manager::GeometryPointer* out, const float* localPos,
                                             const int32_t* collResult);
// Exact port of GetGeometryPointerWithCollisionAttributeJudgeFunc (PREVIEW MANAGER 0x402ACC08):
// UPGRADED: mods -- GetGeometryPointerWithCollisionAttributeJudgeFunc is hookable
inline int32_t GetGeometryPointerWithCollisionAttributeJudgeFunc(::manager::GeometryPointer* out, int32_t obj,
                                                                 void* judgeFunc) {
    AOM_MOD_HOOK(GetGeometryPointerWithCollisionAttributeJudgeFunc, out, obj, judgeFunc);
    alignas(16) int32_t collResult[4] = {};
    int32_t found = GetLayoutObjCollisionDBWithTargetAttributeJudgeFunc(collResult, obj, judgeFunc);
    if (found != 0) {
        MakeGeometryPointerCollisionInfo(
            0.0f, 0.0f, out, ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::kernel::ZeroPoint)),
            collResult);
    }
    return found;
}

// Exact port of InitialCollisionFinder (RETAIL MANAGER 0x40320410)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x403109F0 -- the collision finder is 0x14 bytes, all zero in both builds
inline const uint32_t InitialCollisionFinder[sizeof(::manager::CollisionFinder) / 4] = {0, 0, 0, 0, 0};

struct KPrintfContext;
void iosSetKPrintfLocateContext(float x, float y, KPrintfContext& ctx);
void kprintfContext(void* ctx, const char* fmt, ...);
float DEBUG_disp_collision_attribute_info(uint64_t attr, void* ctx, float x, float y, float lineH);

inline int DebugGetParentCharColAttr(void* outAttr, int32_t obj);  // debug/debug_parent_char_col_attr.h

// Exact port of DEBUG_disp_collision_attribute_info_extend (RETAIL MANAGER 0x40201AD0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40201AA0 -- the attribute comes from DebugGetParentCharColAttr
// UPGRADED: mods -- DEBUG_disp_collision_attribute_info_extend is hookable
inline float DEBUG_disp_collision_attribute_info_extend(int32_t obj, void* ctx, float x, float y, float lineH) {
    AOM_MOD_HOOK(DEBUG_disp_collision_attribute_info_extend, obj, ctx, x, y, lineH);
    uint64_t attribute = 0;
    if (DebugGetParentCharColAttr(&attribute, obj) != 1) {  // 40201b0c
        return y;
    }
    iosSetKPrintfLocateContext(x, y, *static_cast<KPrintfContext*>(ctx));

    uint8_t* const lc = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    const char* name = "-----";  // 0x40315558
    const int32_t parent = GetLayoutParentObj(lc);
    if (parent != 0) {
        ::manager::LayoutClass* const plc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent)));
        name = ::kernel::ps2mem::ps2ptr<const char>(plc->name.addr);
    }
    kprintfContext(ctx, "%s", name);

    return DEBUG_disp_collision_attribute_info(attribute, ctx, x, y + lineH * 0x1.333332p+0f, lineH);
}

uint32_t GAMEUTIL_get_parent_collision_attribute(uint64_t* outAttribute, uint64_t collisionObj);

uint8_t* GetCollisionDBPlane(uint8_t* collResult);
// GetPlaneSlopeDegree (0x402AE3C8).  a0 is a PLANE-NORMAL FLOAT POINTER: the body's only
//   read of it is `lwc1 f12,4(a0)` (relocated2 0x400FE3DC), i.e. plane[1] as a float.
//   Sole definition: src/manager/motion/motion_matrix_walk.h (inline, manager::).
float GetPlaneSlopeDegree(const float* plane);

// Exact port of charrootdyn_getGPPlaneInfoByCollisionDBData (RETAIL MANAGER 0x40264630)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025EED0 -- character class offsets
// UPGRADED: mods -- charrootdyn_getGPPlaneInfoByCollisionDBData is hookable
inline void charrootdyn_getGPPlaneInfoByCollisionDBData(::manager::CharacterClass* obj, uint8_t* param) {
    AOM_MOD_HOOK(charrootdyn_getGPPlaneInfoByCollisionDBData, obj, param);
    using namespace vu0;

    // Callees are declared at manager:: scope above this function (GetCollisionDBPlane,
    // GetPlaneSlopeDegree) and earlier in the TU (GetCollisionDBAttributeAdr
    // (int32_t -> int32_t), GetPlaneZTopYPlaneCoordQuaternion, GetTurnYAngleFromGlobalDir).

    // Stack: 64 bytes
    alignas(16) float stack[16];

    // External function calls (4025eeec-4025ef00). s0 = the FIRST call's return (captured in the
    // 0x400aeefc delay slot); v0 = the SECOND call's return, read by the ld at 0x400aef04.
    uint8_t* result1 = GetCollisionDBPlane(param);
    // GetCollisionDBAttributeAdr: param cast to int32_t (PS2 pointer)
    int32_t attrAdr2 = ::manager::GetCollisionDBAttributeAdr(param);
    void* result2 = reinterpret_cast<void*>(static_cast<uintptr_t>(attrAdr2));

    // Load 64-bit value from result2 and store to obj (4025ef04-4025ef10)
    uint64_t val = *reinterpret_cast<uint64_t*>(result2);
    obj->lastParentColAttr = val;
    obj->parentColAttr = val;

    // Call external and store result (4025ef0c-4025ef18)
    float floatResult = GetPlaneSlopeDegree(reinterpret_cast<const float*>(result1));
    obj->parentPlaneSlopeDegree = floatResult;

    // Load vec4 from result1 and store to obj (4025ef1c-4025ef2c)
    vec4f loaded = load(result1);
    store(obj->parentPlane, loaded);

    GetPlaneZTopYPlaneCoordQuaternion(stack, reinterpret_cast<const float*>(result1));

    // VU0 quaternion operations (4025ef30-4025ef6c)
    void* quatPtr =
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj->layout.quatPtr.addr));  // 400aef14 lw s2,316(s1)
    vec4f vf4 = load(quatPtr);

    // Quaternion operations (similar to previous quat-to-matrix patterns)
    vec4f vf5 = vmul(vf4, vf4);  // vf5 = vf4²
    vec4f vf6 = vmr32(vf4);      // rotate
    vec4f vf7 = vmul(vf6, vf4);  // vf7 = rotated * vf4
    vf6 = vmr32(vf6);            // rotate again
    vec4f vf8 = vmul(vf6, vf4);  // vf8 = rotated² * vf4

    // Build the rotated Z-axis, PER-LANE (disasm 0x400aef4c-0x400aef68; vsub.w clears ONLY lane w,
    // NOT the whole vector — the prior port zeroed everything and stored {1,1,1,1}).
    vf6.z = VF00.z - vf5.x;   // vsubbc.z.x vf6,vf0,vf5
    vf6.z = vf6.z - vf5.y;    // vsubbc.z.y vf6,vf6,vf5
    vf6.y = vf7.y + vf7.w;    // vaddbc.y.w vf6,vf7,vf7
    vf6.x = vf8.x - vf8.y;    // vsubbc.x.y vf6,vf8,vf8
    vf6.w = VF00.w - VF00.w;  // vsub.w vf6,vf0,vf0  (= 0)
    vf5.w = VF00.w + VF00.w;  // vadd.w vf5,vf0,vf0  (= 2)
    vf6.x = vf6.x * vf5.w;    // vmulbc.xyz.w vf6,vf6,vf5
    vf6.y = vf6.y * vf5.w;
    vf6.z = vf6.z * vf5.w;
    vf6.z = vf6.z + VF00.w;  // vaddbc.z.w vf6,vf6,vf0  (+1 diagonal)

    // Store rotated Z-axis (2(xz-wy), 2(yz+wx), 1-2x^2-2y^2, 0) at sp+16
    store(stack + 4, vf6);

    // Final external call (4025ef70-4025ef78)
    float finalResult = GetTurnYAngleFromGlobalDir(stack, stack + 4);
    obj->parentPlaneTurnYAngle = finalResult;
}

// Exact port of GetCollisionCameraAttributeShareArray (RETAIL MANAGER 0x402A7C18)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029B960 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionCameraAttributeShareArray is hookable
inline void GetCollisionCameraAttributeShareArray(uint64_t outAttr, uint64_t geoPtr) {
    AOM_MOD_HOOK(GetCollisionCameraAttributeShareArray, outAttr, geoPtr);
    uint32_t cameraAttr = 0;

    // Get collision cell descriptor
    int* cellDesc = reinterpret_cast<int*>(GetGeometryPointerCollisionDB(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uintptr_t>(geoPtr))));

    // Get layout class from first field
    int layoutAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cellDesc[0])))));
    ::manager::LayoutClass* layoutCls =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutAddr));

    const ::manager::CollisionDbHeader* const dbHeader =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutCls->collisionData.addr)->header20.get();

    uint64_t* out = reinterpret_cast<uint64_t*>(static_cast<std::uintptr_t>(outAttr));

    if (!((dbHeader->version <= 4) || (dbHeader->cameraAttributeShareArrayNumber == 0))) {
        // Decode material ID from cellDesc[1]
        if (cellDesc[0] == 0) {
            cameraAttr = 0xffffffff;
        } else {
            uint32_t surfIndex = cellDesc[1] & ::manager::kCollisionSurfIndexMask;  // Lower 24 bits = index
            const uint32_t groupIdx = (cellDesc[1] >> ::manager::kCollisionSurfGroupShift) &
                                      ::manager::kCollisionSurfGroupMask;  // Bits 24-30 = table index
            layoutAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cellDesc[0])))));
            layoutCls = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutAddr));
            ::manager::CollisionDbHeader* const db =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutCls->collisionData.addr)->header20.get();

            // Sign bit determines lookup path
            if (cellDesc[1] < 0) {
                // Path A: direct lookup via 16-bit table
                cameraAttr = db->groups.get()[groupIdx].cameraAttributes.get()[surfIndex];
            } else {
                // Path B: indirect lookup via two-level table
                cameraAttr = ::kernel::ps2mem::ps2ptr<uint16_t>(
                    db->cameraAttributeShareArray
                        .addr)[db->groups.get()[groupIdx].multiDepSurfaceSlots.get()[surfIndex]];
            }
        }

        // Write encoded material ID to output
        if (outAttr != 0) {
            *out = (uint64_t)(int32_t)(cameraAttr << 0xf);  // Shift material ID left by 15
            *(uint32_t*)(out + 1) = 0x3f800000;             // Write 1.0f (float constant)
        }
        return;
    }
    // Alternate path when material table is missing
    int* fallbackCell = reinterpret_cast<int*>(GetGeometryPointerCollisionDB(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uintptr_t>(geoPtr))));
    layoutAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(fallbackCell[0])))));
    layoutCls = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutAddr));
    ::manager::CollisionDbHeader* const attrDb =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutCls->collisionData.addr)->header20.get();

    const uint32_t fallbackGroup =
        (fallbackCell[1] >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    uint32_t surfIndex = fallbackCell[1] & ::manager::kCollisionSurfIndexMask;
    uint32_t attrIdx;

    int fallbackLayout = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(fallbackCell[0])))));
    ::manager::CollisionDbHeader* const fallbackDb =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<uint32_t>(fallbackLayout))->collisionData.addr)
            ->header20.get();

    // Sign bit determines lookup path
    if (fallbackCell[1] < 0) {
        const ::manager::CollisionDbGroup* const group = &fallbackDb->groups.get()[fallbackGroup];
        if (group->compact == 0) {
            // Path A1: 52-byte stride lookup at offset +0x30
            attrIdx = static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(group->surfaces.addr)[surfIndex].attribute);
        } else {
            // Path A2: 20-byte stride lookup
            attrIdx = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(group->surfaces.addr)[surfIndex]
                          .attribute;
        }
    } else {
        // Path B: 64-byte stride lookup at offset +0x3c
        attrIdx = static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCornerSurface>(
                fallbackDb->cornerSurfaces
                    .addr)[fallbackDb->groups.get()[fallbackGroup].multiDepSurfaceSlots.get()[surfIndex]]
                .attribute);
    }

    // Load attribute from table and mask bits 15-20
    uint64_t attribute = *::kernel::ps2mem::ps2ptr<uint64_t>(
        static_cast<std::uint32_t>(static_cast<int>(attrDb->attributes.addr) + attrIdx * 0x10));
    *(uint32_t*)(out + 1) = 0x3f800000;
    *out = attribute & ::manager::kCollisionAttrCameraMask;
}

inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of GetCollisionDBEdgeVertexPoint3 (RETAIL MANAGER 0x402AF120)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A2900 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBEdgeVertexPoint3 is hookable
inline void GetCollisionDBEdgeVertexPoint3(uint32_t* output, uint32_t* param2, int param3) {
    AOM_MOD_HOOK(GetCollisionDBEdgeVertexPoint3, output, param2, param3);
    // Local overrides for collGetVertexPoints3* to match this callsite's argument types.
    // (File-scope forward-decls use void** / uint64_t; this function uses uint32_t* / void*.)

    alignas(16) uint32_t stackArray[4] = {};

    uint32_t val1 = param2[1];
    uint32_t lowerBits = val1 & ::manager::kCollisionSurfIndexMask;  // Lower 24 bits
    uint32_t midBits =
        (val1 >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;  // Bits 24-30 (7 bits)
    bool signBit = (int)val1 < 0;                                                            // Bit 31 (sign)

    ::manager::LayoutClass* objPtr =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param2[0])));

    if (signBit) {
        // Negative: use collGetVertexPoints3Comp
        collGetVertexPoints3Comp(stackArray, nullptr, objPtr, midBits, lowerBits);
    } else {
        // Positive: use collGetVertexPoints3Full with complex pointer arithmetic
        ::manager::LayoutClass* obj = objPtr;

        ::manager::CollisionDbHeader* const collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(obj->collisionData.addr)->header20.get();
        const uint32_t layer2 =
            static_cast<uint32_t>(collData->groups.get()[midBits].multiDepSurfaceSlots.get()[lowerBits]);

        collGetVertexPoints3Full(
            stackArray, nullptr,
            static_cast<int>(obj->collisionWork +
                             static_cast<uint32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints))),
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(obj->collisionWork)->groups,
            static_cast<int>(obj->nodeMatrices4.addr), static_cast<int>(collData->groups.addr),
            static_cast<int>(collData->vertexGroupLists.addr),
            static_cast<int>(collData->cornerSurfaces.addr + layer2 * 0x40));
    }

    uint32_t idx0 = param3;
    uint32_t idx1 = triEdgeNextVertex[param3];
    uint32_t idx2 = triEdgePrevVertex[param3];

    output[0] = stackArray[idx0];
    output[1] = stackArray[idx1];
    output[2] = stackArray[idx2];
}

// Exact port of CheckCollisionFinderAlive (RETAIL MANAGER 0x402B15F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A4BF8 -- collision finder: entries +0x8 -> +0xC, links +0xC -> +0x10
// UPGRADED: mods -- CheckCollisionFinderAlive is hookable
inline int32_t CheckCollisionFinderAlive(int32_t* finder) {
    AOM_MOD_HOOK(CheckCollisionFinderAlive, finder);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    bool alive = false;

    if ((finderObj->entryArray.addr != 0) && (alive = true, finderObj->twoWayLinkArray.addr == 0)) {
        alive = false;
    }

    return alive;
}
