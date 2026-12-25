#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/memory/ps2_memory.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"

// link_bridges.h
extern "C" int aomcc_collDB_execGroupGate(std::uint32_t ps2CodeWord, std::uint8_t* vec, int mtxA, std::uint8_t* mtxC,
                                          void* userData);
extern "C" int aomcc_collDB_execElemGate(std::uint32_t ps2CodeWord, std::uint8_t* element, int mtxA, void* userData);
extern "C" int aomcc_collDB_execPairGate(std::uint32_t ps2CodeWord, std::uint32_t pairAddr, void* userData);

// ---- canonical in-TU bodies (exact emitted signatures; declarations only) ----
namespace manager {
inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);  // 0x402C1130
void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);  // 0x40290300
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2,
                              int t3);                                                  // 0x40291798
std::int32_t AddTwoWayLinkNext(std::int32_t headAddr, std::int32_t nodeAddr);           // 0x402C1300
inline void EntryCollisionFinder(int32_t* finder, int32_t obj, int32_t packedSurface);  // 0x402A4A40
void InitTwoWayLink(std::uint8_t* link, std::uint8_t* owner);                           // 0x402C12F0
inline std::uint8_t* getLayoutClassCollisionIndepSurfBoundary(::manager::LayoutClass* layoutObj,
                                                              std::uint32_t layoutIdx,
                                                              std::uint32_t surfIdx);  // 0x402944A0
inline std::int32_t CheckCollisionFinderExistData(const std::int32_t* finder, std::int32_t startIdx,
                                                  std::uint32_t target);                              // 0x402A4C20
inline void EntryCollisionFinder(std::int32_t* finder, std::int32_t objHandle, std::int32_t packed);  // 0x402A4A40
}  // namespace manager

namespace manager {
namespace vu0_ports {

namespace ctsc_detail {

struct CtscWalkCtx {
    std::int32_t* resultList;    // +0x00  a0  (collision-finder block)
    std::uint32_t collisionObj;  // +0x04  caller stack[0]
    std::uint32_t layoutClass;   // +0x08  t3
    std::uint32_t mtxA;          // +0x0C  t0  (group node matrix addr)
    float maxScale;              // +0x10  f13
    std::uint32_t group;         // +0x14  a3  (stored; unread in this closure)
    float radius;                // +0x18  f12 (halfLen + radius1)
    const float* midpoint;       // +0x1C  t1  (stored; unread in this closure)
    const float* worldCenter;    // +0x20  t2  (leaf refPos)
    std::int32_t groupIdx;       // +0x24  caller stack[8] (stored; unread)
    std::uint32_t cb1;           // +0x28  caller stack[16], a PS2 code word
    std::uint32_t cb2;           // +0x2C  caller stack[24], a PS2 code word
    void* userData;              // +0x30  caller stack[32]
    std::int32_t searchStart;    // +0x34  *(int*)a0 at collTestSphereCapsuleTree entry
};

// Leaf callback shape: (ctx in a0, tree block in a1, leaf index in a2).
// The binary passes the raw code addresses 0x40290B78/0x40290E28/0x402910E0
// through a3 into the walkers; host equivalent = direct function pointers.
typedef void (*CtscLeafFn)(CtscWalkCtx* ctx, const ::manager::CollisionDbTree* tree, std::int32_t idx);

// Exact port of leafSurfaceDetect (PREVIEW MANAGER 0x40290B78)
// Name invented: not in the binary
// UPGRADED: mods -- leafSurfaceDetect is hookable
// — leaf for the 16-byte
// node tree.  Entry decode (0x400E0B7C-0x400E0BDC): 8-byte group entries,
// int32 count/offset, int32 surface indices (stride 4).
inline void leafSurfaceDetect(CtscWalkCtx* ctx, const ::manager::CollisionDbTree* tree, std::int32_t grp) {
    AOM_MOD_HOOK(leafSurfaceDetect, ctx, tree, grp);
    const ::manager::CollisionDbWideLeaf* const entry = ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbWideLeaf>(
        static_cast<std::uint32_t>(tree->leaves) + static_cast<std::uint32_t>(grp) * 8u);
    const std::uint32_t base = static_cast<std::uint32_t>(tree->leafData);
    std::int32_t remaining = entry->surfaceCount - 1;                                    // count-1
    std::uint32_t idxArr = base + static_cast<std::uint32_t>(entry->firstSurface) * 4u;  // s6
    for (; remaining != -1; --remaining, idxArr += 4u) {                                 // beq/bne vs -1
        {  // surface test (inline in each leaf walker)
            const std::int32_t surfIdx = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(idxArr));
            ::manager::LayoutClass* const lc =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(ctx->layoutClass));  // s7
            const float* refPos = ctx->worldCenter;                                                              // s5
            const float sphereRadius = ctx->radius;                                                              // f20

            const std::int32_t sph = static_cast<std::int32_t>(
                reinterpret_cast<std::uintptr_t>(::manager::getLayoutClassCollisionIndepSurfBoundary(
                    lc, 0,
                    static_cast<std::uint32_t>(surfIdx))));  // jal 0x002944a0
            const std::uint32_t sphA = static_cast<std::uint32_t>(sph);
            const float* const sphV = ::kernel::ps2mem::ps2ptr<const float>(sphA);

            // 0x400E0BF8-0x400E0C28: float square (no int truncation here, unlike the
            // main tester's inner sphere loop).
            float reachSq = sphV[3] + sphereRadius;
            reachSq = reachSq * reachSq;
            const float d2 = ::vu0::dot3(::vu0::vsub(::vu0::load(sphV), ::vu0::load(refPos)),
                                         ::vu0::vsub(::vu0::load(sphV), ::vu0::load(refPos)));
            if (!(d2 < reachSq)) {
                continue;  // bc1fl skip
            }

            if (ctx->cb1 != 0u) {  // 0x400E0C30
                if (aomcc_collDB_execElemGate(ctx->cb1,
                                              ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(sphA)),
                                              static_cast<int>(ctx->mtxA), ctx->userData) == 0) {
                    continue;  // beql skip
                }
            }

