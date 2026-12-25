#include "../../geometry/layout_class_struct.h"
#include "../collision_db_header_struct.h"
#include "../collision_finder_hit_struct.h"
// Exact port of ClipCollisionFinderWithKeep4DSlopeLimit (RETAIL MANAGER 0x402A5E90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40299F20 -- each entry is transformed from the start point
// first; codes 5/6 move the slope start; the keep fallback is collConstraintSolver4D
// UPGRADED: mods -- ClipCollisionFinderWithKeep4DSlopeLimit is hookable
inline int32_t ClipCollisionFinderWithKeep4DSlopeLimit(float slope, uint8_t* outResult, const float* startPos,
                                                       const uint8_t* rayCtx, const float* endPos,
                                                       const int32_t* finder) {
    AOM_MOD_HOOK(ClipCollisionFinderWithKeep4DSlopeLimit, slope, outResult, startPos, rayCtx, endPos, finder);
    alignas(16) uint8_t fr[224] = {};

    uint8_t* const out = outResult;
    const int32_t* const keepList = reinterpret_cast<const int32_t*>(endPos);
    const ::manager::CollisionFinder* const keepListObj = reinterpret_cast<const ::manager::CollisionFinder*>(keepList);
    const ::manager::CollisionEdgeLinkDB* const slopeList =
        reinterpret_cast<const ::manager::CollisionEdgeLinkDB*>(finder);
    int32_t found = 0;

    std::memcpy(out, rayCtx, 16);

    if (slopeList != nullptr && slopeList->entryCount != 0) {
        std::memcpy(fr + 0, startPos, 16);
        uint8_t* entry = reinterpret_cast<uint8_t*>(slopeList->entries.get());
        for (int32_t i = slopeList->entryCount - 1; i != -1; --i, entry += sizeof(::manager::CollisionEdgeLinkEntry)) {
            transformCollisionPoint(reinterpret_cast<float*>(fr + 112), reinterpret_cast<const int32_t*>(entry),
                                    reinterpret_cast<const float*>(fr + 0), 1);
            const uint32_t code = collisionMultiDepSurfBoundary(
                slope, fr + 32, fr + 16, fr + 112, out, entry,
                reinterpret_cast<uint8_t*>(const_cast<::manager::CollisionEdgeLinkDB*>(slopeList)));
            if (code == 0)
                continue;
            if (code - 5 < 2)
                std::memcpy(fr + 0, fr + 96, 16);
            found = static_cast<int32_t>(code);
            std::memcpy(out, fr + 96, 16);
            std::memcpy(out + 16, fr + 16, 16);
            std::memcpy(out + 32, entry, 8);
        }
    }

    int32_t count = keepListObj->entryCount;
    if (keepListObj->capacity < count)
        count = keepListObj->capacity;
    if (count == 0)
        return found;
    const uint8_t* entry = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(keepListObj->entryArray.addr));
    for (int32_t i = count - 1; i != -1; --i, entry += 8) {
        if (*reinterpret_cast<const int32_t*>(entry) == 0)
            continue;
        transformCollisionPoint(reinterpret_cast<float*>(fr + 96), reinterpret_cast<const int32_t*>(entry), startPos,
                                1);
        std::memcpy(fr + 112, out, 16);
        const int32_t r = static_cast<int32_t>(testSegmentGeometryIntersection(
            slope, reinterpret_cast<int32_t*>(fr + 16), reinterpret_cast<int32_t*>(fr + 0),
            reinterpret_cast<const float*>(fr + 96), reinterpret_cast<const float*>(fr + 112),
            *reinterpret_cast<const uint64_t*>(entry)));
        bool hit = false;
        if (r == 1) {
            hit = true;
            std::memcpy(fr + 112, fr + 80, 16);
        }
        if (r == 0 && collConstraintSolver4D(
                          slope, reinterpret_cast<uint32_t*>(fr + 16), reinterpret_cast<uint32_t*>(fr + 0),
                          reinterpret_cast<const float*>(fr + 96), startPos,
                          reinterpret_cast<const uint32_t*>(fr + 112), reinterpret_cast<const int32_t*>(entry)) != 0)
            hit = true;
        if (!hit)
            continue;
        found = hit;
        std::memcpy(out, fr + 80, 16);
        std::memcpy(out + 16, fr + 0, 16);
        std::memcpy(out + 32, entry, 8);
    }
    return found;
}

inline std::int32_t ClipCollisionFinderWithKeep4DSlopeLimitCB(std::uint8_t* outHit, std::uint8_t* a1_endPos,
                                                              const std::uint8_t* srcQuad,
                                                              const std::int32_t* collFinder, std::uint8_t* volList,
                                                              std::int32_t filterCB, std::int32_t hitCB,
                                                              std::uint8_t* userData, float limit);
inline void getBossDBInfo(uint8_t* out, const uint8_t* in);

// Exact port of SlideCollisionFinder4DCB (RETAIL MANAGER 0x402ADFC8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029AF48 -- the callback path is Keep4DSlopeLimitCB; a hit fills the
// +0x30 block (the binary's inline expansion of getBossDBInfo); callback is a PS2 code word
// UPGRADED: mods -- SlideCollisionFinder4DCB is hookable
inline int32_t SlideCollisionFinder4DCB(uint8_t* workCtx, const float* startPosPtr, const float* endPosPtr,
                                        uint8_t* params, uint8_t* collObjList, void* callback, int32_t callbackParam,
                                        float radius, float slideThreshold) {
    AOM_MOD_HOOK(SlideCollisionFinder4DCB, workCtx, startPosPtr, endPosPtr, params, collObjList, callback,
                 callbackParam, radius, slideThreshold);
    alignas(16)::manager::CollisionFinderHit sp0 = {};
    alignas(16) float sp50[4] = {};
    alignas(16) float sp60[4] = {};
    const uint32_t callbackWord = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(callback));

    std::memcpy(sp50, startPosPtr, 16);
    std::memcpy(sp60, endPosPtr, 16);
    reinterpret_cast<::manager::SlideCollisionResult*>(workCtx)->bossInfo.found = 0;
    int32_t hit;
    if (callbackWord != 0)
        hit = ClipCollisionFinderWithKeep4DSlopeLimitCB(
            reinterpret_cast<uint8_t*>(&sp0), reinterpret_cast<uint8_t*>(sp50), reinterpret_cast<const uint8_t*>(sp60),
            reinterpret_cast<const int32_t*>(params), collObjList, static_cast<int32_t>(callbackWord), 0,
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(callbackParam))), radius);
    else
        hit = ClipCollisionFinderWithKeep4DSlopeLimit(
            radius, reinterpret_cast<uint8_t*>(&sp0), sp50, reinterpret_cast<const uint8_t*>(sp60),
            reinterpret_cast<const float*>(params), reinterpret_cast<const int32_t*>(collObjList));
    if (hit == 0)
        return 0;
    getBossDBInfo(reinterpret_cast<uint8_t*>(&reinterpret_cast<::manager::SlideCollisionResult*>(workCtx)->bossInfo),
                  reinterpret_cast<const uint8_t*>(&sp0));
    return static_cast<int32_t>(collisionSegmentBspTraverse(
        radius, slideThreshold, workCtx, reinterpret_cast<uint8_t*>(&sp0), reinterpret_cast<uint8_t*>(sp60), params,
        collObjList, callbackWord, callbackParam));
}

// Exact port of SlideCollisionFinder4D (RETAIL MANAGER 0x402ADDA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A1A48 -- a full body (preview tail-called the CB finder); a hit
// fills the +0x30 block before the slide pass
// UPGRADED: mods -- SlideCollisionFinder4D is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools, so the
// source-level position of f12/f13 against the five GPR arguments is not decidable from this
// code.  CHOICE: floats last -- the order SlideCollisionFinder4DCB above uses.
inline int32_t SlideCollisionFinder4D(uint8_t* workCtx, const float* startPosPtr, const float* endPosPtr,
                                      uint8_t* params, uint8_t* collObjList, float radius, float slideThreshold) {
    AOM_MOD_HOOK(SlideCollisionFinder4D, workCtx, startPosPtr, endPosPtr, params, collObjList, radius, slideThreshold);
    alignas(16)::manager::CollisionFinderHit sp0 = {};
    alignas(16) float sp50[4] = {};
    alignas(16) float sp60[4] = {};
    std::memcpy(sp50, startPosPtr, 16);
    std::memcpy(sp60, endPosPtr, 16);
    reinterpret_cast<::manager::SlideCollisionResult*>(workCtx)->bossInfo.found = 0;
    if (ClipCollisionFinderWithKeep4DSlopeLimit(
            radius, reinterpret_cast<uint8_t*>(&sp0), sp50, reinterpret_cast<const uint8_t*>(sp60),
            reinterpret_cast<const float*>(params), reinterpret_cast<const int32_t*>(collObjList)) == 0)
        return 0;
    getBossDBInfo(reinterpret_cast<uint8_t*>(&reinterpret_cast<::manager::SlideCollisionResult*>(workCtx)->bossInfo),
                  reinterpret_cast<const uint8_t*>(&sp0));
    return static_cast<int32_t>(
        collisionSegmentBspTraverse(radius, slideThreshold, workCtx, reinterpret_cast<uint8_t*>(&sp0),
                                    reinterpret_cast<uint8_t*>(sp60), params, collObjList, 0, 0));
}

inline void RelocateTwoWayLinkHeader(int32_t header);  // later in this TU

// Exact port of RelocateCollisionWork (PREVIEW MANAGER 0x4029B308)
// UPGRADED: mods -- RelocateCollisionWork is hookable
// Lays the work block's arrays out from `work`; InitCollisionWork and the garbage-move callback
// 0x402A43D0 both call it.
inline void RelocateCollisionWork(int32_t work, int32_t params) {
    AOM_MOD_HOOK(RelocateCollisionWork, work, params);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::LayoutCollisionWork* const w = ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(work));
    // The array address is re-read for every store, after RelocateModifiedManager returns (4029b3b0..3c8).
    const auto groupAt = [w](int32_t n) {
        return &ps2ptr<::manager::CollisionWorkGroup>(static_cast<uint32_t>(w->groups))[n];
    };
    SetLayoutClassCollisionWorkAdr(ps2ptr<::manager::LayoutClass>(static_cast<uint32_t>(w->owner)), work);  // 4029b348
    const ::manager::CollisionDbHeader* const header =
        ps2ptr<::manager::CollisionDbHeader>(static_cast<uint32_t>(params));
    const int32_t groupCount = header->groupCount;  // 4029b34c
    RelocateTwoWayLinkHeader(work + 0x10);          // 4029b350
    int32_t buf = work + 0x90;
    w->groups = buf;  // 4029b368
    buf += groupCount * 96;
    if (groupCount > 0) {  // 4029b36c blez
        for (int32_t i = 0; i < groupCount; ++i) {
            const ::manager::CollisionDbGroup* const e = &header->groups.get()[i];
            const int32_t vert = e->vertexCount, surf = e->surfaceCount;
            groupAt(i)->vertexPoints.elements = RelocateModifiedManager(&groupAt(i)->vertexPoints, vert, buf);
            buf += GetSizeOfModifiedManagerWork(vert) + vert * 16;
            groupAt(i)->vertexNormals.elements = RelocateModifiedManager(&groupAt(i)->vertexNormals, vert, buf);
            buf += GetSizeOfModifiedManagerWork(vert) + vert * 16;
            groupAt(i)->surfacePlanes.elements = RelocateModifiedManager(&groupAt(i)->surfacePlanes, surf, buf);
            buf += GetSizeOfModifiedManagerWork(surf) + surf * 16;
            groupAt(i)->surfaceBoundaries.elements = RelocateModifiedManager(&groupAt(i)->surfaceBoundaries, surf, buf);
            buf += GetSizeOfModifiedManagerWork(surf) + surf * 16;
        }
    }
    const int32_t sharedA = header->multiDepVertexCount, sharedB = header->multiDepSurfaceCount;  // 4029b47c/88
    w->multiDepVertexPoints.elements = RelocateModifiedManager(&w->multiDepVertexPoints, sharedA, buf);
    buf += GetSizeOfModifiedManagerWork(sharedA) + sharedA * 16;
    w->multiDepVertexNormals.elements = RelocateModifiedManager(&w->multiDepVertexNormals, sharedA, buf);
    buf += GetSizeOfModifiedManagerWork(sharedA) + sharedA * 16;
    w->multiDepSurfacePlanes.elements = RelocateModifiedManager(&w->multiDepSurfacePlanes, sharedB, buf);
    buf += GetSizeOfModifiedManagerWork(sharedB) + sharedB * 16;
    w->multiDepSurfaceBoundaries.elements = RelocateModifiedManager(&w->multiDepSurfaceBoundaries, sharedB, buf);
    buf += GetSizeOfModifiedManagerWork(sharedB) + sharedB * 16;
}

