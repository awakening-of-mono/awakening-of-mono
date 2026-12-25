#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"

namespace manager {

int GetCollisionDBNext3(int32_t* out, const int32_t* collResult);                // 0x40295ff8 (2-arg)
int GetCollisionDBEdgeInfoNext3(int32_t* out, const int32_t* collResult);        // 0x40295ba0 (2-arg)
uint8_t* GetCollisionDBPlane(uint8_t* collResult);                               // 0x402a04d0 (1-arg -> ptr)
inline float GetPointDistanceFromPlane(const float* plane, const float* point);  // 0x402ae0a0
int32_t GetCollisionEdgePointerHVPlane(int32_t* outA, int32_t* outB,             // 0x40295530 (5-arg -> int)
                                       int32_t* outC, int32_t* outD, const int32_t* edgeInfo);
void GetCollisionEdgePointerVertexPoint(int32_t* out, const int32_t* edgeInfo);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);  // 0x402abc88
// 0x402a0af8 — a0..a3 are all addresses.
inline int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos, int32_t* finder);
inline int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);
inline bool GetCollisionEdgePointerOtherSideDBData(int32_t* out, const int32_t* edgeInfo);

}  // namespace manager

extern "C" int acceptEdgeCollisionCandidate(uint8_t* a0, float f12, float f13, uint8_t* a1, uint8_t* a2, uint8_t* a3,
                                            uint8_t* t0, uint8_t* t1, uint8_t* t2, uint8_t* t3, uint8_t* t4);

