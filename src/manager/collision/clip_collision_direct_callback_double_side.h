#pragma once

#include <cstdint>
#include <cstring>

#include "clip_collision_direct_callback.h"  // ccd_* helpers (usings at manager scope),
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"
#include "collision_point_struct.h"
// BSP A/B/C, invmat,
// iosAbsVector / _CalcCollisionMultiDepSurfBoundary / EntryModifiedManager,
// isysGroupForFirst / isysGroupForNext / isysGroupForExit

namespace manager {

// Exact port of ClipCollisionDirectCallBackDoubleSide (RETAIL MANAGER 0x402B7638)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402AA720 -- BSP path gated by a segB0 cylinder test; U8U24 root via the visitors
inline int64_t ClipCollisionDirectCallBackDoubleSide(int32_t* out, float* pos, float* ray, int32_t params,
                                                     int32_t dbConfig, ccd_FilterFn filterCb, ccd_ObjPreFn preCb,
                                                     ccd_LeafPreFn sweepCb, ccd_LeafRecFn recCb, void* userArg) {
    using namespace vu0;

    // ---- stack-frame quads/scalars (host mirror of the 608-byte PS2 frame) ----
    float dirBasis[16];         // sp+0x00 — invmat's 2nd out.  SIXTEEN floats:
                                //   a1 = sp+0 and the matrix sink a0 = sp+0x40
                                //   are 64 bytes apart, so the callee's second
                                //   output occupies sp+0x00..0x3F.
    float M[16];                // sp+0x40 (s6 = sp+0x40 @0x400FA814)
    float bestSeed[4];          // sp+0x80
    float cc[4];                // sp+0x90 (s0 @0x400FA800)
    float bestRec[4];           // sp+0xA0
    float segXform[16];         // sp+0xB0 (s8 @0x400FA938; spilled to sp+0x1E0)
    float segB0[4];             // sp+0xF0
    ccd_paramBlk leafParams{};  // sp+0x100 in its leaf-parameter role
    float blk100[4];            // sp+0x100 quad-scratch role
    float blk110[4];            // sp+0x110
    float blk120[4];            // sp+0x120
    // sp+0x130..0x180 lives in the ps2mem arena: sp+0x130 (0xACE4) and sp+0x160 (0xB09C) are
    // handed to recCb, whose consumers take the record as a 32-bit address.
    static thread_local std::uintptr_t s_recFrame = ::kernel::ps2mem::createPartition(0x50, 0x40);
    int32_t* const recDB = reinterpret_cast<int32_t*>(s_recFrame + 0x00);   // sp+0x130
    float* const absScratch = reinterpret_cast<float*>(s_recFrame + 0x10);  // sp+0x140
    float* const vcScratch = reinterpret_cast<float*>(s_recFrame + 0x20);   // sp+0x150
    float* const clipA = reinterpret_cast<float*>(s_recFrame + 0x30);       // sp+0x160 (s2)
    float* const clipB = reinterpret_cast<float*>(s_recFrame + 0x40);       // sp+0x170 (s1)
    std::memset(cc, 0, sizeof(cc));
    std::memset(blk100, 0, sizeof(blk100));
    std::memset(blk110, 0, sizeof(blk110));
    std::memset(blk120, 0, sizeof(blk120));
    std::memset(recDB, 0, 0x10);

    const uint8_t* M8 = reinterpret_cast<const uint8_t*>(M);

    float rayDepth = ::manager::freshre_a_detail::fra_GetArbitraryDirectionInverseMatrix(M, dirBasis, pos, ray);

    bool found = false;  // sp+0x194 (sw zero,404 @0x400FA7A0,
                         //   the bc1t delay slot — runs on both arms)
    if (rayDepth < 0.0f)
        return 0;

    // ---- 0x400FA7A4..0x400FA7C0 : bestSeed = load(ray) ; iter = isysGroupForFirst(params,0) ----
    store(bestSeed, load(reinterpret_cast<const uint8_t*>(ray)));
    int32_t listHandle = 0;
    int32_t iter = ::kernel::isysGroupForFirst(params);

    // ================== per-object loop (top 0x400FA7D0) ==================
    // 0x400FB1E0/0x400FB1E4 : iter = isysGroupForNext(iter, 0)
    for (; iter != 0; iter = ::kernel::isysGroupForNext(iter)) {  // 0x400FB1F4 bne a0,zero,0x400FA7D0
        // 0x400FA7D4 `lw v1,0(v1)` reads the OBJECT out of the PS2 list NODE.  The
        // host isys cursor IS the object (kernel::isysGroupFor{First,Next} return
        // node.objDataPtr), so that indirection must NOT be reproduced.
        int32_t objHandle = iter;  // lw v1,0(v1)   [host isys seam]
        listHandle = objHandle;    // sp+0x198 (sw v1,408 @0x400FA7DC)

        // ---- 0x400FA7D0..0x400FA7F4 : per-object FILTER callback (t1) ----
        // if (filterCb) { if (filterCb(objHandle, userArg) == 0) -> next object }
        if (filterCb != nullptr) {
            int32_t fr = filterCb(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)),
                                  userArg);  // 0x400FA7E8 jalr v1
            if (fr == 0)
                continue;  // 0x400FA7F0 beq -> 0x400FB1E4
        }