            // 0x400E0C50-0x400E0C70: plane record for surface s2 (group-0 indexing —
            // no vtxBase/group offset in the leaf path).
            const std::uint32_t geo = static_cast<std::uint32_t>(static_cast<std::int32_t>(lc->collisionWork));
            const std::uint32_t rec =
                static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(geo)->groups) +
                static_cast<std::uint32_t>(offsetof(::manager::CollisionWorkGroup, surfacePlanes));  // s3
            ::manager::ModifiedManager* const recObj = ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(rec);
            const std::uint32_t plane =
                static_cast<std::uint32_t>(recObj->elements) + static_cast<std::uint32_t>(surfIdx) * 16u;  // s0
            float* const planeV = ::kernel::ps2mem::ps2ptr<float>(plane);
            if (*::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(recObj->modifiedFlags) +
                                                        static_cast<std::uint32_t>(surfIdx)) == 0) {
                std::int32_t vp[4];     // sp+0x00
                std::int32_t vpAlt[4];  // sp+0x10
                ::manager::collGetVertexPoints3Comp(vp, vpAlt, lc, 0u,
                                                    static_cast<unsigned int>(surfIdx));  // jal 0x00290300
                {  // plane of the surface: cross of the edges, vrsqrt, w = -dot(n, v0)

                    const std::uint32_t vtx0Addr = static_cast<std::uint32_t>(vp[0]);
                    const std::uint32_t vtx1Addr = static_cast<std::uint32_t>(vp[1]);
                    const std::uint32_t vtx2Addr = static_cast<std::uint32_t>(vp[2]);
                    const float* vtx0 = reinterpret_cast<const float*>(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vtx0Addr)));
                    const float* vtx1 = reinterpret_cast<const float*>(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vtx1Addr)));
                    const float* vtx2 = reinterpret_cast<const float*>(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vtx2Addr)));
                    using ::vu0::ps2_fadd;
                    using ::vu0::ps2_fsub;
                    using ::vu0::ps2_fmul;
                    // VU0-rounded lane by lane, as every other writer of this plane cache.
                    const float e0x = ps2_fsub(vtx0[0], vtx1[0]), e0y = ps2_fsub(vtx0[1], vtx1[1]),
                                e0z = ps2_fsub(vtx0[2], vtx1[2]);
                    const float e1x = ps2_fsub(vtx1[0], vtx2[0]), e1y = ps2_fsub(vtx1[1], vtx2[1]),
                                e1z = ps2_fsub(vtx1[2], vtx2[2]);
                    float nx = ps2_fsub(ps2_fmul(e0y, e1z), ps2_fmul(e1y, e0z));  // cross(edge0, edge1)
                    float ny = ps2_fsub(ps2_fmul(e0z, e1x), ps2_fmul(e1z, e0x));
                    float nz = ps2_fsub(ps2_fmul(e0x, e1y), ps2_fmul(e1x, e0y));
                    const float q = ::vu0::vrsqrt(
                        1.0f, ps2_fadd(ps2_fadd(ps2_fmul(nx, nx), ps2_fmul(ny, ny)), ps2_fmul(nz, nz)));  // vrsqrt
                    nx = ps2_fmul(nx, q);
                    ny = ps2_fmul(ny, q);
                    nz = ps2_fmul(nz, q);
                    planeV[0] = nx;
                    planeV[1] = ny;
                    planeV[2] = nz;
                    const float dot =
                        ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(nx, vtx0[0]), ::vu0::ps2_fmul(ny, vtx0[1])),
                                        ::vu0::ps2_fmul(nz, vtx0[2]));
                    planeV[3] = ::vu0::ps2_fsub(0.0f, dot);  // vf6.w(=0) - dot
                }
                ::manager::EntryModifiedManager(&recObj->entryCount,
                                                surfIdx);  // jal 0x002c1130
            }

            // 0x400E0D2C-0x400E0D88: |signed dist| strictly below radius.
            float planeDist = ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(planeV[0], (refPos)[0]),
                                                                              ::vu0::ps2_fmul(planeV[1], (refPos)[1])),
                                                              ::vu0::ps2_fmul(planeV[2], (refPos)[2])),
                                              planeV[3]);
            if (planeDist < 0.0f) {
                planeDist = -planeDist;
            }
            if (!(planeDist < sphereRadius)) {
                continue;
            }

            const std::uint32_t packed = ::manager::kCollisionSurfInGroup | static_cast<std::uint32_t>(surfIdx);  // s0
            if (ctx->cb2 != 0u) {  // 0x400E0D94
                // Two 4-byte words {collisionObj, packed} at sp+0, passed by 4-byte address: the
                // callbacks hand it to GetCollisionDBAttributeAdr, so it lives in the low-4GB arena.
                static thread_local const std::uintptr_t s_pair = ::kernel::ps2mem::createPartition(8, 0x10);
                std::uint32_t* const pair = reinterpret_cast<std::uint32_t*>(s_pair);
                pair[0] = static_cast<std::uint32_t>(ctx->collisionObj);
                pair[1] = packed;
                if (aomcc_collDB_execPairGate(ctx->cb2, static_cast<std::uint32_t>(s_pair), ctx->userData) == 0) {
                    continue;  // beql skip
                }
            }
            if (::manager::CheckCollisionFinderExistData(ctx->resultList, ctx->searchStart,
                                                         static_cast<std::uint32_t>(surfIdx)) != 0) {
                continue;  // bnel skip
            }
            ::manager::EntryCollisionFinder(ctx->resultList, static_cast<std::int32_t>(ctx->collisionObj),
                                            static_cast<std::int32_t>(packed));  // jal 0x002a4a40
        }
    }
}

// Exact port of leafTriListByte (PREVIEW MANAGER 0x40290E28)
// Name invented: not in the binary
// UPGRADED: mods -- leafTriListByte is hookable
// — leaf for the 8-byte
// node tree, byte-packed header.  Entry decode (0x400E0E5C-0x400E0E90):
// 4-byte group entries; count = low BYTE of the entry word; halfword-index
// offset = full entry word >> 8 (24 bits, no mask); uint16 indices (stride 2).
inline void leafTriListByte(CtscWalkCtx* ctx, const ::manager::CollisionDbTree* tree, std::int32_t grp) {
    AOM_MOD_HOOK(leafTriListByte, ctx, tree, grp);
    const ::manager::CollisionDbPackedLeaf* const entry =
        ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbPackedLeaf>(static_cast<std::uint32_t>(tree->leaves) +
                                                                         static_cast<std::uint32_t>(grp) * 4u);
    const std::uint32_t base = static_cast<std::uint32_t>(tree->leafData);
    std::int32_t remaining = static_cast<std::int32_t>(entry->surfaceCount8) - 1;
    std::uint32_t idxArr = base + (entry->packedSurfaces >> 8) * 2u;  // sll 1
    for (; remaining != -1; --remaining, idxArr += 2u) {
        {  // surface test (inline in each leaf walker)
            const std::int32_t surfIdx =
                static_cast<std::int32_t>(*::kernel::ps2mem::ps2ptr<std::uint16_t>(static_cast<std::uint32_t>(idxArr)));
            ::manager::LayoutClass* const lc =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(ctx->layoutClass));  // s7
            const float* refPos = ctx->worldCenter;                                                              // s5
            const float sphereRadius = ctx->radius;                                                              // f20

            const std::int32_t sph = static_cast<std::int32_t>(
                reinterpret_cast<std::uintptr_t>(::manager::getLayoutClassCollisionIndepSurfBoundary(
                    lc, 0,
                    static_cast<std::uint32_t>(surfIdx))));  // jal 0x002944a0
            const std::uint32_t sphA = static_cast<std::uint32_t>(sph);
            const float* const sphV = ::kernel::ps2mem::ps2ptr<const float>(sphA);

            // 0x400E0BF8-0x400E0C28: float square (no int truncation here, unlike the
            // main tester's inner sphere loop).
            float reachSq = sphV[3] + sphereRadius;
            reachSq = reachSq * reachSq;
            const float d2 = ::vu0::dot3(::vu0::vsub(::vu0::load(sphV), ::vu0::load(refPos)),
                                         ::vu0::vsub(::vu0::load(sphV), ::vu0::load(refPos)));
            if (!(d2 < reachSq)) {
                continue;  // bc1fl skip
            }

            if (ctx->cb1 != 0u) {  // 0x400E0C30
                if (aomcc_collDB_execElemGate(ctx->cb1,
                                              ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(sphA)),
                                              static_cast<int>(ctx->mtxA), ctx->userData) == 0) {
                    continue;  // beql skip
                }
            }

            // 0x400E0C50-0x400E0C70: plane record for surface s2 (group-0 indexing —
            // no vtxBase/group offset in the leaf path).
            const std::uint32_t geo = static_cast<std::uint32_t>(static_cast<std::int32_t>(lc->collisionWork));
            const std::uint32_t rec =
                static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(geo)->groups) +
                static_cast<std::uint32_t>(offsetof(::manager::CollisionWorkGroup, surfacePlanes));  // s3
            ::manager::ModifiedManager* const recObj = ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(rec);
            const std::uint32_t plane =
                static_cast<std::uint32_t>(recObj->elements) + static_cast<std::uint32_t>(surfIdx) * 16u;  // s0
            float* const planeV = ::kernel::ps2mem::ps2ptr<float>(plane);
            if (*::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(recObj->modifiedFlags) +
                                                        static_cast<std::uint32_t>(surfIdx)) == 0) {
                std::int32_t vp[4];     // sp+0x00
                std::int32_t vpAlt[4];  // sp+0x10
                ::manager::collGetVertexPoints3Comp(vp, vpAlt, lc, 0u,
                                                    static_cast<unsigned int>(surfIdx));  // jal 0x00290300
                {  // plane of the surface: cross of the edges, vrsqrt, w = -dot(n, v0)

                    const std::uint32_t vtx0Addr = static_cast<std::uint32_t>(vp[0]);
                    const std::uint32_t vtx1Addr = static_cast<std::uint32_t>(vp[1]);
                    const std::uint32_t vtx2Addr = static_cast<std::uint32_t>(vp[2]);
                    const float* vtx0 = reinterpret_cast<const float*>(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vtx0Addr)));
                    const float* vtx1 = reinterpret_cast<const float*>(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vtx1Addr)));
                    const float* vtx2 = reinterpret_cast<const float*>(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vtx2Addr)));
                    using ::vu0::ps2_fadd;
                    using ::vu0::ps2_fsub;
                    using ::vu0::ps2_fmul;
                    // VU0-rounded lane by lane, as every other writer of this plane cache.
                    const float e0x = ps2_fsub(vtx0[0], vtx1[0]), e0y = ps2_fsub(vtx0[1], vtx1[1]),
                                e0z = ps2_fsub(vtx0[2], vtx1[2]);
                    const float e1x = ps2_fsub(vtx1[0], vtx2[0]), e1y = ps2_fsub(vtx1[1], vtx2[1]),
                                e1z = ps2_fsub(vtx1[2], vtx2[2]);
                    float nx = ps2_fsub(ps2_fmul(e0y, e1z), ps2_fmul(e1y, e0z));  // cross(edge0, edge1)
                    float ny = ps2_fsub(ps2_fmul(e0z, e1x), ps2_fmul(e1z, e0x));
                    float nz = ps2_fsub(ps2_fmul(e0x, e1y), ps2_fmul(e1x, e0y));
                    const float q = ::vu0::vrsqrt(
                        1.0f, ps2_fadd(ps2_fadd(ps2_fmul(nx, nx), ps2_fmul(ny, ny)), ps2_fmul(nz, nz)));  // vrsqrt
                    nx = ps2_fmul(nx, q);
                    ny = ps2_fmul(ny, q);
                    nz = ps2_fmul(nz, q);
                    planeV[0] = nx;
                    planeV[1] = ny;
                    planeV[2] = nz;
                    const float dot =
                        ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(nx, vtx0[0]), ::vu0::ps2_fmul(ny, vtx0[1])),
                                        ::vu0::ps2_fmul(nz, vtx0[2]));
                    planeV[3] = ::vu0::ps2_fsub(0.0f, dot);  // vf6.w(=0) - dot
                }
                ::manager::EntryModifiedManager(&recObj->entryCount,
                                                surfIdx);  // jal 0x002c1130
            }

            // 0x400E0D2C-0x400E0D88: |signed dist| strictly below radius.
            float planeDist = ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(planeV[0], (refPos)[0]),
                                                                              ::vu0::ps2_fmul(planeV[1], (refPos)[1])),
                                                              ::vu0::ps2_fmul(planeV[2], (refPos)[2])),
                                              planeV[3]);
            if (planeDist < 0.0f) {
                planeDist = -planeDist;
            }
            if (!(planeDist < sphereRadius)) {
                continue;
            }

            const std::uint32_t packed = ::manager::kCollisionSurfInGroup | static_cast<std::uint32_t>(surfIdx);  // s0
            if (ctx->cb2 != 0u) {  // 0x400E0D94
                // Two 4-byte words {collisionObj, packed} at sp+0, passed by 4-byte address: the
                // callbacks hand it to GetCollisionDBAttributeAdr, so it lives in the low-4GB arena.
                static thread_local const std::uintptr_t s_pair = ::kernel::ps2mem::createPartition(8, 0x10);
                std::uint32_t* const pair = reinterpret_cast<std::uint32_t*>(s_pair);
                pair[0] = static_cast<std::uint32_t>(ctx->collisionObj);
                pair[1] = packed;
                if (aomcc_collDB_execPairGate(ctx->cb2, static_cast<std::uint32_t>(s_pair), ctx->userData) == 0) {
                    continue;  // beql skip
                }
            }
            if (::manager::CheckCollisionFinderExistData(ctx->resultList, ctx->searchStart,
                                                         static_cast<std::uint32_t>(surfIdx)) != 0) {
                continue;  // bnel skip
            }
            ::manager::EntryCollisionFinder(ctx->resultList, static_cast<std::int32_t>(ctx->collisionObj),
                                            static_cast<std::int32_t>(packed));  // jal 0x002a4a40
        }
    }
}