// Exact port of GetCollisionWorkSize (PREVIEW MANAGER 0x4029b7a0):
// UPGRADED: mods -- GetCollisionWorkSize is hookable
inline int32_t GetCollisionWorkSize(const ::manager::CollisionDbHeader* collClass) {
    AOM_MOD_HOOK(GetCollisionWorkSize, collClass);
    int32_t numGroups = collClass->groupCount;
    int32_t totalSize = numGroups * 0x60 + 0x90;

    if (numGroups > 0) {
        const ::manager::CollisionDbGroup* const groupBase = collClass->groups.get();
        for (int i = 0; i < numGroups; i++) {
            const ::manager::CollisionDbGroup* const group = &groupBase[i];
            int32_t vertCount = group->vertexCount;
            int32_t faceCount = group->surfaceCount;
            totalSize += GetSizeOfModifiedManagerWork(vertCount) * 2 + vertCount * 0x20 +
                         GetSizeOfModifiedManagerWork(faceCount) * 2 + faceCount * 0x20;
        }
    }

    int32_t extraVerts = collClass->multiDepVertexCount;
    int32_t extraFaces = collClass->multiDepSurfaceCount;
    totalSize += GetSizeOfModifiedManagerWork(extraVerts) * 2 + extraVerts * 0x20 +
                 GetSizeOfModifiedManagerWork(extraFaces) * 2 + extraFaces * 0x20 + 0x33;
    return totalSize;
}

// Exact port of GetCollisionCameraAttributeShareArrayNumber (RETAIL MANAGER 0x402A7B80)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029B8C8 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionCameraAttributeShareArrayNumber is hookable
inline int32_t GetCollisionCameraAttributeShareArrayNumber(int32_t geoPtr) {
    AOM_MOD_HOOK(GetCollisionCameraAttributeShareArrayNumber, geoPtr);
    if (!CheckLegalCollisionGP(
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(geoPtr)))) {
        return -1;
    }
    const int32_t* collDB = reinterpret_cast<const int32_t*>(GetGeometryPointerCollisionDB(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoPtr))));
    ::manager::LayoutClass* layoutClass =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collDB[0])));
    const ::manager::CollisionDbHeader* const header =  // 400eb8fc lw v1,32(v1)
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass->collisionData.addr)->header20.get();
    int32_t arrayNum = -1;
    if (header->version > 4 && header->cameraAttributeShareArrayNumber != 0) {
        if (collDB[0] == 0) {
            arrayNum = 1;
        } else {
            // Unused call to GetLayoutClass in original
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collDB[0])));
            arrayNum = 1;
        }
    }
    int32_t result = 1;
    if (arrayNum >= 0) {
        result = arrayNum;
    }
    return result;
}

inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
inline int32_t glBegin(int32_t primType);                       // render/gl.h
inline void glBlendFunc(int32_t srcFactor, int64_t dstFactor);  // render/camera_blur_params.h

// Exact port of DebugDispCollisionDBEdge (RETAIL MANAGER 0x402A89E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029C728 -- no GetGlDebugSw gate
// UPGRADED: mods -- DebugDispCollisionDBEdge is hookable
inline void DebugDispCollisionDBEdge(const int32_t* collResult, int edgeIdx) {
    AOM_MOD_HOOK(DebugDispCollisionDBEdge, collResult, edgeIdx);
    ::glLoadMatrixf(::UnitMatrix);        // 402a8a0c
    ::glEnable(3);                        // 402a8a14
    ::kernel::iosDlPushLayer(23);         // 402a8a1c
    glBegin(2);                           // 402a8a24
    glBlendFunc(5, 6);                    // 402a8a30
    ::glZOffset(0x1.147ae0p+0f);          // 402a8a44 (0x3F8A3D70)
    ::glEnd();                            // 402a8a4c
    ::glColor4f(0.0f, 1.0f, 0.0f, 1.0f);  // 402a8a64
    glBegin(8);                           // 402a8a6c
    ::glEnable(7);                        // 402a8a74
    glBlendFunc(5, 1);                    // 402a8a80
    ::glEnd();                            // 402a8a88

    const uint32_t packed = static_cast<uint32_t>(collResult[1]);
    const uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    const uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* lc =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));  // 402a8ab0

    alignas(16) int32_t vertPtrs[4] = {};  // sp+16
    if (static_cast<int32_t>(packed) < 0) {
        collGetVertexPoints3Comp(vertPtrs, nullptr, lc, groupIdx, surfIdx);  // 402a8ad0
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
                             static_cast<int32_t>(vertSurfIdx) * 0x40));  // 402a8b34
    }
    int32_t line[2];  // sp+0
    line[0] = vertPtrs[edgeIdx];
    line[1] = vertPtrs[kEdgeNextVertex[edgeIdx]];  // the {1,2,0} table at 0x40328E48
    glBegin(1);                                    // 402a8b68
    ::glVertex4fv(::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(line[0])));  // 402a8b70
    ::glVertex4fv(::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(line[1])));  // 402a8b78
    ::glEnd();                                                                             // 402a8b80
    glBegin(8);                                                                            // 402a8b88
    glBlendFunc(5, 6);                                                                     // 402a8b94
    ::glEnd();                                                                             // 402a8b9c
    glBegin(8);                                                                            // 402a8ba4
    ::glZOffset(1.0f);                                                                     // 402a8bb4
    ::glEnable(8);                                                                         // 402a8bbc
    glBlendFunc(5, 6);                                                                     // 402a8bc8
    ::glEnd();                                                                             // 402a8bd0
    ::kernel::iosDlPopLayer();                                                             // 402a8bd8
    ::glEnable(3);                                                                         // 402a8be0
}

void GetCollisionDBEdgeInfo(int32_t* out, int32_t collResult);  // 0x40296490
void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);  // 0x40290300
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2,
                              int t3);  // 0x40291798

// Exact port of DebugDispManualEdgeCollisionDB (RETAIL MANAGER 0x402A98E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029D650 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- DebugDispManualEdgeCollisionDB is hookable
inline void DebugDispManualEdgeCollisionDB(const int32_t* collResult, const float* color, int32_t zTest) {
    AOM_MOD_HOOK(DebugDispManualEdgeCollisionDB, collResult, color, zTest);
    // MANAGER .data 0x403191C0 = {1,2,0}: the far endpoint of edge i.  Baked as static data per
    // the kProbeTable convention further down this file.
    static const int32_t kEdgeFarVertex[3] = {1, 2, 0};

    int32_t edge[12];           // sp+0   3 x {handle, packed, edgeIdx, edgeFlag}
    alignas(16) float line[8];  // sp+48  the 2-vertex strip handed to glDrawLineStrip
    // sp+96, collGetVertexPoints3* output.
    alignas(16) int32_t vtx[4] = {};
    vtx[0] = vtx[1] = vtx[2] = vtx[3] = 0;

    GetCollisionDBEdgeInfo(edge, static_cast<int32_t>(reinterpret_cast<uintptr_t>(collResult)));

    for (int32_t i = 0; i < 3; ++i) {
        if (edge[i * 4 + 3] == 0)
            continue;  // 400ed6b0
        const int32_t packed = edge[i * 4 + 1];
        const uint32_t group =
            (static_cast<uint32_t>(packed) >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
        const uint32_t surf = static_cast<uint32_t>(packed) & ::manager::kCollisionSurfIndexMask;
        const int32_t edgeIdx = edge[i * 4 + 2];
        ::manager::LayoutClass* const lc =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(edge[i * 4 + 0])));

        if (packed < 0) {  // 400ed70c bgez -> the Full arm
            collGetVertexPoints3Comp(vtx, nullptr, lc, group, surf);
        } else {
            const int32_t work = static_cast<int32_t>(lc->collisionWork);
            ::manager::CollisionDbHeader* const collData =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
            const int32_t info = static_cast<int32_t>(collData->groups.addr);
            const int32_t vertIdx = *::kernel::ps2mem::ps2ptr<int32_t>(
                static_cast<uint32_t>(static_cast<int32_t>(collData->groups.get()[group].multiDepSurfaceSlots.addr) +
                                      static_cast<int32_t>(surf) * 4));
            collGetVertexPoints3Full(
                vtx, nullptr,
                work + static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(work))->groups,
                static_cast<int32_t>(lc->nodeMatrices4.addr), info,
                static_cast<int32_t>(collData->vertexGroupLists.addr),
                static_cast<int32_t>(collData->cornerSurfaces.addr) + (vertIdx << 6));
        }

        // 400ed790/7a8 also spill these two pointers to sp+80/sp+84; neither slot is read again.
        const int32_t vtxNear = vtx[edgeIdx];
        const int32_t vtxFar = vtx[kEdgeFarVertex[edgeIdx]];
        std::memcpy(&line[0], ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(vtxNear)),
                    16);  // lq/sq 400ed7ac/7b0
        std::memcpy(&line[4], ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(vtxFar)),
                    16);                                         // lq/sq 400ed7b4/7bc
        ::glDrawLineStrip(line, 2, ::UnitMatrix, color, zTest);  // 400ed7b8
    }
}

namespace rayvol_detail {
// Probe table @ MANAGER .data 0x40319210 (STATIC data; the 1:1 arena is zeroed for
// non-runtime-written cells — baked as a host constant; bits verified
// from MANAGER_relocated2.bin file offset 0x119210): +X, -X, +Y, -Y in ray space.
alignas(16) static const float kProbeTable[4][4] = {
    {1.0f, 0.0f, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f, 0.0f},
    {0.0f, -1.0f, 0.0f, 0.0f},
};

}  // namespace rayvol_detail

int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);  // 0x402A7D28
extern "C" int32_t (*aomcc_clip_ccdFilterFn(uint32_t ps2CodeWord))(void*, void*);
extern "C" int32_t (*aomcc_clip_ccdObjPreFn(uint32_t ps2CodeWord))(void*, void*, void*, void*, float);
extern "C" int32_t (*aomcc_clip_ccdLeafPreFn(uint32_t ps2CodeWord))(void*, void*, void*);
extern "C" int32_t (*aomcc_clip_ccdRecFn(uint32_t ps2CodeWord))(void*, void*);

