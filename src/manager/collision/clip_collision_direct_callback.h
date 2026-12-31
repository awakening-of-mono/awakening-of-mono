#pragma once

#include "../geometry/layout_class_struct.h"
#include <cstdint>
#include <cstring>
#include <cmath>

#include "../../gamecore/player/clip_coll_direct_leaf_tests.h"  // leaves + ccd_* helpers + extern FUN_* decls
#include "clip_collision_direct_bsp_i32.h"                      // clipCollDirectTraverseBspI32 (BSP A) body
#include "clip_collision_direct_bsp_u16.h"                      // clipCollDirectTraverseBspU16 (BSP B) body
#include "clip_collision_direct_bsp_u8u24.h"                    // clipCollDirectTraverseBspU8U24 (BSP C) body
#include "../math/arbitrary_direction_inverse_matrix.h"         // fra_GetArbitraryDirectionInverseMatrix (0x402AD450)
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "collision_db_header_struct.h"
#include "collision_point_struct.h"
#include "ray_cull_backend.h"

namespace manager {
namespace clipcolldirect_callback_re {

using gamecore::player_clipcolldirect_re::ccd_paramBlk;
using gamecore::player_clipcolldirect_re::ccd_FilterFn;
using gamecore::player_clipcolldirect_re::ccd_ObjPreFn;
using gamecore::player_clipcolldirect_re::ccd_LeafPreFn;
using gamecore::player_clipcolldirect_re::ccd_LeafRecFn;

}  // namespace clipcolldirect_callback_re

using clipcolldirect_callback_re::ccd_paramBlk;
using clipcolldirect_callback_re::ccd_FilterFn;
using clipcolldirect_callback_re::ccd_ObjPreFn;
using clipcolldirect_callback_re::ccd_LeafPreFn;
using clipcolldirect_callback_re::ccd_LeafRecFn;
// Exact port of ClipCollisionDirectCallBack (RETAIL MANAGER 0x402B4738)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A7D28 -- sweep gated by a segB0 cylinder test; U8U24 root via the visitors
inline int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params, ccd_FilterFn filterCb,
                                           ccd_ObjPreFn preCb, ccd_LeafPreFn sweepCb, ccd_LeafRecFn recCb,
                                           void* userArg) {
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
    // sp+0x130..0x180 lives in the ps2mem arena: sp+0x130 (0x82dc) and sp+0x160 (0x8658) are
    // handed to recCb, whose consumers take the record as a 32-bit address.
    static thread_local std::uintptr_t s_recFrame = ::kernel::ps2mem::createPartition(0x50, 0x40);
    int32_t* const recDB = reinterpret_cast<int32_t*>(s_recFrame + 0x00);   // sp+0x130
    float* const absScratch = reinterpret_cast<float*>(s_recFrame + 0x10);  // sp+0x140
    float* const vcScratch = reinterpret_cast<float*>(s_recFrame + 0x20);   // sp+0x150
    float* const clipA = reinterpret_cast<float*>(s_recFrame + 0x30);       // sp+0x160 (s2)
    float* const clipB = reinterpret_cast<float*>(s_recFrame + 0x40);       // sp+0x170 (s1)
    std::memset(blk100, 0, sizeof(blk100));
    std::memset(blk110, 0, sizeof(blk110));
    std::memset(blk120, 0, sizeof(blk120));
    std::memset(recDB, 0, 0x10);

    const uint8_t* M8 = reinterpret_cast<const uint8_t*>(M);

    float dirMat[16];
    float rayDepth = ::manager::freshre_a_detail::fra_GetArbitraryDirectionInverseMatrix(M, dirMat, pos, ray);

    bool found = false;  // sp+0x194 (sw zero @0x7da4)
    // 0x7d9c c.olt.s f20,0 ; bc1t 0x7dc8 -> if f20 < 0 return 0 (0x7dc8 -> tail).
    if (rayDepth < 0.0f)
        return 0;
    const RayCull rayCull(M, rayDepth);
    const bool cull = preCb == nullptr && sweepCb == nullptr;  // either is handed M, and could write it

    // ---- 0x7da8..0x7dbc : bestSeed = load(ray); iter = isysGroupForFirst(params,0) ----
    store(bestSeed, load(reinterpret_cast<const uint8_t*>(ray)));  // sq v0,128(sp)
    int32_t listHandle = 0;                                        // sp+0x198 (current obj handle)
    int32_t iter = ::kernel::isysGroupForFirst(params);            // 0x7db8 isysGroupForFirst
    // 0x7dc0 beq zero,zero -> 0x8778 : the loop bne back-edge test (iter != 0).

    // ---- per-object loop (0x7dd0 entry; back-edge 0x877c bne a0,0x7dd0) ----
    for (; iter != 0; iter = ::kernel::isysGroupForNext(iter)) {  // 0x876c advance
        // 0x7dd4 lw v0,0(v0) reads the OBJECT out of the PS2 list NODE.  The host isys
        // cursor IS the object (kernel::isysGroupForFirst/Next return node.objDataPtr), so
        // the indirection must NOT be reproduced.
        int32_t objHandle = iter;  // lw v0,0(v0)  [host isys seam]
        listHandle = objHandle;    // sp+0x198 (sw v0,408 @0x7ddc)

        // ---- 0x7dd0..0x7df0 : per-object FILTER callback (t0) ----
        // if (filterCb) { if (filterCb(objHandle, userArg) == 0) -> next object } (0x7dec beq).
        if (filterCb != nullptr) {
            int32_t fr = filterCb(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)),
                                  userArg);  // 0x7de4 jalr v1(=t0)
            if (fr == 0)
                continue;
        }

        {
            ::manager::LayoutClass* lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(listHandle)))));  // 0x7df8 (a0=listHandle)
            ::manager::LayoutClass* curLC = lc;                                               // sp+0x1A0
            const ::manager::LayoutClass* lcp = curLC;

            // 0x7e04 : if *(int8*)(lc+0x1B8)==0 -> next object (0x8750 -> v1=0 tail).
            if (lcp->collisionEnable != 0) {
                // 0x7e10 : if *(int8*)(curLC+0x1BB)==0 -> next object (0x8754).
                if (static_cast<int8_t>(lcp->collisionActive) != 0) {
                    {
                        // 0x7e1c : s8 = *(int*)(*(int*)(curLC+0x184)+0x20); f21(margin) = *(float*)(curLC+0x90)
                        int32_t collHdr = static_cast<const int32_t>(lcp->collisionData.addr);
                        ::manager::CollisionDbHeader* dbHdr = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
                            static_cast<std::uint32_t>(static_cast<int32_t>(
                                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(static_cast<uint32_t>(collHdr))
                                    ->header20.addr)));  // sp+0x1A4
                        const ::manager::CollisionDbHeader* hdr = dbHdr;
                        float objScale = lcp->scale[0];

                        // 0x7e2c : f2 = *(float*)(s8+0x2C) ; if f2 != 0 do the broad-phase gate.
                        float boundR = hdr->boundRadius;
                        if (boundR != 0.0f) {
                            float boundReach = boundR * objScale;  // 0x7e3c
                            int32_t posQuad = static_cast<const int32_t>(lcp->posPtr.addr);
                            float cc[4];
                            store(cc, ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16), ::vu0::load(M8 + 32),
                                                           ::vu0::load(M8 + 48),
                                                           load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                                               posQuad)))));  // M * load(*(curLC+0x134))
                            if (!(cc[0] * cc[0] + cc[1] * cc[1] < boundReach * boundReach && -boundReach < cc[2] &&
                                  cc[2] < rayDepth + boundReach))
                                continue;  // 0x7e6c..0x7eb8 -> 0x8754
                        }

                        // ---- 0x7ec0..0x7f1c : descTab + per-object context ----
                        int32_t descTab = static_cast<const int32_t>(lcp->collisionWork);
                        int32_t triBase = ::kernel::ps2mem::ps2ptr<const ::manager::LayoutCollisionWork>(
                                              static_cast<uint32_t>(descTab))
                                              ->groups;    // sp+0x1A8
                        int32_t surfTab = descTab + 0x28;  // sp+0x1AC
                        const ::manager::CollisionDbGroup* curGroup = hdr->groups.get();
                        int32_t triRow = static_cast<const int32_t>(lcp->nodeMatrices2.addr);   // sp+0x1B0
                        int32_t quadRow = static_cast<const int32_t>(lcp->nodeMatrices4.addr);  // sp+0x1B4
                        int32_t depRow = static_cast<const int32_t>(lcp->nodeMatrices10.addr);  // sp+0x1B8
                        store(bestRec, load(bestSeed));                                         // sq v1,160(sp)
                        int32_t surfCount = hdr->groupCount;
                        if (surfCount <= 0)
                            continue;  // 0x7f1c blez -> 0x8738

                        bool anyHit = false;  // sp+0x1C0

                        // ================== outer surface-group loop ==================
                        // 0x7f28..0x8730.  surfCount (v1) is RE-LOADED from *(s8+4) at the bottom of
                        // EVERY iteration (0x86e8 / 0x86f4) before the 0x8708 slt test.
                        int32_t i = 0;  // sp+0x1BC
                        for (;;) {
                            if (curGroup->vertices.addr != 0) {
                                bool objHit = false;
                                bool doSweep = false;
                                if (curGroup->surfaceCount != 0) {
                                    float groupReach = curGroup->boundRadius * objScale;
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
                                            load(curGroup->boundCenter)));  // sp+0xf0 (quadRow xform = *(sp+0x1b4))

                                    // 0x402B498C..4A08: M * segB0 must fall in the segment cylinder, else the dep tail.
                                    float vc0[4];
                                    store(vc0, ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                    ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                    load(reinterpret_cast<const uint8_t*>(segB0))));
                                    bool preReject = !(vc0[0] * vc0[0] + vc0[1] * vc0[1] < groupReach * groupReach &&
                                                       -groupReach < vc0[2] && vc0[2] < rayDepth + groupReach);
                                    if (!preReject && preCb != nullptr) {
                                        int32_t pr = preCb(segB0, dirMat, M, userArg, groupReach);
                                        if (pr == 0)
                                            preReject = true;  // beql -> the dep tail
                                    }

                                    if (!preReject) {
                                        // 0x8014 : s0BSP = *(int*)(s8+0x1c) ; if 0 -> per-vertex sweep (beql 0x81c0).
                                        int32_t bspDesc = static_cast<const int32_t>(hdr->tree.addr);
                                        if (bspDesc != 0) {
                                            // ---- 0x8024 : s3 = GetLayoutClass(listHandle) ; build paramBlk (sp+0x100) ----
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
                                                static_cast<uint32_t>(triRow));
                                            leafParams.M2 = M8;
                                            leafParams.scale = objScale;
                                            leafParams.config = 0;
                                            leafParams.preCb = sweepCb;
                                            leafParams.recCb = recCb;
                                            leafParams.cbArg = userArg;
                                            // ---- clipA = M(depRow) * load(posPtr) ; clipB = M(depRow) * load(bestRec) ----
                                            const uint8_t* mDep = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                static_cast<uint32_t>(depRow));  // v0 = *(sp+0x1b8)
                                            store(clipA,
                                                  ::vu0::mat4_mul_vec4(
                                                      ::vu0::load(mDep), ::vu0::load(mDep + 16), ::vu0::load(mDep + 32),
                                                      ::vu0::load(mDep + 48),
                                                      load(reinterpret_cast<const uint8_t*>(pos))));  // 0x80a8 (s2)
                                            store(clipB,
                                                  ::vu0::mat4_mul_vec4(
                                                      ::vu0::load(mDep), ::vu0::load(mDep + 16), ::vu0::load(mDep + 32),
                                                      ::vu0::load(mDep + 48),
                                                      load(reinterpret_cast<const uint8_t*>(bestRec))));  // 0x80d8 (s1)
                                            // 0x80dc : recDB seed = lq(sp+0x160=clipA) ; sq sp+0x130.
                                            std::memcpy(recDB, clipA, 16);
                                            // 0x80e8..0x8104 : vcScratch = clipB - clipA ; iosAbsVector(absScratch, vcScratch).
                                            store(vcScratch, vsub(load(clipB), load(clipA)));
                                            ::kernel::iosAbsVector(absScratch, vcScratch);

                                            // ---- 0x8108 : BSP dispatch selector (on the s0BSP block) ----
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
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bspDesc)),
                                                    node, reinterpret_cast<uint8_t*>(&leafParams));
                                            } else {
                                                // 0x8140 : v1 = *(int*)(*(int*)(s3+0x184)+0x20) ; cnt = *(v1) ; <3 -> B else C.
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
                                                    // BSP C: the 0x402B8E28 dispatch, inlined (0x402B4B70..4C4C).
                                                    uint8_t* const dsc = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                        static_cast<uint32_t>(bspDesc));
                                                    uint8_t* const pb = reinterpret_cast<uint8_t*>(&leafParams);
                                                    const int32_t ax = static_cast<int32_t>(
                                                        reinterpret_cast<const ::manager::CollisionDbPackedNode*>(node)
                                                            ->packed &
                                                        3u);
                                                    if (clipB[ax] <= clipA[ax]) {
                                                        bspRet = clipCollDirectVisitHiBspU8U24(out, clipA, clipB, dsc,
                                                                                               node, pb);
                                                        if (bspRet == 0)
                                                            bspRet = clipCollDirectVisitLoBspU8U24(out, clipA, clipB,
                                                                                                   dsc, node, pb);
                                                    } else {
                                                        bspRet = clipCollDirectVisitLoBspU8U24(out, clipA, clipB, dsc,
                                                                                               node, pb);
                                                        if (bspRet == 0)
                                                            bspRet = clipCollDirectVisitHiBspU8U24(out, clipA, clipB,
                                                                                                   dsc, node, pb);
                                                    }
                                                } else
                                                    bspRet = clipCollDirectTraverseBspU16(
                                                        out, clipA, clipB,
                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(bspDesc)),
                                                        node,
                                                        reinterpret_cast<uint8_t*>(&leafParams));  // BSP B
                                            }
                                            // 0x81ac : if bspRet != 0 -> objHit = 1 (sw 1,452); either
                                            // way control joins the dep tail at 0x8338.
                                            if (bspRet != 0)
                                                objHit = true;
                                        } else {
                                            // 0x801c beql taken -> the per-vertex sweep at 0x81c0.
                                            doSweep = true;
                                        }
                                    }
                                    // 0x800c beql taken (preReject) -> 0x833c, i.e. the dep tail.
                                }

                                if (doSweep) {
                                    // ================ per-vertex sweep (0x81c0) ================
                                    bool s6flag = false;  // s3 (sltu at 0x8330)
                                    // 0x801c beql v0,zero,0x81c0 is a LIKELY branch whose delay slot
                                    // lw a0,408(sp) executes when TAKEN, so a0 = listHandle here.
                                    ::manager::LayoutClass* sweepLayout =
                                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
                                            static_cast<uint32_t>(listHandle)));  // 0x81c4
                                    std::memcpy(blk100, bestRec, 16);             // lq 160 ; sq 256
                                    int32_t s0hi =
                                        (i << ::manager::
                                             kCollisionSurfGroupShift);  // sll s0... actually (i<<24) per 0x82b4
                                    if (curGroup->surfaceCount > 0) {
                                        int32_t v = 0;
                                        do {
                                            // surfB = getLayoutClassCollisionIndepSurfBoundary(s7, surfI(i), v)  (0x81f4 ; a1=*(sp+0x1bc)=i, a2=v)
                                            uint8_t* surfB = reinterpret_cast<uint8_t*>(
                                                ::manager::getLayoutClassCollisionIndepSurfBoundary(
                                                    sweepLayout, static_cast<uint32_t>(i),
                                                    static_cast<uint32_t>(v)));  // 0x2944a0
                                            float* recB = blk110;                // sp+0x110 (s2)
                                            std::memcpy(recB, surfB, 16);        // lq v1,0(v0) ; sq 272
                                            recB[3] = 1.0f;                      // swc1 f0(=1.0),284(sp)
                                            float radius =
                                                reinterpret_cast<const ::vu0::vec4f*>(surfB)->w;  // lwc1 f3,12(v0)
                                            if (cull && rayCull.missesCylinder(recB, radius))
                                                continue;
                                            float vc[4];
                                            store(vc, ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                           ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                           load(reinterpret_cast<const uint8_t*>(
                                                                               recB))));  // sp+0x120 (s1)
                                            // accept = cyl(vc, radius, f20)  (0x8240..0x8288)
                                            if (!(vc[0] * vc[0] + vc[1] * vc[1] < radius * radius && -radius < vc[2] &&
                                                  vc[2] < rayDepth + radius))
                                                continue;  // 0x8288 beq -> advance (0x831c)

                                            // ---- 0x828c..0x82a4 : sweep PRE-FILTER callback (t2) ----
                                            // if (sweepCb) { if (sweepCb(recB(sp+0x110), M, userArg) == 0) -> advance } (beql 0x8320).
                                            if (sweepCb != nullptr) {
                                                int32_t sr = sweepCb(recB, M, userArg);  // 0x829c jalr v0(=t2)
                                                if (sr == 0)
                                                    continue;  // 0x82a4 beql -> 0x8320
                                            }

                                            // packed word = (i<<24) | v | 0x80000000  (0x82b4 sll 24 ; or s0=v ; or 0x80000000)
                                            int32_t packedW =
                                                (s0hi | v) | static_cast<int32_t>(::manager::kCollisionSurfInGroup);
                                            recDB[0] = listHandle;  // sw v1(=*sp+0x198),304(sp) rec[0]=listHandle
                                            recDB[1] = packedW;     // sw v0,308(sp) rec[1]=packed

                                            // ---- 0x82ac..0x82e4 : RECORD callback (t3) ----
                                            // if (recCb) { if (recCb(recDB(sp+0x130), userArg) == 0) -> advance } (beql 0x8320).
                                            if (recCb != nullptr) {
                                                int32_t rr = recCb(recDB, userArg);  // 0x82dc jalr v0(=t3)
                                                if (rr == 0)
                                                    continue;  // 0x82e4 beql -> 0x8320
                                            }

                                            // ClipCollisionDB(out, posPtr, paramBlk(seed), recDB)  (4-arg)  (0x82f8)
                                            int64_t db =
                                                ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(out), pos,
                                                                           blk100, const_cast<std::int32_t*>(recDB));
                                            if (db != 0) {
                                                out[0] = recDB[0];  // CopyCollisionDBData, inlined
                                                out[1] = recDB[1];
                                                s6flag = true;  // addiu s3,zero,1 (0x8314)
                                                std::memcpy(blk100,
                                                            reinterpret_cast<const uint8_t*>(
                                                                reinterpret_cast<const ::manager::CollisionPoint*>(out)
                                                                    ->hitPoint),
                                                            16);  // lq 64(s5) ; sq 256
                                            }
                                        } while (++v < curGroup->surfaceCount);  // 0x831c/0x8320/0x8324/0x8328
                                    }
                                    objHit = s6flag;  // 0x8330 sltu s3,zero,s3 ; sw s3,452
                                }

                                int32_t depCount = curGroup->multiDepSurfaceCount;  // lw v0,80(s4) @0x8338
                                if (depCount != 0) {
                                    float groupReach = curGroup->multiDepBoundRadius * objScale;
                                    store(
                                        blk100,
                                        ::vu0::mat4_mul_vec4(
                                            ::vu0::load(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow))),
                                            ::vu0::load(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow)) + 16),
                                            ::vu0::load(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow)) + 32),
                                            ::vu0::load(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow)) + 48),
                                            load(curGroup->multiDepBoundCenter)));  // sqc2 vf10,0(a0) @0x8378
                                    store(blk110, ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                       ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                       load(reinterpret_cast<const uint8_t*>(
                                                                           blk100))));  // sqc2 vf10,0(v0) @0x83a8
                                    if ((blk110[0] * blk110[0] + blk110[1] * blk110[1] < groupReach * groupReach &&
                                         -groupReach < blk110[2] && blk110[2] < rayDepth + groupReach)) {
                                        bool depPreReject = false;
                                        if (preCb != 0) {
                                            int32_t pr =
                                                preCb(blk100, dirMat, M, userArg, groupReach);  // 0x840c jalr v0(=t1)
                                            if (pr == 0)
                                                depPreReject = true;  // 0x8414 beq -> 0x86cc
                                        }
                                        if (!depPreReject) {
                                            // segXform = M * quadRow (4 columns, 0x402B4EEC..4F64), only on this path.
                                            {
                                                const uint8_t* qr =
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow));
                                                for (int c = 0; c < 4; ++c)
                                                    store(segXform + 4 * c,
                                                          ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                               ::vu0::load(M8 + 32),
                                                                               ::vu0::load(M8 + 48),
                                                                               load(qr + 16 * c)));
                                            }
                                            const RayCull segCull(segXform, rayDepth);
                                            // ---- setup (0x841c..0x8478) ----
                                            int32_t depCount2 =
                                                curGroup
                                                    ->multiDepSurfaceCount;  // sp+0x1D4 (lw v1,80(s4) @0x841c) == depCount
                                            int32_t quadRow2 = static_cast<const int32_t>(
                                                curLC->nodeMatrices4
                                                    .addr);  // sp+0x1D8 (lw v1,348(curLC) @0x8434) -> _Calc t0
                                            int32_t s3surf =
                                                surfTab + 0x48;  // s3 = *(sp+0x1AC)+0x48 (0x8438 addiu s3,a0,72)
                                            int32_t depHdrA = static_cast<const int32_t>(
                                                hdr->groups.addr);  // sp+0x1CC (lw a0,8(s8) @0x8454) -> _Calc t1
                                            int32_t s8_14 = static_cast<const int32_t>(
                                                hdr->vertexGroupLists
                                                    .addr);  // sp+0x1D0 (lw v1,20(s8) @0x8464) -> _Calc t2
                                            int32_t s8_18 = static_cast<const int32_t>(
                                                hdr->cornerSurfaces
                                                    .addr);  // a3 base in the dep loop (lw a3,24(s8) @0x8498)
                                            int32_t s2cursor = static_cast<int32_t>(
                                                curGroup->multiDepSurfaceSpheres
                                                    .addr);  // s2 (stride 0x10) (lw s2,88(s4) @0x8448)
                                            int32_t s6cursor = static_cast<int32_t>(
                                                curGroup->multiDepSurfaceSlots
                                                    .addr);  // s6 (stride 4)    (lw s6,84(s4) @0x8458)
                                            std::memcpy(blk120, bestRec,
                                                        16);      // lq 160 ; sq 288 (sp+0x120 seed) @0x8450/0x8468
                                            bool depHit = false;  // sp+0x1C8 (sw zero,456 @0x844c)
                                            // s7 (segXform = sp+0xB0) is SPILLED to sp+0x1DC (sw s7,476 @0x8424) and
                                            // reloaded as the per-dep transform matrix (lw a0,476 @0x84b4).

                                            for (int32_t d = 0; d < depCount2;            // s8reg = dep index d
                                                 ++d, s2cursor += 0x10, s6cursor += 4) {  // 0x86a0/0x86a4/0x86b0
                                                int32_t s0idx =
                                                    *reinterpret_cast<const int32_t*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                        static_cast<uint32_t>(s6cursor)));  // s0 = *(s6) @0x8480
                                                // v0 = *(s3+8)+s0 ; a1 = lbu(v0) (already-processed marker) @0x8484..0x84a0
                                                int32_t markBase =
                                                    ::kernel::ps2mem::ps2ptr<const ::manager::ModifiedManager>(
                                                        static_cast<uint32_t>(s3surf))
                                                        ->modifiedFlags;
                                                uint8_t mark =
                                                    *reinterpret_cast<uint8_t*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                        static_cast<uint32_t>(markBase + s0idx)));
                                                int32_t cornerA =
                                                    ::kernel::ps2mem::ps2ptr<const ::manager::ModifiedManager>(
                                                        static_cast<uint32_t>(s3surf))
                                                        ->elements +
                                                    (s0idx << 4);  // s1 = *(s3+0x14)+s0*16 @0x8494/0x84a4
                                                int32_t corner3 =
                                                    s8_18 +
                                                    (s0idx << 6);  // t3 = *(s8+0x18)+s0*64 @0x84ac (the _Calc 8th arg)
                                                if (mark == 0) {
                                                    // recDB(sp+0x130) = lq(s2cursor) ; +0xC=1.0 ; f3 = *(s2+0xC)*f21margin. (0x84b0..0x84c8)
                                                    float* recLo = reinterpret_cast<float*>(recDB);
                                                    std::memcpy(recLo,
                                                                ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                    static_cast<uint32_t>(s2cursor)),
                                                                16);  // sq 304
                                                    recLo[3] = 1.0f;  // swc1 f22(=1.0),316(sp)
                                                    float fd3 = ::kernel::ps2mem::ps2ptr<const ::vu0::vec4f>(
                                                                    static_cast<uint32_t>(s2cursor))
                                                                    ->w *
                                                                objScale;
                                                    if (cull && segCull.missesCylinder(recLo, fd3))
                                                        continue;
                                                    // s7 boundary = (segXform spill) * recLo : a0 = *(sp+0x1DC) = the spilled
                                                    // outer s7 (segXform = sp+0xB0) reloaded @0x84b4 as the transform matrix.
                                                    float vcd[4];
                                                    store(vcd,
                                                          ::vu0::mat4_mul_vec4(
                                                              ::vu0::load(reinterpret_cast<const uint8_t*>(segXform)),
                                                              ::vu0::load(reinterpret_cast<const uint8_t*>(segXform) +
                                                                          16),
                                                              ::vu0::load(reinterpret_cast<const uint8_t*>(segXform) +
                                                                          32),
                                                              ::vu0::load(reinterpret_cast<const uint8_t*>(segXform) +
                                                                          48),
                                                              load(reinterpret_cast<const uint8_t*>(
                                                                  recLo))));  // sp+0x140 (s7)
                                                    store(absScratch, load(vcd));
                                                    if (!(vcd[0] * vcd[0] + vcd[1] * vcd[1] < fd3 * fd3 &&
                                                          -fd3 < vcd[2] && vcd[2] < rayDepth + fd3))
                                                        continue;  // 0x853c -> 0x869c
                                                    ::manager::_CalcCollisionMultiDepSurfBoundary(
                                                        reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(cornerA))),
                                                        surfTab, triBase, quadRow2, depHdrA, s8_14, corner3);
                                                    // EntryModifiedManager(a0=s3surf, a1=s0idx). (0x8560..0x8568)
                                                    ::manager::EntryModifiedManager(
                                                        ::kernel::ps2mem::ps2ptr<std::int32_t>(
                                                            static_cast<std::uint32_t>(s3surf)),
                                                        s0idx);
                                                }
                                                vu0::vec4f bq = load(
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cornerA)));
                                                bq.w = 1.0f;  // sp+0x140 boundary quad
                                                float cornerR2 = ::kernel::ps2mem::ps2ptr<const ::vu0::vec4f>(
                                                                     static_cast<uint32_t>(cornerA))
                                                                     ->w;  // f2 = *(s1+0xC)
                                                if (cull && rayCull.missesCapsule(&bq.x, cornerR2))
                                                    continue;
                                                float vc2[4];
                                                store(vc2,
                                                      ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                           ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                           bq));  // M * (cornerA,w=1) @0x8584..0x85a8
                                                store(vcScratch, load(vc2));      // sp+0x150 store (sq 336)
                                                bool acc = false;
                                                if (vc2[0] * vc2[0] + vc2[1] * vc2[1] < cornerR2) {
                                                    float fz = vc2[2];
                                                    bool passZneg = true;
                                                    if (!(0.0f <= fz)) {  // z < 0
                                                        passZneg = (fz * fz < cornerR2);
                                                    }
                                                    if (passZneg) {
                                                        if (fz <= rayDepth)
                                                            acc = true;  // 0x85f0 c.ole f1,f20 ; bc1t v0=1
                                                        else {
                                                            float dd = fz - rayDepth;
                                                            acc = (dd * dd < cornerR2);  // 0x85fc..0x8608
                                                        }
                                                    }
                                                }
                                                if (acc) {
                                                    // ---- 0x8614..0x862c : dep-twin PRE-FILTER callback (t2) ----
                                                    // if (sweepCb) { if (sweepCb(cornerA, 0, userArg) == 0) -> advance } (beq 0x86a0).
                                                    bool keep = true;
                                                    if (sweepCb != 0) {
                                                        int32_t sr = sweepCb(
                                                            ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                static_cast<uint32_t>(cornerA)),
                                                            0,
                                                            userArg);  // 0x8624 jalr v0(=t2) ; a0=s1=cornerA, a1=0
                                                        if (sr == 0)
                                                            keep = false;  // 0x862c beq -> 0x86a0
                                                    }
                                                    if (keep) {
                                                        // 0x8634..0x8648 : rec[0]=*(sp+0x198)=listHandle ; rec[1]=(i<<24)|s8reg(d).
                                                        int32_t* rec =
                                                            reinterpret_cast<int32_t*>(clipA);  // a3 = sp+0x160
                                                        rec[0] = listHandle;                    // sw a0,352(sp)
                                                        rec[1] = (i << ::manager::kCollisionSurfGroupShift) |
                                                                 d;  // sw v0,356(sp)
                                                        // ---- 0x864c..0x8660 : dep-twin RECORD callback (t3) ----
                                                        // if (recCb) { if (recCb(rec(sp+0x160), userArg) == 0) -> advance } (beq 0x86a0).
                                                        if (recCb != 0) {
                                                            int32_t rr = recCb(
                                                                rec, userArg);  // 0x8658 jalr v0(=t3) ; a0=sp+0x160
                                                            if (rr == 0)
                                                                keep = false;  // 0x8660 beq -> 0x86a0
                                                        }
                                                        if (keep) {
                                                            // ClipCollisionDB(out, posPtr, paramBlk+0x20(seed), rec)  (0x8674)
                                                            int64_t db = ::manager::ClipCollisionDB(
                                                                reinterpret_cast<std::uint8_t*>(out), pos, blk120,
                                                                const_cast<std::int32_t*>(rec));  // a3 = sp+0x160
                                                            if (db != 0) {
                                                                out[0] = rec[0];  // CopyCollisionDBData, inlined
                                                                out[1] = rec[1];
                                                                depHit = true;  // sw 1,456 (0x8694)
                                                                std::memcpy(
                                                                    blk120,
                                                                    reinterpret_cast<const uint8_t*>(
                                                                        reinterpret_cast<
                                                                            const ::manager::CollisionPoint*>(out)
                                                                            ->hitPoint),
                                                                    16);  // sq 288
                                                            }
                                                        }
                                                    }
                                                }
                                            }  // s2/s6/d advance is the for-header (0x86a0..0x86b0)
                                            // 0x86b4 : if depHit -> objHit = 1 (movn v1,1,depHit ; sw v1,452).
                                            if (depHit)
                                                objHit = true;
                                        }
                                    }
                                }

                                if (objHit) {
                                    anyHit = true;  // sp+0x1C0 (sw 1,448 @0x86d8)
                                    store(bestRec, load(reinterpret_cast<const uint8_t*>(
                                                       reinterpret_cast<const ::manager::CollisionPoint*>(out)
                                                           ->hitPoint)));  // sq 160 @0x86dc
                                }
                            }  // *(s4+4) != 0  (0x7f2c beq -> 0x86f8 skips everything above)

                            // ---- outer advance (0x86f8..0x8730) ----
                            surfCount = hdr->groupCount;  // lw v1,4(s8) @0x86e8/0x86f4
                            ++curGroup;
                            ++i;
                            triRow += 0x40;
                            quadRow += 0x40;
                            depRow += 0x40;
                            if (i >= surfCount)
                                break;  // 0x8708 slt ; 0x872c bne
                        }  // outer surface-group loop

                        // 0x8734 : if anyHit -> out+0x40 = bestRec (0x873c lq 160 / 0x8748 sq 64(s5)).
                        if (anyHit) {
                            store(
                                reinterpret_cast<uint8_t*>(reinterpret_cast<::manager::CollisionPoint*>(out)->hitPoint),
                                load(bestRec));
                            // 0x8754 : v1 != 0 -> found = 1 AND bestSeed = load(out+0x40)
                            // (0x875c lq v0,64(s5) ; 0x8760 sw v1,404 ; 0x8764 sq v0,128(sp)).
                            store(bestSeed, load(reinterpret_cast<const uint8_t*>(
                                                reinterpret_cast<const ::manager::CollisionPoint*>(out)->hitPoint)));
                            found = true;
                        }
                    }
                }
            }
        }
    }

    if (listHandle != 0)
        ::kernel::isysGroupForExit(listHandle);  // 0x8790
    return found;
}

}  // namespace manager