// Exact port of leafTriListHalf (PREVIEW MANAGER 0x402910E0)
// Name invented: not in the binary
// UPGRADED: mods -- leafTriListHalf is hookable
// same loop body (binary-diff verified), halfword-pair header. Entry decode
// (0x400E1114-0x400E1144): count = lhu(entry+0); offset = lhu(entry+2).
inline void leafTriListHalf(CtscWalkCtx* ctx, const ::manager::CollisionDbTree* tree, std::int32_t grp) {
    AOM_MOD_HOOK(leafTriListHalf, ctx, tree, grp);
    const ::manager::CollisionDbPackedLeaf* const entry =
        ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbPackedLeaf>(static_cast<std::uint32_t>(tree->leaves) +
                                                                         static_cast<std::uint32_t>(grp) * 4u);
    const std::uint32_t base = static_cast<std::uint32_t>(tree->leafData);
    std::int32_t remaining = static_cast<std::int32_t>(entry->surfaceCount16) - 1;
    std::uint32_t idxArr = base + static_cast<std::uint32_t>(entry->firstSurface16) * 2u;
    for (; remaining != -1; --remaining, idxArr += 2u) {
        {  // surface test (inline in each leaf walker)
            const std::int32_t surfIdx =
                static_cast<std::int32_t>(*::kernel::ps2mem::ps2ptr<std::uint16_t>(static_cast<std::uint32_t>(idxArr)));
            ::manager::LayoutClass* const lc =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(ctx->layoutClass));  // s7
            const float* refPos = ctx->worldCenter;                                                              // s5
            const float sphereRadius = ctx->radius;                                                              // f20

            const std::int32_t sph = static_cast<std::int32_t>(
                reinterpret_cast<std::uintptr_t>(::manager::getLayoutClassCollisionIndepSurfBoundary(
                    lc, 0,
                    static_cast<std::uint32_t>(surfIdx))));  // jal 0x002944a0
            const std::uint32_t sphA = static_cast<std::uint32_t>(sph);
            const float* const sphV = ::kernel::ps2mem::ps2ptr<const float>(sphA);

            // 0x400E0BF8-0x400E0C28: float square (no int truncation here, unlike the
            // main tester's inner sphere loop).
            float reachSq = sphV[3] + sphereRadius;
            reachSq = reachSq * reachSq;
            const float d2 = ::vu0::dot3(::vu0::vsub(::vu0::load(sphV), ::vu0::load(refPos)),
                                         ::vu0::vsub(::vu0::load(sphV), ::vu0::load(refPos)));
            if (!(d2 < reachSq)) {
                continue;  // bc1fl skip
            }

            if (ctx->cb1 != 0u) {  // 0x400E0C30
                if (aomcc_collDB_execElemGate(ctx->cb1,
                                              ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(sphA)),
                                              static_cast<int>(ctx->mtxA), ctx->userData) == 0) {
                    continue;  // beql skip
                }
            }

            // 0x400E0C50-0x400E0C70: plane record for surface s2 (group-0 indexing —
            // no vtxBase/group offset in the leaf path).
            const std::uint32_t geo = static_cast<std::uint32_t>(static_cast<std::int32_t>(lc->collisionWork));
            const std::uint32_t rec =
                static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(geo)->groups) +
                static_cast<std::uint32_t>(offsetof(::manager::CollisionWorkGroup, surfacePlanes));  // s3
            ::manager::ModifiedManager* const recObj = ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(rec);
            const std::uint32_t plane =
                static_cast<std::uint32_t>(recObj->elements) + static_cast<std::uint32_t>(surfIdx) * 16u;  // s0
            float* const planeV = ::kernel::ps2mem::ps2ptr<float>(plane);
            if (*::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(recObj->modifiedFlags) +
                                                        static_cast<std::uint32_t>(surfIdx)) == 0) {
                std::int32_t vp[4];     // sp+0x00
                std::int32_t vpAlt[4];  // sp+0x10
                ::manager::collGetVertexPoints3Comp(vp, vpAlt, lc, 0u,
                                                    static_cast<unsigned int>(surfIdx));  // jal 0x00290300
                {  // plane of the surface: cross of the edges, vrsqrt, w = -dot(n, v0)

                    const std::uint32_t vtx0Addr = static_cast<std::uint32_t>(vp[0]);
                    const std::uint32_t vtx1Addr = static_cast<std::uint32_t>(vp[1]);
                    const std::uint32_t vtx2Addr = static_cast<std::uint32_t>(vp[2]);
                    const float* vtx0 = reinterpret_cast<const float*>(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vtx0Addr)));
                    const float* vtx1 = reinterpret_cast<const float*>(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vtx1Addr)));
                    const float* vtx2 = reinterpret_cast<const float*>(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vtx2Addr)));
                    using ::vu0::ps2_fadd;
                    using ::vu0::ps2_fsub;
                    using ::vu0::ps2_fmul;
                    // VU0-rounded lane by lane, as every other writer of this plane cache.
                    const float e0x = ps2_fsub(vtx0[0], vtx1[0]), e0y = ps2_fsub(vtx0[1], vtx1[1]),
                                e0z = ps2_fsub(vtx0[2], vtx1[2]);
                    const float e1x = ps2_fsub(vtx1[0], vtx2[0]), e1y = ps2_fsub(vtx1[1], vtx2[1]),
                                e1z = ps2_fsub(vtx1[2], vtx2[2]);
                    float nx = ps2_fsub(ps2_fmul(e0y, e1z), ps2_fmul(e1y, e0z));  // cross(edge0, edge1)
                    float ny = ps2_fsub(ps2_fmul(e0z, e1x), ps2_fmul(e1z, e0x));
                    float nz = ps2_fsub(ps2_fmul(e0x, e1y), ps2_fmul(e1x, e0y));
                    const float q = ::vu0::vrsqrt(
                        1.0f, ps2_fadd(ps2_fadd(ps2_fmul(nx, nx), ps2_fmul(ny, ny)), ps2_fmul(nz, nz)));  // vrsqrt
                    nx = ps2_fmul(nx, q);
                    ny = ps2_fmul(ny, q);
                    nz = ps2_fmul(nz, q);
                    planeV[0] = nx;
                    planeV[1] = ny;
                    planeV[2] = nz;
                    const float dot =
                        ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(nx, vtx0[0]), ::vu0::ps2_fmul(ny, vtx0[1])),
                                        ::vu0::ps2_fmul(nz, vtx0[2]));
                    planeV[3] = ::vu0::ps2_fsub(0.0f, dot);  // vf6.w(=0) - dot
                }
                ::manager::EntryModifiedManager(&recObj->entryCount,
                                                surfIdx);  // jal 0x002c1130
            }

            // 0x400E0D2C-0x400E0D88: |signed dist| strictly below radius.
            float planeDist = ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(planeV[0], (refPos)[0]),
                                                                              ::vu0::ps2_fmul(planeV[1], (refPos)[1])),
                                                              ::vu0::ps2_fmul(planeV[2], (refPos)[2])),
                                              planeV[3]);
            if (planeDist < 0.0f) {
                planeDist = -planeDist;
            }
            if (!(planeDist < sphereRadius)) {
                continue;
            }

            const std::uint32_t packed = ::manager::kCollisionSurfInGroup | static_cast<std::uint32_t>(surfIdx);  // s0
            if (ctx->cb2 != 0u) {  // 0x400E0D94
                // Two 4-byte words {collisionObj, packed} at sp+0, passed by 4-byte address: the
                // callbacks hand it to GetCollisionDBAttributeAdr, so it lives in the low-4GB arena.
                static thread_local const std::uintptr_t s_pair = ::kernel::ps2mem::createPartition(8, 0x10);
                std::uint32_t* const pair = reinterpret_cast<std::uint32_t*>(s_pair);
                pair[0] = static_cast<std::uint32_t>(ctx->collisionObj);
                pair[1] = packed;
                if (aomcc_collDB_execPairGate(ctx->cb2, static_cast<std::uint32_t>(s_pair), ctx->userData) == 0) {
                    continue;  // beql skip
                }
            }
            if (::manager::CheckCollisionFinderExistData(ctx->resultList, ctx->searchStart,
                                                         static_cast<std::uint32_t>(surfIdx)) != 0) {
                continue;  // bnel skip
            }
            ::manager::EntryCollisionFinder(ctx->resultList, static_cast<std::int32_t>(ctx->collisionObj),
                                            static_cast<std::int32_t>(packed));  // jal 0x002a4a40
        }
    }
}