// Exact port of GetRayVolumeUncollisionPoint (PREVIEW MANAGER 0x4029D800)
// UPGRADED: mods -- GetRayVolumeUncollisionPoint is hookable
inline int32_t GetRayVolumeUncollisionPoint(float* outPoint,        // a0: output quad
                                            const float* startPos,  // a1 (s8)
                                            const float* endPos,    // a2 (s3)
                                            const float* refPos,    // a3: pivot/reference position (sp+548)
                                            float probeScale,       // f12 (s7): lateral probe radius
                                            int32_t fwd0, int32_t fwd1, int32_t fwd2,
                                            int32_t fwd3,                  // t0..t3 -> ClipCollision a3,t0,t1,t2
                                            int32_t fwd4, int32_t fwd5) {  // stack0/1 -> ClipCollision t3,0(sp)
    AOM_MOD_HOOK(GetRayVolumeUncollisionPoint, outPoint, startPos, endPos, refPos, probeScale, fwd0, fwd1, fwd2, fwd3,
                 fwd4, fwd5);
    using namespace rayvol_detail;
    using namespace vu0;

    // ---- basis around the ray (0x4029D864..0x4029D930) ----
    alignas(16) float dir[4];  // sp+224: end - start, normalized
    for (int i = 0; i < 4; i++)
        dir[i] = endPos[i];
    dir[0] -= startPos[0];
    dir[1] -= startPos[1];
    dir[2] -= startPos[2];
    store(dir, vmove_xyz(load(dir), vmulq(load(dir), vrsqrt(VF00.w, dot3(load(dir), load(dir))))));
    alignas(16) float up[4];                            // sp+240
    ::kernel::iosGetArbitraryUpVectorElement(up, dir);  // jal 0x40011900
    alignas(16) float quat[4];                          // sp+256
    ::kernel::GetQuaternionByAxisDirZY(quat, dir, up);  // jal 0x4000dc80

    // ---- probe loop (0x4029D958..0x4029D9F8): 4 lateral probes ----
    alignas(16) float probe[4];          // sp+16: rotated+scaled offset
    alignas(16) float segA[4], segB[4];  // sp+32 / sp+48
    // Low-4GB arena: collResult goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_collResult = ::kernel::ps2mem::createPartition(sizeof(float) * 20, 0x10);
    float* const collResult = reinterpret_cast<float*>(s_collResult);
    int32_t hit = 0;   // sp+568
    int probeIdx = 0;  // s5
    for (; probeIdx < 4; probeIdx++) {
        store(probe, quat_matrix_mul(load(quat), load(kProbeTable[probeIdx])));  // rows sp+160.., row3 = vf0
        probe[0] *= probeScale;
        probe[1] *= probeScale;
        probe[2] *= probeScale;  // vmulbc.xyz.x f12
        for (int i = 0; i < 4; i++) {
            segA[i] = startPos[i];
            segB[i] = endPos[i];
        }
        segA[0] += probe[0];
        segA[1] += probe[1];
        segA[2] += probe[2];
        segB[0] += probe[0];
        segB[1] += probe[1];
        segB[2] += probe[2];
        hit = static_cast<int32_t>(ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(collResult), segA, segB, fwd0,
            aomcc_clip_ccdFilterFn(static_cast<uint32_t>(fwd1)), aomcc_clip_ccdObjPreFn(static_cast<uint32_t>(fwd2)),
            aomcc_clip_ccdLeafPreFn(static_cast<uint32_t>(fwd3)), aomcc_clip_ccdRecFn(static_cast<uint32_t>(fwd4)),
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(fwd5))));
        if (hit != 0)
            break;  // bne -> 0x4029DBD8
    }
    if (hit == 0) {  // all probes clear (0x4029E0D8)
        for (int i = 0; i < 4; i++)
            outPoint[i] = startPos[i];  // lq/sq whole quad
        return 0;
    }

    // ---- hit: collision DB + transformed hit point (0x4029DBD8..0x4029DC14) ----
    (void)GetGeometryPointerCollisionDB(
        reinterpret_cast<::manager::GeometryPointer*>(collResult));  // jal 0x402acbd0 (result unused)
    // Low-4GB arena: hitPoint goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_hitPoint = ::kernel::ps2mem::createPartition(sizeof(float) * 4, 0x10);
    float* const hitPoint = reinterpret_cast<float*>(s_hitPoint);
    // Low-4GB arena: axis goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_axis = ::kernel::ps2mem::createPartition(sizeof(float) * 4, 0x10);
    float* const axis = reinterpret_cast<float*>(s_axis);
    // transformCollisionPoint(sp+272, sp+80, sp+144, 0) — the binary sets no 5th arg;
    // host signature has transformFlag: pass 0 (the a3=0 path does not consume it).
    transformCollisionPoint(axis, reinterpret_cast<const int32_t*>(collResult), hitPoint, 0);
    alignas(16) float hitDelta[4];  // sp+64: transformed - hitPoint
    for (int i = 0; i < 4; i++)
        hitDelta[i] = axis[i] - hitPoint[i];

    // ---- retreat geometry (0x4029DA04..0x4029DC3C) ----
    alignas(16) float withdraw[4];  // sp+320: (start - segB) - hitDelta, normalized
    for (int i = 0; i < 4; i++)
        withdraw[i] = startPos[i] - segB[i];
    withdraw[0] -= hitDelta[0];
    withdraw[1] -= hitDelta[1];
    withdraw[2] -= hitDelta[2];
    store(withdraw,
          vmove_xyz(load(withdraw), vmulq(load(withdraw), vrsqrt(VF00.w, dot3(load(withdraw), load(withdraw))))));
    alignas(16) float fwdDir[4];  // sp+352: normalize(end - start)
    for (int i = 0; i < 4; i++)
        fwdDir[i] = endPos[i] - startPos[i];
    store(fwdDir, vmove_xyz(load(fwdDir), vmulq(load(fwdDir), vrsqrt(VF00.w, dot3(load(fwdDir), load(fwdDir))))));
    alignas(16) float refDir[4];  // sp+336: (end - refPos) + hitDelta, normalized
    for (int i = 0; i < 4; i++)
        refDir[i] = endPos[i] - refPos[i];
    refDir[0] += hitDelta[0];
    refDir[1] += hitDelta[1];
    refDir[2] += hitDelta[2];
    store(refDir, vmove_xyz(load(refDir), vmulq(load(refDir), vrsqrt(VF00.w, dot3(load(refDir), load(refDir))))));
    const float dot = fwdDir[0] * refDir[0] + fwdDir[1] * refDir[1] + fwdDir[2] * refDir[2];
    const float angle = ::kernel::iosGetACosfExact(dot);  // jal 0x400113b0 -> f23
    alignas(16) float startDelta[4];                      // sp+288: start - refPos, normalized
    for (int i = 0; i < 4; i++)
        startDelta[i] = startPos[i] - refPos[i];
    store(startDelta, vmove_xyz(load(startDelta),
                                vmulq(load(startDelta), vrsqrt(VF00.w, dot3(load(startDelta), load(startDelta))))));
    // 0.01f (0x3c23d70a) threshold: tiny angle -> YUnitVector axis; else cross product
    if (0.01f < angle) {
        // vopmula/vopmsub cross: axis = startDelta x withdraw, w = 0, normalized
        axis[0] = startDelta[1] * withdraw[2] - startDelta[2] * withdraw[1];
        axis[1] = startDelta[2] * withdraw[0] - startDelta[0] * withdraw[2];
        axis[2] = startDelta[0] * withdraw[1] - startDelta[1] * withdraw[0];
        axis[3] = 0.0f;
        store(axis, vmove_xyz(load(axis), vmulq(load(axis), vrsqrt(VF00.w, dot3(load(axis), load(axis))))));
    } else {
        for (int i = 0; i < 4; i++)
            axis[i] = ::YUnitVector[i];  // reloc YUnitVector at 0x400edc20 (stale decode 0x40033060)
    }
    ::manager::CompletePlaneD(axis, startPos);  // jal 0x402ae130

    // ---- angular bisection (0x4029DC44..0x4029DF54) ----
    alignas(16) float retreat[4];  // sp+400: -probe (of the hitting row)
    store(retreat, quat_matrix_mul(load(quat), load(kProbeTable[probeIdx])));
    retreat[0] *= -probeScale;
    retreat[1] *= -probeScale;
    retreat[2] *= -probeScale;                                 // (scaled probe) * -1.0
    probe[3] = 1.0f;                                           // swc1 f1,28(sp): probe quad w = 1
    alignas(16) float candStart[4];                            // sp+416
    alignas(16) float rotStart[4], rotEnd[4];                  // sp+512 / sp+528
    alignas(16) float rq[4], endRow3[4];                       // sp+496 quat + sp+432 matrix rows
    alignas(16) float finalPos[4] = {0.0f, 0.0f, 0.0f, 0.0f};  // sp+384 — see outer-exhaustion note
    for (int i = 0; i < 4; i++) {
        endRow3[i] = endPos[i];
    }
    endRow3[3] = 1.0f;                                        // vmove.w vf4,vf0: row3.w = vf0.w = 1.0
    float loAngle = 0.0f, hiAngle = angle, curAngle = angle;  // f22 / f21 / f20
    bool bisectionDone = false;
    for (int outer = 0; outer < 2;) {  // *(sp+572) < 2
        retreat[3] = 1.0f;             // swc1 sp+412: retreat quad w = 1
        for (int i = 0; i < 4; i++)
            candStart[i] = retreat[i];
        candStart[0] += probe[0];
        candStart[1] += probe[1];
        candStart[2] += probe[2];
        int inner = 0;  // s4
        bool restartedOuter = false;
        for (;;) {
            // angle -> PS2 s16 rotation units, negated: -(int)(f20 * 32768 / PI)
            const int16_t fixedAngle =
                static_cast<int16_t>(-static_cast<int32_t>(curAngle * 32768.0f / 0x1.921fb4p+1f));  // 0x40490fda
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rq, fixedAngle, axis);
            store(rotStart, vadd_xyz(quat_matrix_mul(load(rq), load(candStart)),
                                     vmulbc_w(load(endRow3), load(candStart))));  // rows sp+432.., row3 = endPos
            store(rotEnd, vadd_xyz(quat_matrix_mul(load(rq), load(probe)), vmulbc_w(load(endRow3), load(probe))));
            const int32_t r = static_cast<int32_t>(ClipCollisionDirectCallBack(
                reinterpret_cast<int32_t*>(collResult), rotStart, rotEnd, fwd0,
                aomcc_clip_ccdFilterFn(static_cast<uint32_t>(fwd1)),
                aomcc_clip_ccdObjPreFn(static_cast<uint32_t>(fwd2)),
                aomcc_clip_ccdLeafPreFn(static_cast<uint32_t>(fwd3)), aomcc_clip_ccdRecFn(static_cast<uint32_t>(fwd4)),
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(fwd5))));
            if (r == 0) {            // clear at this angle
                hiAngle = curAngle;  // 0x4029DF40: f21 = f20
            } else if (inner != 0) {
                loAngle = curAngle;  // bnel: f22 = f20
            } else {
                // inner==0 and still hitting: test the REVERSE segment
                const int32_t rr = static_cast<int32_t>(
                    ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(collResult), rotEnd, rotStart, fwd0,
                                                aomcc_clip_ccdFilterFn(static_cast<uint32_t>(fwd1)),
                                                aomcc_clip_ccdObjPreFn(static_cast<uint32_t>(fwd2)),
                                                aomcc_clip_ccdLeafPreFn(static_cast<uint32_t>(fwd3)),
                                                aomcc_clip_ccdRecFn(static_cast<uint32_t>(fwd4)),
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(fwd5))));
                if (rr == 0)
                    return hit;  // 0x4029E0E4: out NOT written (faithful)
                // both directions hit: shrink the retreat by the penetration fraction
                float pen = vsqrt(
                    dot3(vsub(load(hitPoint), load(rotEnd)), vsub(load(hitPoint), load(rotEnd))));  // |sp+144 - sp+528|
                const float span = vsqrt(
                    dot3(vsub(load(rotStart), load(rotEnd)), vsub(load(rotStart), load(rotEnd))));  // |sp+512 - sp+528|
                if (0x1.999998p-3f < pen)
                    pen -= 0x1.999998p-3f;
                else
                    pen = 0.0f;  // 0x3e4ccccc margin (bit-exact 0.2f)
                const float frac = ::vu0::ps2_div(pen, span);
                retreat[0] *= frac;
                retreat[1] *= frac;
                retreat[2] *= frac;
                outer++;  // (*(sp+572))++, restart outer
                restartedOuter = true;
                break;
            }
            inner++;  // s4++
            if (inner >= 7)
                break;                              // slti s4,7
            curAngle = (loAngle + hiAngle) * 0.5f;  // bisect
        }
        if (restartedOuter)
            continue;
        bisectionDone = true;
        break;
    }
    if (bisectionDone) {
        const int16_t fixedAngle =
            static_cast<int16_t>(-static_cast<int32_t>(hiAngle * 32768.0f / 3.14159274f));  // f21: widest clear angle
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rq, fixedAngle, axis);
        alignas(16) float endRow3b[4] = {endPos[0], endPos[1], endPos[2], 1.0f};
        store(finalPos, vadd_xyz(quat_matrix_mul(load(rq), load(retreat)),
                                 vmulbc_w(load(endRow3b), load(retreat))));  // sp+384 = rotated retreat point
    }
    alignas(16) float outDelta[4];                                                   // sp+416 reused: finalPos - end
    store(outDelta, vmove_xyz(load(finalPos), vsub(load(finalPos), load(endPos))));  // 0x4029e040 vsub.xyz
    const float segLen =
        vsqrt(dot3(vsub(load(endPos), load(startPos)), vsub(load(endPos), load(startPos))));  // |end - start|
    const float deltaLen = vsqrt(dot3(load(outDelta), load(outDelta)));                       // 0x4029e088 vsqrt
    const float rescale = ::vu0::ps2_div(segLen, deltaLen);                                   // div.s
    store(outDelta, vmulbc_xyz_x(load(outDelta), qmtc2(rescale)));
    store(outPoint, vadd_xyz(load(endPos), load(outDelta)));  // vadd.xyz: w stays = endPos.w
    return hit;                                               // v0 = *(sp+568)
}

// Exact port of ConstructorCollisionPoint (PREVIEW MANAGER 0x4029EBD0)
// UPGRADED: mods -- ConstructorCollisionPoint is hookable
inline void ConstructorCollisionPoint(::manager::CollisionPoint* out) {
    AOM_MOD_HOOK(ConstructorCollisionPoint, out);
    std::memset(out, 0, sizeof(::manager::CollisionPoint));
    out->geometryPointer00.t = 1.0f;            // swc1 @0x400eec04
    out->geometryPointer00.position[3] = 1.0f;  // swc1 @0x400eec08
    out->hitPoint[3] = 1.0f;                    // swc1 @0x400eec00
}

// Exact port of ConstructorCollisionDynamics (PREVIEW MANAGER 0x4029EC60)
// UPGRADED: mods -- ConstructorCollisionDynamics is hookable
inline void ConstructorCollisionDynamics(uint64_t* out) {
    AOM_MOD_HOOK(ConstructorCollisionDynamics, out);
    std::memset(out, 0, 0x30);  // Zero 48 bytes
}

// Exact port of CopyCollisionPoint (PREVIEW MANAGER 0x4029ECD0):
// UPGRADED: mods -- CopyCollisionPoint is hookable
inline void CopyCollisionPoint(uint8_t* dst, const uint8_t* src) {
    AOM_MOD_HOOK(CopyCollisionPoint, dst, src);
    // Copy geometry pointer (calls CopyGeometryPointer internally)
    std::memcpy(dst, src, 64);
    // Copy collision point data at +0x40 (16 bytes: vec4)
    std::memcpy(dst + 0x40, src + 0x40, 16);
}

// Exact port of CopyCollisionDynamics (PREVIEW MANAGER 0x4029ED08)
// (retail 0x402AB130).
// UPGRADED: mods -- CopyCollisionDynamics is hookable
inline void CopyCollisionDynamics(int32_t* dst, const int64_t* src) {
    AOM_MOD_HOOK(CopyCollisionDynamics, dst, src);
    std::memcpy(dst, src, 40);  // 10 words: pos(4) + normal(4) + 2 scalars
}

void triangleDispSetup();
// trianglePolyColor: a0 is set explicitly (`addiu a0,zero,1`) at every one of its seven sites,
// and f12..f15 are all loaded with -1.0f (`lui at,0xbf80`).  UNRECOVERABLE: the ARGUMENT ORDER.
// PS2 EABI draws GPR and FP argument registers from independent pools, so (int,float,float,
// float,float) and (float,float,float,float,int) compile to identical PS2 code.  CHOICE:
// int first, matching the GPR-then-FP spelling already used for debugDispCollisionRecord's int tail below.
void trianglePolyColor(int32_t mode, float r, float g, float b, float a);
// entry[1]&0x80000000 @0x4029BF74); f12..f15 = RGBA.  UNRECOVERABLE: GPR-vs-FP order — GPRs
// first, matching trianglePolyColor's int-first spelling above.
void DebugDispTriangleVectorPointerArray(const int32_t* vecPtrs, uint32_t mode, float r, float g, float b, float a);

void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
bool GetCollisionEdgePointerOtherSideDBData(int32_t* out, const int32_t* edgeInfo);
int32_t iosInitKPrintfContext3D(float* ctx, const float* pos, int32_t alpha, int32_t dynamics, float r, float g,
                                float b, float a);
