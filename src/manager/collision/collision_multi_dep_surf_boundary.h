#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "coll_constraint_solver.h"  // triEdge*Vertex
#include "../../kernel/memory/ps2_memory.h"
#include "collision_edge_link_db_struct.h"

namespace manager {
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2,
                              int t3);  // 0x40291798
void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);  // 0x40290300

// ---- sub-closure callees with faithful in-tree bodies, fwd-declared by exact ABI ----
inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);  // 0x402C1130
void CompletePlaneD(float* plane, const float* point);             // 0x402ae130
int clipVectorPlaneVolume(float* outPoint, float* outNormal,       // 0x402e56f4
                          const float* v0, const float* v1, const float* v2, const float* v3, const float* v4,
                          const float* v5);

// Exact port of collisionMultiDepSurfBoundary (RETAIL MANAGER 0x402A4F60)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40299028 -- returns on the first clip (3/4, or 5/6 for a
// projected point); a key plane facing away from the surface rejects
// UPGRADED: mods -- collisionMultiDepSurfBoundary is hookable
inline std::uint32_t collisionMultiDepSurfBoundary(float scaleLimit, std::uint8_t* hitOutA, std::uint8_t* outB,
                                                   std::uint8_t* basis, std::uint8_t* rayDesc, std::uint8_t* entry,
                                                   std::uint8_t* keyDB) {
    AOM_MOD_HOOK(collisionMultiDepSurfBoundary, scaleLimit, hitOutA, outB, basis, rayDesc, entry, keyDB);
    using ::kernel::ps2mem::ps2ptr;
    using vu0::ps2_fadd;
    using vu0::ps2_fmul;
    using vu0::ps2_fsub;
    using vu0::vec4f;

    alignas(16) std::uint8_t fr[384] = {};
    const float f20 = scaleLimit;

    const auto at = [](std::int32_t addr) { return ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(addr)); };
    const auto word = [](const std::uint8_t* p, int off) { return *reinterpret_cast<const std::int32_t*>(p + off); };
    const auto dot3r = [](const vec4f& a, const vec4f& b) {
        return ps2_fadd(ps2_fadd(ps2_fmul(a.x, b.x), ps2_fmul(a.y, b.y)), ps2_fmul(a.z, b.z));
    };
    const auto scaleXyz = [](vec4f v, float s) {
        v.x = ps2_fmul(v.x, s);
        v.y = ps2_fmul(v.y, s);
        v.z = ps2_fmul(v.z, s);
        return v;
    };
    const auto addXyz = [](vec4f a, const vec4f& b) {
        a.x = ps2_fadd(a.x, b.x);
        a.y = ps2_fadd(a.y, b.y);
        a.z = ps2_fadd(a.z, b.z);
        return a;
    };
    const auto subXyz = [](vec4f a, const vec4f& b) {
        a.x = ps2_fsub(a.x, b.x);
        a.y = ps2_fsub(a.y, b.y);
        a.z = ps2_fsub(a.z, b.z);
        return a;
    };
    // normalize(cross(A, B)) with w = 0 (vopmula/vopmsub, vrsqrt, vmulq.xyz).
    const auto crossNormal = [](const vec4f& A, const vec4f& B) {
        vec4f c = {ps2_fsub(ps2_fmul(A.y, B.z), ps2_fmul(B.y, A.z)), ps2_fsub(ps2_fmul(A.z, B.x), ps2_fmul(B.z, A.x)),
                   ps2_fsub(ps2_fmul(A.x, B.y), ps2_fmul(B.x, A.y)), 0.0f};
        const float q =
            vu0::vrsqrt(1.0f, ps2_fadd(ps2_fadd(ps2_fmul(c.x, c.x), ps2_fmul(c.y, c.y)), ps2_fmul(c.z, c.z)));
        c.x = ps2_fmul(c.x, q);
        c.y = ps2_fmul(c.y, q);
        c.z = ps2_fmul(c.z, q);
        return c;
    };
    // The three vertex pointers of a collision entry {obj, packed} into out[0..2].
    const auto fetchVertices = [&](std::uint8_t* out, const std::uint8_t* ref) {
        const std::int32_t packed = word(ref, 4);
        const std::int32_t node = packed & ::manager::kCollisionSurfIndexMask;
        const std::int32_t klass = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
        ::manager::LayoutClass* const lcObj = ::manager::GetLayoutClass(at(word(ref, 0)));
        if (word(ref, 4) < 0) {
            collGetVertexPoints3Comp(out, nullptr, lcObj, static_cast<unsigned int>(klass),
                                     static_cast<unsigned int>(node));
            return;
        }
        const std::int32_t info =
            static_cast<std::int32_t>(ps2ptr<::manager::LayoutCollisionData>(lcObj->collisionData.addr)->header20.addr);
        const ::manager::CollisionDbHeader* const infoHdr =
            ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(info));
        const std::int32_t rows = static_cast<std::int32_t>(infoHdr->groups.addr);
        const std::int32_t vtx = static_cast<std::int32_t>(lcObj->collisionWork);
        const std::int32_t tri = word(
            at(static_cast<std::int32_t>(ps2ptr<::manager::CollisionDbGroup>(static_cast<std::uint32_t>(rows))[klass]
                                             .multiDepSurfaceSlots.addr) +
               (node << 2)),
            0);
        collGetVertexPoints3Full(
            out, nullptr,
            vtx + static_cast<std::int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
            ps2ptr<::manager::LayoutCollisionWork>(static_cast<std::uint32_t>(vtx))->groups,
            static_cast<std::int32_t>(lcObj->nodeMatrices4.addr), rows,
            static_cast<std::int32_t>(infoHdr->vertexGroupLists.addr),
            static_cast<std::int32_t>(infoHdr->cornerSurfaces.addr) + (tri << 6));
    };
    // The inlined GetCollisionDBPlane: the cached plane of an entry's surface.
    const auto surfacePlane = [](const std::uint8_t* ref) {
        return GetCollisionDBPlane(const_cast<std::uint8_t*>(ref));
    };
    const auto vtxAt = [&](const std::uint8_t* list, std::int32_t i) { return at(word(list, i * 4)); };

    std::uint8_t* const verts = fr + 0x20;
    const std::int32_t edge = word(entry, 8);
    fetchVertices(verts, entry);
    std::memcpy(fr + 0x10, rayDesc, 16);
    *reinterpret_cast<std::int32_t*>(fr + 0) = word(verts, edge * 4);
    *reinterpret_cast<std::int32_t*>(fr + 4) =
        word(verts, static_cast<std::int32_t>(::manager::triEdgeNextVertex[edge]) * 4);
    const bool keyed = reinterpret_cast<const ::manager::CollisionEdgeLinkDB*>(keyDB)->planeSource == 0;
    const std::int32_t keyByte = static_cast<std::int8_t>(keyDB[0x12]);
    const float planeOffset = reinterpret_cast<const ::manager::CollisionEdgeLinkDB*>(keyDB)->planeOffset;

    std::uint8_t* plane = surfacePlane(entry);
    if (keyed) {
        if (dot3r(vu0::load(plane), vu0::load(keyDB)) < 0.0f)
            return 0;
        plane = keyDB;
    }

    float* const segEnd = reinterpret_cast<float*>(fr + 0x10);
    float* const clipPlane = reinterpret_cast<float*>(fr + 0x80);
    const float* const segStart = reinterpret_cast<const float*>(basis);
    const auto finish = [&](int clip, std::uint32_t code, std::uint32_t projectedCode) {
        std::memcpy(hitOutA + 0x40, segEnd, 16);
        std::memcpy(outB, clipPlane, 16);
        return clip == 2 ? projectedCode : code;
    };

    vu0::store(fr + 0x30, scaleXyz(vu0::load(plane), planeOffset));
    std::uint8_t* nearV;
    std::uint8_t* farV;
    if (keyByte != 0) {
        farV = vtxAt(fr, 0);
        nearV = vtxAt(fr, 1);
    } else {
        farV = vtxAt(fr, 1);
        nearV = vtxAt(fr, 0);
    }
    vu0::store(fr + 0x40, subXyz(vu0::load(farV), vu0::load(nearV)));
    vu0::store(fr + 0x50, crossNormal(vu0::load(fr + 0x40), vu0::load(plane)));
    CompletePlaneD(reinterpret_cast<float*>(fr + 0x50), reinterpret_cast<const float*>(nearV));
    vu0::store(fr + 0x60, scaleXyz(vu0::load(fr + 0x50), f20));
    vu0::store(fr + 0x70, addXyz(vu0::load(nearV), vu0::load(fr + 0x60)));
    vu0::store(fr + 0x90, addXyz(vu0::load(fr + 0x40), vu0::load(fr + 0x30)));

    float* const sideBase = reinterpret_cast<float*>(fr + 0x70);
    const float* const nearF = reinterpret_cast<const float*>(nearV);
    int clip = clipVectorPlaneVolume(segEnd, clipPlane, segStart, segEnd, sideBase, nearF,
                                     reinterpret_cast<float*>(fr + 0x90), reinterpret_cast<float*>(fr + 0x40));
    if (clip == 0)
        clip = clipVectorPlaneVolume(segEnd, clipPlane, segStart, segEnd, sideBase, nearF,
                                     reinterpret_cast<float*>(fr + 0x30), reinterpret_cast<float*>(fr + 0x90));
    if (clip != 0)
        return finish(clip, 3, 5);

    const vec4f sidePlane = vu0::load(fr + 0x50);
    const auto behindSide = [&](const std::uint8_t* v) {
        return ps2_fadd(dot3r(sidePlane, vu0::load(v)), sidePlane.w) < 0.0f;
    };

    const std::int32_t capARef = keyByte == 0 ? word(entry, 0x0C) : word(entry, 0x10);
    if (capARef != 0) {
        const std::uint8_t* const capA = at(capARef);
        std::uint8_t* const capVerts = fr + 0xC0;
        std::uint8_t* const tri = fr + 0xB0;
        const std::int32_t capEdge = word(capA, 8);
        fetchVertices(capVerts, capA);
        *reinterpret_cast<std::int32_t*>(tri + 0) = word(capVerts, capEdge * 4);
        *reinterpret_cast<std::int32_t*>(tri + 4) =
            word(capVerts, static_cast<std::int32_t>(::manager::triEdgeNextVertex[capEdge]) * 4);
        *reinterpret_cast<std::int32_t*>(tri + 8) =
            word(capVerts, static_cast<std::int32_t>(::manager::triEdgePrevVertex[capEdge]) * 4);
        std::int32_t pick = 0;
        const std::uint8_t* const capPlane = keyed ? keyDB : surfacePlane(capA);
        vec4f capEdgeVec = subXyz(vu0::load(vtxAt(tri, 1)), vu0::load(vtxAt(tri, 0)));
        if (keyByte != 0) {
            capEdgeVec = scaleXyz(capEdgeVec, -1.0f);
            pick = 1;
        }
        const vec4f capSide = scaleXyz(crossNormal(capEdgeVec, vu0::load(capPlane)), f20);
        if (!keyed || behindSide(vtxAt(tri, pick))) {
            vu0::store(tri, subXyz(capSide, vu0::load(fr + 0x60)));
            clip = clipVectorPlaneVolume(segEnd, clipPlane, segStart, segEnd, sideBase, nearF,
                                         reinterpret_cast<float*>(tri), reinterpret_cast<float*>(fr + 0x30));
            if (clip != 0)
                return finish(clip, 4, 6);
        }
    }

    const std::int32_t capBRef = keyByte == 0 ? word(entry, 0x10) : word(entry, 0x0C);
    if (capBRef == 0)
        return 0;
    const std::uint8_t* const capB = at(capBRef);
    vu0::store(fr + 0xA0, addXyz(vu0::load(farV), vu0::load(fr + 0x60)));
    std::uint8_t* const capVerts = fr + 0x130;
    std::uint8_t* const tri = fr + 0x120;
    const std::int32_t capEdge = word(capB, 8);
    fetchVertices(capVerts, capB);
    *reinterpret_cast<std::int32_t*>(tri + 0) = word(capVerts, capEdge * 4);
    *reinterpret_cast<std::int32_t*>(tri + 4) =
        word(capVerts, static_cast<std::int32_t>(::manager::triEdgeNextVertex[capEdge]) * 4);
    *reinterpret_cast<std::int32_t*>(tri + 8) =
        word(capVerts, static_cast<std::int32_t>(::manager::triEdgePrevVertex[capEdge]) * 4);
    std::int32_t pick = 1;
    const std::uint8_t* const capPlane = keyed ? keyDB : surfacePlane(capB);
    vec4f capEdgeVec = subXyz(vu0::load(vtxAt(tri, 1)), vu0::load(vtxAt(tri, 0)));
    if (keyByte != 0) {
        capEdgeVec = scaleXyz(capEdgeVec, -1.0f);
        pick = 0;
    }
    const vec4f capSide = scaleXyz(crossNormal(capEdgeVec, vu0::load(capPlane)), f20);
    if (keyed && !behindSide(vtxAt(tri, pick)))
        return 0;
    vu0::store(fr + 0xC0, addXyz(subXyz(capSide, vu0::load(fr + 0x60)), scaleXyz(vu0::load(capPlane), planeOffset)));
    clip = clipVectorPlaneVolume(segEnd, clipPlane, segStart, segEnd, reinterpret_cast<float*>(fr + 0xA0),
                                 reinterpret_cast<const float*>(farV), reinterpret_cast<float*>(fr + 0x30),
                                 reinterpret_cast<float*>(fr + 0xC0));
    if (clip != 0)
        return finish(clip, 4, 6);
    return 0;
}

}  // namespace manager