// Exact port of walkNodes16 (PREVIEW MANAGER 0x402A34E8)
// Name invented: not in the binary
// UPGRADED: mods -- walkNodes16 is hookable
// recursive sphere-vs-BVH descent, 16-byte nodes
inline void walkNodes16(const float* sphere, const ::manager::CollisionDbTree* tree, std::int32_t idx, CtscLeafFn leaf,
                        CtscWalkCtx* ctx) {
    AOM_MOD_HOOK(walkNodes16, sphere, tree, idx, leaf, ctx);
    float scaleMax = ctx->maxScale;  // 0x400F351C PREHEADER
    for (;;) {
        const float rad = sphere[3];  // 0x400F3528 IN-LOOP (f21)
        const ::manager::CollisionDbWideNode* const node =
            ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbWideNode>(
                static_cast<std::uint32_t>(tree->nodes) + static_cast<std::uint32_t>(idx) * 16u);  // s0
        float splitPos = node->split;
        const std::int32_t axis = node->axis;
        float reach = splitPos * scaleMax + rad;
        const float c = sphere[axis];  // f20
        if (c <= reach) {              // c.ole.s
            const std::int32_t ch0 = node->lowChild;
            const std::int32_t li = (static_cast<std::int32_t>(static_cast<std::uint32_t>(ch0) << 1) >> 1);
            if (ch0 < 0) {
                leaf(ctx, tree, li);  // jalr s2
            } else {
                walkNodes16(sphere, tree, li, leaf, ctx);  // jal 0x002a34e8
            }
            splitPos = node->split;    // reload
            scaleMax = ctx->maxScale;  // reload
        }
        reach = splitPos * scaleMax - rad;
        if (!(reach <= c)) {  // bc1fl exit
            return;
        }
        const std::int32_t ch1 = node->highChild;
        if (ch1 >= 0) {                                                                    // bgezl
            idx = (static_cast<std::int32_t>(static_cast<std::uint32_t>(ch1) << 1) >> 1);  // tail-loop
            continue;
        }
        leaf(ctx, tree, (static_cast<std::int32_t>(static_cast<std::uint32_t>(ch1) << 1) >> 1));
        return;
    }
}

// Exact port of walkNodes8 (PREVIEW MANAGER 0x402A3610)
// Name invented: not in the binary
// UPGRADED: mods -- walkNodes8 is hookable
// Also serves 0x402A3740, word-identical apart from its self-call. Recursive descent, 8-byte packed nodes.
inline void walkNodes8(const float* sphere, const ::manager::CollisionDbTree* tree, std::int32_t idx, CtscLeafFn leaf,
                       CtscWalkCtx* ctx) {
    AOM_MOD_HOOK(walkNodes8, sphere, tree, idx, leaf, ctx);
    float scaleMax = ctx->maxScale;  // 0x402a3644 PREHEADER
    for (;;) {
        const float rad = sphere[3];  // 0x402a3650 IN-LOOP
        const ::manager::CollisionDbPackedNode* const node =
            ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbPackedNode>(static_cast<std::uint32_t>(tree->nodes) +
                                                                             static_cast<std::uint32_t>(idx) * 8u);
        float splitPos = node->split;
        std::uint32_t packed = node->packed;
        float reach = splitPos * scaleMax + rad;
        const float c = sphere[packed & 3u];
        if (c <= reach) {
            const std::int32_t li = static_cast<std::int32_t>((packed >> ::manager::kCollisionNodeLoShift) &
                                                              ::manager::kCollisionNodeChildMask);
            if (((packed >> ::manager::kCollisionNodeLoLeafShift) & 1u) != 0u) {
                leaf(ctx, tree, li);
            } else {
                walkNodes8(sphere, tree, li, leaf, ctx);  // jal self
            }
            splitPos = node->split;
            scaleMax = ctx->maxScale;
        }
        reach = splitPos * scaleMax - rad;
        if (!(reach <= c)) {
            return;
        }
        packed = node->packed;  // reload
        const std::int32_t ri = static_cast<std::int32_t>((packed >> ::manager::kCollisionNodeHiShift) &
                                                          ::manager::kCollisionNodeChildMask);
        if (static_cast<std::int32_t>(packed) >= 0) {  // bgezl
            idx = ri;
            continue;
        }
        leaf(ctx, tree, ri);
        return;
    }
}

}  // namespace ctsc_detail