void kprintfContextCentering(void* ctx, const char* fmt, ...);

// Exact port of debugDispCollisionFinderKeepEntry (RETAIL MANAGER 0x402A7E60)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029BBA8 -- layout class: collision data +0x17C -> +0x184
// symtab-absent file-local static; PREVIEW 0x4029BBA8
// UPGRADED: mods -- debugDispCollisionFinderKeepEntry is hookable
// UNRECOVERABLE: cross-pool order of the a0 pointer vs the float pack — entry first, matching
// debugDispCollisionRecord's canonical GPR/FP grouping.
inline void debugDispCollisionFinderKeepEntry(const int32_t* entry, float c0, float c1, float c2, float c3, float c4,
                                              float c5, float c6, float c7, float sk0, float sk1,
                                              float sk2) {  // 0x4029BBA8
    AOM_MOD_HOOK(debugDispCollisionFinderKeepEntry, entry, c0, c1, c2, c3, c4, c5, c6, c7, sk0, sk1, sk2);
    using ::kernel::ps2mem::ps2ptr;
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fsub;
    using ::vu0::ps2_fmul;
    // The vertex-pointer outputs, the lifted face verts and the skirt vertex all go out as 4-byte
    // words (collGetVertexPoints3Full, the pointer table), so they live in the low-4GB arena:
    // +0x00 vp, +0x10 alt, +0x30 vp48, +0x40 shifted, +0x70 third.
    static thread_local const std::uintptr_t s_bba8 = ::kernel::ps2mem::createPartition(0x80, 0x10);

    const uint32_t packed = static_cast<uint32_t>(entry[1]);                                 // lw v1,4(s6) @0x400ebc14
    const int32_t prim = static_cast<int32_t>(packed & ::manager::kCollisionSurfIndexMask);  // s7/s3
    const int32_t group = static_cast<int32_t>((packed >> ::manager::kCollisionSurfGroupShift) &
                                               ::manager::kCollisionSurfGroupMask);  // s5/s1

    ::manager::LayoutClass* const lcA =
        GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(entry[0])));  // jal @0x400ebc28 (s4, reloc-NAMED)
    ::manager::LayoutClass* const lcB =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(GetLayoutClass(
            ps2ptr<uint8_t>(static_cast<uint32_t>(entry[0])))));  // jal @0x400ebc44 (a3) — binary calls twice

    // Plane recompute (head 0x400ebca8..0x400ebe44; neighbour clones @0x400ec060/0x400ec180):
    // n = cross(v0-v1, v1-v2) [vopmula/vopmsub], normalize by vrsqrt, store w=0, then
    // w = -dot(n, v0) [vmul.xyz + x+=y + x+=z; vsubbc.w vf4,vf6,vf5 with vf6.w=0].

    int32_t planeCell;
    {
        ::manager::LayoutClass* const lcBw = lcB;
        if (entry[1] < 0) {  // bgez @0x400ebc54 / 0x400ec00c
            ::manager::ModifiedManager* const hdr =
                &::kernel::ps2mem::ps2ptr<::manager::CollisionWorkGroup>(static_cast<uint32_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lcBw->collisionWork)->groups))[group]
                     .surfacePlanes;                // s2
            planeCell = hdr->elements + prim * 16;  // s0
            if (*ps2ptr<uint8_t>(static_cast<uint32_t>(hdr->modifiedFlags + prim)) ==
                0) {  // lbu @0x400ebc84 / 0x400ec040
                int32_t* const vp = reinterpret_cast<int32_t*>(s_bba8);
                int32_t* const alt = reinterpret_cast<int32_t*>(s_bba8 + 0x10);
                collGetVertexPoints3Comp(vp, alt, lcBw, group,
                                         prim);  // jal 0x40290300
                {                                // plane recompute: cross, vrsqrt, w = -dot(n, v0)
                    const float* q0 = ps2ptr<const float>(static_cast<uint32_t>(vp[0]));
                    const float* q1 = ps2ptr<const float>(static_cast<uint32_t>(vp[1]));
                    const float* q2 = ps2ptr<const float>(static_cast<uint32_t>(vp[2]));
                    // VU0-rounded lane by lane, as every other writer of this plane cache.
                    const float e1x = ps2_fsub(q0[0], q1[0]), e1y = ps2_fsub(q0[1], q1[1]),
                                e1z = ps2_fsub(q0[2], q1[2]);
                    const float e2x = ps2_fsub(q1[0], q2[0]), e2y = ps2_fsub(q1[1], q2[1]),
                                e2z = ps2_fsub(q1[2], q2[2]);
                    float n0 = ps2_fsub(ps2_fmul(e1y, e2z), ps2_fmul(e2y, e1z));  // vopmula.xyz/vopmsub.xyz = cross
                    float n1 = ps2_fsub(ps2_fmul(e1z, e2x), ps2_fmul(e2z, e1x));
                    float n2 = ps2_fsub(ps2_fmul(e1x, e2y), ps2_fmul(e2x, e1y));
                    const float rq = ::vu0::vrsqrt(1.0f, ps2_fadd(ps2_fadd(ps2_fmul(n0, n0), ps2_fmul(n1, n1)),
                                                                  ps2_fmul(n2, n2)));  // vrsqrt Q,vf0w,vf7w
                    n0 = ps2_fmul(n0, rq);
                    n1 = ps2_fmul(n1, rq);
                    n2 = ps2_fmul(n2, rq);  // vmulq.xyz
                    float* c = ps2ptr<float>(static_cast<uint32_t>(planeCell));
                    c[0] = n0;
                    c[1] = n1;
                    c[2] = n2;
                    c[3] = 0.0f;  // sqc2 vf31 (w zeroed by vsub.w)
                    const float d =
                        ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(c[0], q0[0]), ::vu0::ps2_fmul(c[1], q0[1])),
                                        ::vu0::ps2_fmul(c[2], q0[2]));  // reload + vmul.xyz + adds
                    c[3] = ::vu0::ps2_fsub(0.0f, d);                    // vsubbc.w vf4,vf6,vf5
                }
                ::manager::EntryModifiedManager(reinterpret_cast<int32_t*>(hdr),
                                                prim);  // jal 0x402C1130
            }
        } else {
            ::manager::CollisionDbHeader* const collData =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lcBw->collisionData.addr)->header20.get();
            ::manager::ModifiedManager* const hdr =
                &::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lcBw->collisionWork)
                     ->multiDepSurfacePlanes;  // s2
            const int32_t faceIdx = *ps2ptr<int32_t>(static_cast<uint32_t>(
                static_cast<int32_t>(collData->groups.get()[group].multiDepSurfaceSlots.addr) + prim * 4));
            planeCell = hdr->elements + faceIdx * 16;
            if (*ps2ptr<uint8_t>(static_cast<uint32_t>(hdr->modifiedFlags + faceIdx)) ==
                0) {  // lbu @0x400ebd84 / 0x400ec144
                int32_t* const vp = reinterpret_cast<int32_t*>(s_bba8);
                int32_t* const alt = reinterpret_cast<int32_t*>(s_bba8 + 0x10);
                collGetVertexPoints3Full(
                    vp, alt,
                    static_cast<int32_t>(lcBw->collisionWork) +
                        static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lcBw->collisionWork)->groups,
                    static_cast<int32_t>(lcBw->nodeMatrices4.addr), static_cast<int32_t>(collData->groups.addr),
                    static_cast<int32_t>(collData->vertexGroupLists.addr),
                    static_cast<int32_t>(collData->cornerSurfaces.addr) + faceIdx * 0x40);  // jal 0x40291798
                {  // plane recompute: cross, vrsqrt, w = -dot(n, v0)
                    const float* q0 = ps2ptr<const float>(static_cast<uint32_t>(vp[0]));
                    const float* q1 = ps2ptr<const float>(static_cast<uint32_t>(vp[1]));
                    const float* q2 = ps2ptr<const float>(static_cast<uint32_t>(vp[2]));
                    // VU0-rounded lane by lane, as every other writer of this plane cache.
                    const float e1x = ps2_fsub(q0[0], q1[0]), e1y = ps2_fsub(q0[1], q1[1]),
                                e1z = ps2_fsub(q0[2], q1[2]);
                    const float e2x = ps2_fsub(q1[0], q2[0]), e2y = ps2_fsub(q1[1], q2[1]),
                                e2z = ps2_fsub(q1[2], q2[2]);
                    float n0 = ps2_fsub(ps2_fmul(e1y, e2z), ps2_fmul(e2y, e1z));  // vopmula.xyz/vopmsub.xyz = cross
                    float n1 = ps2_fsub(ps2_fmul(e1z, e2x), ps2_fmul(e2z, e1x));
                    float n2 = ps2_fsub(ps2_fmul(e1x, e2y), ps2_fmul(e2x, e1y));
                    const float rq = ::vu0::vrsqrt(1.0f, ps2_fadd(ps2_fadd(ps2_fmul(n0, n0), ps2_fmul(n1, n1)),
                                                                  ps2_fmul(n2, n2)));  // vrsqrt Q,vf0w,vf7w
                    n0 = ps2_fmul(n0, rq);
                    n1 = ps2_fmul(n1, rq);
                    n2 = ps2_fmul(n2, rq);  // vmulq.xyz
                    float* c = ps2ptr<float>(static_cast<uint32_t>(planeCell));
                    c[0] = n0;
                    c[1] = n1;
                    c[2] = n2;
                    c[3] = 0.0f;  // sqc2 vf31 (w zeroed by vsub.w)
                    const float d =
                        ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(c[0], q0[0]), ::vu0::ps2_fmul(c[1], q0[1])),
                                        ::vu0::ps2_fmul(c[2], q0[2]));  // reload + vmul.xyz + adds
                    c[3] = ::vu0::ps2_fsub(0.0f, d);                    // vsubbc.w vf4,vf6,vf5
                }
                ::manager::EntryModifiedManager(reinterpret_cast<int32_t*>(hdr),
                                                faceIdx);  // jal 0x402C1130
            }
        }
    }

    // scaledNormal (sp+0x50) = plane.xyz * sk2, w = plane.w    @0x400ebe58..0x400ebe70
    float scaled[4];
    {
        const float* pc = ps2ptr<const float>(static_cast<uint32_t>(planeCell));
        scaled[0] = pc[0] * sk2;  // vmulbc.xyz.x (qmtc2 sp+0x1F0 word)
        scaled[1] = pc[1] * sk2;
        scaled[2] = pc[2] * sk2;
        scaled[3] = pc[3];
    }
    float bound96[4];                            // sp+0x60 — written by the callee, never read (binary too)
    GetCollisionDBSurfBoundary(bound96, entry);  // jal 0x40294620 @0x400ebe78

    // Original vertex pointers (sp+0x30), outAlt = 0          @0x400ebe80..0x400ebf0c
    int32_t* const vp48 = reinterpret_cast<int32_t*>(s_bba8 + 0x30);
    if (entry[1] < 0) {  // bgez @0x400ebe84
        collGetVertexPoints3Comp(vp48, nullptr, lcA, group,
                                 prim);  // jal @0x400ebe9c (a1=0)
    } else {
        ::manager::CollisionDbHeader* const collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lcA->collisionData.addr)->header20.get();
        const int32_t vtxIdx = *ps2ptr<int32_t>(static_cast<uint32_t>(
            static_cast<int32_t>(collData->groups.get()[group].multiDepSurfaceSlots.addr) + prim * 4));
        collGetVertexPoints3Full(
            vp48, nullptr,
            static_cast<int32_t>(lcA->collisionWork) +
                static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lcA->collisionWork)->groups,
            static_cast<int32_t>(lcA->nodeMatrices4.addr), static_cast<int32_t>(collData->groups.addr),
            static_cast<int32_t>(collData->vertexGroupLists.addr),
            static_cast<int32_t>(collData->cornerSurfaces.addr) + vtxIdx * 0x40);  // jal @0x400ebf04 (a1=0)
    }

    // Lifted face verts (sp+0..0x2f) + 32-bit pointer table (sp+0x40)   @0x400ebf30..0x400ebf5c
    float (*const shifted)[4] = reinterpret_cast<float (*)[4]>(s_bba8 + 0x40);
    int32_t table[3];
    for (int i = 0; i < 3; ++i) {
        const float* src = ps2ptr<const float>(static_cast<uint32_t>(vp48[i]));
        shifted[i][0] = src[0] + scaled[0];  // vadd.xyz (w kept from the vertex)
        shifted[i][1] = src[1] + scaled[1];
        shifted[i][2] = src[2] + scaled[2];
        shifted[i][3] = src[3];
        table[i] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&shifted[i][0]));
    }
    // Face triangle: a1 = entry[1] & 0x80000000               @0x400ebf64..0x400ebf98
    DebugDispTriangleVectorPointerArray(table, packed & ::manager::kCollisionSurfInGroup, c0, c1, c2, sk1);

    for (int32_t e = 0; e < 3; ++e) {                                  // s4 loop, bnel @0x400ec368
        const int32_t edgeKey[3] = {entry[0], entry[1], e};            // sw sp+0xC0/C4/C8
        float ourBound[4];                                             // sp+0xE0 (s8)
        GetCollisionDBSurfBoundary(ourBound, entry);                   // jal 0x40294620 @0x400ebfc4
        int32_t nbDesc[2];                                             // sp+0xD0
        if (!GetCollisionEdgePointerOtherSideDBData(nbDesc, edgeKey))  // jal 0x40295990 @0x400ebfd8
            continue;                                                  // beq v0,zero @0x400ebfe0
        const uint32_t nbPacked = static_cast<uint32_t>(nbDesc[1]);
        const int32_t nbPrim = static_cast<int32_t>(nbPacked & ::manager::kCollisionSurfIndexMask);  // s3
        const int32_t nbGroup = static_cast<int32_t>((nbPacked >> ::manager::kCollisionSurfGroupShift) &
                                                     ::manager::kCollisionSurfGroupMask);  // s1
        ::manager::LayoutClass* const nbLc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(nbDesc[0])))));  // jal @0x400ebffc
        int32_t nbCell;
        {
            ::manager::LayoutClass* const nbLcw = nbLc;
            if (nbDesc[1] < 0) {  // bgez @0x400ebc54 / 0x400ec00c
                ::manager::ModifiedManager* const hdr =
                    &::kernel::ps2mem::ps2ptr<::manager::CollisionWorkGroup>(static_cast<uint32_t>(
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(nbLcw->collisionWork)
                            ->groups))[nbGroup]
                         .surfacePlanes;               // s2
                nbCell = hdr->elements + nbPrim * 16;  // s0
                if (*ps2ptr<uint8_t>(static_cast<uint32_t>(hdr->modifiedFlags + nbPrim)) ==
                    0) {  // lbu @0x400ebc84 / 0x400ec040
                    int32_t* const vp = reinterpret_cast<int32_t*>(s_bba8);
                    int32_t* const alt = reinterpret_cast<int32_t*>(s_bba8 + 0x10);
                    collGetVertexPoints3Comp(vp, alt, nbLc, nbGroup, nbPrim);  // jal 0x40290300
                    {  // plane recompute: cross, vrsqrt, w = -dot(n, v0)
                        const float* q0 = ps2ptr<const float>(static_cast<uint32_t>(vp[0]));
                        const float* q1 = ps2ptr<const float>(static_cast<uint32_t>(vp[1]));
                        const float* q2 = ps2ptr<const float>(static_cast<uint32_t>(vp[2]));
                        // VU0-rounded lane by lane, as every other writer of this plane cache.
                        const float e1x = ps2_fsub(q0[0], q1[0]), e1y = ps2_fsub(q0[1], q1[1]),
                                    e1z = ps2_fsub(q0[2], q1[2]);
                        const float e2x = ps2_fsub(q1[0], q2[0]), e2y = ps2_fsub(q1[1], q2[1]),
                                    e2z = ps2_fsub(q1[2], q2[2]);
                        float n0 = ps2_fsub(ps2_fmul(e1y, e2z), ps2_fmul(e2y, e1z));  // vopmula.xyz/vopmsub.xyz = cross
                        float n1 = ps2_fsub(ps2_fmul(e1z, e2x), ps2_fmul(e2z, e1x));
                        float n2 = ps2_fsub(ps2_fmul(e1x, e2y), ps2_fmul(e2x, e1y));
                        const float rq = ::vu0::vrsqrt(1.0f, ps2_fadd(ps2_fadd(ps2_fmul(n0, n0), ps2_fmul(n1, n1)),
                                                                      ps2_fmul(n2, n2)));  // vrsqrt Q,vf0w,vf7w
                        n0 = ps2_fmul(n0, rq);
                        n1 = ps2_fmul(n1, rq);
                        n2 = ps2_fmul(n2, rq);  // vmulq.xyz
                        float* c = ps2ptr<float>(static_cast<uint32_t>(nbCell));
                        c[0] = n0;
                        c[1] = n1;
                        c[2] = n2;
                        c[3] = 0.0f;  // sqc2 vf31 (w zeroed by vsub.w)
                        const float d =
                            ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(c[0], q0[0]), ::vu0::ps2_fmul(c[1], q0[1])),
                                            ::vu0::ps2_fmul(c[2], q0[2]));  // reload + vmul.xyz + adds
                        c[3] = ::vu0::ps2_fsub(0.0f, d);                    // vsubbc.w vf4,vf6,vf5
                    }
                    ::manager::EntryModifiedManager(reinterpret_cast<int32_t*>(hdr),
                                                    nbPrim);  // jal 0x402C1130
                }
            } else {
                ::manager::CollisionDbHeader* const collData =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(nbLcw->collisionData.addr)->header20.get();
                ::manager::ModifiedManager* const hdr =
                    &::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(nbLcw->collisionWork)
                         ->multiDepSurfacePlanes;  // s2
                const int32_t faceIdx = *ps2ptr<int32_t>(static_cast<uint32_t>(
                    static_cast<int32_t>(collData->groups.get()[nbGroup].multiDepSurfaceSlots.addr) + nbPrim * 4));
                nbCell = hdr->elements + faceIdx * 16;
                if (*ps2ptr<uint8_t>(static_cast<uint32_t>(hdr->modifiedFlags + faceIdx)) ==
                    0) {  // lbu @0x400ebd84 / 0x400ec144
                    int32_t* const vp = reinterpret_cast<int32_t*>(s_bba8);
                    int32_t* const alt = reinterpret_cast<int32_t*>(s_bba8 + 0x10);
                    collGetVertexPoints3Full(
                        vp, alt,
                        static_cast<int32_t>(nbLcw->collisionWork) +
                            static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(nbLcw->collisionWork)->groups,
                        static_cast<int32_t>(nbLcw->nodeMatrices4.addr), static_cast<int32_t>(collData->groups.addr),
                        static_cast<int32_t>(collData->vertexGroupLists.addr),
                        static_cast<int32_t>(collData->cornerSurfaces.addr) + faceIdx * 0x40);  // jal 0x40291798
                    {  // plane recompute: cross, vrsqrt, w = -dot(n, v0)
                        const float* q0 = ps2ptr<const float>(static_cast<uint32_t>(vp[0]));
                        const float* q1 = ps2ptr<const float>(static_cast<uint32_t>(vp[1]));
                        const float* q2 = ps2ptr<const float>(static_cast<uint32_t>(vp[2]));
                        // VU0-rounded lane by lane, as every other writer of this plane cache.
                        const float e1x = ps2_fsub(q0[0], q1[0]), e1y = ps2_fsub(q0[1], q1[1]),
                                    e1z = ps2_fsub(q0[2], q1[2]);
                        const float e2x = ps2_fsub(q1[0], q2[0]), e2y = ps2_fsub(q1[1], q2[1]),
                                    e2z = ps2_fsub(q1[2], q2[2]);
                        float n0 = ps2_fsub(ps2_fmul(e1y, e2z), ps2_fmul(e2y, e1z));  // vopmula.xyz/vopmsub.xyz = cross
                        float n1 = ps2_fsub(ps2_fmul(e1z, e2x), ps2_fmul(e2z, e1x));
                        float n2 = ps2_fsub(ps2_fmul(e1x, e2y), ps2_fmul(e2x, e1y));
                        const float rq = ::vu0::vrsqrt(1.0f, ps2_fadd(ps2_fadd(ps2_fmul(n0, n0), ps2_fmul(n1, n1)),
                                                                      ps2_fmul(n2, n2)));  // vrsqrt Q,vf0w,vf7w
                        n0 = ps2_fmul(n0, rq);
                        n1 = ps2_fmul(n1, rq);
                        n2 = ps2_fmul(n2, rq);  // vmulq.xyz
                        float* c = ps2ptr<float>(static_cast<uint32_t>(nbCell));
                        c[0] = n0;
                        c[1] = n1;
                        c[2] = n2;
                        c[3] = 0.0f;  // sqc2 vf31 (w zeroed by vsub.w)
                        const float d =
                            ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(c[0], q0[0]), ::vu0::ps2_fmul(c[1], q0[1])),
                                            ::vu0::ps2_fmul(c[2], q0[2]));  // reload + vmul.xyz + adds
                        c[3] = ::vu0::ps2_fsub(0.0f, d);                    // vsubbc.w vf4,vf6,vf5
                    }
                    ::manager::EntryModifiedManager(reinterpret_cast<int32_t*>(hdr),
                                                    faceIdx);  // jal 0x402C1130
                }
            }
        }
        {  // signed distance of our boundary point vs the neighbour plane  @0x400ec214..40
            const float* np = ps2ptr<const float>(static_cast<uint32_t>(nbCell));
            const float d = ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(np[0], ourBound[0]),
                                                                            ::vu0::ps2_fmul(np[1], ourBound[1])),
                                                            ::vu0::ps2_fmul(np[2], ourBound[2])),
                                            np[3]);  // inline GetPointDistanceFromPlane
            if (0.0f <= d)
                continue;  // c.ole.s f21,f0 / bc1tl
        }
        {  // scaledNormal <- neighbour plane * sk2 (overwrites sp+0x50)    @0x400ec248..58
            const float* np = ps2ptr<const float>(static_cast<uint32_t>(nbCell));
            scaled[0] = np[0] * sk2;
            scaled[1] = np[1] * sk2;
            scaled[2] = np[2] * sk2;
            scaled[3] = np[3];
        }
        ::kernel::iosDlPushLayer(24);                 // jal @0x400ec25c (reloc-NAMED)
        float nbPoint[4];                             // sp+0xF0 (s7)
        GetCollisionDBSurfBoundary(nbPoint, nbDesc);  // jal 0x40294620 @0x400ec26c
        nbPoint[3] = 1.0f;                            // swc1 f20,252(sp) @0x400ec274
        nbPoint[0] += scaled[0];                      // vadd.xyz (w stays 1.0)
        nbPoint[1] += scaled[1];
        nbPoint[2] += scaled[2];
        float kctx[16];                                                        // sp+0x100
        iosInitKPrintfContext3D(kctx, nbPoint, 0, 1, 1.0f, 1.0f, 1.0f, 1.0f);  // jal @0x400ec2a4 — v0 UNCHECKED
        ::kernel::iosDlPopLayer();                                             // jal @0x400ec2ac (reloc-NAMED)
        {  // re-evaluate after the calls                    @0x400ec2b4..0x400ec2e0
            const float* np = ps2ptr<const float>(static_cast<uint32_t>(nbCell));
            const float d = ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(np[0], ourBound[0]),
                                                                            ::vu0::ps2_fmul(np[1], ourBound[1])),
                                                            ::vu0::ps2_fmul(np[2], ourBound[2])),
                                            np[3]);  // inline GetPointDistanceFromPlane
            if (!(d < 0.0f))
                continue;  // c.olt.s f0,f21 / bc1fl
        }
        // Skirt triangle {shifted[e], shifted[next], vp48[e]+scaledNb}  @0x400ec2e8..0x400ec35c
        float* const third = reinterpret_cast<float*>(s_bba8 + 0x70);  // sp+0x140
        {
            const float* src = ps2ptr<const float>(static_cast<uint32_t>(vp48[e]));
            third[0] = src[0] + scaled[0];
            third[1] = src[1] + scaled[1];
            third[2] = src[2] + scaled[2];
            third[3] = src[3];
        }
        table[0] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&shifted[e][0]));
        table[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            &shifted[kEdgeNextVertex[e]][0]));  // *(0x403191C0 + e*4) {1,2,0} — sect10 HI/LO
                                                // reloc @0x4029C310/14; == kEdgeNextVertex
        table[2] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&third[0]));
        DebugDispTriangleVectorPointerArray(table, 1u, c6, c7, sk0, sk1);  // jal @0x400ec358
    }
}

