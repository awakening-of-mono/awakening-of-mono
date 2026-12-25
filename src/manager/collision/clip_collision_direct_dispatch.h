#pragma once

#include "../geometry/layout_class_struct.h"
#include <cstdint>
#include <cstring>
#include <cmath>

#include "../../gamecore/player/clip_coll_direct_leaf_tests.h"  // leaves + ccd_* helpers + extern FUN_* decls
#include "clip_collision_direct_bsp_i32.h"                      // clipCollDirectTraverseBspI32 (BSP A) body
#include "clip_collision_direct_bsp_u16.h"                      // clipCollDirectTraverseBspU16 (BSP B) body
#include "clip_collision_direct_bsp_u8u24.h"                    // clipCollDirectTraverseBspU8U24 (BSP C) body
#include "../math/arbitrary_direction_inverse_matrix.h"  // fra_GetArbitraryDirectionInverseMatrix (0x402AD450, faithful, kernel:: callees)
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "collision_db_header_struct.h"
#include "collision_point_struct.h"

// iosAbsVector (KERNEL 0x000118A8) link name (jal @0x400F95D4 : out=|in|).
// _CalcCollisionMultiDepSurfBoundary (0x4029F1E8) link name.

namespace manager {
namespace clipcolldirect_dispatch_re {

using gamecore::player_clipcolldirect_re::ccd_paramBlk;

}  // namespace clipcolldirect_dispatch_re

using clipcolldirect_dispatch_re::ccd_paramBlk;

// Exact port of ClipCollisionDirect (RETAIL MANAGER 0x402B5F00)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A9270 -- BSP/sweep gated by a segB0 cylinder test; U8U24 root via the visitors
// UPGRADED: mods -- ClipCollisionDirect is hookable
inline int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params) {
    AOM_MOD_HOOK(ClipCollisionDirect, out, pos, ray, params);
    using namespace vu0;

    // ---- stack-frame quads/scalars (host mirror of the 592-byte PS2 frame) ----
    float M[16];                // sp+0x40
    float bestSeed[4];          // sp+0x80
    float bestRec[4];           // sp+0xA0
    float segXform[16];         // sp+0xB0 (4 columns; only col0 used)
    float segB0[4];             // sp+0xF0
    ccd_paramBlk leafParams{};  // sp+0x100 in its leaf-parameter role
    float blk100[4];            // sp+0x100 quad-scratch role
    float blk110[4];            // sp+0x110 quad-scratch role
    float blk120[4];            // sp+0x120 quad-scratch role
    float vcScratch[4];         // sp+0x120
    // sp+0x130..0x180 lives in the ps2mem arena: sp+0x130 (0x979c) and sp+0x160 are handed to
    // ClipCollisionDB as its surfaceRef, which it passes on as a 32-bit address.
    static thread_local std::uintptr_t s_recFrame = ::kernel::ps2mem::createPartition(0x50, 0x40);
    int32_t* const recDB = reinterpret_cast<int32_t*>(s_recFrame + 0x00);   // sp+0x130
    float* const absScratch = reinterpret_cast<float*>(s_recFrame + 0x10);  // sp+0x140
    float* const absIn = reinterpret_cast<float*>(s_recFrame + 0x20);       // sp+0x150
    float* const clipA = reinterpret_cast<float*>(s_recFrame + 0x30);       // sp+0x160
    float* const clipB = reinterpret_cast<float*>(s_recFrame + 0x40);       // sp+0x170
    std::memset(blk100, 0, sizeof(blk100));
    std::memset(blk110, 0, sizeof(blk110));
    std::memset(blk120, 0, sizeof(blk120));
    std::memset(recDB, 0, 0x10);

    const uint8_t* M8 = reinterpret_cast<const uint8_t*>(M);

    float dirBasis[16];
    float rayDepth = ::manager::freshre_a_detail::fra_GetArbitraryDirectionInverseMatrix(M, dirBasis, pos, ray);

    bool found = false;  // sp+0x184 (sw zero @0x92dc)
    // 0x92d4 c.olt.s f20,0 ; bc1t 0x9300 -> if f20 < 0 return 0.
    if (rayDepth < 0.0f)
        return 0;

    // ---- 0x92e0..0x92fc : bestSeed = load(ray); iter = isysGroupForFirst(params,0) ----
    store(bestSeed, load(reinterpret_cast<const uint8_t*>(ray)));  // sq v0,128(sp)
    int32_t listHandle = 0;                                        // sp+0x188 (current obj handle)
    int32_t iter = ::kernel::isysGroupForFirst(params);            // 0x9690 isysGroupForFirst

    // ---- per-object loop (0x9308 entry; back-edge 0x9bb4 bne a0,0x9308) ----
    for (; iter != 0; iter = ::kernel::isysGroupForNext(iter)) {  // 0x9c50 advance
        int32_t objHandle = iter;                                 // lw v0,0(v0)  [host isys seam]
        ::manager::LayoutClass* lc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));  // 0x26f1a0
        listHandle = objHandle;              // sp+0x188 (the GetLayoutClass arg)
        ::manager::LayoutClass* curLC = lc;  // sp+0x190
        const ::manager::LayoutClass* lcp = curLC;

        // 0x9320 : if *(int8*)(lc+0x1B8)==0 -> next object.
        if (lcp->collisionEnable != 0) {
            // 0x932c : if *(int8*)(curLC+0x1BB)==0 -> release tail (no body for this object).
            if (static_cast<int8_t>(lcp->collisionActive) != 0) {
                {
                    // 0x9338 : s8 = *(int*)(*(int*)(curLC+0x184)+0x20); f22 = *(float*)(curLC+0x90)
                    int32_t collHdr = static_cast<const int32_t>(lcp->collisionData.addr);
                    ::manager::CollisionDbHeader* dbHdr = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
                        static_cast<std::uint32_t>(static_cast<int32_t>(
                            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(static_cast<uint32_t>(collHdr))
                                ->header20.addr)));
                    const ::manager::CollisionDbHeader* hdr = dbHdr;
                    float objScale = lcp->scale[0];

                    // 0x9344 : f2 = *(float*)(s8+0x2C) ; if f2 != 0 do the broad-phase gate.
                    float boundR = hdr->boundRadius;
                    if (boundR != 0.0f) {
                        float boundReach = boundR * objScale;  // 0x9354
                        int32_t posQuad = static_cast<const int32_t>(lcp->posPtr.addr);
                        float cc[4];
                        store(cc, ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16), ::vu0::load(M8 + 32),
                                                       ::vu0::load(M8 + 48),
                                                       load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                                           posQuad)))));  // M * load(*(curLC+0x134))
                        if (!(cc[0] * cc[0] + cc[1] * cc[1] < boundReach * boundReach && -boundReach < cc[2] &&
                              cc[2] < rayDepth + boundReach))
                            continue;  // 0x9388..0x93d0
                    }

                    // ---- 0x93dc..0x9424 : descTab + per-object context ----
                    const ::manager::LayoutClass* lcp2 = curLC;  // v1 reloaded from sp+0x190
                    int32_t descTab = static_cast<const int32_t>(lcp2->collisionWork);
                    int32_t triBase =
                        ::kernel::ps2mem::ps2ptr<const ::manager::LayoutCollisionWork>(static_cast<uint32_t>(descTab))
                            ->groups;                  // sp+0x194
                    int32_t surfTab = descTab + 0x28;  // sp+0x198
                    const ::manager::CollisionDbGroup* curGroup = hdr->groups.get();
                    int32_t triRow = static_cast<const int32_t>(lcp2->nodeMatrices2.addr);   // sp+0x19c
                    int32_t quadRow = static_cast<const int32_t>(lcp2->nodeMatrices4.addr);  // sp+0x1a0
                    int32_t depRow = static_cast<const int32_t>(lcp2->nodeMatrices10.addr);  // sp+0x1a4
                    store(bestRec, load(bestSeed));                                          // sq v1,160(sp)
                    int32_t surfCount = hdr->groupCount;
                    if (surfCount <= 0)
                        continue;  // 0x942c blez

                    bool anyHit = false;  // sp+0x1ac (and 0x1a8 i seed)

                    for (int32_t i = 0;;) {
                        bool objHit = false;  // sp+0x1b0

                        if (curGroup->vertices.addr != 0) {  // 0x943c beq -> 0x9b30

                            bool didBsp = false;  // also set when the cylinder test sends the group to the dep tail
                            {
                                // 0x94c0 `lw v0,16(s4)` / 0x94c4 `beq v0,zero,0x97d4` : no surfaces ->
                                // jump straight to the multi-dep boundary tail (skipping BOTH the BSP
                                // dispatch and the per-vertex sweep).
                                if (curGroup->surfaceCount != 0) {
                                    store(
                                        segB0,
                                        ::vu0::mat4_mul_vec4(
                                            ::vu0::load(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow))),
                                            ::vu0::load(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow)) + 16),
                                            ::vu0::load(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow)) + 32),
                                            ::vu0::load(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow)) + 48),
                                            load(curGroup->boundCenter)));  // sp+0xf0
                                    // 0x402B6124..61A0: M * segB0 must fall in the segment cylinder (radius
                                    // *(s4+0x1C) * margin), else straight to the dep tail.
                                    const float fr = curGroup->boundRadius * objScale;
                                    float vc0[4];
                                    store(vc0, ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                    ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                    load(reinterpret_cast<const uint8_t*>(segB0))));
                                    const bool inCyl = vc0[0] * vc0[0] + vc0[1] * vc0[1] < fr * fr && -fr < vc0[2] &&
                                                       vc0[2] < rayDepth + fr;
                                    // 0x94fc : s0BSP = *(int*)(s8+0x1c) ; if 0 -> per-vertex sweep.
                                    int32_t bspDesc = static_cast<const int32_t>(hdr->tree.addr);
                                    if (!inCyl) {
                                        didBsp = true;
                                    } else if (bspDesc != 0) {
                                        // ---- 0x9508 : s3 = GetLayoutClass(listHandle) ; build paramBlk (sp+0x100) ----
                                        ::manager::LayoutClass* const bspLayout = ::manager::GetLayoutClass(
                                            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(listHandle)));
                                        uint8_t* bspLayoutBytes = reinterpret_cast<uint8_t*>(bspLayout);
                                        const uint8_t* bspTree =
                                            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bspDesc));
                                        leafParams = ccd_paramBlk{};
                                        leafParams.recHdrWord = listHandle;     // sw v0,256(sp)
                                        leafParams.layoutCol = bspLayoutBytes;  // sw s3,260(sp)
                                        leafParams.depth = rayDepth;            // swc1 f20,264(sp)
                                        leafParams.M1 = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                            static_cast<uint32_t>(triRow));  // sw v1,268(sp)
                                        leafParams.M2 = M8;                  // sw a0(=sp+0x40),272(sp)
                                        leafParams.scale = objScale;         // swc1 f22,276(sp)
                                        // +0x18,+0x1C,+0x20,+0x24 = 0: this entry point passes NO
                                        // callbacks (that is what separates 0x402A9270 from 0x402A7D28).
                                        // ---- clipA = M(depRow) * load(posPtr) ; clipB = M(depRow) * load(bestRec) ----
                                        const uint8_t* mDep = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                            static_cast<uint32_t>(depRow));  // v0 = *(sp+0x1a4)
                                        store(clipA, ::vu0::mat4_mul_vec4(
                                                         ::vu0::load(mDep), ::vu0::load(mDep + 16),
                                                         ::vu0::load(mDep + 32), ::vu0::load(mDep + 48),
                                                         load(reinterpret_cast<const uint8_t*>(pos))));  // 0x957c
                                        store(clipB, ::vu0::mat4_mul_vec4(
                                                         ::vu0::load(mDep), ::vu0::load(mDep + 16),
                                                         ::vu0::load(mDep + 32), ::vu0::load(mDep + 48),
                                                         load(reinterpret_cast<const uint8_t*>(bestRec))));  // 0x95ac
                                        // 0x95b0 : recDB seed = paramBlk lq(352)? -> lq v0,352 ; sq 304.  (sp+0x160=clipA -> sp+0x130)
                                        std::memcpy(recDB, clipA, 16);
                                        // 0x95bc..0x95d8 : absIn = clipB - clipA ; iosAbsVector(absScratch, absIn).
                                        store(absIn, vsub(load(clipB), load(clipA)));
                                        ::kernel::iosAbsVector(absScratch, absIn);

                                        // ---- 0x95dc : BSP dispatch selector (on the s0BSP block) ----
                                        int32_t sel =
                                            reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)->wideNodes;
                                        int32_t nodeArrBase =
                                            reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)->nodes;
                                        int32_t nodeIdx =
                                            reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)->rootNode;
                                        int32_t bspRet = 0;
                                        if (sel != 0) {
                                            // BSP A (0x2a5478): node = base + idx*16.
                                            uint8_t* node = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                static_cast<uint32_t>(nodeArrBase + nodeIdx * 16));
                                            bspRet = clipCollDirectTraverseBspI32(
                                                out, clipA, clipB,
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bspDesc)), node,
                                                reinterpret_cast<uint8_t*>(&leafParams));
                                        } else {
                                            // 0x9618 : v1 = *(int*)(*(int*)(s3+0x184)+0x20) ; cnt = *(v1) ; <3 -> B else C.
                                            ::manager::CollisionDbHeader* s3hdr =
                                                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
                                                    static_cast<std::uint32_t>(static_cast<int32_t>(
                                                        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                                            static_cast<uint32_t>(static_cast<const int32_t>(
                                                                bspLayout->collisionData.addr)))
                                                            ->header20.addr)));
                                            int32_t triCnt = s3hdr->version;
                                            uint8_t* node = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                static_cast<uint32_t>(nodeArrBase + nodeIdx * 8));
                                            if (triCnt >= 3) {
                                                // BSP C: the 0x402B8E28 dispatch, inlined (0x402B62E0..63BC).
                                                uint8_t* const dsc =
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bspDesc));
                                                uint8_t* const pb = reinterpret_cast<uint8_t*>(&leafParams);
                                                const int32_t ax = static_cast<int32_t>(
                                                    reinterpret_cast<const ::manager::CollisionDbPackedNode*>(node)
                                                        ->packed &
                                                    3u);
                                                if (clipB[ax] <= clipA[ax]) {
                                                    bspRet =
                                                        clipCollDirectVisitHiBspU8U24(out, clipA, clipB, dsc, node, pb);
                                                    if (bspRet == 0)
                                                        bspRet = clipCollDirectVisitLoBspU8U24(out, clipA, clipB, dsc,
                                                                                               node, pb);
                                                } else {
                                                    bspRet =
                                                        clipCollDirectVisitLoBspU8U24(out, clipA, clipB, dsc, node, pb);
                                                    if (bspRet == 0)
                                                        bspRet = clipCollDirectVisitHiBspU8U24(out, clipA, clipB, dsc,
                                                                                               node, pb);
                                                }
                                            } else
                                                bspRet = clipCollDirectTraverseBspU16(
                                                    out, clipA, clipB,
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bspDesc)),
                                                    node,
                                                    reinterpret_cast<uint8_t*>(&leafParams));  // BSP B
                                        }
                                        // 0x9684 : if bspRet != 0 -> objHit = 1.  Both -> boundary tail.
                                        if (bspRet != 0)
                                            objHit = true;
                                        didBsp = true;
                                    }
                                }
                            }

                            if (!didBsp && curGroup->surfaceCount != 0) {
                                bool s6flag = false;  // s6
                                ::manager::LayoutClass* sweepLayout = ::manager::GetLayoutClass(
                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(listHandle)));  // 0x969c
                                std::memcpy(blk100, bestRec, 16);         // lq 160 ; sq 256 (sp+0x100 seed)
                                int32_t vCount = curGroup->surfaceCount;  // lw v1,16(s4)
                                int32_t s3hi =
                                    (i << ::manager::kCollisionSurfGroupShift);  // sll s3,*(sp+0x1a8),24  (i<<24)
                                for (int32_t v = 0; v < vCount; ++v) {
                                    // surfB = getLayoutClassCollisionIndepSurfBoundary(s7, i, v)
                                    uint8_t* surfB =
                                        reinterpret_cast<uint8_t*>(::manager::getLayoutClassCollisionIndepSurfBoundary(
                                            sweepLayout, static_cast<uint32_t>(i),
                                            static_cast<uint32_t>(v)));  // 0x2944a0 (a1=i, a2=v)
                                    float* recB = blk110;                // sp+0x110
                                    std::memcpy(recB, surfB, 16);        // lq v1,0(v0) ; sq 272
                                    recB[3] = 1.0f;                      // swc1 f21(=1.0),284(sp)
                                    float radius = reinterpret_cast<const ::vu0::vec4f*>(surfB)->w;  // lwc1 f3,12(v0)
                                    float vc[4];
                                    store(vc, ::vu0::mat4_mul_vec4(
                                                  ::vu0::load(M8), ::vu0::load(M8 + 16), ::vu0::load(M8 + 32),
                                                  ::vu0::load(M8 + 48),
                                                  load(reinterpret_cast<const uint8_t*>(recB))));  // sp+0x120
                                    store(vcScratch, load(vc));
                                    // packed word = (i<<24) | v | 0x80000000  (0x972c or ; 0x973c or 0x80000000)
                                    int32_t packedW =
                                        (s3hi | v) | static_cast<int32_t>(::manager::kCollisionSurfInGroup);
                                    // accept = cyl(vc, radius, f20)  (0x9754..0x9788)
                                    if ((vc[0] * vc[0] + vc[1] * vc[1] < radius * radius && -radius < vc[2] &&
                                         vc[2] < rayDepth + radius)) {
                                        recDB[0] = listHandle;  // sw v0,304(sp)
                                        recDB[1] = packedW;     // sw v0,308(sp)
                                        // ClipCollisionDB(out, posPtr, paramBlk(seed), recDB)  (4-arg)
                                        int64_t db =
                                            ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(out), pos,
                                                                       blk100, const_cast<std::int32_t*>(recDB));
                                        if (db != 0) {
                                            out[0] = recDB[0];  // CopyCollisionDBData, inlined
                                            out[1] = recDB[1];
                                            s6flag = true;
                                            std::memcpy(
                                                blk100,
                                                reinterpret_cast<const uint8_t*>(
                                                    reinterpret_cast<const ::manager::CollisionPoint*>(out)->hitPoint),
                                                16);  // lq 64(s5) ; sq 256
                                        }
                                    }
                                }
                                objHit = s6flag;  // sltu s6,zero,s6 ; sw s6,432
                            }

                            int32_t depCount = curGroup->multiDepSurfaceCount;  // lw v0,80(s4)
                            if (depCount != 0) {
                                float boundReach = curGroup->multiDepBoundRadius * objScale;
                                store(
                                    blk100,
                                    ::vu0::mat4_mul_vec4(
                                        ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow))),
                                        ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow)) +
                                                    16),
                                        ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow)) +
                                                    32),
                                        ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow)) +
                                                    48),
                                        load(curGroup->multiDepBoundCenter)));
                                float cc[4];
                                store(cc,
                                      ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16), ::vu0::load(M8 + 32),
                                                           ::vu0::load(M8 + 48), load(blk100)));
                                std::memcpy(blk110, cc, 16);  // sq vf10,0(v0=sp+0x110)
                                if ((cc[0] * cc[0] + cc[1] * cc[1] < boundReach * boundReach && -boundReach < cc[2] &&
                                     cc[2] < rayDepth + boundReach)) {
                                    // segXform = M * quadRow (4 columns, 0x402B65FC..6674), only on this path.
                                    {
                                        const uint8_t* qm =
                                            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow));
                                        for (int c = 0; c < 4; ++c)
                                            store(segXform + c * 4,
                                                  ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                       ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                       load(qm + c * 16)));
                                    }
                                    // ---- setup (0x9894..0x98e4) ----
                                    int32_t depHdrA = static_cast<const int32_t>(hdr->groups.addr);  // sp+0x1b8
                                    int32_t depHdrB =
                                        static_cast<const int32_t>(hdr->vertexGroupLists.addr);  // sp+0x1bc
                                    int32_t quadRow2 = static_cast<const int32_t>(
                                        curLC->nodeMatrices4.addr);  // sp+0x1c4 (_Calc t0 arg)
                                    int32_t s2cursor = static_cast<int32_t>(
                                        curGroup->multiDepSurfaceSpheres.addr);  // s2 (stride 0x10)
                                    int32_t s6cursor =
                                        static_cast<int32_t>(curGroup->multiDepSurfaceSlots.addr);  // s6 (stride 4)
                                    int32_t s3surf = surfTab + 0x48;  // s3 = *(sp+0x198)+0x48
                                    int32_t s8_18 =
                                        static_cast<const int32_t>(hdr->cornerSurfaces.addr);  // a3 in the dep loop
                                    std::memcpy(blk120, bestRec, 16);  // lq 160 ; sq 288 (sp+0x120 seed)
                                    bool depHit = false;               // sp+0x1b4

                                    for (int32_t d = 0; d < depCount;             // t4
                                         ++d, s2cursor += 0x10, s6cursor += 4) {  // 0x9aec/0x9af0/0x9afc
                                        int32_t s0idx =
                                            *reinterpret_cast<const int32_t*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                static_cast<uint32_t>(s6cursor)));  // s0 = *(s6)
                                        // v0 = *(s3+8)+s0 ; a1 = lbu(v0) (already-processed marker)
                                        int32_t markBase = ::kernel::ps2mem::ps2ptr<const ::manager::ModifiedManager>(
                                                               static_cast<uint32_t>(s3surf))
                                                               ->modifiedFlags;
                                        uint8_t mark = *reinterpret_cast<uint8_t*>(
                                            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(markBase + s0idx)));
                                        int32_t cornerA = ::kernel::ps2mem::ps2ptr<const ::manager::ModifiedManager>(
                                                              static_cast<uint32_t>(s3surf))
                                                              ->elements +
                                                          s0idx * 16;            // s1 = *(s3+0x14)+s0*16
                                        int32_t corner3 = s8_18 + (s0idx << 6);  // t3 = *(s8+0x18)+s0*64
                                        if (mark == 0) {
                                            // recDB(sp+0x130) = lq(s2cursor) ; +0x3C=1.0 ; f3 = *(s2+0xC)*f22.
                                            float* recLo = reinterpret_cast<float*>(recDB);
                                            std::memcpy(
                                                recLo,
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s2cursor)),
                                                16);          // sq 304
                                            recLo[3] = 1.0f;  // swc1 f21,316(sp)
                                            float fd3 = ::kernel::ps2mem::ps2ptr<const ::vu0::vec4f>(
                                                            static_cast<uint32_t>(s2cursor))
                                                            ->w *
                                                        objScale;
                                            float vcd[4];
                                            store(vcd,
                                                  ::vu0::mat4_mul_vec4(
                                                      ::vu0::load(reinterpret_cast<const uint8_t*>(segXform)),
                                                      ::vu0::load(reinterpret_cast<const uint8_t*>(segXform) + 16),
                                                      ::vu0::load(reinterpret_cast<const uint8_t*>(segXform) + 32),
                                                      ::vu0::load(reinterpret_cast<const uint8_t*>(segXform) + 48),
                                                      load(reinterpret_cast<const uint8_t*>(recLo))));  // sp+0x140 (s7)
                                            store(absScratch, load(vcd));
                                            if (!(vcd[0] * vcd[0] + vcd[1] * vcd[1] < fd3 * fd3 && -fd3 < vcd[2] &&
                                                  vcd[2] < rayDepth + fd3))
                                                continue;  // 0x99b0 -> 0x9ae8
                                            // _CalcCollisionMultiDepSurfBoundary(a0=cornerA, ...) writes into cornerA.
                                            ::manager::_CalcCollisionMultiDepSurfBoundary(
                                                reinterpret_cast<float*>(
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cornerA))),
                                                surfTab, triBase, quadRow2, depHdrA, depHdrB, corner3);
                                            // EntryModifiedManager(a0=s3surf, a1=s0idx).
                                            ::manager::EntryModifiedManager(::kernel::ps2mem::ps2ptr<std::int32_t>(
                                                                                static_cast<std::uint32_t>(s3surf)),
                                                                            s0idx);
                                        }
                                        std::memcpy(absScratch,
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cornerA)),
                                                    16);       // sq 320(sp)  -> sp+0x140
                                        absScratch[3] = 1.0f;  // swc1 f21,332(sp)
                                        float cornerR2 =
                                            ::kernel::ps2mem::ps2ptr<const ::vu0::vec4f>(static_cast<uint32_t>(cornerA))
                                                ->w;  // lwc1 f2,12(s1)
                                        float vc2[4];
                                        store(vc2, ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                        ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                        load(absScratch)));  // M * s7
                                        store(absIn, load(vc2));                             // sq vf10,0(a0=sp+0x150)
                                        bool acc = false;
                                        if (vc2[0] * vc2[0] + vc2[1] * vc2[1] < cornerR2) {
                                            float fz = vc2[2];
                                            bool passZneg = true;
                                            if (!(0.0f <= fz)) {  // z < 0
                                                passZneg = (fz * fz < cornerR2);
                                            }
                                            if (passZneg) {
                                                if (fz <= rayDepth)
                                                    acc = true;  // 0x9a6c c.ole f1,f20 ; bc1t v0=1
                                                else {
                                                    float dd = fz - rayDepth;
                                                    acc = (dd * dd < cornerR2);  // 0x9a78..0x9a84
                                                }
                                            }
                                        }
                                        if (acc) {
                                            // 0x9a90..0x9ac0 (traced exact):
                                            //   a0=out, a1=posPtr(sp+0x180), a2=sp+0x120(seed), a3=sp+0x160(rec).
                                            //   rec[0](352)=*(sp+0x188)=listHandle ; rec[1](356)=(i<<24)|t4.
                                            int32_t* rec = reinterpret_cast<int32_t*>(clipA);         // a3 = sp+0x160
                                            rec[0] = listHandle;                                      // sw v0,352(sp)
                                            rec[1] = (i << ::manager::kCollisionSurfGroupShift) | d;  // sw v0,356(sp)
                                            int64_t db = ::manager::ClipCollisionDB(
                                                reinterpret_cast<std::uint8_t*>(out), pos, blk120,
                                                const_cast<std::int32_t*>(rec));  // a3 = sp+0x160
                                            if (db != 0) {
                                                out[0] = rec[0];  // CopyCollisionDBData, inlined
                                                out[1] = rec[1];
                                                depHit = true;  // sw 1,436
                                                std::memcpy(blk120,
                                                            reinterpret_cast<const uint8_t*>(
                                                                reinterpret_cast<const ::manager::CollisionPoint*>(out)
                                                                    ->hitPoint),
                                                            16);  // sq 288
                                            }
                                        }
                                    }  // s2/s6/d advance is the for-header (0x9aec..0x9afc)
                                    // 0x9b00 : if depHit -> objHit = 1.
                                    if (depHit)
                                        objHit = true;
                                }
                            }

                            // 0x9b14..0x9b28 : if objHit -> anyHit=1 ; sp+0xA0 (bestRec) = *(out+0x40).
                            // `sq v0,160(sp)` is sp+0xA0 = bestRec — NOT sp+0x80 (bestSeed).
                            if (objHit) {
                                anyHit = true;  // sw v1(=1),428(sp)
                                store(
                                    bestRec,
                                    load(reinterpret_cast<const uint8_t*>(
                                        reinterpret_cast<const ::manager::CollisionPoint*>(out)->hitPoint)));  // sq 160
                            }

                            // ---- outer advance (0x9b2c..0x9b68): s4+=0x90 ; quad/dep/tri rows += 0x40 ----
                            surfCount = hdr->groupCount;  // 0x9b2c lw v1,4(s8)
                        }  // end 0x943c-guarded body

                        // ---- 0x9b30 join (the `s4->4 == 0` shortcut lands HERE, after the reload) ----
                        ++i;              // 0x9b38
                        ++curGroup;       // 0x9b34
                        quadRow += 0x40;  // 0x9b48 (sp+0x1a0)
                        depRow += 0x40;   // 0x9b58 (sp+0x1a4)
                        triRow += 0x40;   // 0x9b60 (sp+0x19c)
                        if (i >= surfCount)
                            break;  // 0x9b40 slt ; 0x9b64 bne
                    }  // outer surface-group loop

                    // 0x9b6c..0x9b9c : if anyHit -> *(out+0x40) = bestRec (sq v0,64(s5) @0x9b80),
                    // then bestSeed (sp+0x80) = *(out+0x40) (sq v0,128(sp) @0x9b9c) and found = 1.
                    if (anyHit) {
                        store(reinterpret_cast<uint8_t*>(reinterpret_cast<::manager::CollisionPoint*>(out)->hitPoint),
                              load(bestRec));  // 0x9b80
                        store(bestSeed,
                              load(reinterpret_cast<const uint8_t*>(
                                  reinterpret_cast<const ::manager::CollisionPoint*>(out)->hitPoint)));  // 0x9b9c
                        found = true;                                                                    // 0x9b98
                    }
                }
            }
        }
    }

    if (listHandle != 0)
        ::kernel::isysGroupForExit(listHandle);  // 0x9d38
    return found;
}

}  // namespace manager