// Exact port of collTestSphereCapsuleTree (RETAIL MANAGER 0x4029B6E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40291390 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- collTestSphereCapsuleTree is hookable
inline void collTestSphereCapsuleTree(std::int32_t* finder,         // a0
                                      std::uint32_t unusedGeoData,  // a1, never read
                                      std::int32_t collInfoRaw,     // a2
                                      std::uint32_t group,          // a3
                                      std::uint32_t mtxA,           // t0
                                      const float* midpoint,        // t1
                                      const float* worldCenter,     // t2
                                      std::int32_t layoutClass,     // t3
                                      float radius,                 // f12
                                      float maxScale,               // f13
                                      std::uint32_t collisionObj,   // stack[0x00]
                                      std::int32_t groupIdx,        // stack[0x08]
                                      std::uint32_t cb1,            // stack[0x10]
                                      std::uint32_t cb2,            // stack[0x18]
                                      void* userData) {
    AOM_MOD_HOOK(collTestSphereCapsuleTree, finder, unusedGeoData, collInfoRaw, group, mtxA, midpoint, worldCenter,
                 layoutClass, radius, maxScale, collisionObj, groupIdx, cb1, cb2, userData);
    ::manager::CollisionDbHeader* const collInfo =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(collInfoRaw));
    ::manager::LayoutClass* const layoutClassObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutClass));  // stack[0x20]
    using namespace ctsc_detail;

    CtscWalkCtx ctx;                                            // sp+0x00 (copied block)
    ctx.resultList = finder;                                    // +0x00
    ctx.collisionObj = collisionObj;                            // +0x04
    ctx.layoutClass = static_cast<std::uint32_t>(layoutClass);  // +0x08
    ctx.mtxA = mtxA;                                            // +0x0C
    ctx.maxScale = maxScale;                                    // +0x10
    ctx.group = group;                                          // +0x14
    ctx.radius = radius;                                        // +0x18
    ctx.midpoint = midpoint;                                    // +0x1C
    ctx.worldCenter = worldCenter;                              // +0x20
    ctx.groupIdx = groupIdx;                                    // +0x24
    ctx.cb1 = cb1;                                              // +0x28
    ctx.cb2 = cb2;                                              // +0x2C
    ctx.userData = userData;                                    // +0x30
    ctx.searchStart = finder[0];                                // +0x34 (lw t6,0(a0))

    float sphere[4];                    // sp+0x40 after overwrite
    std::memcpy(sphere, midpoint, 16);  // lq v0,0(t1); sq 64(sp)
    sphere[3] = radius;                 // swc1 f20,76(sp)

    const ::manager::CollisionDbTree* const tree = ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbTree>(
        static_cast<std::uint32_t>(static_cast<std::int32_t>(collInfo->tree.addr)));  // s0

    if (tree->wideNodes != 0) {
        // ---- 16-byte node root (0x400E149C-0x400E1584) ----------------------
        const ::manager::CollisionDbWideNode* const node =
            ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbWideNode>(
                static_cast<std::uint32_t>(tree->nodes) + static_cast<std::uint32_t>(tree->rootNode) * 16u);  // s1
        float splitPos = node->split;
        const std::int32_t axis = node->axis;
        float reach = splitPos * ctx.maxScale + radius;
        const float c = sphere[axis];  // f21
        if (c <= reach) {              // bc1f skip
            const std::int32_t ch0 = node->lowChild;
            const std::int32_t li = (static_cast<std::int32_t>(static_cast<std::uint32_t>(ch0) << 1) >> 1);
            if (ch0 < 0) {
                leafSurfaceDetect(&ctx, tree, li);  // jalr 0x40290B78
            } else {
                walkNodes16(sphere, tree, li, &leafSurfaceDetect, &ctx);  // jal 0x002a34e8
            }
            splitPos = node->split;  // reload f1/f2
        }
        reach = splitPos * ctx.maxScale - radius;  // 0x400E1528
        if (!(reach <= c)) {                       // bc1fl exit
            return;
        }
        const std::int32_t ch1 = node->highChild;
        const std::int32_t ri = (static_cast<std::int32_t>(static_cast<std::uint32_t>(ch1) << 1) >> 1);
        if (ch1 >= 0) {
            walkNodes16(sphere, tree, ri, &leafSurfaceDetect, &ctx);
        } else {
            leafSurfaceDetect(&ctx, tree, ri);  // jalr s5
        }
        return;
    }

    // ---- 8-byte node root (0x400E1588-0x400E1768) ---------------------------
    // Variant select from the re-derived collision info block.
    ::manager::CollisionDbHeader* const ci2 =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                static_cast<std::uint32_t>(static_cast<std::int32_t>(layoutClassObj->collisionData.addr)))
                ->header20.addr)));
    const bool byteVariant = (ci2->version >= 3);            // slti/bne
    const CtscLeafFn leaf = byteVariant ? &leafTriListByte   // 0x40290E28
                                        : &leafTriListHalf;  // 0x402910E0
    // walker = 0x402A3740 (byte variant) / 0x402A3610 (halfword variant) —
    // word-identical bodies, both served by walkNodes8.

    const ::manager::CollisionDbPackedNode* const node =
        ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbPackedNode>(
            static_cast<std::uint32_t>(tree->nodes) + static_cast<std::uint32_t>(tree->rootNode) * 8u);  // s1
    float splitPos = node->split;
    std::uint32_t packed = node->packed;
    float reach = splitPos * ctx.maxScale + radius;
    const float c = sphere[packed & 3u];  // f21
    if (c <= reach) {                     // bc1f skip
        const std::int32_t li = static_cast<std::int32_t>((packed >> ::manager::kCollisionNodeLoShift) &
                                                          ::manager::kCollisionNodeChildMask);
        if (((packed >> ::manager::kCollisionNodeLoLeafShift) & 1u) != 0u) {
            leaf(&ctx, tree, li);  // jalr s2
        } else {
            walkNodes8(sphere, tree, li, leaf, &ctx);  // jal walker
        }
        splitPos = node->split;  // reload
    }
    reach = splitPos * ctx.maxScale - radius;
    if (!(reach <= c)) {  // bc1fl exit
        return;
    }
    packed = node->packed;  // reload
    const std::int32_t ri =
        static_cast<std::int32_t>((packed >> ::manager::kCollisionNodeHiShift) & ::manager::kCollisionNodeChildMask);
    if (static_cast<std::int32_t>(packed) < 0) {  // bltz/bgez
        leaf(&ctx, tree, ri);                     // 0x400E1734
    } else {
        walkNodes8(sphere, tree, ri, leaf, &ctx);
    }
}