// Exact port of DebugDispCollisionFinderKeep (RETAIL MANAGER 0x402A9A90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029EF30 -- a blend-state block and glEnable(3) before the triangles; entries at +0x0C
// UPGRADED: mods -- DebugDispCollisionFinderKeep is hookable
inline void DebugDispCollisionFinderKeep(const int32_t* finderKeep, float f12) {
    AOM_MOD_HOOK(DebugDispCollisionFinderKeep, finderKeep, f12);
    const ::manager::CollisionFinder* const finderKeepObj =
        reinterpret_cast<const ::manager::CollisionFinder*>(finderKeep);
    int32_t count = finderKeepObj->entryCount;  // @0x400eef68
    if (finderKeepObj->capacity < count)
        count = finderKeepObj->capacity;               // movn @0x400eef74
    ::kernel::iosDlPushLayer(23);                      // 402a9ad0
    glBegin(8);                                        // 402a9ad8
    ::glEnable(7);                                     // 402a9ae0
    glBlendFunc(5, 1);                                 // 402a9aec
    ::glEnd();                                         // 402a9af4
    ::glEnable(3);                                     // 402a9afc
    triangleDispSetup();                               // 402a9b04
    trianglePolyColor(1, -1.0f, -1.0f, -1.0f, -1.0f);  // @0x400eef94
    if (count > 0) {                                   // blezl @0x400eef9c
        constexpr float kC0 = 0.5f;                    // 0x3F000000 (f20)
        float kC1;
        {
            constexpr uint32_t b = 0x3f333333u;
            std::memcpy(&kC1, &b, 4);
        }  // f21
        float kA;
        {
            constexpr uint32_t b = 0x3dccccccu;
            std::memcpy(&kA, &b, 4);
        }  // f23
        for (int32_t i = 0; i < count; ++i) {  // slt/bnel @0x400ef010/14
            const int32_t* entry =
                ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(finderKeepObj->entryArray.addr + i * 8));
            if (entry[0] != 0) {  // beq @0x400eefd8
                debugDispCollisionFinderKeepEntry(entry, kC0, kC1, kC0, kC0, kC1, kC0, kC0, kC1, kC1, kA,
                                                  f12);  // jal @0x400ef008
            }
        }
    }
    ::kernel::iosDlPopLayer();  // tail j @0x400ef03c (reloc-NAMED)
}