        {
            ::manager::LayoutClass* curLC = ::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(listHandle)));  // jal @0x400FA7FC
            const ::manager::LayoutClass* lcp = curLC;                                  // sp+0x1A0 (sw v0,416)

            if (lcp->collisionEnable != 0) {
                // 0x400FA820 beql : if *(int8*)(curLC+0x1BB) == 0 -> next object (0x400FB1CC).
                //   LIKELY branch: the `daddu v1,zero,zero` delay slot runs only when TAKEN,
                //   which is why v1 (holding curLC on the fall-through) is not clobbered here.
                if (static_cast<const int8_t>(lcp->collisionActive) != 0) {
                    {
                        // 0x400FA828/0x400FA830 : s8coll = *(*(curLC+0x184)+0x20)
                        // 0x400FA844 (bc1t delay, runs on both arms): f21 = *(float*)(curLC+0x90)
                        int32_t collHdr = static_cast<const int32_t>(lcp->collisionData.addr);
                        ::manager::CollisionDbHeader* dbHdr = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
                            static_cast<std::uint32_t>(static_cast<int32_t>(
                                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(static_cast<uint32_t>(collHdr))
                                    ->header20.addr)));  // sp+0x1A4
                        const ::manager::CollisionDbHeader* hdr = dbHdr;
                        float objScale = lcp->scale[0];

                        // 0x400FA838/0x400FA83C : f2 = *(float*)(s8+0x2C) ; f2 != 0 -> broad-phase gate.
                        float boundR = hdr->boundRadius;
                        if (boundR != 0.0f) {
                            float boundReach = boundR * objScale;                            // 0x400FA848
                            int32_t posQuad = static_cast<const int32_t>(lcp->posPtr.addr);  // 0x400FA84C
                            store(cc, ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16), ::vu0::load(M8 + 32),
                                                           ::vu0::load(M8 + 48),
                                                           load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                                               posQuad)))));  // 0x400FA850..0x400FA874
                            if (!(cc[0] * cc[0] + cc[1] * cc[1] < boundReach * boundReach && -boundReach < cc[2] &&
                                  cc[2] < rayDepth + boundReach))
                                continue;  // 0x400FA8C0 -> 0x400FB1CC
                        }

                        // ---- 0x400FA8C8..0x400FA924 : descTab + per-object context ----
                        int32_t descTab = static_cast<const int32_t>(lcp->collisionWork);  // lw v0,372(a0)
                        int32_t surfI = 0;                                                 // sp+0x1BC (sw zero,444)
                        bool anyHit = false;                                               // sp+0x1C0 (sw zero,448)
                        int32_t triBase = ::kernel::ps2mem::ps2ptr<const ::manager::LayoutCollisionWork>(
                                              static_cast<uint32_t>(descTab))
                                              ->groups;    // sp+0x1A8 (lw a0,36(v0))
                        int32_t surfTab = descTab + 0x28;  // sp+0x1AC (addiu v0,v0,40)
                        int32_t triRow = static_cast<const int32_t>(lcp->nodeMatrices2.addr);  // sp+0x1B0
                        const ::manager::CollisionDbGroup* curGroup = hdr->groups.get();
                        int32_t quadRow = static_cast<const int32_t>(lcp->nodeMatrices4.addr);  // sp+0x1B4
                        int32_t depRow = static_cast<const int32_t>(lcp->nodeMatrices10.addr);  // sp+0x1B8
                        store(bestRec, load(bestSeed));  // lq 128 ; sq v1,160 @0x400FA918
                        if (!(hdr->groupCount <= 0)) {
                            // ============ outer surface-group loop (top 0x400FA930) ============
                            // The group count *(s8+4) is RELOADED on every advance (0x400FB164 /
                            // 0x400FB16C), so it is read fresh each pass here too.
                            for (;;) {
                                bool objHit = false;  // sp+0x1C4 (sw zero,452
                                                      //   @0x400FA93C — geometry
                                                      //   path only; the skip path
                                                      //   never reads it)

                                // 0x400FA930/0x400FA934 : *(s4+4) == 0 -> SKIP THIS GROUP ENTIRELY
                                //   (branch target 0x400FB170 is the advance block, PAST the objHit test).
                                if (curGroup->vertices.addr != 0) {
                                    // 0x400FA9B4/0x400FA9B8 : *(s4+0x10) == 0 -> dep tail (0x400FAD70).
                                    //   NOT the per-vertex sweep: that is reached ONLY through
                                    //   bspDesc == 0 below (0x400FAA1C beql -> 0x400FABC8).
                                    if (curGroup->surfaceCount != 0) {
                                        float groupReach = curGroup->boundRadius * objScale;
                                        // segB0(sp+0xF0) = quadRowMat * lq(s4+0x20)  (0x400FA9C4..0x400FA9F0;
                                        //   the transform in v1 is still *(sp+0x1B4) from 0x400FA940).
                                        store(segB0,
                                              ::vu0::mat4_mul_vec4(::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                       static_cast<uint32_t>(quadRow))),
                                                                   ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                   static_cast<uint32_t>(quadRow)) +
                                                                               16),
                                                                   ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                   static_cast<uint32_t>(quadRow)) +
                                                                               32),
                                                                   ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                   static_cast<uint32_t>(quadRow)) +
                                                                               48),
                                                                   load(curGroup->boundCenter)));

                                        // 0x402B78C0..7910: M * segB0 must fall in the segment cylinder, else the dep tail.
                                        bool inReach;
                                        {
                                            float vc0[4];
                                            store(vc0,
                                                  ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                       ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                       load(reinterpret_cast<const uint8_t*>(segB0))));
                                            inReach = vc0[0] * vc0[0] + vc0[1] * vc0[1] < groupReach * groupReach &&
                                                      -groupReach < vc0[2] && vc0[2] < rayDepth + groupReach;
                                        }
                                        if (inReach &&
                                            (preCb == nullptr || preCb(segB0, dirBasis, M, userArg, groupReach) !=
                                                                     0)) {  // 0x400FAA04 jalr v0; beql -> 0x400FAD74
                                            // 0x400FAA14/0x400FAA1C : bspDesc = *(s8coll+0x1C) ; == 0 ->
                                            //   per-vertex sweep (the beql delay slot loads a0 = listHandle).
                                            int32_t bspDesc = static_cast<const int32_t>(hdr->tree.addr);
                                            if (bspDesc == 0) {  // 0x400FABC8
                                                {
                                                    bool s3flag = false;  // s3 (0x400FABC8)
                                                    // a0 for this call is the beql delay-slot load at 0x400FAA20
                                                    // (`lw a0,408(sp)` = listHandle), which runs because the branch is taken.
                                                    ::manager::LayoutClass* pvLC =
                                                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(listHandle)));  // s7 @0x400FABCC
                                                    std::memcpy(blk100, bestRec, 16);             // lq 160 ; sq 256
                                                    // vertex count *(s4+0x10) reloaded per pass (0x400FABE0 / 0x400FAD54).
                                                    for (int32_t v = 0; v < curGroup->surfaceCount; ++v) {
                                                        // surfB = getLayoutClassCollisionIndepSurfBoundary(pvLC, surfI, v)
                                                        //   a1 = *(sp+0x1BC) = surfI, a2 = s0 = v  (0x400FABF4..0x400FAC00).
                                                        uint8_t* surfB = reinterpret_cast<uint8_t*>(
                                                            ::manager::getLayoutClassCollisionIndepSurfBoundary(
                                                                pvLC, static_cast<uint32_t>(surfI),
                                                                static_cast<uint32_t>(v)));
                                                        float* recB = blk110;          // s2 = sp+0x110
                                                        std::memcpy(recB, surfB, 16);  // lq v1,0(v0) ; sq 272
                                                        recB[3] = 1.0f;                // swc1 f0(=1.0),284
                                                        float radius = reinterpret_cast<const ::vu0::vec4f*>(surfB)
                                                                           ->w;  // lwc1 f3,12(v0)
                                                        float* vc = blk120;      // s1 = sp+0x120
                                                        store(vc, ::vu0::mat4_mul_vec4(
                                                                      ::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                      ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                      load(reinterpret_cast<const uint8_t*>(recB))));
                                                        if (!(vc[0] * vc[0] + vc[1] * vc[1] < radius * radius &&
                                                              -radius < vc[2] && vc[2] < rayDepth + radius))
                                                            continue;  // 0x400FAC8C -> advance

                                                        // ---- 0x400FAC90..0x400FACA8 : sweep PRE-FILTER callback (t3) ----
                                                        //   a0 = recB (sp+0x110), a1 = M, a2 = userArg.
                                                        if (sweepCb != nullptr) {
                                                            int32_t sr =
                                                                sweepCb(recB, M, userArg);  // 0x400FACA4 jalr v1
                                                            if (sr == 0)
                                                                continue;  // beql -> advance
                                                        }
                                                        // packed word = (surfI<<24) | v | 0x80000000 (0x400FACB4..0x400FACC8)
                                                        recDB[1] =
                                                            (surfI << ::manager::kCollisionSurfGroupShift) | v |
                                                            static_cast<int32_t>(::manager::kCollisionSurfInGroup);
                                                        recDB[0] = listHandle;  // sw v1,304
                                                        // ---- 0x400FACD4..0x400FACEC : RECORD callback (sp+0x260) ----
                                                        if (recCb != nullptr) {
                                                            int32_t rr = recCb(recDB, userArg);  // 0x400FACE4 jalr v1
                                                            if (rr == 0)
                                                                continue;  // beql -> advance
                                                        }
                                                        // ---- 0x400FACF4..0x400FAD3C : dbConfig-gated fwd/rev DB pair ----
                                                        //   a2/a1 = sp+0x100 seed, a3 = sp+0x130 rec, a1/a2 = pos.
                                                        if ((dbConfig != 2 && ::manager::ClipCollisionDB(
                                                                                  reinterpret_cast<std::uint8_t*>(out),
                                                                                  pos, blk100, recDB) != 0) ||
                                                            (dbConfig != 0 && ::manager::ClipCollisionDB(
                                                                                  reinterpret_cast<std::uint8_t*>(out),
                                                                                  blk100, pos, recDB) != 0)) {
                                                            out[0] = recDB[0];  // CopyCollisionDBData, inlined
                                                            out[1] = recDB[1];
                                                            s3flag = true;  // addiu s3,zero,1
                                                            std::memcpy(
                                                                blk100,
                                                                reinterpret_cast<const uint8_t*>(
                                                                    reinterpret_cast<const ::manager::CollisionPoint*>(
                                                                        out)
                                                                        ->hitPoint),
                                                                16);
                                                        }
                                                    }
                                                    objHit = s3flag;  // sltu s3,zero,s3 ; sw 452
                                                }
                                            } else {
                                                // ---- 0x400FAA24 : s3 = GetLayoutClass(listHandle) ----
                                                ::manager::LayoutClass* const bspLayout =
                                                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                        static_cast<uint32_t>(listHandle)));
                                                uint8_t* bspLayoutBytes = reinterpret_cast<uint8_t*>(bspLayout);
                                                const uint8_t* bspTree =
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bspDesc));

                                                // ---- leaf parameter block, sp+0x100 (0x400FAA3C..0x400FAA74) ----
                                                leafParams = ccd_paramBlk{};
                                                leafParams.recHdrWord = listHandle;     // sw a0,256  @0x400FAA3C
                                                leafParams.layoutCol = bspLayoutBytes;  // sw s3,260  @0x400FAA6C
                                                leafParams.depth = rayDepth;            // swc1 f20,264 @0x400FAA70
                                                leafParams.M1 = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                    static_cast<uint32_t>(triRow));
                                                leafParams.M2 = M8;
                                                leafParams.scale = objScale;
                                                leafParams.config = dbConfig;  // not 0: the leaves get the double-side config word
                                                leafParams.preCb = sweepCb;          // sw v0,284  @0x400FAA60
                                                leafParams.recCb = recCb;            // sw v1,288  @0x400FAA64
                                                leafParams.cbArg = userArg;          // sw a0,292  @0x400FAA68

                                                // ---- clipA = M(depRow)*load(pos) ; clipB = M(depRow)*load(bestRec) ----
                                                //   0x400FAA7C loads the transform from *(sp+0x1B8) = depRow;
                                                //   s2 = sp+0x160 (0x400FAA40), s1 = sp+0x170 (0x400FAAB0).
                                                const uint8_t* mDep =
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(depRow));
                                                store(clipA, ::vu0::mat4_mul_vec4(
                                                                 ::vu0::load(mDep), ::vu0::load(mDep + 16),
                                                                 ::vu0::load(mDep + 32), ::vu0::load(mDep + 48),
                                                                 load(reinterpret_cast<const uint8_t*>(pos))));
                                                store(clipB, ::vu0::mat4_mul_vec4(
                                                                 ::vu0::load(mDep), ::vu0::load(mDep + 16),
                                                                 ::vu0::load(mDep + 32), ::vu0::load(mDep + 48),
                                                                 load(reinterpret_cast<const uint8_t*>(bestRec))));
                                                std::memcpy(recDB, clipA, 16);  // lq 352 ; sq 304
                                                // vcScratch = clipB - clipA ; iosAbsVector(absScratch, vcScratch).
                                                store(vcScratch, vsub(load(clipB), load(clipA)));
                                                ::kernel::iosAbsVector(absScratch, vcScratch);  // jal 0x000118A8

                                                // ---- BSP dispatch selector on the bspDesc block ----
                                                int32_t sel =
                                                    reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)
                                                        ->wideNodes;
                                                int32_t nodeArrBase =
                                                    reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)->nodes;
                                                int32_t nodeIdx =
                                                    reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)
                                                        ->rootNode;
                                                int32_t bspRet;
                                                if (sel != 0) {
                                                    // BSP A (0x402A5478): node = base + idx*16 (sll t0,t0,4).
                                                    uint8_t* node = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                        static_cast<uint32_t>(nodeArrBase + nodeIdx * 16));
                                                    bspRet = clipCollDirectTraverseBspI32(
                                                        out, clipA, clipB,
                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(bspDesc)),
                                                        node, reinterpret_cast<uint8_t*>(&leafParams));
                                                } else {
                                                    ::manager::CollisionDbHeader* s3hdr = ::kernel::ps2mem::ps2ptr<
                                                        ::manager::CollisionDbHeader>(
                                                        static_cast<std::uint32_t>(static_cast<int32_t>(
                                                            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                                                static_cast<uint32_t>(static_cast<const int32_t>(
                                                                    bspLayout->collisionData.addr)))
                                                                ->header20.addr)));
                                                    int32_t triCnt = s3hdr->version;
                                                    uint8_t* node = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                        static_cast<uint32_t>(nodeArrBase + nodeIdx * 8));
                                                    if (triCnt < 3)
                                                        bspRet = clipCollDirectTraverseBspU16(
                                                            out, clipA, clipB,
                                                            ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                static_cast<uint32_t>(bspDesc)),
                                                            node, reinterpret_cast<uint8_t*>(&leafParams));
                                                    else {
                                                        // The 0x402B8E28 dispatch, inlined.
                                                        uint8_t* const dsc = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(bspDesc));
                                                        uint8_t* const pb = reinterpret_cast<uint8_t*>(&leafParams);
                                                        const int32_t ax = static_cast<int32_t>(
                                                            reinterpret_cast<const ::manager::CollisionDbPackedNode*>(
                                                                node)
                                                                ->packed &
                                                            3u);
                                                        if (clipB[ax] <= clipA[ax]) {
                                                            bspRet = clipCollDirectVisitHiBspU8U24(out, clipA, clipB,
                                                                                                   dsc, node, pb);
                                                            if (bspRet == 0)
                                                                bspRet = clipCollDirectVisitLoBspU8U24(
                                                                    out, clipA, clipB, dsc, node, pb);
                                                        } else {
                                                            bspRet = clipCollDirectVisitLoBspU8U24(out, clipA, clipB,
                                                                                                   dsc, node, pb);
                                                            if (bspRet == 0)
                                                                bspRet = clipCollDirectVisitHiBspU8U24(
                                                                    out, clipA, clipB, dsc, node, pb);
                                                        }
                                                    }
                                                }
                                                if (bspRet != 0)
                                                    objHit = true;  // sw a0(=1),452
                                            }
                                        }
                                    }

                                    {
                                        // 0x400FAD70/0x400FAD74 : *(s4+0x50) == 0 -> objHit test (0x400FB144).
                                        if (curGroup->multiDepSurfaceCount != 0) {
                                            // broad-phase, TWO transforms (0x400FAD78..0x400FADE0):
                                            //   blk100(sp+0x100) = quadRowMat * lq(s4+0x60)
                                            //   blk110(sp+0x110) = M * blk100
                                            float depReach = curGroup->multiDepBoundRadius * objScale;
                                            store(blk100,
                                                  ::vu0::mat4_mul_vec4(::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                           static_cast<uint32_t>(quadRow))),
                                                                       ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                       static_cast<uint32_t>(quadRow)) +
                                                                                   16),
                                                                       ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                       static_cast<uint32_t>(quadRow)) +
                                                                                   32),
                                                                       ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                       static_cast<uint32_t>(quadRow)) +
                                                                                   48),
                                                                       load(curGroup->multiDepBoundCenter)));
                                            store(blk110,
                                                  ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                       ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                       load(reinterpret_cast<const uint8_t*>(blk100))));
                                            if ((blk110[0] * blk110[0] + blk110[1] * blk110[1] < depReach * depReach &&
                                                 -depReach < blk110[2] && blk110[2] < rayDepth + depReach)) {
                                                bool depPre = true;
                                                if (preCb != nullptr) {
                                                    int32_t pr =
                                                        preCb(blk100, dirBasis, M, userArg, depReach);  // 0x400FAE48
                                                    if (pr == 0)
                                                        depPre = false;  // beq -> 0x400FB148
                                                }
                                                if (depPre) {
                                                    // segXform = M * quadRow (4 columns), only on this path.
                                                    {
                                                        const uint8_t* qr = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(quadRow));
                                                        for (int c = 0; c < 4; ++c)
                                                            store(segXform + 4 * c,
                                                                  ::vu0::mat4_mul_vec4(
                                                                      ::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                      ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                      load(qr + 16 * c)));
                                                    }
                                                    // ---- setup (0x400FAE58..0x400FAEAC) ----
                                                    const int32_t depCount =
                                                        curGroup->multiDepSurfaceCount;  // sp+0x1D8
                                                    int32_t quadRow2 = static_cast<const int32_t>(
                                                        lcp->nodeMatrices4.addr);     // sp+0x1DC
                                                    int32_t s3surf = surfTab + 0x48;  // s3 (addiu s3,v1,72)
                                                    int32_t s2cursor = static_cast<int32_t>(
                                                        curGroup->multiDepSurfaceSpheres.addr);  // s2, stride 0x10
                                                    bool depHit = false;                         // sp+0x1CC
                                                    int32_t depHdrA =
                                                        static_cast<const int32_t>(hdr->groups.addr);  // sp+0x1D0
                                                    int32_t s7cursor = static_cast<int32_t>(
                                                        curGroup->multiDepSurfaceSlots.addr);  // s7, stride 4
                                                    int32_t s8_14 = static_cast<const int32_t>(
                                                        hdr->vertexGroupLists.addr);   // sp+0x1D4
                                                    std::memcpy(blk120, bestRec, 16);  // lq 160 ; sq 288
                                                    for (int32_t d = 0; d < depCount;  // blez @0x400FAEA8
                                                         ++d, s2cursor += 0x10,
                                                                 s7cursor += 4) {  // 0x400FB114/0x400FB11C/0x400FB120
                                                        int32_t s0idx = *reinterpret_cast<const int32_t*>(
                                                            ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                static_cast<uint32_t>(s7cursor)));  // lw s0,0(s7)
                                                        int32_t markBase =
                                                            ::kernel::ps2mem::ps2ptr<const ::manager::ModifiedManager>(
                                                                static_cast<uint32_t>(s3surf))
                                                                ->modifiedFlags;  // lw v0,8(s3)
                                                        uint8_t mark = *::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(markBase + s0idx));  // lbu a1,0(v0)
                                                        int32_t cornerA =
                                                            ::kernel::ps2mem::ps2ptr<const ::manager::ModifiedManager>(
                                                                static_cast<uint32_t>(s3surf))
                                                                ->elements +
                                                            (s0idx << 4);  // s1
                                                        int32_t corner3 =
                                                            static_cast<const int32_t>(hdr->cornerSurfaces.addr) +
                                                            (s0idx << 6);  // t3
                                                        if (mark == 0) {   // bne a1,zero
                                                            float* recLo = reinterpret_cast<float*>(recDB);
                                                            std::memcpy(recLo,
                                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                            static_cast<uint32_t>(s2cursor)),
                                                                        16);  // lq s2 ; sq 304
                                                            recLo[3] = 1.0f;  // swc1 f22,316
                                                            float fd3 = ::kernel::ps2mem::ps2ptr<const ::vu0::vec4f>(
                                                                            static_cast<uint32_t>(s2cursor))
                                                                            ->w *
                                                                        objScale;
                                                            // absScratch(sp+0x140) = segXform(spill sp+0x1E0) * recLo
                                                            store(absScratch,
                                                                  ::vu0::mat4_mul_vec4(
                                                                      ::vu0::load(
                                                                          reinterpret_cast<const uint8_t*>(segXform)),
                                                                      ::vu0::load(
                                                                          reinterpret_cast<const uint8_t*>(segXform) +
                                                                          16),
                                                                      ::vu0::load(
                                                                          reinterpret_cast<const uint8_t*>(segXform) +
                                                                          32),
                                                                      ::vu0::load(
                                                                          reinterpret_cast<const uint8_t*>(segXform) +
                                                                          48),
                                                                      load(reinterpret_cast<const uint8_t*>(recLo))));
                                                            if (!(absScratch[0] * absScratch[0] +
                                                                          absScratch[1] * absScratch[1] <
                                                                      fd3 * fd3 &&
                                                                  -fd3 < absScratch[2] &&
                                                                  absScratch[2] < rayDepth + fd3))
                                                                continue;  // -> 0x400FB110
                                                            ::manager::_CalcCollisionMultiDepSurfBoundary(
                                                                reinterpret_cast<float*>(
                                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                        static_cast<uint32_t>(cornerA))),
                                                                surfTab, triBase, quadRow2, depHdrA, s8_14, corner3);
                                                            ::manager::EntryModifiedManager(
                                                                ::kernel::ps2mem::ps2ptr<std::int32_t>(
                                                                    static_cast<std::uint32_t>(s3surf)),
                                                                s0idx);
                                                        }
                                                        vu0::vec4f bq = load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(cornerA)));
                                                        bq.w = 1.0f;
                                                        store(absScratch, bq);
                                                        float cornerR2 = ::kernel::ps2mem::ps2ptr<const ::vu0::vec4f>(
                                                                             static_cast<uint32_t>(cornerA))
                                                                             ->w;
                                                        store(vcScratch,
                                                              ::vu0::mat4_mul_vec4(
                                                                  ::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                  ::vu0::load(M8 + 32), ::vu0::load(M8 + 48), bq));
                                                        bool acc = false;
                                                        if (vcScratch[0] * vcScratch[0] + vcScratch[1] * vcScratch[1] <
                                                            cornerR2) {
                                                            float fz = vcScratch[2];
                                                            bool passZneg = true;
                                                            if (!(0.0f <= fz))
                                                                passZneg = (fz * fz < cornerR2);
                                                            if (passZneg) {
                                                                if (fz <= rayDepth)
                                                                    acc = true;
                                                                else {
                                                                    float dd = fz - rayDepth;
                                                                    acc = (dd * dd < cornerR2);
                                                                }
                                                            }
                                                        }
                                                        if (acc) {
                                                            // ---- 0x400FB050..0x400FB06C : dep-twin PRE-FILTER (t3) ----
                                                            //   a0 = cornerA, a1 = 0, a2 = userArg.
                                                            bool keep = true;
                                                            if (sweepCb != nullptr) {
                                                                int32_t sr =
                                                                    sweepCb(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                static_cast<uint32_t>(cornerA)),
                                                                            0, userArg);
                                                                if (sr == 0)
                                                                    keep = false;  // 0x400FB06C beq
                                                            }
                                                            if (keep) {
                                                                // rec(sp+0x160): [0] = listHandle,
                                                                //                [1] = (surfI<<24) | d
                                                                //   (0x400FB074..0x400FB094).
                                                                int32_t* rec = reinterpret_cast<int32_t*>(clipA);
                                                                rec[1] =
                                                                    (surfI << ::manager::kCollisionSurfGroupShift) |
                                                                    d;                // sw v0,356
                                                                rec[0] = listHandle;  // sw a0,352
                                                                // ---- 0x400FB08C..0x400FB0A4 : dep-twin RECORD (sp+0x260) ----
                                                                if (recCb != nullptr) {
                                                                    int32_t rr = recCb(rec, userArg);  // 0x400FB09C
                                                                    if (rr == 0)
                                                                        keep = false;  // 0x400FB0A4 beq
                                                                }
                                                                if (keep) {
                                                                    // ---- 0x400FB0AC..0x400FB0F0 : fwd/rev DB pair ----
                                                                    if ((dbConfig != 2 &&
                                                                         ::manager::ClipCollisionDB(
                                                                             reinterpret_cast<std::uint8_t*>(out), pos,
                                                                             blk120, rec) != 0) ||
                                                                        (dbConfig != 0 &&
                                                                         ::manager::ClipCollisionDB(
                                                                             reinterpret_cast<std::uint8_t*>(out),
                                                                             blk120, pos, rec) != 0)) {
                                                                        out[0] =
                                                                            rec[0];  // CopyCollisionDBData, inlined
                                                                        out[1] = rec[1];
                                                                        depHit = true;  // sw v1(=1),460
                                                                        std::memcpy(
                                                                            blk120,
                                                                            reinterpret_cast<const uint8_t*>(
                                                                                reinterpret_cast<
                                                                                    const ::manager::CollisionPoint*>(
                                                                                    out)
                                                                                    ->hitPoint),
                                                                            16);  // lq 64(s5) ; sq 288
                                                                    }
                                                                }
                                                            }
                                                        }
                                                    }  // s2/s7/d advance is the for-header (0x400FB110..0x400FB12C)
                                                    // 0x400FB130..0x400FB140 : movn — depHit -> objHit = 1.
                                                    if (depHit)
                                                        objHit = true;
                                                }
                                            }
                                        }
                                    }

                                    // 0x400FB144/0x400FB148 : objHit -> anyHit = 1 ; bestRec = load(out+0x40).
                                    if (objHit) {
                                        anyHit = true;  // sw v1(=1),448 @0x400FB154
                                        store(bestRec,
                                              load(reinterpret_cast<const uint8_t*>(
                                                  reinterpret_cast<const ::manager::CollisionPoint*>(out)->hitPoint)));
                                    }
                                }
                                // 0x400FB170..0x400FB1A8
                                ++surfI;          // sp+0x1BC
                                ++curGroup;       // addiu s4,s4,144
                                quadRow += 0x40;  // sp+0x1B4
                                depRow += 0x40;   // sp+0x1B8
                                triRow += 0x40;   // sp+0x1B0
                                if (!(surfI < hdr->groupCount))
                                    break;
                            }  // outer surface-group loop
                        }
                        if (anyHit) {
                            store(
                                reinterpret_cast<uint8_t*>(reinterpret_cast<::manager::CollisionPoint*>(out)->hitPoint),
                                load(bestRec));  // sq v0,64(s5)
                            found = true;        // sw v1,404
                            store(bestSeed,
                                  load(reinterpret_cast<const uint8_t*>(
                                      reinterpret_cast<const ::manager::CollisionPoint*>(out)->hitPoint)));  // sq 128
                        }
                    }
                }
            }
        }
    }

    if (listHandle != 0)
        ::kernel::isysGroupForExit(listHandle);
    return found;  // lw v0,404(sp) @0x400FB210
}

}  // namespace manager