// Exact port of collTestSphereCapsule (RETAIL MANAGER 0x4029C338)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40291FE8 -- returns the number of finder entries it added
// UPGRADED: mods -- collTestSphereCapsule is hookable
std::int32_t collTestSphereCapsule(float radius1,                // f12 -> f23
                                   float radius2,                // f13 -> f21 (broad phase only — f21 is
                                                                 //        re-purposed per group, see below)
                                   std::int32_t* user_param,     // a0   (collision finder)
                                   std::uint8_t* collision_obj,  // a1
                                   std::uint8_t* vec1,           // a2
                                   std::uint8_t* vec2,           // a3
                                   std::uint8_t* pos_ref,        // t0 -> s0
                                   std::uint32_t callback0,      // t1, PS2 code word
                                   std::uint32_t callback1,      // t2, PS2 code word
                                   std::uint32_t callback2,      // t3, PS2 code word
                                   void* user_data) {            // stack[0]
    AOM_MOD_HOOK(collTestSphereCapsule, radius1, radius2, user_param, collision_obj, vec1, vec2, pos_ref, callback0,
                 callback1, callback2, user_data);
    using namespace ctsc_detail;

    const std::uint32_t objAddr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(collision_obj));

    // 0x400E204C: lc = GetLayoutClass(collision_obj)
    ::manager::LayoutClass* const lcObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objAddr)));
    uint8_t* const lc = reinterpret_cast<uint8_t*>(lcObj);

    // 0x400E2058-0x400E2080: enable gates (signed byte loads, zero tests).
    if (static_cast<std::int8_t>(lcObj->collisionActive) == 0) {
        return 0;  // beql exit
    }
    if (lcObj->collisionEnable == 0) {
        return 0;  // beq exit
    }
    const float sclX = lcObj->scale[0];
    if (sclX == 0.0f) {
        return 0;  // c.eq.s + bc1tl exit
    }
    const std::int32_t entriesBefore = *user_param;  // sp+224

    // 0x400E2088-0x400E20D4: f20 = max of the three scale floats at lc+0x90/94/98.
    // Exact branch structure preserved (c.ole.s chains with bc1tl/bc1fl).
    const float scaleZ = lcObj->scale[2];
    const float scaleY = lcObj->scale[1];
    const float scaleX = sclX;
    float maxScale;  // max scale
    bool viaC;
    if (scaleZ <= scaleY) {
        if (scaleY <= scaleX) {
            maxScale = scaleX;
            viaC = false;
        } else {
            maxScale = scaleY;
            viaC = true;
        }
    } else {
        if (!(scaleZ <= scaleX)) {
            maxScale = scaleY;
            viaC = true;
        } else {
            maxScale = scaleX;
            viaC = false;
        }
    }
    if (viaC && !(scaleZ <= maxScale)) {
        maxScale = scaleZ;  // 0x400E20C8-0x400E20D0
    }

    // 0x400E20D4-0x400E2144: geo block + lazily-built object bounding sphere.
    const std::uint32_t geo = static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->collisionWork));
    ::manager::LayoutCollisionWork* const geoObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(geo);
    const std::uint32_t collInfo = static_cast<std::uint32_t>(
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                 static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->collisionData.addr)))
                                 ->header20.addr));  // [0xE0]
    ::manager::CollisionDbHeader* const collInfoObj = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(collInfo);
    if (geoObj->moveBoundSphereValid == 0) {
        // 0x400E20F4 `lw a0,312(a0)`: a0 is still lc (the geo load went to a1).
        const float* p1 = ::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->prevPosPtr.addr)));
        const float* p2 =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->posPtr.addr)));
        const float dist = ::vu0::vsqrt(::vu0::dot3(::vu0::vsub(::vu0::load(p1), ::vu0::load(p2)),
                                                    ::vu0::vsub(::vu0::load(p1), ::vu0::load(p2))));  // vsqrt Q,vf9x
        // sqc2 vf8,0(geo): vadd.xyzw + vmulbc.xyzw.x by 0.5, then w = (vf0.w * Q) * 0.5 (vmulq.w, vmulbc.w.x).
        ::vu0::vec4f quad = ::vu0::vmulbc_x(::vu0::vadd(::vu0::load(p1), ::vu0::load(p2)), ::vu0::qmtc2(0.5f));
        quad.w = ::vu0::ps2_fmul(::vu0::ps2_fmul(::vu0::VF00.w, dist), 0.5f);
        ::vu0::store(geoObj->moveBoundSphere, quad);
        geoObj->moveBoundSphereValid = 1;
    }

    // 0x400E2148-0x400E21A0: broad phase.  totalR accumulates in EXACT fpu
    // order; the bc1t delay slot (+radius1) executes on both paths.
    const float geoRad = geoObj->moveBoundSphere[3];
    const float cScale = collInfoObj->boundRadius;
    const float totalR = ((cScale * maxScale + geoRad) + radius2) + radius1;
    if (cScale != 0.0f) {  // c.eq.s + bc1t skip
        const float d2 = ::vu0::dot3(
            ::vu0::vsub(::vu0::load(geoObj->moveBoundSphere), ::vu0::load(reinterpret_cast<const float*>(pos_ref))),
            ::vu0::vsub(::vu0::load(geoObj->moveBoundSphere), ::vu0::load(reinterpret_cast<const float*>(pos_ref))));
        if (!(d2 < totalR * totalR)) {
            return *user_param - entriesBefore;  // bc1f exit
        }
    }

    // 0x400E21A8-0x400E2218: per-group cursor setup (stack-slot mirror).
    const std::int32_t numGroups = collInfoObj->groupCount;                                               // [0x108]
    std::uint32_t mtxA_s = static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->nodeMatrices4.addr));   // [0xE4]
    const std::uint32_t mtxA_base = mtxA_s;                                                               // [0xE8]
    std::uint32_t geoData_s = static_cast<std::uint32_t>(geoObj->groups);                                 // [0xFC]
    const std::uint32_t geoData_base = geoData_s;                                                         // [0xF8]
    std::uint32_t mtxB_s = static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->nodeMatrices2.addr));   // [0xEC]
    std::uint32_t mtxC_s = static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->nodeMatrices10.addr));  // [0xF0]
    std::uint32_t mtxD_s = static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->nodeMatrices20.addr));  // [0xF4]
    const std::uint32_t geoP28 =
        geo + static_cast<std::uint32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints));  // [0x100]
    if (numGroups <= 0) {
        return *user_param - entriesBefore;  // blez exit
    }
    std::uint32_t grp = static_cast<std::uint32_t>(static_cast<std::int32_t>(collInfoObj->groups.addr));  // s5
    std::int32_t vtxBase = 0;                                                                             // [0x118]

    float vec1Model[4];  // sp+0x50: mtxC*vec1
    float vec2Model[4];  // sp+0x60: mtxD*vec2
    float mid[4];        // sp+0x30 (s4)
    float wctr[4];       // sp+0x40 (s7)
    float scaled[4];     // sp+0x70 / sp+0x80 / sp+0xA0

    // f21 starts as radius2 but is re-purposed to (halfLen + radius1) per
    // group at 0x400E232C — the redefinition sits in an always-executed beq
    // delay slot, so it applies on BOTH the sphere and the vertex paths.
    for (std::int32_t i = 0; i < numGroups; ++i, grp += 0x90u, vtxBase += 0x60, geoData_s += 0x60u, mtxA_s += 0x40u,
                      mtxB_s += 0x40u, mtxC_s += 0x40u, mtxD_s += 0x40u) {
        const ::manager::CollisionDbGroup* const group =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbGroup>(static_cast<std::uint32_t>(grp));
        if (group->vertices.addr == 0) {
            continue;  // group disabled
        }

        // 0x400E222C-0x400E2320: segment ends to model space, midpoint,
        // half-length, world-space centre.
        ::vu0::store(vec1Model,
                     ::vu0::mat4_mul_vec4(
                         ::vu0::load(reinterpret_cast<const float*>(
                             ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(mtxC_s)))),
                         ::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(mtxC_s)) + 4),
                         ::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(mtxC_s)) + 8),
                         ::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(mtxC_s)) + 12),
                         ::vu0::load(reinterpret_cast<const float*>(vec1))));
        ::vu0::store(vec2Model,
                     ::vu0::mat4_mul_vec4(
                         ::vu0::load(reinterpret_cast<const float*>(
                             ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(mtxD_s)))),
                         ::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(mtxD_s)) + 4),
                         ::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(mtxD_s)) + 8),
                         ::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(mtxD_s)) + 12),
                         ::vu0::load(reinterpret_cast<const float*>(vec2))));
        {  // 0x402922b4: vsubbc.w.x (1 - 0.5), vmulabc.xyzw.x, vmaddbc.xyzw.w
            const ::vu0::vec4f half = ::vu0::qmtc2(0.5f);
            ::vu0::store(mid, ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(vec1Model), half), ::vu0::load(vec2Model),
                                               ::vu0::vsubbc_x(::vu0::VF00, half)));
        }
        const float halfLen =
            ::vu0::vsqrt(::vu0::dot3(::vu0::vsub(::vu0::load(mid), ::vu0::load(vec1Model)),
                                     ::vu0::vsub(::vu0::load(mid), ::vu0::load(vec1Model))));  // vsqrt Q,vf7w
        ::vu0::store(wctr,
                     ::vu0::mat4_mul_vec4(
                         ::vu0::load(reinterpret_cast<const float*>(
                             ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(mtxB_s)))),
                         ::vu0::load(reinterpret_cast<const float*>(
                                         ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(mtxB_s))) +
                                     4),
                         ::vu0::load(reinterpret_cast<const float*>(
                                         ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(mtxB_s))) +
                                     8),
                         ::vu0::load(reinterpret_cast<const float*>(
                                         ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(mtxB_s))) +
                                     12),
                         ::vu0::load(mid)));

        const float reachRadius = halfLen + radius1;  // 0x400E232C (delay slot)

        // ---------------- sphere part (0x400E2324-0x400E263C) ----------------
        if (group->surfaceCount != 0) {
            const float groupReach = reachRadius + group->boundRadius * maxScale;
            // vmulbc.xyz.x: scale xyz by f20, w copied unscaled.
            scaled[0] = group->boundCenter[0] * maxScale;
            scaled[1] = group->boundCenter[1] * maxScale;
            scaled[2] = group->boundCenter[2] * maxScale;
            scaled[3] = group->boundCenter[3];
            const float d2 = ::vu0::dot3(::vu0::vsub(::vu0::load(mid), ::vu0::load(scaled)),
                                         ::vu0::vsub(::vu0::load(mid), ::vu0::load(scaled)));
            if (d2 < groupReach * groupReach) {  // c.olt.s + bc1fl skip
                bool ok = true;
                if (callback0 != 0u) {  // 0x400E238C
                    ok = aomcc_collDB_execGroupGate(
                             callback0, reinterpret_cast<std::uint8_t*>(mid), static_cast<int>(mtxA_s),
                             ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(mtxC_s)),
                             user_data) != 0;  // beql skip on 0
                }
                if (ok) {
                    if (static_cast<std::int32_t>(collInfoObj->tree.addr) != 0) {
                        // 0x400E23C4-0x400E2410: delegate the group to the
                        // BVH dispatcher.
                        collTestSphereCapsuleTree(user_param, geoData_s, static_cast<std::int32_t>(collInfo), grp,
                                                  mtxA_s, mid, wctr,
                                                  static_cast<int32_t>(reinterpret_cast<uintptr_t>(lc)), reachRadius,
                                                  maxScale, objAddr, i, callback1, callback2, user_data);
                    } else {
                        // 0x400E2420-0x400E263C: flat per-sphere loop.
                        const std::int32_t cnt = group->surfaceCount;  // s2+1
                        for (std::int32_t j = 0; j < cnt; ++j) {
                            const std::int32_t sph = static_cast<std::int32_t>(
                                reinterpret_cast<std::uintptr_t>(::manager::getLayoutClassCollisionIndepSurfBoundary(
                                    lcObj, static_cast<std::uint32_t>(i),
                                    static_cast<std::uint32_t>(j))));  // jal 0x002944a0
                            const std::uint32_t sphA = static_cast<std::uint32_t>(sph);
                            const float* const sphV = ::kernel::ps2mem::ps2ptr<const float>(sphA);
                            // 0x400E2454-0x400E2494: radius sum TRUNCATED to
                            // int (cvt.w.s chops on the EE) and squared with
                            // the 3-operand MULT (rd = low 32 bits of LO).
                            std::int32_t ri = static_cast<std::int32_t>(sphV[3] + reachRadius);
                            ri = static_cast<std::int32_t>(static_cast<std::int64_t>(ri) * ri);
                            const float d2s = ::vu0::dot3(::vu0::vsub(::vu0::load(sphV), ::vu0::load(wctr)),
                                                          ::vu0::vsub(::vu0::load(sphV), ::vu0::load(wctr)));
                            if (!(d2s < static_cast<float>(ri))) {
                                continue;  // bc1fl skip
                            }
                            if (callback1 != 0u) {  // 0x400E249C
                                if (aomcc_collDB_execElemGate(
                                        callback1,
                                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(sphA)),
                                        static_cast<int>(mtxA_s), user_data) == 0) {
                                    continue;  // beql skip
                                }
                            }
                            // 0x400E24B8-0x400E24E8: per-surface plane record
                            // (geoData + vtxBase block, group-relative).
                            const std::uint32_t rec =
                                static_cast<std::uint32_t>(
                                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(
                                        static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->collisionWork)))
                                        ->groups) +
                                static_cast<std::uint32_t>(vtxBase) +
                                static_cast<std::uint32_t>(
                                    offsetof(::manager::CollisionWorkGroup, surfacePlanes));  // s1
                            ::manager::ModifiedManager* const recObj =
                                ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(rec);
                            const std::uint32_t plane = static_cast<std::uint32_t>(recObj->elements) +
                                                        static_cast<std::uint32_t>(j) * 16u;  // s0
                            float* const planeV = ::kernel::ps2mem::ps2ptr<float>(plane);
                            if (*::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                    static_cast<std::uint32_t>(recObj->modifiedFlags) +
                                    static_cast<std::uint32_t>(j)) == 0) {
                                std::int32_t vp[4];     // sp+0x80
                                std::int32_t vpAlt[4];  // sp+0x90
                                ::manager::collGetVertexPoints3Comp(vp, vpAlt, lcObj, static_cast<unsigned int>(i),
                                                                    static_cast<unsigned int>(j));  // jal 0x00290300
                                {  // plane of the surface: cross of the edges, vrsqrt, w = -dot(n, v0)

                                    const std::uint32_t vtx0Addr = static_cast<std::uint32_t>(vp[0]);
                                    const std::uint32_t vtx1Addr = static_cast<std::uint32_t>(vp[1]);
                                    const std::uint32_t vtx2Addr = static_cast<std::uint32_t>(vp[2]);
                                    const float* vtx0 = reinterpret_cast<const float*>(
                                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vtx0Addr)));
                                    const float* vtx1 = reinterpret_cast<const float*>(
                                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vtx1Addr)));
                                    const float* vtx2 = reinterpret_cast<const float*>(
                                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vtx2Addr)));
                                    using ::vu0::ps2_fadd;
                                    using ::vu0::ps2_fsub;
                                    using ::vu0::ps2_fmul;
                                    // VU0-rounded lane by lane, as every other writer of this plane cache.
                                    const float e0x = ps2_fsub(vtx0[0], vtx1[0]), e0y = ps2_fsub(vtx0[1], vtx1[1]),
                                                e0z = ps2_fsub(vtx0[2], vtx1[2]);
                                    const float e1x = ps2_fsub(vtx1[0], vtx2[0]), e1y = ps2_fsub(vtx1[1], vtx2[1]),
                                                e1z = ps2_fsub(vtx1[2], vtx2[2]);
                                    float nx = ps2_fsub(ps2_fmul(e0y, e1z), ps2_fmul(e1y, e0z));  // cross(edge0, edge1)
                                    float ny = ps2_fsub(ps2_fmul(e0z, e1x), ps2_fmul(e1z, e0x));
                                    float nz = ps2_fsub(ps2_fmul(e0x, e1y), ps2_fmul(e1x, e0y));
                                    const float q =
                                        ::vu0::vrsqrt(1.0f, ps2_fadd(ps2_fadd(ps2_fmul(nx, nx), ps2_fmul(ny, ny)),
                                                                     ps2_fmul(nz, nz)));  // vrsqrt
                                    nx = ps2_fmul(nx, q);
                                    ny = ps2_fmul(ny, q);
                                    nz = ps2_fmul(nz, q);
                                    planeV[0] = nx;
                                    planeV[1] = ny;
                                    planeV[2] = nz;
                                    const float dot = ::vu0::ps2_fadd(
                                        ::vu0::ps2_fadd(::vu0::ps2_fmul(nx, vtx0[0]), ::vu0::ps2_fmul(ny, vtx0[1])),
                                        ::vu0::ps2_fmul(nz, vtx0[2]));
                                    planeV[3] = ::vu0::ps2_fsub(0.0f, dot);  // vf6.w(=0) - dot
                                }
                                ::manager::EntryModifiedManager(&recObj->entryCount,
                                                                j);  // jal 0x002c1130
                            }
                            // 0x400E259C-0x400E25D8: |signed dist| < f21
                            // (bc1tl: neg.s in the taken-only delay slot).
                            float sd =
                                ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(planeV[0], (wctr)[0]),
                                                                                ::vu0::ps2_fmul(planeV[1], (wctr)[1])),
                                                                ::vu0::ps2_fmul(planeV[2], (wctr)[2])),
                                                planeV[3]);
                            if (sd < 0.0f) {
                                sd = -sd;
                            }
                            if (!(sd < reachRadius)) {
                                continue;  // bc1fl skip
                            }
                            const std::uint32_t packed =
                                ::manager::kCollisionSurfInGroup |
                                (static_cast<std::uint32_t>(i) << ::manager::kCollisionSurfGroupShift) |
                                static_cast<std::uint32_t>(j);  // 0x400E25E0
                            if (callback2 != 0u) {
                                // 0x400E2604/08 `sw v0,128(sp)` / `sw s0,132(sp)`: two words,
                                // passed by 4-byte address (low-4GB arena, as in leafTestSurf).
                                static thread_local const std::uintptr_t s_pair =
                                    ::kernel::ps2mem::createPartition(8, 0x10);
                                std::uint32_t* const pair = reinterpret_cast<std::uint32_t*>(s_pair);
                                pair[0] = objAddr;
                                pair[1] = packed;
                                if (aomcc_collDB_execPairGate(callback2, static_cast<std::uint32_t>(s_pair),
                                                              user_data) == 0) {
                                    continue;  // beql skip
                                }
                            }
                            ::manager::EntryCollisionFinder(user_param, static_cast<std::int32_t>(objAddr),
                                                            static_cast<std::int32_t>(packed));  // jal 0x002a4a40
                        }
                    }
                }
            }
        }

        // ---------------- vertex part (0x400E2640-0x400E2904) -----------------
        if (group->multiDepSurfaceCount == 0) {
            continue;  // beq -> group tail
        }
        {
            const float multiDepReach = reachRadius + group->multiDepBoundRadius * maxScale;
            scaled[0] = group->multiDepBoundCenter[0] * maxScale;  // vmulbc.xyz.x (sp+0x80)
            scaled[1] = group->multiDepBoundCenter[1] * maxScale;
            scaled[2] = group->multiDepBoundCenter[2] * maxScale;
            scaled[3] = group->multiDepBoundCenter[3];
            const float d2 = ::vu0::dot3(::vu0::vsub(::vu0::load(mid), ::vu0::load(scaled)),
                                         ::vu0::vsub(::vu0::load(mid), ::vu0::load(scaled)));
            if (!(d2 < multiDepReach * multiDepReach)) {
                continue;  // bc1f -> group tail
            }
            if (callback0 != 0u) {  // 0x400E26A4
                if (aomcc_collDB_execGroupGate(
                        callback0, reinterpret_cast<std::uint8_t*>(mid), static_cast<int>(mtxA_s),
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(mtxC_s)), user_data) == 0) {
                    continue;  // beq -> group tail
                }
            }
            // 0x400E26CC-0x400E270C: vertex-loop cursors.
            const std::int32_t vcount = group->multiDepSurfaceCount;                                     // [0x114]
            std::uint32_t vdata = group->multiDepSurfaceSpheres.addr;                                    // s2
            std::uint32_t vindex = group->multiDepSurfaceSlots.addr;                                     // s3
            const std::int32_t cInfo8 = static_cast<std::int32_t>(collInfoObj->groups.addr);             // [0x10C]
            const std::int32_t cInfo14 = static_cast<std::int32_t>(collInfoObj->vertexGroupLists.addr);  // [0x110]
            if (vcount <= 0) {
                continue;  // blez -> group tail
            }
            // f22 = 0x3EAAAAAA (the binary's 1/3 — NOT 1.0f/3.0f; bit-exact).
            float third;
            {
                const std::uint32_t thirdBits = 0x3EAAAAAAu;
                std::memcpy(&third, &thirdBits, 4);
            }
            const std::uint32_t vrec = geo + static_cast<std::uint32_t>(offsetof(::manager::LayoutCollisionWork,
                                                                                 multiDepSurfaceBoundaries));  // s4
            ::manager::ModifiedManager* const vrecObj = ::kernel::ps2mem::ps2ptr<::manager::ModifiedManager>(vrec);
            for (std::int32_t surfIdx = 0; surfIdx < vcount; ++surfIdx, vdata += 16u, vindex += 4u) {
                const std::int32_t cornerIdx =
                    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(vindex));  // s1
                const std::uint32_t cornerSurface =
                    static_cast<std::uint32_t>(static_cast<std::int32_t>(collInfoObj->cornerSurfaces.addr)) +
                    static_cast<std::uint32_t>(cornerIdx) * 64u;  // t3 (sll 6)
                const std::uint32_t point =
                    static_cast<std::uint32_t>(vrecObj->elements) + static_cast<std::uint32_t>(cornerIdx) * 16u;  // s0
                float* const pointV = ::kernel::ps2mem::ps2ptr<float>(point);
                const float* const vdataV = ::kernel::ps2mem::ps2ptr<const float>(vdata);
                if (*::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vrecObj->modifiedFlags) +
                                                            static_cast<std::uint32_t>(cornerIdx)) == 0) {
                    // 0x400E2750-0x400E2768: int-truncate-square pretest.
                    std::int32_t ri = static_cast<std::int32_t>(vdataV[3] * maxScale + reachRadius);
                    ri = static_cast<std::int32_t>(static_cast<std::int64_t>(ri) * ri);
                    // vmulbc.xyzw.x: ALL FOUR lanes scaled here (unlike the
                    // group-sphere .xyz scale) — w is scratch-only either way.
                    scaled[0] = vdataV[0] * maxScale;  // sp+0xA0 (s7)
                    scaled[1] = vdataV[1] * maxScale;
                    scaled[2] = vdataV[2] * maxScale;
                    scaled[3] = vdataV[3] * maxScale;
                    const float d2v = ::vu0::dot3(::vu0::vsub(::vu0::load(scaled), ::vu0::load(mid)),
                                                  ::vu0::vsub(::vu0::load(scaled), ::vu0::load(mid)));  // vs sp+0x30
                    if (static_cast<float>(ri) < d2v) {
                        continue;  // bc1t -> loop tail
                    }
                    // sp+0xB0: 3 vertex ptrs, in the low-4GB arena: 0x40291798 narrows its a0.
                    static thread_local const std::uintptr_t s_outv = ::kernel::ps2mem::createPartition(0x10, 0x10);
                    std::int32_t* const outv = reinterpret_cast<std::int32_t*>(s_outv);
                    ::manager::collGetVertexPoints3Full(outv, reinterpret_cast<void*>(static_cast<std::uintptr_t>(0)),
                                                        static_cast<int>(geoP28),          // a2 [0x100]
                                                        static_cast<int>(geoData_base),    // a3 [0xF8]
                                                        static_cast<int>(mtxA_base),       // t0 [0xE8]
                                                        static_cast<int>(cInfo8),          // t1 [0x10C]
                                                        static_cast<int>(cInfo14),         // t2 [0x110]
                                                        static_cast<int>(cornerSurface));  // jal 0x00291798
                    // 0x400E27D4-0x400E283C: centroid (*(1/3)) + max corner
                    // dist^2 stored as {c.xyz, maxDist2}.
                    const float* w0 = reinterpret_cast<const float*>(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(outv[0])));
                    const float* w1 = reinterpret_cast<const float*>(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(outv[1])));
                    const float* w2 = reinterpret_cast<const float*>(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(outv[2])));
                    float cx = (w0[0] + w1[0] + w2[0]) * third;
                    float cy = (w0[1] + w1[1] + w2[1]) * third;
                    float cz = (w0[2] + w1[2] + w2[2]) * third;
                    float ctr[4];
                    ctr[0] = cx;
                    ctr[1] = cy;
                    ctr[2] = cz;
                    ctr[3] = 0.0f;
                    float m = ::vu0::dot3(::vu0::vsub(::vu0::load(w0), ::vu0::load(ctr)),
                                          ::vu0::vsub(::vu0::load(w0), ::vu0::load(ctr)));  // vmaxbc.x.x
                    const float m1 = ::vu0::dot3(::vu0::vsub(::vu0::load(w1), ::vu0::load(ctr)),
                                                 ::vu0::vsub(::vu0::load(w1), ::vu0::load(ctr)));
                    if (m1 > m) {
                        m = m1;
                    }
                    const float m2 = ::vu0::dot3(::vu0::vsub(::vu0::load(w2), ::vu0::load(ctr)),
                                                 ::vu0::vsub(::vu0::load(w2), ::vu0::load(ctr)));
                    if (m2 > m) {
                        m = m2;
                    }
                    pointV[0] = cx;
                    pointV[1] = cy;
                    pointV[2] = cz;
                    pointV[3] = m;  // vmulbc.w.x (1.0*m)
                    ::manager::EntryModifiedManager(&vrecObj->entryCount,
                                                    cornerIdx);  // jal 0x002c1130
                }
                // 0x400E284C-0x400E2880: cached-point test (c.ole.s — proceed
                // on dist2 <= (sqrt(maxDist2)+f21)^2).
                const float maxD2 = pointV[3];
                const float d2p = ::vu0::dot3(::vu0::vsub(::vu0::load(pointV), ::vu0::load(wctr)),
                                              ::vu0::vsub(::vu0::load(pointV), ::vu0::load(wctr)));
                float lim = ::vu0::ps2_sqrt(maxD2) + reachRadius;  // sqrt.s + add.s
                lim = lim * lim;
                if (!(d2p <= lim)) {
                    continue;  // bc1f -> loop tail
                }
                if (callback1 != 0u) {  // 0x400E2888
                    if (aomcc_collDB_execElemGate(
                            callback1, ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(point)), 0,
                            user_data) == 0) {
                        continue;  // beq -> loop tail
                    }
                }
                // 0x400E28A8-0x400E28B8: packed = (i<<24) | LOOP index (s8) —
                // no 0x80000000 flag and no array-index here, unlike the
                // sphere path.
                const std::uint32_t packed = (static_cast<std::uint32_t>(i) << ::manager::kCollisionSurfGroupShift) |
                                             static_cast<std::uint32_t>(surfIdx);
                if (callback2 != 0u) {
                    // sp+0xB0, two words, passed by 4-byte address (low-4GB arena).
                    static thread_local const std::uintptr_t s_pair = ::kernel::ps2mem::createPartition(8, 0x10);
                    std::uint32_t* const pair = reinterpret_cast<std::uint32_t*>(s_pair);
                    pair[0] = objAddr;
                    pair[1] = packed;
                    if (aomcc_collDB_execPairGate(callback2, static_cast<std::uint32_t>(s_pair), user_data) == 0) {
                        continue;  // beq -> loop tail
                    }
                }
                ::manager::EntryCollisionFinder(user_param, static_cast<std::int32_t>(objAddr),
                                                static_cast<std::int32_t>(packed));  // jal 0x002a4a40
            }
        }
    }
    return *user_param - entriesBefore;
}

}  // namespace vu0_ports
}  // namespace manager