// Exact port of debugDispCollisionRecord (RETAIL MANAGER 0x402A8678)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029C3C0 -- layout class: collision data +0x17C -> +0x184
// symtab-absent file-local static; PREVIEW 0x4029C3C0
// UPGRADED: mods -- debugDispCollisionRecord is hookable
// UNRECOVERABLE: GPR-vs-FP argument order — floats first, matching the canonical decl
// (independent pools on PS2, byte-identical either way).
extern "C" inline void debugDispCollisionRecord(float negR, float negG, float negB, float posR, float posG, float posB,
                                                float alpha, void* collisionData, uint32_t drawFlag,
                                                int label) {  // 0x4029C3C0
    AOM_MOD_HOOK(debugDispCollisionRecord, negR, negG, negB, posR, posG, posB, alpha, collisionData, drawFlag, label);

    const int32_t* entry = reinterpret_cast<const int32_t*>(collisionData);                  // s2 = a0
    const uint32_t packed = static_cast<uint32_t>(entry[1]);                                 // lw v1,4(s2) @0x400ec430
    const int32_t prim = static_cast<int32_t>(packed & ::manager::kCollisionSurfIndexMask);  // s1
    const int32_t grp = static_cast<int32_t>((packed >> ::manager::kCollisionSurfGroupShift) &
                                             ::manager::kCollisionSurfGroupMask);  // s0
    ::manager::LayoutClass* const lc =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entry[0])));  // jal @0x400ec440

    alignas(16) uint8_t fr[0x50] = {};  // sp+0 vertex pointers, sp+0x10 print context
    int32_t* const vp = reinterpret_cast<int32_t*>(fr);
    if (entry[1] < 0) {  // bgez @0x400ec450
        collGetVertexPoints3Comp(vp, nullptr, lc, grp,
                                 prim);  // jal @0x400ec460 (a1=0)
    } else {
        ::manager::CollisionDbHeader* const collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
        const int32_t vtxIdx = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(
            static_cast<int32_t>(collData->groups.get()[grp].multiDepSurfaceSlots.addr) + prim * 4));
        collGetVertexPoints3Full(
            vp, nullptr,
            static_cast<int32_t>(lc->collisionWork) +
                static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->groups,
            static_cast<int32_t>(lc->nodeMatrices4.addr), static_cast<int32_t>(collData->groups.addr),
            static_cast<int32_t>(collData->vertexGroupLists.addr),
            static_cast<int32_t>(collData->cornerSurfaces.addr) + vtxIdx * 0x40);  // jal @0x400ec4c4 (a1=0)
    }

    bool special = false;  // s3 = 0 @0x400ec3e0
    if (drawFlag != 0) {   // beq s4,zero @0x400ec4cc
        // _resolveSurfaceMaterial inline (the binary re-resolves lc twice — kept 1:1).
        ::manager::LayoutClass* const lcM =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entry[0])));  // jal @0x400ec4d4
        ::manager::CollisionDbHeader* const matTabOwner =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lcM->collisionData.addr)
                ->header20.get();  // s3 @0x400ec4f8
        ::manager::LayoutClass* const lcM2 =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entry[0])));  // jal @0x400ec4fc
        ::manager::CollisionDbHeader* const collDataM =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lcM2->collisionData.addr)
                ->header20.get();  // a2 (bgez delay)
        uint32_t matIdx;
        if (entry[1] < 0) {  // bgez @0x400ec50c
            const ::manager::CollisionDbGroup* const grpRec = &collDataM->groups.get()[grp];
            if (grpRec->compact == 0)  // beql @0x400ec52c
                matIdx = static_cast<uint32_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(grpRec->surfaces.addr)[prim]
                        .attribute);  // full: 0x34-stride word
            else
                matIdx = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(grpRec->surfaces.addr)[prim]
                             .attribute;  // comp: 0x14-stride u16
        } else {
            const int32_t vIdx = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(
                static_cast<int32_t>(collDataM->groups.get()[grp].multiDepSurfaceSlots.addr) + prim * 4));
            matIdx = static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCornerSurface>(collDataM->cornerSurfaces.addr)[vIdx]
                    .attribute);  // lw +60 @0x400ec5a0
        }
        uint64_t mat;  // ld @0x400ec5c0
        std::memcpy(&mat,
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                        static_cast<int32_t>(matTabOwner->attributes.addr) + static_cast<int32_t>(matIdx) * 0x10)),
                    8);
        const uint64_t hi = mat & ::manager::kCollisionAttrEtcMask;  // 0xf800<<20
        special = true;                                              // beq delay @0x400ec5cc
        if (hi == ::manager::kCollisionEtcHorseOnlyStop ||
            hi == ::manager::kCollisionEtcHorseStopPasThrough) {                   // beq / bnel @0x400ec5d8
            DebugDispTriangleVectorPointerArray(vp, 1u, 1.0f, 1.0f, 0.0f, alpha);  // jal @0x400ec5f8 (yellow)
        } else {
            special = false;  // bnel delay @0x400ec5dc
        }
    }
    if (!special) {                                                                // bne s3 @0x400ec600
        if (entry[1] < 0)                                                          // bgez @0x400ec608
            DebugDispTriangleVectorPointerArray(vp, 1u, negR, negG, negB, alpha);  // @0x400ec624
        else
            DebugDispTriangleVectorPointerArray(vp, 1u, posR, posG, posB, alpha);  // @0x400ec64c
    }
    if (label >= 0) {  // bltz s5 @0x400ec654
        const float* q0 =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(vp[0]));  // lw a0,0(sp) @0x400ec65c
        const float* q1 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(vp[1]));
        const float* q2 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(vp[2]));
        float centroid[4];            // sp+0x50
        centroid[0] = q0[0] + q1[0];  // vadd.xyz (w = q0[3])
        centroid[1] = q0[1] + q1[1];
        centroid[2] = q0[2] + q1[2];
        centroid[3] = q0[3];
        centroid[0] += q2[0];
        centroid[1] += q2[1];
        centroid[2] += q2[2];
        float third;  // 0x3EAAAAA9 — NOT 1.f/3
        {
            const uint32_t b = 0x3eaaaaa9u;
            std::memcpy(&third, &b, 4);
        }
        centroid[0] *= third;  // vmulbc.xyz.x
        centroid[1] *= third;
        centroid[2] *= third;
        float* const kctx = reinterpret_cast<float*>(fr + 0x10);                           // sp+0x10 (s0)
        if (iosInitKPrintfContext3D(kctx, centroid, 0, 1, 1.0f, 1.0f, 1.0f, 1.0f) != 0) {  // jal @0x400ec6c8, v0 gated
            kprintfContextCentering(kctx, "%d",
                                    label);  // jal @0x400ec6e0; a1 =
                                             // sect10 0x40319200 "%d"
        }
    }
}

// Exact port of DebugDispCollisionDBEdgeAngle (RETAIL MANAGER 0x402A8C10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029C968 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- DebugDispCollisionDBEdgeAngle is hookable
// UNRECOVERABLE: the C order of the two GPR argument slots (a0, a1) relative to the one FPR
// slot (f12).  PS2 EABI draws them from independent pools, so any interleaving compiles to
// byte-identical PS2 code.  CHOICE, labelled as a choice: the two GPRs first in register
// order, then the float.  Tie-breakers: there are no call sites in src/ to constrain it, and
// the sibling DebugDispCollisionDBEdge above already spells (collResult, edgeIdx) — appending
// the float keeps the pair readable as one family.
inline void DebugDispCollisionDBEdgeAngle(const int32_t* collisionData, int32_t edgeIdx, float angleDegrees) {
    AOM_MOD_HOOK(DebugDispCollisionDBEdgeAngle, collisionData, edgeIdx, angleDegrees);
    DebugDispCollisionDBEdge(collisionData, edgeIdx);  // 400EC994

    const uint32_t packed = static_cast<uint32_t>(collisionData[1]);    // 400EC99C lw s1,4(s2)
    const uint32_t prim = packed & ::manager::kCollisionSurfIndexMask;  // 400EC9A0/A8/B0
    const uint32_t grp =
        (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;  // 400EC9AC/B4
    ::manager::LayoutClass* const lc =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collisionData[0])));  // 400EC9A4/BC

    alignas(16) int32_t vp[4] = {};
    if (collisionData[1] < 0) {  // 400EC9F0 bgez v1
        collGetVertexPoints3Comp(vp, nullptr, lc, grp,
                                 prim);  // 400EC9F8 (a1 = 0)
    } else {
        // lc+0x174 / lc+0x184 and every cell below are 32-bit PS2 addresses (`lw`).
        using ::kernel::ps2mem::ps2ptr;
        const uint32_t edgeDB = lc->collisionWork;  // 400ECA0C
        ::manager::CollisionDbHeader* const collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)
                ->header20.get();                                                          // 400ECA08/10
        const uint32_t groups = collData->groups.addr;                                     // 400ECA1C
        const uint32_t surfTable = collData->groups.get()[grp].multiDepSurfaceSlots.addr;  // 400ECA2C
        const uint32_t vtxIdx = *ps2ptr<const uint32_t>(prim * 4u + surfTable);            // 400ECA38
        collGetVertexPoints3Full(
            vp, nullptr,
            static_cast<int32_t>(
                edgeDB + static_cast<std::uint32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints))),
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(edgeDB)->groups,  // 400ECA18
            static_cast<const int32_t>(lc->nodeMatrices4.addr),                        // 400ECA28
            static_cast<int32_t>(groups),
            static_cast<int32_t>(collData->vertexGroupLists.addr),  // 400ECA30
            static_cast<int32_t>(collData->cornerSurfaces.addr + (vtxIdx << 6)));
    }

    // 400ECA4C..400ECA84 — the two endpoints, spilled to sp+0x00 / sp+0x04 and read back.
    const float* pA = ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(vp[edgeIdx]));
    const float* pB = ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(vp[kEdgeNextVertex[edgeIdx]]));

    // 400ECA88..400ECAA4 — midpoint, all four lanes (sqc2 to sp+0x10).
    float mid[4];
    mid[0] = pA[0] * 0.5f + pB[0] * 0.5f;
    mid[1] = pA[1] * 0.5f + pB[1] * 0.5f;
    mid[2] = pA[2] * 0.5f + pB[2] * 0.5f;
    mid[3] = pA[3] * 0.5f + pB[3] * 0.5f;

    alignas(16) float kctx[16] = {};                                              // sp+0x20..0x5F
    if (iosInitKPrintfContext3D(kctx, mid, 0, 1, 1.0f, 1.0f, 1.0f, 1.0f) != 0) {  // 400ECAC8, v0 gated
        kprintfContextCentering(kctx, "%d\xC5\xD9\n",
                                static_cast<int32_t>(angleDegrees));  // 400ECAD4/E8
    }
}

// Exact port of DebugDispCollisionDBShine (PREVIEW MANAGER 0x4029EEB8)
// UPGRADED: mods -- DebugDispCollisionDBShine is hookable
// UNRECOVERABLE: this function's own ARGUMENT ORDER — a0 (pointer) and f12 (float) come from
// independent PS2 EABI register pools, so (float,ptr) and (ptr,float) are byte-identical.
// CHOICE: float first, to agree with the only description of a call to it in the tree
// (src/gamecore/demo/rock_motion_shift.h:192 records
// `DebugDispCollisionDBShine(0x3e3851eb, GetGeometryPointerCollisionDB(charAddr + 0xc0))`,
// i.e. shine=0.18f then the entry) and with debugDispCollisionRecord's own floats-first canonical decl.
inline void DebugDispCollisionDBShine(float shine, int32_t* collResult) {
    AOM_MOD_HOOK(DebugDispCollisionDBShine, shine, collResult);
    triangleDispSetup();
    trianglePolyColor(1, -1.0f, -1.0f, -1.0f, -1.0f);
    debugDispCollisionRecord(1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, shine, static_cast<void*>(collResult), 0u, -1);
}

// Exact port of DebugDispCollisionDBColor (PREVIEW MANAGER 0x402A3380)
// ghidra / 0x400F3380 image.
// UPGRADED: mods -- DebugDispCollisionDBColor is hookable
// UNRECOVERABLE: cross-pool argument order.  a0 (pointer) and f12..f15 come from independent
// PS2 EABI register pools, so (floats..., ptr) and (ptr, floats...) are byte-identical PS2 code.
// CHOICE: floats FIRST, then the entry — the order the tree's own recorded call shapes use
// (player/player_effect_manager.h `DebugDispCollisionDBColor(1.0f, 1.0f, 0,
// 0.2f, particle)`) and the order of the sibling DebugDispCollisionDBShine above.
inline void DebugDispCollisionDBColor(float colR, float colG, float colB, float colA,
                                      int32_t* collResult) {  // 0x402A3380
    AOM_MOD_HOOK(DebugDispCollisionDBColor, colR, colG, colB, colA, collResult);
    triangleDispSetup();
    trianglePolyColor(1, -1.0f, -1.0f, -1.0f, -1.0f);
    debugDispCollisionRecord(colR, colG, colB, colR, colG, colB, colA, static_cast<void*>(collResult), 0u, -1);
}

inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of GetCollisionDBVertexPoint (RETAIL MANAGER 0x402AC328)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029FEC0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBVertexPoint is hookable
inline void GetCollisionDBVertexPoint(int32_t* out, const int32_t* collResult) {
    AOM_MOD_HOOK(GetCollisionDBVertexPoint, out, collResult);
    uint32_t packed = static_cast<uint32_t>(collResult[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* lc =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));

    if (static_cast<int32_t>(packed) < 0) {
        // 400eff48 `j 0x40290300` -- a TAIL CALL, with a1 = 0 from the bgez delay slot at
        // 400eff30 `daddu a1,zero,zero`.  FIVE arguments.
        collGetVertexPoints3Comp(out, nullptr, lc, groupIdx, surfIdx);
    } else {
        ::manager::CollisionDbHeader* collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
        int32_t surfTable = static_cast<int32_t>(collData->groups.get()[groupIdx].multiDepSurfaceSlots.addr);
        int32_t vertSurfIdx = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(surfIdx * 4 + surfTable));
        collGetVertexPoints3Full(
            out, nullptr,
            static_cast<int>(static_cast<int32_t>(lc->collisionWork) +
                             static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints))),
            static_cast<int>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->groups),
            static_cast<int>(static_cast<int32_t>(lc->nodeMatrices4.addr)),
            static_cast<int>(static_cast<int32_t>(collData->groups.addr)),
            static_cast<int>(static_cast<int32_t>(collData->vertexGroupLists.addr)),
            static_cast<int>(static_cast<int32_t>(collData->cornerSurfaces.addr) +
                             static_cast<int32_t>(vertSurfIdx) * 0x40));
    }
}

// Exact port of GetCollisionDBRegion (PREVIEW MANAGER 0x4029FFB0)
// UPGRADED: mods -- GetCollisionDBRegion is hookable
inline void GetCollisionDBRegion(float* outMidpoint, float* outRadius, const float* pointA, const float* pointB,
                                 float regionOffset) {
    AOM_MOD_HOOK(GetCollisionDBRegion, outMidpoint, outRadius, pointA, pointB, regionOffset);
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fsub;
    using ::vu0::ps2_fmul;
    const float half = 0.5f;

    for (int i = 0; i < 4; ++i)  // vmulabc/vmaddbc.xyzw
        outMidpoint[i] = ps2_fadd(ps2_fmul(pointA[i], half), ps2_fmul(pointB[i], half));

    const float dx = ps2_fsub(pointA[0], pointB[0]);
    const float dy = ps2_fsub(pointA[1], pointB[1]);
    const float dz = ps2_fsub(pointA[2], pointB[2]);
    const float d2 = ps2_fadd(ps2_fadd(ps2_fmul(dx, dx), ps2_fmul(dy, dy)), ps2_fmul(dz, dz));
    const float halfDistance = ps2_fmul(::vu0::ps2_sqrt(d2), half);  // sqrt.s, mul.s
    outRadius[0] = ps2_fadd(regionOffset, halfDistance);             // 0x400EFFD8 add.s
}

inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of GetCollisionDBPositionWithST (RETAIL MANAGER 0x402AC458)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029FFF0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBPositionWithST is hookable
inline void GetCollisionDBPositionWithST(float* out, const int32_t* collResult, float s, float t) {
    AOM_MOD_HOOK(GetCollisionDBPositionWithST, out, collResult, s, t);
    uint32_t packed = static_cast<uint32_t>(collResult[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* lc =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));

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

    // pos.xyz = v0.xyz + (v1-v0).xyz * s + (v2-v0).xyz * t ;  pos.w = v0.w
    const float* vtx0 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[0]));
    const float* vtx1 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[1]));
    const float* vtx2 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[2]));

    float d1[4], d2[4];  // sp+0 / sp+16
    for (int i = 0; i < 4; i++)
        d1[i] = vtx1[i] - vtx0[i];  // 0x400f00f0 vsub.xyzw -> sqc2 0(s6)
    for (int i = 0; i < 4; i++)
        d2[i] = vtx2[i] - vtx0[i];  // 0x400f0100 vsub.xyzw -> sqc2 0(s4)

    out[0] = d1[0] * s + d2[0] * t;
    out[1] = d1[1] * s + d2[1] * t;
    out[2] = d1[2] * s + d2[2] * t;
    out[3] = d1[3];
    out[0] = vtx0[0] + out[0];
    out[1] = vtx0[1] + out[1];
    out[2] = vtx0[2] + out[2];
    out[3] = vtx0[3];
}

inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of collisionPointTriCheck (RETAIL MANAGER 0x4029EF48)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402947C0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- collisionPointTriCheck is hookable
inline uint8_t* collisionPointTriCheck(float* out, ::manager::LayoutClass* layoutClass, int32_t idx) {
    AOM_MOD_HOOK(collisionPointTriCheck, out, layoutClass, idx);
    int32_t collWork = static_cast<int32_t>(layoutClass->collisionWork);  // 0x400e4808

    // ---- bounding-sphere cache (centroid.xyz, max squared distance in w) ----
    ::manager::ModifiedManager* const bsphereHeader =
        &::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(collWork))
             ->multiDepSurfaceBoundaries;                        // 0x400e480c
    int32_t bsphereSlot = bsphereHeader->elements + idx * 0x10;  // 0x400e4814 / 0x400e4820
    if (*::kernel::ps2mem::ps2ptr<int8_t>(static_cast<uint32_t>(bsphereHeader->modifiedFlags + idx)) ==
        0) {  // 0x400e4810..4824 lbu/bne
        alignas(16) int32_t vertPtrs[4] = {};
        ::manager::CollisionDbHeader* const collDataF =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass->collisionData.addr)->header20.get();
        collGetVertexPoints3Full(
            vertPtrs, nullptr,
            static_cast<int>(static_cast<int32_t>(layoutClass->collisionWork) +
                             static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints))),
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(layoutClass->collisionWork)->groups),
            static_cast<int>(static_cast<int32_t>(layoutClass->nodeMatrices4.addr)),
            static_cast<int>(static_cast<int32_t>(collDataF->groups.addr)),
            static_cast<int>(static_cast<int32_t>(collDataF->vertexGroupLists.addr)),
            static_cast<int>(static_cast<int32_t>(collDataF->cornerSurfaces.addr) + static_cast<int32_t>(idx) * 0x40));
        const float* p0 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[0]));
        const float* p1 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[1]));
        const float* p2 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[2]));
        using ::vu0::ps2_fadd;
        using ::vu0::ps2_fsub;
        using ::vu0::ps2_fmul;
        const float third = 0.3333333134651184f;
        const float cx = ps2_fmul(ps2_fadd(ps2_fadd(p0[0], p1[0]), p2[0]), third);
        const float cy = ps2_fmul(ps2_fadd(ps2_fadd(p0[1], p1[1]), p2[1]), third);
        const float cz = ps2_fmul(ps2_fadd(ps2_fadd(p0[2], p1[2]), p2[2]), third);
        // vsub.xyz; vmul.xyz; vaddbc.x.y; vaddbc.x.z per vertex, then two vmaxbc.x.x (0x400e4890..0x400e48c4)
        const float* const pv[3] = {p0, p1, p2};
        float d[3];
        for (int i = 0; i < 3; i++) {
            const float dx = ps2_fsub(pv[i][0], cx), dy = ps2_fsub(pv[i][1], cy), dz = ps2_fsub(pv[i][2], cz);
            d[i] = ps2_fadd(ps2_fadd(ps2_fmul(dx, dx), ps2_fmul(dy, dy)), ps2_fmul(dz, dz));
        }
        float maxD = d[0] > d[1] ? d[0] : d[1];
        maxD = maxD > d[2] ? maxD : d[2];
        float* dst = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(bsphereSlot));
        dst[0] = cx;
        dst[1] = cy;
        dst[2] = cz;
        dst[3] = ps2_fmul(1.0f, maxD);  // vmulbc.w.x vf7,vf0,vf8
        ::manager::EntryModifiedManager(reinterpret_cast<int32_t*>(bsphereHeader),
                                        idx);  // 0x400e48d4 EntryModifiedManager
    }

    // ---- first world vertex of the surface ----
    uint8_t* const vertPos = collGetVertexPosWorld(layoutClass, idx);  // 0x400e48e4, v0 -> s5
    collWork = static_cast<int32_t>(layoutClass->collisionWork);       // 0x400e48f0 (re-read)

    // ---- plane cache (normal.xyz, -dot(normal, v0) in w) ----
    ::manager::ModifiedManager* const planeHeader =
        &::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(collWork))
             ->multiDepSurfacePlanes;                        // 0x400e4900
    int32_t planeSlot = planeHeader->elements + idx * 0x10;  // 0x400e490c / 0x400e491c
    if (*::kernel::ps2mem::ps2ptr<int8_t>(static_cast<uint32_t>(planeHeader->modifiedFlags + idx)) ==
        0) {  // 0x400e4908..4918 lbu/bne
        // sp+16 vertex pointers; sp+32..55 the three 8-byte id pairs Full stores (0x400E17F0 sdl/sdr).
        alignas(16) int32_t slotsB[12] = {};
        int32_t* const vertPtrs = slotsB;
        ::manager::CollisionDbHeader* const collDataF =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass->collisionData.addr)->header20.get();
        int32_t* const idPairScratch = slotsB + 4;
        collGetVertexPoints3Full(
            vertPtrs, idPairScratch,
            static_cast<int>(static_cast<int32_t>(layoutClass->collisionWork) +
                             static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints))),
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(layoutClass->collisionWork)->groups),
            static_cast<int>(static_cast<int32_t>(layoutClass->nodeMatrices4.addr)),
            static_cast<int>(static_cast<int32_t>(collDataF->groups.addr)),
            static_cast<int>(static_cast<int32_t>(collDataF->vertexGroupLists.addr)),
            static_cast<int>(static_cast<int32_t>(collDataF->cornerSurfaces.addr) + static_cast<int32_t>(idx) * 0x40));
        using ::vu0::ps2_fadd;
        using ::vu0::ps2_fsub;
        using ::vu0::ps2_fmul;
        const ::vu0::vec4f vtx0 =
            ::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[0])));
        const ::vu0::vec4f vtx1 =
            ::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[1])));
        const ::vu0::vec4f vtx2 =
            ::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[2])));
        ::vu0::vec4f n = ::vu0::cross3(::vu0::vsub(vtx0, vtx1), ::vu0::vsub(vtx1, vtx2));
        const float q = ::vu0::vrsqrt(
            1.0f, ps2_fadd(ps2_fadd(ps2_fmul(1.0f, ps2_fmul(n.x, n.x)), ps2_fmul(1.0f, ps2_fmul(n.y, n.y))),
                           ps2_fmul(1.0f, ps2_fmul(n.z, n.z))));
        n = {ps2_fmul(n.x, q), ps2_fmul(n.y, q), ps2_fmul(n.z, q), 0.0f};
        // vsubbc.xyzw.w vf6,vf0,vf0 then vsubbc.w.x: w = 0 - ((nx*x + ny*y) + nz*z) (0x400e49bc..0x400e49cc)
        n.w = ps2_fsub(0.0f, ps2_fadd(ps2_fadd(ps2_fmul(n.x, vtx0.x), ps2_fmul(n.y, vtx0.y)), ps2_fmul(n.z, vtx0.z)));
        ::vu0::store(::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(planeSlot)), n);
        ::manager::EntryModifiedManager(reinterpret_cast<int32_t*>(planeHeader),
                                        idx);  // 0x400e49d8 EntryModifiedManager
    }

    // ---- zDir = normalize(sphereCentre - firstWorldVertex) ----------------------
    // 0x400e49e0..0x400e4a10: vsub.xyz then vrsqrt-normalise, XYZ only, so the w lane
    // still carries the bounding sphere's squared radius (unread by 0x4000DC80).
    const float* ctr = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(bsphereSlot));
    const float* vp = reinterpret_cast<const float*>(vertPos);
    alignas(16) float zDir[4] = {::vu0::ps2_fsub(ctr[0], vp[0]), ::vu0::ps2_fsub(ctr[1], vp[1]),
                                 ::vu0::ps2_fsub(ctr[2], vp[2]), ctr[3]};
    {
        using ::vu0::ps2_fadd;
        using ::vu0::ps2_fmul;
        const float q = ::vu0::vrsqrt(1.0f, ps2_fadd(ps2_fadd(ps2_fmul(1.0f, ps2_fmul(zDir[0], zDir[0])),
                                                              ps2_fmul(1.0f, ps2_fmul(zDir[1], zDir[1]))),
                                                     ps2_fmul(1.0f, ps2_fmul(zDir[2], zDir[2]))));
        zDir[0] = ps2_fmul(zDir[0], q);
        zDir[1] = ps2_fmul(zDir[1], q);
        zDir[2] = ps2_fmul(zDir[2], q);
    }

    kernel::GetQuaternionByAxisDirZY(out, zDir,
                                     ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(planeSlot)));
    return vertPos;  // 0x400e4a24 daddu v0,s5,zero
}

// Exact port of GetCollisionDBQuaternion (RETAIL MANAGER 0x402AC670)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A0208 -- layout-class collision header +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBQuaternion is hookable
inline void GetCollisionDBQuaternion(float* out, const int32_t* collResult) {
    AOM_MOD_HOOK(GetCollisionDBQuaternion, out, collResult);
    ::manager::LayoutClass* layoutClass =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));
    int32_t typeField = collResult[1];
    int32_t surfIdx = typeField & ::manager::kCollisionSurfIndexMask;
    int32_t boneIdx = (typeField >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;

    if (typeField < 0) {
        // Independent surface — quaternion from bone transform array
        int32_t transformBase = static_cast<int32_t>(layoutClass->nodeQuats.addr);
        const float* quat =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(transformBase + boneIdx * 0x10));
        out[0] = quat[0];
        out[1] = quat[1];
        out[2] = quat[2];
        out[3] = quat[3];
    } else {
        // Full surface — resolve the vertex index, then tail-call collisionPointTriCheck.
        ::manager::CollisionDbHeader* surfData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass->collisionData.addr)->header20.get();
        int32_t surfTable = static_cast<int32_t>(surfData->groups.get()[boneIdx].multiDepSurfaceSlots.addr);
        int32_t vertIdx = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(surfIdx * 4 + surfTable));
        collisionPointTriCheck(out, layoutClass, vertIdx);  // tail call
    }
}