namespace manager {

// Exact port of testCollisionIntersection (RETAIL MANAGER 0x4025A0C0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402553A8 -- surface-attribute filter instead of the plane-side gate;
// the edge normal averages in the other side's plane when that one faces down
// UPGRADED: mods -- testCollisionIntersection is hookable
inline int32_t testCollisionIntersection(uint32_t param1, uint32_t param2, uint8_t* param3, uint8_t* param4,
                                         int32_t param5, float* posStart, float* posEnd, int32_t* collDB) {
    AOM_MOD_HOOK(testCollisionIntersection, param1, param2, param3, param4, param5, posStart, posEnd, collDB);
    using namespace vu0;

    float f21;
    std::memcpy(&f21, &param1, sizeof(float));
    float f20;
    std::memcpy(&f20, &param2, sizeof(float));
    uint8_t* const ctx = param3;
    ::manager::EdgeSearchResult* const ctxRes = reinterpret_cast<::manager::EdgeSearchResult*>(param3);
    uint8_t* const coll = param4;
    uint8_t* const points = reinterpret_cast<uint8_t*>(posStart);

    alignas(16) uint8_t sp10[0x1B0] = {};
    alignas(16) uint8_t segments[0x18] = {};
    alignas(16) uint32_t vertexPoint[2] = {};
    alignas(16) float planeNormal[4] = {};
    alignas(16) float sp1E0[4] = {};
    alignas(16) float sp1F0[4] = {};
    alignas(16) float sp200[4] = {};
    alignas(16) float sp210[4] = {};
    alignas(16) float probeB[4] = {};
    alignas(16) float halfEdgeDir[4] = {};
    alignas(16) float sp240[4] = {};
    alignas(16) uint8_t clipRec[0x50] = {};
    uint8_t* const edges = sp10;

    const int segs = GetCollisionDBNext3(reinterpret_cast<int32_t*>(segments), reinterpret_cast<const int32_t*>(coll));
    int nEdges = 0;
    if (segs == 0) {
        nEdges = GetCollisionDBEdgeInfoNext3(reinterpret_cast<int32_t*>(edges), reinterpret_cast<const int32_t*>(coll));
    } else {
        const uint8_t* seg = segments;
        for (int i = segs - 1; i != -1; --i, seg += 8)
            nEdges += GetCollisionDBEdgeInfoNext3(reinterpret_cast<int32_t*>(edges + nEdges * 16),
                                                  reinterpret_cast<const int32_t*>(seg));
    }

    bool found = false;
    uint8_t* edge = edges;
    for (int e = nEdges - 1; e != -1; --e, edge += 16) {
        std::uint64_t attr;
        std::memcpy(&attr, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(GetCollisionDBAttributeAdr(edge))),
                    8);
        if ((attr & ::manager::kCollisionAttrActionMask) == ::manager::kCollisionActEdgeNoHang)
            continue;
        if ((attr & ::manager::kCollisionAttrDpMask) == ::manager::kCollisionDpSplEdgeNoHang)
            continue;
        const int32_t hv = GetCollisionEdgePointerHVPlane(
            reinterpret_cast<int32_t*>(sp1E0), reinterpret_cast<int32_t*>(sp1F0), reinterpret_cast<int32_t*>(sp200),
            reinterpret_cast<int32_t*>(sp210), reinterpret_cast<const int32_t*>(edge));
        bool hit = false;
        if (hv != 0 && f21 < sp1E0[1]) {
            uint8_t* point = points;
            for (int p = param5 - 1; p != -1; --p, point += 16) {
                if (!(f20 <= GetPointDistanceFromPlane(sp200, reinterpret_cast<const float*>(point))))
                    continue;
                if (!(f20 <= GetPointDistanceFromPlane(sp210, reinterpret_cast<const float*>(point))))
                    continue;
                if (acceptEdgeCollisionCandidate(
                        ctx, f21, f20, edge, coll, reinterpret_cast<uint8_t*>(sp1E0), reinterpret_cast<uint8_t*>(sp1F0),
                        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(hv))), point,
                        reinterpret_cast<uint8_t*>(posEnd), reinterpret_cast<uint8_t*>(collDB)) != 0) {
                    hit = true;
                    break;
                }
            }
        }
        found |= hit;
    }
    if (!found)
        return 0;

    uint8_t* const ctxEdge = reinterpret_cast<uint8_t*>(&ctxRes->edgeObject);
    GetCollisionEdgePointerVertexPoint(reinterpret_cast<int32_t*>(vertexPoint),
                                       reinterpret_cast<const int32_t*>(ctxEdge));
    std::memcpy(planeNormal, GetCollisionDBPlane(ctxEdge), 16);
    if (GetCollisionEdgePointerOtherSideDBData(reinterpret_cast<int32_t*>(sp1E0),
                                               reinterpret_cast<const int32_t*>(ctxEdge))) {
        std::memcpy(sp1F0, GetCollisionDBPlane(reinterpret_cast<uint8_t*>(sp1E0)), 16);
        if (sp1F0[1] < 0.0f) {
            store(planeNormal, vadd_xyz(load(planeNormal), load(sp1F0)));
            const vec4f n = load(planeNormal);
            store(planeNormal, vmove_xyz(n, vmulq(n, vrsqrt(VF00.w, dot3(n, n)))));
        }
    }

    uint8_t* const pos = reinterpret_cast<uint8_t*>(sp240);
    GetGeometryPointerPosition(reinterpret_cast<float*>(pos), &ctxRes->geometryPointer);
    store(sp1E0, vmulbc_x(load(planeNormal), qmtc2(0.1f)));
    store(sp1F0, vadd_xyz(load(::kernel::ps2mem::ps2ptr<uint8_t>(vertexPoint[0])), load(sp1E0)));
    store(sp200, vadd_xyz(load(::kernel::ps2mem::ps2ptr<uint8_t>(vertexPoint[1])), load(sp1E0)));
    store(pos, vadd_xyz(load(pos), load(sp1E0)));

    bool haveDir = false;
    vec4f d = vmul(vsub(load(pos), load(sp1F0)), vsub(load(pos), load(sp1F0)));
    if (0.25f < ::vu0::ps2_fadd(::vu0::ps2_fadd(d.x, d.y), d.z)) {
        store(halfEdgeDir, vmove_xyz(load(sp200), vsub(load(sp200), load(sp1F0))));
        const vec4f n = load(halfEdgeDir);
        store(halfEdgeDir, vmove_xyz(n, vmulq(n, vrsqrt(VF00.w, dot3(n, n)))));
        store(halfEdgeDir, vmulbc_xyz_x(load(halfEdgeDir), qmtc2(0.5f)));
        store(sp210, vmove_xyz(load(pos), vsub(load(pos), load(halfEdgeDir))));
        haveDir = true;
    } else {
        std::memcpy(sp210, sp1F0, 16);
    }
    d = vmul(vsub(load(pos), load(sp200)), vsub(load(pos), load(sp200)));
    if (0.25f < ::vu0::ps2_fadd(::vu0::ps2_fadd(d.x, d.y), d.z)) {
        if (!haveDir) {
            store(halfEdgeDir, vmove_xyz(load(sp200), vsub(load(sp200), load(sp1F0))));
            const vec4f n = load(halfEdgeDir);
            store(halfEdgeDir, vmove_xyz(n, vmulq(n, vrsqrt(VF00.w, dot3(n, n)))));
            store(halfEdgeDir, vmulbc_xyz_x(load(halfEdgeDir), qmtc2(0.5f)));
        }
        store(probeB, vadd_xyz(load(pos), load(halfEdgeDir)));
    } else {
        std::memcpy(probeB, sp200, 16);
    }

    if (ClipCollisionFinder(clipRec, sp210, pos, collDB) != nullptr)
        return 0;
    if (ClipCollisionFinder(clipRec, probeB, pos, collDB) != nullptr)
        return 0;
    return found;
}

}  // namespace manager
