#pragma once

#include "../geometry/layout_class_struct.h"
#include <cstdint>
#include <cstring>

#include "clip_collision_direct_callback_obj_ary.h"  // ObjAry sibling (pulls the whole CCD lane)
#include "collision_db_header_struct.h"
#include "collision_point_struct.h"

namespace manager {

// Exact port of ClipCollisionDirectCallBackObjAryDoubleSide (RETAIL MANAGER 0x402B69F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A9C10 -- BSP path gated by a segB0 cylinder test; U8U24 root via the visitors
inline int64_t ClipCollisionDirectCallBackObjAryDoubleSide(int32_t* out, float* pos, float* ray, int32_t* objAry,
                                                           int32_t objCount, int32_t dbConfig, ccd_FilterFn filterCb,
                                                           ccd_ObjPreFn preCb, ccd_LeafPreFn sweepCb,
                                                           ccd_LeafRecFn recCb, void* userArg) {
    using namespace vu0;

    // ---- stack-frame quads/scalars (host mirror of the 608-byte PS2 frame) ----
    float dirBasis[16];         // sp+0x00 (invmat 2nd out; the preCb a1 arg @0x9ED8/0xA31C)
    float M[16];                // sp+0x40 (s6 = sp+0x40 per object @0x9CCC)
    float bestSeed[4];          // sp+0x80
    float bestRec[4];           // sp+0xA0
    float segXform[16];         // sp+0xB0 (s8 @0x9E10; spilled to sp+0x1E0 @0xA334)
    float segB0[4];             // sp+0xF0
    ccd_paramBlk leafParams{};  // sp+0x100 leaf-parameter role
    float blk100[4];            // sp+0x100 quad-scratch role (pv seed / dep corner)
    float blk110[4];            // sp+0x110 (pv recB / dep corner in M space)
    float blk120[4];            // sp+0x120 (dep seed)
    // sp+0x130..0x180 lives in the ps2mem arena: sp+0x130 (0xA1BC) and sp+0x160 (0xA574) are
    // handed to recCb, whose consumers take the record as a 32-bit address.
    static thread_local std::uintptr_t s_recFrame = ::kernel::ps2mem::createPartition(0x50, 0x40);
    int32_t* const recDB = reinterpret_cast<int32_t*>(s_recFrame + 0x00);  // sp+0x130
    float* const absScratch =
        reinterpret_cast<float*>(s_recFrame + 0x10);  // sp+0x140 (iosAbsVector out / dep boundary quad)
    float* const vcScratch = reinterpret_cast<float*>(s_recFrame + 0x20);  // sp+0x150 (clipB-clipA / dep vc2)
    float* const clipA = reinterpret_cast<float*>(s_recFrame + 0x30);  // sp+0x160 (s2; also the dep-twin record quad)
    float* const clipB = reinterpret_cast<float*>(s_recFrame + 0x40);  // sp+0x170 (s1)
    std::memset(blk100, 0, sizeof(blk100));
    std::memset(blk110, 0, sizeof(blk110));
    std::memset(blk120, 0, sizeof(blk120));
    std::memset(recDB, 0, 0x10);

    const uint8_t* M8 = reinterpret_cast<const uint8_t*>(M);

    // ---- 0x9C18/0x9C2C + jal @0x9C7C : f20 = invmat(M=sp+0x40, dirBasis=sp+0, pos, ray) ----
    float rayDepth = ::manager::freshre_a_detail::fra_GetArbitraryDirectionInverseMatrix(M, dirBasis, pos, ray);

    bool found = false;  // sp+0x198 (sw zero @0x9C80, jal delay)
    // 0x9C8C c.olt.s f20,0 ; 0x9C90 bc1t -> 0xA6E4 epilogue with v0=0 (delay @0x9C94).
    if (rayDepth < 0.0f)
        return 0;

    store(bestSeed, load(reinterpret_cast<const uint8_t*>(ray)));  // 0x9C98 lq(s0) ; 0x9CA0 sq 128

    // ---- object-array loop: entry 0x9C9C -> test 0xA6C4 ; body 0x9CA8 ; advance 0xA6BC ----
    int32_t idx = 0;           // host mirror of (cursor-a3)/4
    int32_t count = objCount;  // sp+0x188
    // 0xA6B8..0xA6C0 : cursor += 4
    for (;; idx += 1) {
        count -= 1;  // 0xA6C8 addiu v0,v0,-1
        if (count == -1)
            break;  // 0xA6D0/0xA6D8 bne v1,-1
        {
            // ---- 0x9CA8..0x9CBC : per-object FILTER callback (t2) ----
            // v1 = *(sp+0x190) loaded in the loop-test delay slot @0xA6DC.
            if (filterCb != nullptr) {
                int32_t obj0 = objAry[idx];  // 0x9CB8 lw a0,0(v0=cursor)
                if (filterCb(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj0)), userArg) ==
                    0)         // 0x9CB4 jalr ; a1=*(sp+0x270) @0x9CB0
                    continue;  // 0x9CBC beq -> 0xA6BC
            }
            {
                int32_t obj = objAry[idx];  // 0x9CC4/0x9CD4 lw v1,0(cursor) (reload)
                ::manager::LayoutClass* curLC = ::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // jal 0x4026F1A0 @0x9CDC
                //   (delay sw v1,412 : sp+0x19C = obj)
                const ::manager::LayoutClass* lcp = curLC;  // sp+0x1A0 (sw v0,416 @0x9CE4)

                // 0x9CE8 lb : if *(int8*)(curLC+0x1B8)==0 -> advance (0xA6A0 v1=0 -> 0xA6B8).
                if (lcp->collisionEnable != 0) {
                    // 0x9CF4 lb : if *(int8*)(curLC+0x1BB)==0 -> advance (beql 0xA6A4, v1=0).
                    if (static_cast<int8_t>(lcp->collisionActive) != 0) {
                        {
                            // 0x9D00/0x9D08 : s8coll = *(*(curLC+0x184)+0x20) ; 0x9D1C (bc1t delay,
                            // always): f21(margin) = *(float*)(curLC+0x90)
                            int32_t collHdr = static_cast<const int32_t>(lcp->collisionData.addr);
                            ::manager::CollisionDbHeader* dbHdr =
                                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
                                    static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                                             static_cast<uint32_t>(collHdr))
                                                             ->header20.addr)));  // sp+0x1A4
                            const ::manager::CollisionDbHeader* hdr = dbHdr;
                            float objScale = lcp->scale[0];

                            // 0x9D10/0x9D14 : f2 = *(float*)(s8+0x2C) ; if f2 != 0 broad-phase gate.
                            float boundR = hdr->boundRadius;
                            if (boundR != 0.0f) {
                                float boundReach = boundR * objScale;                            // 0x9D20
                                int32_t posQuad = static_cast<const int32_t>(lcp->posPtr.addr);  // 0x9D24
                                float cc[4];                                                     // sp+0x90 (s0 @0x9CD0)
                                store(cc,
                                      ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16), ::vu0::load(M8 + 32),
                                                           ::vu0::load(M8 + 48),
                                                           load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                               static_cast<uint32_t>(posQuad)))));  // 0x9D28..0x9D4C
                                if (!(cc[0] * cc[0] + cc[1] * cc[1] < boundReach * boundReach && -boundReach < cc[2] &&
                                      cc[2] < rayDepth + boundReach))
                                    continue;  // 0x9D50..0x9D98 -> 0xA6A4
                            }

                            // ---- 0x9DA0..0x9DF8 : descTab + per-object context ----
                            int32_t descTab = static_cast<const int32_t>(lcp->collisionWork);
                            bool anyHit = false;  // sp+0x1C0 (sw zero @0x9DB0)
                            int32_t triBase = ::kernel::ps2mem::ps2ptr<const ::manager::LayoutCollisionWork>(
                                                  static_cast<uint32_t>(descTab))
                                                  ->groups;    // sp+0x1A8
                            int32_t surfTab = descTab + 0x28;  // sp+0x1AC
                            const ::manager::CollisionDbGroup* curGroup = hdr->groups.get();
                            int32_t triRow = static_cast<const int32_t>(lcp->nodeMatrices2.addr);   // sp+0x1B0
                            int32_t quadRow = static_cast<const int32_t>(lcp->nodeMatrices4.addr);  // sp+0x1B4
                            int32_t depRow = static_cast<const int32_t>(lcp->nodeMatrices10.addr);  // sp+0x1B8
                            store(bestRec, load(bestSeed));  // 0x9DA4 lq 128 ; 0x9DF0 sq 160

                            // ============ outer surface-group loop (0x9E08..0xA67C) ============
                            // count *(s8+4) is RELOADED every pass (0x9DF8 first, 0xA63C/0xA644 advance).
                            for (int32_t surfI = 0; surfI < hdr->groupCount;) {  // sp+0x1BC
                                bool objHit = false;                             // sp+0x1C4 (binary zeroes it @0x9E14
                                                                                 // on the geometry path only; the skip
                                // path never reads it — hoist is inert)

                                // 0x9E08/0x9E0C : if *(s4+4)==0 -> SKIP THIS GROUP entirely (-> 0xA648 advance).
                                if (curGroup->vertices.addr != 0) {
                                    // 0x9E8C/0x9E90 : if *(s4+0x10)==0 -> dep tail (0xA248). Per-vertex is
                                    // reached ONLY via bspDesc==0 below.
                                    if (curGroup->surfaceCount != 0) {
                                        float groupReach = curGroup->boundRadius * objScale;
                                        // segB0(sp+0xF0) = quadRowMat * lq(s4+0x20) (0x9E9C addiu v0,s4,32 ;
                                        // 0x9EA4 lqc2 vf8,0(v0) ; matrix = v1, still *(sp+0x1B4) from 0x9E18).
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
                                                                   load(curGroup->boundCenter)));  // 0x9EA8..0x9EC8

                                        // ---- 0x9ECC..0x9EE0 : BSP-path PRE-FILTER callback (t3) ----
                                        // a0=segB0 @0x9E94(delay), a1=sp+0 @0x9ED8, a2=M @0x9EE0, a3=userArg @0x9ED4,
                                        // $f12 = the object radius from 0x9EA0.
                                        // 0x402B6C68..6CB8: M * segB0 must fall in the segment cylinder, else the dep tail.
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
                                                                     0)) {  // 0x9EDC jalr; 0x9EE4 beql -> 0xA24C
                                            // 0x9EEC/0x9EF0 : bspDesc = *(s8coll+0x1C); ==0 -> per-vertex
                                            // (beql 0xA0A0, delay lw a0,412 = obj).
                                            int32_t bspDesc = static_cast<const int32_t>(hdr->tree.addr);
                                            if (bspDesc == 0) {  // 0xA0A0
                                                {
                                                    bool s3flag = false;  // s3 (0xA0A0)
                                                    ::manager::LayoutClass* pvLC = ::manager::GetLayoutClass(
                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                                            obj)));  // @0xA0A4 (a0 = beql delay 0x9EF8) -> s7
                                                    std::memcpy(blk100, bestRec, 16);  // 0xA0B0 lq 160 ; 0xA0B4 sq 256
                                                    // vCount *(s4+0x10) RELOADED per pass (0xA0B8 first, 0xA22C advance).
                                                    for (int32_t v = 0; v < curGroup->surfaceCount; ++v) {
                                                        // surfB = getLayoutClassCollisionIndepSurfBoundary(pvLC, surfI, v) @0xA0D4
                                                        uint8_t* surfB = reinterpret_cast<uint8_t*>(
                                                            ::manager::getLayoutClassCollisionIndepSurfBoundary(
                                                                pvLC, static_cast<uint32_t>(surfI),
                                                                static_cast<uint32_t>(v)));
                                                        float* recB = blk110;          // s2 = sp+0x110 (0xA0C4)
                                                        std::memcpy(recB, surfB, 16);  // 0xA0E4 lq ; 0xA0E8 sq 272
                                                        recB[3] = 1.0f;  // 0xA0DC..0xA0EC swc1 f0(=1.0),284
                                                        float radius = reinterpret_cast<const ::vu0::vec4f*>(surfB)
                                                                           ->w;  // 0xA0F0 lwc1 f3,12(v0)
                                                        float vc[4];             // s1 = sp+0x120 (0xA0C8)
                                                        store(vc, ::vu0::mat4_mul_vec4(
                                                                      ::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                      ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                      load(reinterpret_cast<const uint8_t*>(
                                                                          recB))));  // 0xA0F4..0xA118
                                                        if (!(vc[0] * vc[0] + vc[1] * vc[1] < radius * radius &&
                                                              -radius < vc[2] && vc[2] < rayDepth + radius))
                                                            continue;  // 0xA11C..0xA164 -> 0xA22C

                                                        // ---- 0xA168..0xA180 : sweep PRE-FILTER callback (*(sp+0x260)) ----
                                                        // a0=recB(sp+0x110) @0xA174, a1=M @0xA180, a2=userArg @0xA170.
                                                        if (sweepCb != nullptr) {
                                                            if (sweepCb(recB, M, userArg) == 0)  // 0xA17C jalr
                                                                continue;  // 0xA184 beql -> 0xA230
                                                        }
                                                        // packed = (surfI<<24) | v | 0x80000000  (0xA18C..0xA1A0)
                                                        recDB[1] =
                                                            (surfI << ::manager::kCollisionSurfGroupShift) | v |
                                                            static_cast<int32_t>(
                                                                ::manager::kCollisionSurfInGroup);  // sw v0,308 @0xA1A8
                                                        recDB[0] = obj;  // sw v1(*sp+0x19C),304 @0xA1B0
                                                        // ---- 0xA198..0xA1C0 : RECORD callback (*(sp+0x268)) ----
                                                        if (recCb != nullptr) {
                                                            if (recCb(recDB, userArg) ==
                                                                0)         // 0xA1BC jalr ; a1=*(sp+0x270)
                                                                continue;  // 0xA1C4 beql -> 0xA230
                                                        }
                                                        // ---- 0xA1CC..0xA214 : cfg-gated forward/reverse DB pair ----
                                                        if ((dbConfig != 2 && ::manager::ClipCollisionDB(
                                                                                  reinterpret_cast<std::uint8_t*>(out),
                                                                                  pos, blk100, recDB) != 0) ||
                                                            (dbConfig != 0 && ::manager::ClipCollisionDB(
                                                                                  reinterpret_cast<std::uint8_t*>(out),
                                                                                  blk100, pos, recDB) != 0)) {
                                                            out[0] = recDB[0];  // CopyCollisionDBData, inlined
                                                            out[1] = recDB[1];
                                                            s3flag = true;  // 0xA224
                                                            std::memcpy(
                                                                blk100,
                                                                reinterpret_cast<const uint8_t*>(
                                                                    reinterpret_cast<const ::manager::CollisionPoint*>(
                                                                        out)
                                                                        ->hitPoint),
                                                                16);  // 0xA220 lq 64(s5) ; 0xA228 sq 256
                                                        }
                                                    }
                                                    objHit = s3flag;  // 0xA240 sltu ; 0xA244 sw 452
                                                }
                                            } else {
                                                // ---- 0x9EFC : s3 = GetLayoutClass(obj) ; build paramBlk (sp+0x100) ----
                                                ::manager::LayoutClass* const bspLayout = ::manager::GetLayoutClass(
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
                                                uint8_t* bspLayoutBytes = reinterpret_cast<uint8_t*>(bspLayout);
                                                const uint8_t* bspTree =
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bspDesc));
                                                leafParams = ccd_paramBlk{};
                                                leafParams.recHdrWord = obj;            // sw a0,256 @0x9F14
                                                leafParams.layoutCol = bspLayoutBytes;  // sw s3,260 @0x9F44
                                                leafParams.depth = rayDepth;            // swc1 f20,264 @0x9F48
                                                leafParams.M1 = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                    static_cast<uint32_t>(triRow));
                                                leafParams.M2 = M8;
                                                leafParams.scale = objScale;
                                                leafParams.config = dbConfig;  // not 0: the leaves get the double-side config word
                                                leafParams.preCb = sweepCb;          // sw v0(*sp+0x260),284 @0x9F38
                                                leafParams.recCb = recCb;            // sw v1(*sp+0x268),288 @0x9F3C
                                                leafParams.cbArg = userArg;          // sw a0(*sp+0x270),292 @0x9F40
                                                const uint8_t* mDep = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                    static_cast<uint32_t>(depRow));  // 0x9F54 (*(sp+0x1B8))
                                                store(clipA, ::vu0::mat4_mul_vec4(
                                                                 ::vu0::load(mDep), ::vu0::load(mDep + 16),
                                                                 ::vu0::load(mDep + 32), ::vu0::load(mDep + 48),
                                                                 load(reinterpret_cast<const uint8_t*>(pos))));
                                                store(clipB, ::vu0::mat4_mul_vec4(
                                                                 ::vu0::load(mDep), ::vu0::load(mDep + 16),
                                                                 ::vu0::load(mDep + 32), ::vu0::load(mDep + 48),
                                                                 load(reinterpret_cast<const uint8_t*>(bestRec))));
                                                std::memcpy(recDB, clipA, 16);  // 0x9FB8 lq 352 ; 0x9FC0 sq 304
                                                // 0x9FC4..0x9FDC : vcScratch = clipB - clipA ; iosAbsVector(abs, vc).
                                                store(vcScratch, vsub(load(clipB), load(clipA)));
                                                ::kernel::iosAbsVector(absScratch,
                                                                       vcScratch);  // jal 0x000118A8 @0x9FDC

                                                // ---- 0x9FE4 : BSP dispatch selector ----
                                                int32_t bspRet;
                                                if (reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)
                                                        ->wideNodes != 0) {
                                                    // BSP A (0x402A5478): node = *(s0+8) + *(s0+0xC)*16 (0x9FF0..0xA004).
                                                    uint8_t* node =
                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                                            reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)
                                                                ->nodes +
                                                            reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)
                                                                    ->rootNode *
                                                                16));
                                                    bspRet = clipCollDirectTraverseBspI32(
                                                        out, clipA, clipB,
                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(bspDesc)),
                                                        node,
                                                        reinterpret_cast<uint8_t*>(&leafParams));  // @0xA00C
                                                } else {
                                                    // 0xA020..0xA030 : triCnt = **(*(s3+0x184)+0x20) ; <3 -> B else C.
                                                    ::manager::CollisionDbHeader* s3hdr = ::kernel::ps2mem::ps2ptr<
                                                        ::manager::CollisionDbHeader>(
                                                        static_cast<std::uint32_t>(static_cast<int32_t>(
                                                            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                                                static_cast<uint32_t>(static_cast<const int32_t>(
                                                                    bspLayout->collisionData.addr)))
                                                                ->header20.addr)));
                                                    int32_t triCnt = s3hdr->version;
                                                    uint8_t* node =
                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                                            reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)
                                                                ->nodes +
                                                            reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)
                                                                    ->rootNode *
                                                                8));
                                                    if (triCnt < 3)
                                                        bspRet = clipCollDirectTraverseBspU16(
                                                            out, clipA, clipB,
                                                            ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                static_cast<uint32_t>(bspDesc)),
                                                            node,
                                                            reinterpret_cast<uint8_t*>(&leafParams));  // B @0xA084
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
                                                    objHit = true;  // 0xA08C/0xA098
                                            }
                                        }
                                    }

                                    {
                                        // 0xA248/0xA24C : if *(s4+0x50)==0 -> objHit check (0xA61C).
                                        if (curGroup->multiDepSurfaceCount != 0) {
                                            // broad-phase, TWO transforms (0xA254..0xA2B8):
                                            //   blk100(sp+0x100) = quadRowMat * lq(s4+0x60)
                                            //   blk110(sp+0x110) = M * blk100
                                            float depReach = curGroup->multiDepBoundRadius * objScale;  // 0xA254/0xA260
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
                                                 -depReach < blk110[2] &&
                                                 blk110[2] < rayDepth + depReach)) {  // 0xA2BC..0xA304
                                                bool depPre = true;
                                                if (preCb != nullptr) {
                                                    if (preCb(blk100, dirBasis, M, userArg, depReach) ==
                                                        0)               // 0xA320 jalr
                                                        depPre = false;  // 0xA328 beq -> 0xA620 (objHit
                                                                         // reloaded in the delay @0xA32C)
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
                                                    // ---- setup (0xA330..0xA384) ----
                                                    const int32_t depCount2 =
                                                        curGroup->multiDepSurfaceCount;  // sp+0x1D8 @0xA338
                                                    int32_t quadRow2 = static_cast<const int32_t>(
                                                        lcp->nodeMatrices4.addr);     // sp+0x1DC @0xA350
                                                    int32_t s3surf = surfTab + 0x48;  // s3 @0xA34C
                                                    int32_t s2cursor = static_cast<int32_t>(
                                                        curGroup->multiDepSurfaceSpheres.addr);  // s2 @0xA358
                                                    bool depHit = false;                         // sp+0x1CC @0xA35C
                                                    int32_t depHdrA = static_cast<const int32_t>(
                                                        hdr->groups.addr);  // sp+0x1D0 @0xA370
                                                    int32_t s7cursor = static_cast<int32_t>(
                                                        curGroup->multiDepSurfaceSlots.addr);  // s7 @0xA368
                                                    int32_t s8_14 = static_cast<const int32_t>(
                                                        hdr->vertexGroupLists.addr);    // sp+0x1D4 @0xA384
                                                    std::memcpy(blk120, bestRec, 16);   // 0xA360 lq 160 ; 0xA378 sq 288
                                                    for (int32_t d = 0; d < depCount2;  // 0xA380 blez ; 0xA600 bne
                                                         ++d, s2cursor += 0x10,
                                                                 s7cursor += 4) {  // 0xA5EC/0xA5F4/0xA5F8
                                                        int32_t s0idx = *reinterpret_cast<const int32_t*>(
                                                            ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                static_cast<uint32_t>(s7cursor)));  // 0xA398
                                                        int32_t markBase =
                                                            ::kernel::ps2mem::ps2ptr<const ::manager::ModifiedManager>(
                                                                static_cast<uint32_t>(s3surf))
                                                                ->modifiedFlags;  // 0xA39C
                                                        uint8_t mark =
                                                            *::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                                                markBase + s0idx));  // 0xA3A8/0xA3B8 lbu
                                                        int32_t cornerA =
                                                            ::kernel::ps2mem::ps2ptr<const ::manager::ModifiedManager>(
                                                                static_cast<uint32_t>(s3surf))
                                                                ->elements +
                                                            (s0idx << 4);  // 0xA3AC/0xA3B4/0xA3BC (s1)
                                                        int32_t corner3 =
                                                            static_cast<const int32_t>(hdr->cornerSurfaces.addr) +
                                                            (s0idx << 6);  // 0xA3B0/0xA3A4/0xA3C4 (t3)
                                                        if (mark == 0) {   // 0xA3C0 bne -> 0xA484
                                                            float* recLo = reinterpret_cast<float*>(recDB);
                                                            std::memcpy(recLo,
                                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                            static_cast<uint32_t>(s2cursor)),
                                                                        16);  // 0xA3C8/0xA3D0
                                                            recLo[3] = 1.0f;  // 0xA3D8 swc1 f22
                                                            float fd3 = ::kernel::ps2mem::ps2ptr<const ::vu0::vec4f>(
                                                                            static_cast<uint32_t>(s2cursor))
                                                                            ->w *
                                                                        objScale;  // 0xA3DC/0xA3E0
                                                            // absScratch(sp+0x140) = segXform * recLo (a0=*(sp+0x1E0) @0xA3CC).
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
                                                                      load(reinterpret_cast<const uint8_t*>(
                                                                          recLo))));  // 0xA3E4..0xA408
                                                            if (!(absScratch[0] * absScratch[0] +
                                                                          absScratch[1] * absScratch[1] <
                                                                      fd3 * fd3 &&
                                                                  -fd3 < absScratch[2] &&
                                                                  absScratch[2] < rayDepth + fd3))  // 0xA40C..0xA454
                                                                continue;                           // -> 0xA5E8
                                                            // _CalcCollisionMultiDepSurfBoundary @0xA470 (args above).
                                                            ::manager::_CalcCollisionMultiDepSurfBoundary(
                                                                reinterpret_cast<float*>(
                                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                        static_cast<uint32_t>(cornerA))),
                                                                surfTab, triBase, quadRow2, depHdrA, s8_14, corner3);
                                                            ::manager::EntryModifiedManager(
                                                                ::kernel::ps2mem::ps2ptr<std::int32_t>(
                                                                    static_cast<std::uint32_t>(s3surf)),
                                                                s0idx);  // @0xA47C EntryModifiedManager
                                                        }
                                                        // ---- 0xA484 join (both mark values): ----
                                                        vu0::vec4f bq = load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(cornerA)));
                                                        bq.w = 1.0f;            // 0xA484/0xA48C/0xA490
                                                        store(absScratch, bq);  // sq 320 @0xA48C
                                                        float cornerR2 = ::kernel::ps2mem::ps2ptr<const ::vu0::vec4f>(
                                                                             static_cast<uint32_t>(cornerA))
                                                                             ->w;  // 0xA494 lwc1 f2,12(s1)
                                                        store(vcScratch, ::vu0::mat4_mul_vec4(
                                                                             ::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                             ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                             bq));  // 0xA498..0xA4BC
                                                        // accept (0xA4C0..0xA524), f2c NOT squared:
                                                        //   x^2+y^2 < f2c ; z<0 -> z^2 < f2c ;
                                                        //   z <= f20 -> ACCEPT else (z-f20)^2 < f2c.
                                                        bool acc = false;
                                                        if (vcScratch[0] * vcScratch[0] + vcScratch[1] * vcScratch[1] <
                                                            cornerR2) {
                                                            float fz = vcScratch[2];
                                                            bool passZneg = true;
                                                            if (!(0.0f <= fz))
                                                                passZneg = (fz * fz < cornerR2);  // 0xA4E8/0xA4F8
                                                            if (passZneg) {
                                                                if (fz <= rayDepth)
                                                                    acc = true;  // 0xA504/0xA508
                                                                else {
                                                                    float dd = fz - rayDepth;    // 0xA510
                                                                    acc = (dd * dd < cornerR2);  // 0xA514/0xA518
                                                                }
                                                            }
                                                        }
                                                        if (acc) {
                                                            // ---- 0xA528..0xA540 : dep-twin PRE-FILTER (*(sp+0x260)) ----
                                                            // a0=cornerA @0xA534, a1=0 @0xA540, a2=userArg @0xA530.
                                                            bool keep = true;
                                                            if (sweepCb != nullptr) {
                                                                if (sweepCb(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                static_cast<uint32_t>(cornerA)),
                                                                            0, userArg) == 0)  // 0xA53C jalr
                                                                    keep = false;              // 0xA544 beq -> 0xA5EC
                                                            }
                                                            if (keep) {
                                                                // 0xA54C..0xA56C : rec(sp+0x160): [0]=obj, [1]=(surfI<<24)|d.
                                                                int32_t* rec = reinterpret_cast<int32_t*>(clipA);
                                                                rec[0] = obj;  // sw a0(*sp+0x19C),352 @0xA56C
                                                                rec[1] =
                                                                    (surfI << ::manager::kCollisionSurfGroupShift) |
                                                                    d;  // sw v0,356 @0xA560 (d = *(sp+0x1C8))
                                                                // ---- 0xA564..0xA578 : dep-twin RECORD cb (*(sp+0x268)) ----
                                                                if (recCb != nullptr) {
                                                                    if (recCb(rec, userArg) == 0)  // 0xA574 jalr
                                                                        keep = false;  // 0xA57C beq -> 0xA5EC
                                                                }
                                                                if (keep) {
                                                                    // ---- 0xA584..0xA5C8 : cfg-gated fwd/rev DB pair ----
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
                                                                        depHit = true;  // 0xA5DC/0xA5E0
                                                                        std::memcpy(
                                                                            blk120,
                                                                            reinterpret_cast<const uint8_t*>(
                                                                                reinterpret_cast<
                                                                                    const ::manager::CollisionPoint*>(
                                                                                    out)
                                                                                    ->hitPoint),
                                                                            16);  // 0xA5D8 lq 64(s5) ; 0xA5E4 sq 288
                                                                    }
                                                                }
                                                            }
                                                        }
                                                    }  // s2/s7/d advance is the for-header (0xA5EC..0xA604)
                                                    // 0xA608..0xA618 : movn — if depHit -> objHit = 1.
                                                    if (depHit)
                                                        objHit = true;
                                                }
                                            }
                                        }
                                    }

                                    // 0xA61C/0xA620 : if objHit -> anyHit=1 ; bestRec = load(out+0x40).
                                    if (objHit) {
                                        anyHit = true;  // sw v1,448 @0xA62C
                                        store(bestRec, load(reinterpret_cast<const uint8_t*>(out) +
                                                            0x40));  // 0xA628 lq 64(s5) ; 0xA630 sq 160
                                    }
                                }
                                // 0xA648..0xA680
                                ++curGroup;       // 0xA64C
                                quadRow += 0x40;  // 0xA65C..0xA664 (sp+0x1B4)
                                depRow += 0x40;   // 0xA668..0xA670 (sp+0x1B8)
                                triRow += 0x40;   // 0xA674..0xA680 (sp+0x1B0)
                                ++surfI;          // 0xA650/0xA654
                            }  // outer surface-group loop

                            // ---- per-object tail (0xA684..0xA6B4) ----
                            // 0xA688 : anyHit -> out+0x40 = bestRec ; v1=1 ; then 0xA6A4 : v1 ->
                            // found=1 ; bestSeed = load(out+0x40).
                            if (anyHit) {
                                store(reinterpret_cast<uint8_t*>(
                                          reinterpret_cast<::manager::CollisionPoint*>(out)->hitPoint),
                                      load(bestRec));  // sq v0,64(s5) @0xA698
                                found = true;          // sw v1,408 @0xA6B0
                                store(bestSeed,
                                      load(reinterpret_cast<const uint8_t*>(
                                          reinterpret_cast<const ::manager::CollisionPoint*>(out)
                                              ->hitPoint)));  // 0xA6AC lq ; 0xA6B4 sq 128
                            }
                        }
                    }
                }
            }
        }
    }

    return found;  // 0xA6E0 lw v0,408(sp)
}

}  // namespace manager