// Exact port of GetCollisionDBOriginQuatPos (RETAIL MANAGER 0x402AC740)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A02D8 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBOriginQuatPos is hookable
inline void GetCollisionDBOriginQuatPos(float* out, const int32_t* collResult) {
    AOM_MOD_HOOK(GetCollisionDBOriginQuatPos, out, collResult);
    uint32_t packed = static_cast<uint32_t>(collResult[1]);
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* lc =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));

    if (static_cast<int32_t>(packed) < 0) {
        // Compressed: quaternion from bone transform array
        const float* quat = ::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(static_cast<int32_t>(lc->nodeQuats.addr) + groupIdx * 0x10));
        out[0] = quat[0];
        out[1] = quat[1];
        out[2] = quat[2];
        out[3] = quat[3];
        // Position from bone world matrix (last column of 4x4)
        const float* pos = lc->nodeMatrices4.get()[groupIdx].m[3];
        out[4] = pos[0];
        out[5] = pos[1];
        out[6] = pos[2];
        out[7] = pos[3];
    } else {
        // Full surface: collisionPointTriCheck writes out[0..3] and returns the world-vertex pointer.
        uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
        ::manager::CollisionDbHeader* collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)
                ->header20.get();  // 0x400f0368 / 0x400f036c
        int32_t surfTable =
            static_cast<int32_t>(collData->groups.get()[groupIdx].multiDepSurfaceSlots.addr);  // 0x400f0370..0x400f0378
        int32_t vertSurfIdx = *::kernel::ps2mem::ps2ptr<int32_t>(
            static_cast<std::uint32_t>(surfIdx * 4 + surfTable));  // 0x400f037c / 0x400f0384

        const uint8_t* const posPtr = collisionPointTriCheck(out, lc, vertSurfIdx);  // 0x400f0380 jal 0x002947c0
        const float* pos = reinterpret_cast<const float*>(posPtr);                   // 0x400f0388 lq v1,0(v0)
        out[4] = pos[0];
        out[5] = pos[1];
        out[6] = pos[2];
        out[7] = pos[3];  // 0x400f038c sq v1,16(s3)
    }
}

inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of GetCollisionDBVectorPlane (RETAIL MANAGER 0x402AC818)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A03B0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBVectorPlane is hookable
inline int32_t GetCollisionDBVectorPlane(float* outEdge1, float* outEdge2, const int32_t* collResult) {
    AOM_MOD_HOOK(GetCollisionDBVectorPlane, outEdge1, outEdge2, collResult);
    uint32_t packed = static_cast<uint32_t>(collResult[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* lc =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));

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
    const float* vtx0 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[0]));
    const float* vtx1 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[1]));
    const float* vtx2 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[2]));
    for (int i = 0; i < 4; i++)
        outEdge1[i] = vtx1[i] - vtx0[i];
    for (int i = 0; i < 4; i++)
        outEdge2[i] = vtx2[i] - vtx0[i];
    return vertPtrs[0];
}

// Exact port of GetCollisionDBAttribute (RETAIL MANAGER 0x402ACBA0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A0738 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBAttribute is hookable
inline void GetCollisionDBAttribute(int32_t* outAttr, const int32_t* collResult) {
    AOM_MOD_HOOK(GetCollisionDBAttribute, outAttr, collResult);
    // GetLayoutClass returns 0 for an object outside types 9..22 (0x400BF1B4), and a geometry
    // pointer can outlive its object, so every load here may be based at 0 and reads the page-0
    // shadow as the console reads low RAM.
    ::manager::LayoutClass* const layoutClass0 =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])))));
    const int32_t packed = collResult[1];
    const uint32_t surfIdx = static_cast<uint32_t>(packed) & ::manager::kCollisionSurfIndexMask;
    const uint32_t groupIdx =
        (static_cast<uint32_t>(packed) >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::CollisionDbHeader* const collInfo0 =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass0->collisionData.addr)->header20.get();

    ::manager::LayoutClass* const layoutClass1 =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])))));
    ::manager::CollisionDbHeader* const collInfo1 =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass1->collisionData.addr)->header20.get();
    const ::manager::CollisionDbGroup* const group = &collInfo1->groups.get()[groupIdx];

    uint32_t attrIdx = 0;
    if (packed < 0) {
        if (group->compact == 0) {
            attrIdx = static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(group->surfaces.addr)[surfIdx].attribute);
        } else {
            attrIdx =
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(group->surfaces.addr)[surfIdx].attribute;
        }
    } else {
        attrIdx = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::CollisionDbCornerSurface>(
                                            collInfo1->cornerSurfaces.addr)[group->multiDepSurfaceSlots.get()[surfIdx]]
                                            .attribute);
    }

    const int32_t attr = static_cast<int32_t>(collInfo0->attributes.addr) + static_cast<int32_t>(attrIdx * 0x10);
    outAttr[0] = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(attr));
    outAttr[1] = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(attr + 4));
    outAttr[2] = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(attr + 8));
    outAttr[3] = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(attr + 12));
}

// Exact port of GetCollisionDBAttributeAdr (RETAIL MANAGER 0x402ACCC8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A0860 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBAttributeAdr is hookable
inline int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult) {
    AOM_MOD_HOOK(GetCollisionDBAttributeAdr, collResult);
    const int32_t* cr = reinterpret_cast<const int32_t*>(collResult);
    ::manager::LayoutClass* const layoutClass0 =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cr[0])));
    const int32_t packed = cr[1];
    const uint32_t surfIdx = static_cast<uint32_t>(packed) & ::manager::kCollisionSurfIndexMask;
    const uint32_t groupIdx =
        (static_cast<uint32_t>(packed) >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::CollisionDbHeader* const collInfo0 =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass0->collisionData.addr)->header20.get();

    ::manager::LayoutClass* const layoutClass1 =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cr[0])));
    ::manager::CollisionDbHeader* const collInfo1 =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass1->collisionData.addr)->header20.get();
    const ::manager::CollisionDbGroup* const group = &collInfo1->groups.get()[groupIdx];

    uint32_t attrIdx = 0;
    if (packed < 0) {
        if (group->compact == 0) {
            attrIdx = static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(group->surfaces.addr)[surfIdx].attribute);
        } else {
            attrIdx =
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(group->surfaces.addr)[surfIdx].attribute;
        }
    } else {
        attrIdx = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::CollisionDbCornerSurface>(
                                            collInfo1->cornerSurfaces.addr)[group->multiDepSurfaceSlots.get()[surfIdx]]
                                            .attribute);
    }
    return static_cast<int32_t>(collInfo0->attributes.addr) + static_cast<int32_t>(attrIdx * 0x10);
}

// Exact port of getBossDBInfo (RETAIL MANAGER 0x402AFCC0), [0x402AFCC0,0x402AFE48).
// UPGRADED: mods -- getBossDBInfo is hookable
inline void getBossDBInfo(uint8_t* out, const uint8_t* in) {
    AOM_MOD_HOOK(getBossDBInfo, out, in);
    ::manager::BossDBInfo* const outInfo = reinterpret_cast<::manager::BossDBInfo*>(out);
    if (outInfo->found != 0)
        return;

    const int32_t* collResult = reinterpret_cast<const ::manager::CollisionFinderHit*>(in)->collResult;

    ::manager::LayoutClass* const layoutClass0 =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));
    const int32_t packed = collResult[1];
    ::manager::CollisionDbHeader* const collInfo0 =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass0->collisionData.addr)->header20.get();

    const uint32_t groupIdx =
        (static_cast<uint32_t>(packed) >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    const uint32_t surfIdx = static_cast<uint32_t>(packed) & ::manager::kCollisionSurfIndexMask;

    ::manager::LayoutClass* const layoutClass1 =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));
    ::manager::CollisionDbHeader* const collInfo1 =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass1->collisionData.addr)->header20.get();
    const ::manager::CollisionDbGroup* const group = &collInfo1->groups.get()[groupIdx];

    uint32_t attrIdx = 0;
    if (packed < 0) {
        if (group->compact == 0) {
            attrIdx = static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(group->surfaces.addr)[surfIdx].attribute);
        } else {
            attrIdx =
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(group->surfaces.addr)[surfIdx].attribute;
        }
    } else {
        attrIdx = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::CollisionDbCornerSurface>(
                                            collInfo1->cornerSurfaces.addr)[group->multiDepSurfaceSlots.get()[surfIdx]]
                                            .attribute);
    }

    const uint64_t attr = *::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<std::uint32_t>(
        static_cast<int32_t>(collInfo0->attributes.addr) + static_cast<int32_t>(attrIdx * 0x10)));
    if ((attr & ::manager::kCollisionAttrBoss) == 0)
        return;

    for (int32_t i = 0; i < 6; ++i) {
        *reinterpret_cast<uint64_t*>(out + i * 8) = *reinterpret_cast<const uint64_t*>(in + i * 8);
    }
    outInfo->found = 1;
}

int32_t ClipCollisionDB(uint8_t* outResult, const float* startPos, const float* endPos, int32_t* surfaceRef);

// Exact port of ClipCollisionFinderCallBack (RETAIL MANAGER 0x402ACE58)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A09F0 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- ClipCollisionFinderCallBack is hookable
inline int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                            int32_t* collDB, void* filterCB, int32_t filterParam) {
    AOM_MOD_HOOK(ClipCollisionFinderCallBack, rayCtx, rayParams, raySegment, collDB, filterCB, filterParam);
    ::manager::CollisionFinder* const collDBObj = reinterpret_cast<::manager::CollisionFinder*>(collDB);
    using FilterFn = int64_t (*)(int32_t*, int32_t);
    FilterFn filter = reinterpret_cast<FilterFn>(filterCB);

    int32_t count = collDBObj->entryCount;
    if (collDBObj->capacity < count)
        count = collDBObj->capacity;
    if (count == 0)
        return nullptr;

    int32_t workStart[4];
    std::memcpy(workStart, raySegment, 16);

    int32_t* entries = ::kernel::ps2mem::ps2ptr<int32_t>(collDBObj->entryArray.addr);
    int32_t* bestEntry = nullptr;

    for (int32_t i = count - 1; i != -1; --i, entries += 2) {
        if (entries[0] != 0 && filter(entries, filterParam) != 0 &&
            ClipCollisionDB(rayCtx, rayParams, reinterpret_cast<const float*>(workStart), entries) != 0) {
            std::memcpy(workStart, reinterpret_cast<const ::manager::CollisionPoint*>(rayCtx)->hitPoint, 16);
            bestEntry = entries;
        }
    }

    if (bestEntry != nullptr) {
        ::manager::GeometryPointer& hit = reinterpret_cast<::manager::CollisionPoint*>(rayCtx)->geometryPointer00;
        hit.object = bestEntry[0];
        hit.parentNodeId = bestEntry[1];
    }

    return bestEntry;
}

inline int32_t transformCollisionPoint(float* outPoint, const int32_t* entry, const float* param, int32_t useCurrent);
inline int32_t ClipCollisionDB(uint8_t* outResult, const float* startPos, const float* endPos, int32_t* surfaceRef);
// Exact port of ClipCollisionFinder4D (RETAIL MANAGER 0x402AD040)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A0BD8 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- ClipCollisionFinder4D is hookable
inline int32_t ClipCollisionFinder4D(uint8_t* rayCtx, const float* prepParam, const float* initialPoint,
                                     const int32_t* finder) {
    AOM_MOD_HOOK(ClipCollisionFinder4D, rayCtx, prepParam, initialPoint, finder);
    const ::manager::CollisionFinder* const finderObj = reinterpret_cast<const ::manager::CollisionFinder*>(finder);
    int32_t count = finderObj->entryCount;
    if (finderObj->capacity < count)
        count = finderObj->capacity;
    if (count == 0)
        return 0;

    // 4-arg (0x40293B68): no 5th argument exists in any register or on the stack.

    const int32_t* entries =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(finderObj->entryArray.addr));
    float workPoint[4];
    std::memcpy(workPoint, initialPoint, 16);
    const int32_t* bestEntry = nullptr;
    for (int i = 0; i < count; i++) {
        const int32_t* entry = &entries[i * 2];
        if (entry[0] == 0) {
            continue;
        }

        alignas(16) float clipPoint[4] = {};  // sp+16
        transformCollisionPoint(clipPoint, entry, prepParam, 1);
        if (ClipCollisionDB(rayCtx, clipPoint, workPoint, const_cast<int32_t*>(entry)) != 0) {
            bestEntry = entry;
            std::memcpy(workPoint, reinterpret_cast<const ::manager::CollisionPoint*>(rayCtx)->hitPoint, 16);
        }
    }

    if (bestEntry) {
        ::manager::GeometryPointer& hit = reinterpret_cast<::manager::CollisionPoint*>(rayCtx)->geometryPointer00;
        hit.object = bestEntry[0];
        hit.parentNodeId = bestEntry[1];
    }
    return 0;
}
